// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTextureLayerStack.h"

#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "TextureCompiler.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/Package.h"

#include "OdysseyPixelFormat.h"
#include "OdysseyRenderContext.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTextureLayer.h"
#include "OdysseyTextureLayerFolder.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyRasterContentBlocks.h"

#include "ULISLoaderModule.h"
#include "ULISUtils.h"

UOdysseyTextureLayerStack*
UOdysseyTextureLayerStack::CreateEmptyFromTexture(UTexture2D* iTexture, UObject* iOuter)
{
    UOdysseyTextureLayerStack* layerStack = NewObject<UOdysseyTextureLayerStack>(iOuter, "LayerStack", RF_Public | RF_Transactional);
    layerStack->mInvalidTileMap = FOdysseyInvalidTileMap(64, iTexture->Source.GetSizeX(), iTexture->Source.GetSizeY());
    return layerStack;
}

UOdysseyTextureLayerStack*
UOdysseyTextureLayerStack::CreateFromTexture(UTexture2D* iTexture, UObject* iOuter)
{
    UOdysseyTextureLayerStack* layerStack = NewObject<UOdysseyTextureLayerStack>(iOuter, "LayerStack", RF_Public | RF_Transactional);
    layerStack->mInvalidTileMap = FOdysseyInvalidTileMap(64, iTexture->Source.GetSizeX(), iTexture->Source.GetSizeY());

    //Add first layer image
    UOdysseyTextureLayerImageRaster* layer = Cast<UOdysseyTextureLayerImageRaster>(layerStack->CreateLayer(UOdysseyTextureLayerImageRaster::StaticClass()));

    //Set the layer as Current Layer
    layerStack->GetLayerRoot()->AddChild(layer);
    layerStack->SetCurrentLayer(layer);

    //Fill LayerImage with content of Texture
    Odyssey::RasterContentBlocks::EditBlock(layer->GetRasterContent(),
        [&](::ULIS::FBlock& iBlock)
        {
            FillOdysseyBlockFromUTextureData(&iBlock, iTexture, iBlock.Format());
        }
    );

    return layerStack;
}

UOdysseyTextureLayerStack*
UOdysseyTextureLayerStack::CreateWithEmptyRasterLayer(UTexture2D* iTexture, UObject* iOuter)
{
    UOdysseyTextureLayerStack* layerStack = NewObject<UOdysseyTextureLayerStack>(iOuter, "LayerStack", RF_Public | RF_Transactional);
    layerStack->mInvalidTileMap = FOdysseyInvalidTileMap(64, iTexture->Source.GetSizeX(), iTexture->Source.GetSizeY());

    //Add first layer image
    UOdysseyTextureLayerImageRaster* layer = Cast<UOdysseyTextureLayerImageRaster>(layerStack->CreateLayer(UOdysseyTextureLayerImageRaster::StaticClass()));

    //Set the layer as Current Layer
    layerStack->GetLayerRoot()->AddChild(layer);
    layerStack->SetCurrentLayer(layer);

    return layerStack;
}

UOdysseyTextureLayerStack*
UOdysseyTextureLayerStack::CreateWithEmptyVectorLayer(UTexture2D* iTexture, UObject* iOuter)
{
    UOdysseyTextureLayerStack* layerStack = NewObject<UOdysseyTextureLayerStack>(iOuter, "LayerStack", RF_Public | RF_Transactional);
    layerStack->mInvalidTileMap = FOdysseyInvalidTileMap(64, iTexture->Source.GetSizeX(), iTexture->Source.GetSizeY());

    //Add first layer image
    UOdysseyTextureLayerImageVector* layer = Cast<UOdysseyTextureLayerImageVector>(layerStack->CreateLayer(UOdysseyTextureLayerImageVector::StaticClass()));

    //Set the layer as Current Layer
    layerStack->GetLayerRoot()->AddChild(layer);
    layerStack->SetCurrentLayer(layer);

    return layerStack;
}

namespace
{
/** Rounds a float image to 8 bits when it is read into an 8-bit block, which a raw conversion would truncate. */
void RoundFloatImageForBlock(FImage& Image, ::ULIS::eFormat BlockFormat)
{
    const bool bFloatImage = Image.Format == ERawImageFormat::RGBA16F || Image.Format == ERawImageFormat::RGBA32F;
    if (!bFloatImage || ULIS_R_FLOATING(BlockFormat) || ULIS_R_DEPTH(BlockFormat) != 1)
        return;

    // The values are the bytes to write, already encoded when needed: no gamma conversion.
    FImage RoundedImage;
    Image.CopyTo(RoundedImage, ERawImageFormat::BGRA8, EGammaSpace::Linear);
    Image = MoveTemp(RoundedImage);
}

/** Reads an area of the render target back into the same area of a block, converted to its format. Waits for the GPU. */
void ReadbackRect(UTextureRenderTarget2D* RenderTarget, const FIntRect& Rect, ::ULIS::FBlock& Destination)
{
    FImage OutImage;
    if (!FImageUtils::GetRenderTargetImage(RenderTarget, OutImage, Rect))
        return;

    RoundFloatImageForBlock(OutImage, Destination.Format());
    const ::ULIS::eFormat srcFormat = ULISFormatForRawImageFormat(OutImage.Format);
    ::ULIS::FBlock src(OutImage.GetWidth(), OutImage.GetHeight(), srcFormat);
    CopyImageToBlock(OutImage, &src);

    ::ULIS::FContext& ctx = IULISLoaderModule::StaticFindOrAddContext(Destination.Format());
    ctx.ConvertFormat(src, Destination, src.Rect(), ::ULIS::FVec2I(Rect.Min.X, Rect.Min.Y));
    ctx.Finish();
}
}

UOdysseyTextureLayerStack::~UOdysseyTextureLayerStack()
{
    IOdysseyRenderingAbility::OnRenderingChangedDelegate().RemoveAll(this);
    FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
}

UOdysseyTextureLayerStack::UOdysseyTextureLayerStack()
{
    SupportedLayerClasses.Add(UOdysseyTextureLayerFolder::StaticClass());
    SupportedLayerClasses.Add(UOdysseyTextureLayerImageRaster::StaticClass());
    SupportedLayerClasses.Add(UOdysseyTextureLayerImageVector::StaticClass());

    IOdysseyRenderingAbility::OnRenderingChangedDelegate().AddUObject(this, &UOdysseyTextureLayerStack::OnRenderingChanged);
    FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject(this, &UOdysseyTextureLayerStack::OnObjectPropertyChanged);
}

bool
UOdysseyTextureLayerStack::IsSRGB() const
{
    UTexture2D* texture = GetTexture();
    if (!texture)
        return false;

    const ETextureSourceFormat format = texture->Source.GetFormat();
    return (format == TSF_BGRA8 || format == TSF_G8) && texture->SRGB;
}

bool
UOdysseyTextureLayerStack::UsesLinearCompositing() const
{
    const UOdysseyTextureLayerStackUserData* userData = Cast<UOdysseyTextureLayerStackUserData>(GetOuter());
    return userData && userData->bLinearCompositing;
}

bool
UOdysseyTextureLayerStack::KeepsBytesOnSRGBChange() const
{
    const UOdysseyTextureLayerStackUserData* userData = Cast<UOdysseyTextureLayerStackUserData>(GetOuter());
    return !userData || userData->SRGBChangePolicy == EOdysseyTextureSRGBChangePolicy::KeepBytes;
}

EOdysseyColorConversion
UOdysseyTextureLayerStack::GetLayerColorConversion() const
{
    return IsSRGB() && !UsesLinearCompositing() ? EOdysseyColorConversion::Encode : EOdysseyColorConversion::None;
}

EOdysseyColorConversion
UOdysseyTextureLayerStack::GetDisplayColorConversion(const UOdysseyLayer* RenderedLayer) const
{
    return RenderedLayer && GetLayerColorConversion() == EOdysseyColorConversion::None && IsSRGB()
        ? EOdysseyColorConversion::Encode
        : EOdysseyColorConversion::None;
}

EOdysseyColorConversion
UOdysseyTextureLayerStack::GetContentColorConversion(const FOdysseyRenderContext& RenderContext) const
{
    return IsSRGB() && UsesLinearCompositing() ? EOdysseyColorConversion::Encode : EOdysseyColorConversion::None;
}

ETextureRenderTargetFormat
UOdysseyTextureLayerStack::GetCompositingFormat() const
{
    UTexture2D* texture = GetTexture();
    if (!texture)
        return RTF_RGBA8;

    switch (texture->Source.GetFormat())
    {
        // 16-bit and float textures are blended in 32-bit floats, which keep every 16-bit value.
        case TSF_R16F:
        case TSF_G16:
        case TSF_RGBA16:
        case TSF_RGBA16F:
        case TSF_R32F:
        case TSF_RGBA32F:
            return RTF_RGBA32f;

        default:
            // Linear colors need more than 8 bits to keep every sRGB encoded color.
            return IsSRGB() && UsesLinearCompositing() ? RTF_RGBA16f : RTF_RGBA8;
    }
}

void
UOdysseyTextureLayerStack::ColorSettingsChanged()
{
    for (UOdysseyLayer* layer : GetLayers())
    {
        if (UOdysseyTextureLayer* textureLayer = Cast<UOdysseyTextureLayer>(layer))
            textureLayer->ColorSettingsChanged();
    }
    // The stack renders the same layers with other colors.
    RenderingChanged(EOdysseyRenderingChangeType::Pixels);
}

void
UOdysseyTextureLayerStack::OnObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent)
{
    if (!Object || Object != GetTexture())
        return;

    // The sRGB setting changes how the layers interpret the bytes of the texture.
    // Changes without property name are ignored: texture compilations send them, while no texture may be compiled.
    const FName PropertyName = PropertyChangedEvent.GetPropertyName();
    if (PropertyName == GET_MEMBER_NAME_CHECKED(UTexture, SRGB))
    {
        ColorSettingsChanged();
    }

    // Broadcast before the texture rebuilds its resource from the source, which holds the final render.
    const bool bRebuildsResource = !PropertyName.IsNone() && PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive;
    if (bRebuildsResource && mTextureFastUpdateSurface.IsValid())
    {
        bUploadDisplayedPixels = true;
    }
}

void
UOdysseyTextureLayerStack::PostLoad()
{
    Super::PostLoad();
    UTexture2D* texture = GetTexture();
    if (texture)
    {
        mInvalidTileMap = FOdysseyInvalidTileMap(64, texture->Source.GetSizeX(), texture->Source.GetSizeY());
    }
}

/* int
UOdysseyTextureLayerStack::GetWidth() const
{
    UTexture2D* texture = GetTexture();
    if (!texture)
        return Super::GetWidth();

    return texture->GetSizeX();
}

int
UOdysseyTextureLayerStack::GetHeight() const
{
    UTexture2D* texture = GetTexture();
    if (!texture)
        return Super::GetHeight();

    return texture->GetSizeY();
} */

UTexture2D*
UOdysseyTextureLayerStack::GetTexture() const
{
    UObject* outer = GetOuter();
    while(outer)
    {
        if (outer->GetClass() == UTexture2D::StaticClass())
            return Cast<UTexture2D>(outer);

        outer = outer->GetOuter();
    }

    return nullptr;
}

FIntRect
UOdysseyTextureLayerStack::GetDefaultRenderRect() const
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return FIntRect(0, 0, 0, 0);

    return FIntRect(0, 0, texture->Source.GetSizeX(), texture->Source.GetSizeY());
}

void
UOdysseyTextureLayerStack::OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyTextureLayerStack::OnRenderingChanged);
    const FGuid& eventId =  iEvent.GetId();
    TArray<FOdysseyRenderingCompositionEntry> composition = GetRenderingComposition(EOdysseyRenderingType::Editor, 0);
    if (!UE::OdysseyRendering::ContainsRenderingId(composition, eventId))
        return;

    if (!EnumHasAnyFlags(iEvent.GetFlags(), EOdysseyRenderingChangeFlags::Interactive))
    {
        //PATCH BEGIN: because Unreal Undo does not make package dirty correctly
        MarkPackageDirty();
        //PATCH END:
    }

    if (iEvent.GetType() == EOdysseyRenderingChangeType::Pixels)
    {
        mInvalidTileMap.Invalidate(iEvent.GetRects());
    }
    else if (iEvent.GetType() == EOdysseyRenderingChangeType::Composition)
    {
        mInvalidTileMap.Invalidate();
    }

    if (mTextureUpdateMode == EOdysseyTextureLayerStackTextureUpdateMode::Instantaneous)
        UpdateTexture();
}

TSharedPtr<FOdysseySurfaceTexture2DEditable>
UOdysseyTextureLayerStack::GetSurface() const
{
    return mTextureFastUpdateSurface;
}

void
UOdysseyTextureLayerStack::InactivateTextureFastUpdate()
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    FCoreUObjectDelegates::OnPreObjectPropertyChanged.RemoveAll(this);
    UPackage::PreSavePackageWithContextEvent.RemoveAll(this);
    UPackage::PackageSavedWithContextEvent.RemoveAll(this);
    if (RenderPreview)
    {
        RenderPreview->OnInvalidated().Remove(RenderPreviewInvalidatedHandle);
        RenderPreview.Reset();
    }
    CompressTexture();
    texture->UpdateResource();
    mTextureFastUpdateSurface = nullptr;
    // The render target, as large as the texture, is created again when the layers are rendered next.
    if (RenderTarget)
    {
        RenderTarget->ReleaseResource();
        RenderTarget = nullptr;
    }
}

void
UOdysseyTextureLayerStack::ActivateTextureFastUpdate()
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    mTextureFastUpdateSurface = MakeShared<FOdysseySurfaceTexture2DEditable>(texture);
    UncompressTexture();

    FCoreUObjectDelegates::OnPreObjectPropertyChanged.AddUObject(this, &UOdysseyTextureLayerStack::OnPreGlobalObjectPropertyChanged);
    UPackage::PreSavePackageWithContextEvent.AddUObject(this, &UOdysseyTextureLayerStack::OnPackagePreSave);
    UPackage::PackageSavedWithContextEvent.AddUObject(this, &UOdysseyTextureLayerStack::OnPackageSaved);
}

void
UOdysseyTextureLayerStack::UncompressTexture()
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    FTextureFormatSettings textureFormatSettings;
    texture->GetLayerFormatSettings(0, textureFormatSettings);

    // Create new Texture Properties Backup
    mTextureCompressionNone = textureFormatSettings.CompressionNone;

    // Overwrite Texture properties
    textureFormatSettings.CompressionNone = 1;
    mPreviousMipSettings = texture->MipGenSettings;
    texture->MipGenSettings = TextureMipGenSettings::TMGS_NoMipmaps;
    texture->SetLayerFormatSettings(0, textureFormatSettings);

    //needed because we need the texture resource to be uncompressed and ready for edition
    texture->UpdateResource();
    FTextureCompilingManager::Get().FinishCompilation({ texture });
    texture->TemporarilyDisableStreaming(); //needed to be able to draw on previously streamed textures, avoids using NoMipMaps
}

void
UOdysseyTextureLayerStack::CompressTexture()
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    FTextureFormatSettings textureFormatSettings;
    texture->GetLayerFormatSettings(0, textureFormatSettings);
    textureFormatSettings.CompressionNone = mTextureCompressionNone;
    texture->SetLayerFormatSettings(0, textureFormatSettings);
    texture->MipGenSettings = mPreviousMipSettings;
    UpdateTextureSource();
}

void
UOdysseyTextureLayerStack::SetRenderPreview(TSharedPtr<FOdysseyRenderPreview> Preview)
{
    if (RenderPreview == Preview)
    {
        return;
    }
    const bool bHadOverrides = HasPreviewOverrides();
    if (RenderPreview)
    {
        RenderPreview->OnInvalidated().Remove(RenderPreviewInvalidatedHandle);
    }
    RenderPreview = MoveTemp(Preview);
    if (RenderPreview)
    {
        RenderPreviewInvalidatedHandle = RenderPreview->OnInvalidated().AddUObject(this, &UOdysseyTextureLayerStack::OnRenderPreviewInvalidated);
    }
    if (bHadOverrides || HasPreviewOverrides())
    {
        OnRenderPreviewInvalidated({});
    }
}

bool
UOdysseyTextureLayerStack::HasPreviewOverrides() const
{
    if (!RenderPreview)
        return false;

    // The preview may also replace nodes of other assets.
    const TMap<FGuid, FOdysseyRenderOverride>& overrides = RenderPreview->GetContext().Overrides;
    const TArray<FOdysseyRenderingCompositionEntry> composition = GetRenderingComposition(EOdysseyRenderingType::Editor, 0);
    for (const FOdysseyRenderingCompositionEntry& entry : composition)
    {
        if (overrides.Contains(entry.Id))
            return true;
    }
    return false;
}

void
UOdysseyTextureLayerStack::OnRenderPreviewInvalidated(const TArray<FIntRect>& Rects)
{
    if (Rects.IsEmpty())
    {
        mInvalidTileMap.Invalidate();
    }
    else
    {
        mInvalidTileMap.Invalidate(Rects);
    }

    if (mTextureUpdateMode == EOdysseyTextureLayerStackTextureUpdateMode::Instantaneous)
        UpdateTexture();
}

void
UOdysseyTextureLayerStack::FastUpdateTexture(const TArray<FIntRect>& Rects)
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    FTextureCompilingManager::Get().FinishCompilation({ texture });

    // The context of the preview is copied: the edited render is asked without changing the request of the preview.
    FOdysseyRenderContext RenderContext;
    if (RenderPreview)
    {
        RenderContext = RenderPreview->GetContext();
    }
    RenderContext.Type = EOdysseyRenderingType::Editor;
    for (const FIntRect& Rect : Rects)
    {
        Render_GameThread(RenderTarget, RenderContext, Rect);
    }

    //Fence ?
    FRenderCommandFence fence;
    fence.BeginFence();
    fence.Wait();

    // TODO(GPU-tools): the edited texture is read back to the CPU at each update; keep the texture source on the GPU while editing.
    TSharedPtr<::ULIS::FBlock> dst = mTextureFastUpdateSurface->Block();
    for (const FIntRect& Rect : Rects)
    {
        ReadbackRect(RenderTarget, Rect, *dst);
    }

    mTextureFastUpdateSurface->Invalidate(::ULISUtils::ToULISRectIs(Rects));
}

void
UOdysseyTextureLayerStack::RenderFinalPixels(const TConstArrayView<FIntRect> Rects, ::ULIS::FBlock& OutDestination)
{
    if (!RenderTarget)
    {
        CreateRenderTarget();
    }

    UpdateRenderTargetFormat();
    for (const FIntRect& Rect : Rects)
    {
        Render_GameThread(RenderTarget, FOdysseyRenderContext(), Rect);
    }

    for (const FIntRect& Rect : Rects)
    {
        ReadbackRect(RenderTarget, Rect, OutDestination);
    }
}

void
UOdysseyTextureLayerStack::UpdateTextureSource()
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    // Rendered apart from the displayed pixels, which may show the view preview and the editor display options.
    const ETextureSourceFormat SourceFormat = texture->Source.GetFormat();
    const ::ULIS::eFormat Format = ULISFormatForTextureSourceFormat(SourceFormat);
    const FIntRect RenderRect = GetDefaultRenderRect();
    ::ULIS::FBlock SourceBlock(RenderRect.Width(), RenderRect.Height(), Format);
    RenderFinalPixels({ RenderRect }, SourceBlock);
    CopyBlockDataIntoUTexture(&SourceBlock, texture);
}

void
UOdysseyTextureLayerStack::UploadDisplayedPixels()
{
    bUploadDisplayedPixels = false;
    if (!mTextureFastUpdateSurface.IsValid())
    {
        return;
    }

    mTextureFastUpdateSurface->Invalidate();
}

void
UOdysseyTextureLayerStack::OnPreGlobalObjectPropertyChanged(UObject* iObject, const FEditPropertyChain& iEditPropertyChain)
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    if ( texture != Cast<UTexture2D>(iObject) )
        return;

    UpdateTextureSource();
}

void
UOdysseyTextureLayerStack::OnPackagePreSave(UPackage* iPackage, FObjectPreSaveContext ObjectSaveContext)
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    UPackage* package = CastChecked<UPackage>(texture->GetOuter());
    if ( package != iPackage )
        return;

    CompressTexture();
}

void
UOdysseyTextureLayerStack::OnPackageSaved(const FString& iPackageFilename, UPackage* iPackage, FObjectPostSaveContext ObjectSaveContext)
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    UPackage* package = CastChecked<UPackage>(texture->GetOuter());
    if ( package != iPackage )
        return;

    UncompressTexture();
    UploadDisplayedPixels();
}

void
UOdysseyTextureLayerStack::SetTextureUpdateMode(EOdysseyTextureLayerStackTextureUpdateMode iMode)
{
    mTextureUpdateMode = iMode;
    if (mTextureUpdateMode == EOdysseyTextureLayerStackTextureUpdateMode::Instantaneous)
        UpdateTexture();
}

EOdysseyTextureLayerStackTextureUpdateMode
UOdysseyTextureLayerStack::GetTextureUpdateMode()
{
    return mTextureUpdateMode;
}

void
UOdysseyTextureLayerStack::UpdateTexture(bool iForceRefresh)
{
    if (iForceRefresh)
        mInvalidTileMap.Invalidate();

    if (mInvalidTileMap.InvalidTiles().IsEmpty())
        return;

    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    if (!RenderTarget)
        CreateRenderTarget();

    UpdateRenderTargetFormat();

    if ( mTextureFastUpdateSurface.IsValid() )
    {
        const TArray<FIntRect> InvalidRects = mInvalidTileMap.InvalidRects();
        FastUpdateTexture(InvalidRects);
    }
    else
    {
        // Not edited: the texture shows its source.
        const TArray<FIntRect> InvalidRects = mInvalidTileMap.InvalidRects();
        ::ULIS::eFormat format = ULISFormatForTextureSourceFormat(texture->Source.GetFormat());
        TSharedPtr<::ULIS::FBlock, ESPMode::ThreadSafe> dst = MakeShareable(NewBlockFromUTextureData(texture, format));
        RenderFinalPixels(InvalidRects, *dst);
        CopyBlockDataIntoUTexture(dst.Get(), texture);

        texture->UpdateResource();
    }

    mInvalidTileMap.Clear();
}

void
UOdysseyTextureLayerStack::Tick(float DeltaTime)
{
    if (bUploadDisplayedPixels)
    {
        UploadDisplayedPixels();
    }

    if (mTextureUpdateMode != EOdysseyTextureLayerStackTextureUpdateMode::OnTick)
        return;

    UpdateTexture();
}

void
UOdysseyTextureLayerStack::CreateRenderTarget()
{
    RenderTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Public);
}

void
UOdysseyTextureLayerStack::UpdateRenderTargetFormat()
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return;

    FTextureCompilingManager::Get().FinishCompilation({ texture });

    const ETextureRenderTargetFormat format = GetCompositingFormat();

    if (RenderTarget->RenderTargetFormat != format)
    {
        RenderTarget->RenderTargetFormat = format;
        RenderTarget->bForceLinearGamma = true;
        RenderTarget->PostEditChange();
        RenderTarget->UpdateResourceImmediate();
    }

    if (RenderTarget->SizeX != texture->GetSizeX() || RenderTarget->SizeY != texture->GetSizeY() )
    {
        RenderTarget->ResizeTarget(texture->GetSizeX(), texture->GetSizeY());
        RenderTarget->UpdateResourceImmediate();
    }
}

UTextureRenderTarget2D*
UOdysseyTextureLayerStack::CreateRenderingRenderTarget() const
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return nullptr;

    FTextureCompilingManager::Get().FinishCompilation({ texture });

    const ETextureRenderTargetFormat format = GetCompositingFormat();

    UTextureRenderTarget2D* renderTarget = NewObject<UTextureRenderTarget2D>();
    renderTarget->RenderTargetFormat = format;
    renderTarget->bForceLinearGamma = true;
    renderTarget->SRGB = renderTarget->IsSRGB();
    renderTarget->InitAutoFormat(texture->GetSizeX(), texture->GetSizeY());

    return renderTarget;
}

UTexture2D*
UOdysseyTextureLayerStack::CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory )
{
    FString packagePathName = iPackagePath / iAssetName;
    UPackage* package = CreatePackage( *packagePathName );
    if( !ensure(package) )
        return nullptr;

    FObjectDuplicationParameters params(GetTexture(), package );
    params.DestName = FName( iAssetName );
    params.ApplyFlags = RF_Public | RF_Standalone;

    UTexture2D* texture = Cast<UTexture2D>(StaticDuplicateObjectEx(params));
    texture->RemoveUserDataOfClass(UOdysseyTextureLayerStackUserData::StaticClass());

    return texture;
}
