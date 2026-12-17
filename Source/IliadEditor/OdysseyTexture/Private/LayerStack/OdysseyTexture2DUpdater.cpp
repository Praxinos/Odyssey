// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTexture2DUpdater.h"

#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Logging/StructuredLog.h"
#include "RenderingThread.h"
#include "TextureCompiler.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

#include "OdysseyPixelFormat.h"
#include "OdysseyRenderContext.h"
#include "OdysseyRenderingType.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "OdysseyTextureRenderingAbility.h"
#include "ULISLoaderModule.h"
#include "ULISUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyTexture2DUpdater, Log, All);

namespace Odyssey::Texture2DUpdater::Private
{
/** The size of the tiles the changed areas of the render are rounded to. */
constexpr int32 InvalidTileSize = 64;

/** Rounds a float image to 8 bits when it is read into an 8-bit block, which a raw conversion would truncate. */
void RoundFloatImageForBlock(FImage& InOutImage, ::ULIS::eFormat BlockFormat)
{
    const bool bFloatImage = InOutImage.Format == ERawImageFormat::RGBA16F || InOutImage.Format == ERawImageFormat::RGBA32F;
    if (!bFloatImage || ULIS_R_FLOATING(BlockFormat) || ULIS_R_DEPTH(BlockFormat) != 1)
    {
        return;
    }

    // The values are the bytes to write, already encoded when needed: no gamma conversion.
    FImage RoundedImage;
    InOutImage.CopyTo(RoundedImage, ERawImageFormat::BGRA8, EGammaSpace::Linear);
    InOutImage = MoveTemp(RoundedImage);
}

/** Reads an area of the render target back into the same area of a block, converted to its format. Waits for the GPU. */
void ReadbackRect(TNotNull<UTextureRenderTarget2D*> RenderTarget, FIntRect Rect, ::ULIS::FBlock& InOutDestination)
{
    FImage Image;
    if (!FImageUtils::GetRenderTargetImage(RenderTarget, Image, Rect))
    {
        UE_LOGF(LogOdysseyTexture2DUpdater, Warning, "Cannot read %ls of the render target %ls back.", *Rect.ToString(), *RenderTarget->GetName());
        return;
    }

    const ::ULIS::eFormat DestinationFormat = InOutDestination.Format();
    RoundFloatImageForBlock(Image, DestinationFormat);
    const ::ULIS::eFormat SourceFormat = ULISFormatForRawImageFormat(Image.Format);
    ::ULIS::FBlock Source(Image.GetWidth(), Image.GetHeight(), SourceFormat);
    CopyImageToBlock(Image, &Source);

    ::ULIS::FContext& Context = IULISLoaderModule::StaticFindOrAddContext(DestinationFormat);
    Context.ConvertFormat(Source, InOutDestination, Source.Rect(), ::ULIS::FVec2I(Rect.Min.X, Rect.Min.Y));
    Context.Finish();
}
}

FOdysseyTexture2DUpdater::~FOdysseyTexture2DUpdater()
{
    UnbindEditingEvents();
    UnbindRenderPreview();
}

FOdysseyTexture2DUpdater::FOdysseyTexture2DUpdater(const IOdysseyTextureRenderingAbility& InNode, TNotNull<UTexture2D*> InTexture, FGetCompositingFormat InGetCompositingFormat)
    : Node(InNode)
    , Texture(InTexture)
    , GetCompositingFormat(MoveTemp(InGetCompositingFormat))
    , InvalidTileMap(Odyssey::Texture2DUpdater::Private::InvalidTileSize, InTexture->Source.GetSizeX(), InTexture->Source.GetSizeY())
{
}

void FOdysseyTexture2DUpdater::BeginEditing()
{
    UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture)
    {
        return;
    }

    Surface = MakeShared<FOdysseySurfaceTexture2DEditable>(EditedTexture);
    UncompressTexture();

    UnbindEditingEvents();
    FCoreUObjectDelegates::OnPreObjectPropertyChanged.AddRaw(this, &FOdysseyTexture2DUpdater::OnPreObjectPropertyChanged);
    FCoreUObjectDelegates::OnObjectPropertyChanged.AddRaw(this, &FOdysseyTexture2DUpdater::OnObjectPropertyChanged);
    UPackage::PreSavePackageWithContextEvent.AddRaw(this, &FOdysseyTexture2DUpdater::OnPackagePreSave);
    UPackage::PackageSavedWithContextEvent.AddRaw(this, &FOdysseyTexture2DUpdater::OnPackageSaved);
}

void FOdysseyTexture2DUpdater::EndEditing()
{
    UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture)
    {
        return;
    }

    UnbindEditingEvents();
    UnbindRenderPreview();
    RenderPreview.Reset();
    CompressTexture();
    EditedTexture->UpdateResource();
    Surface.Reset();
    // The render target, as large as the texture, is created again when the node is rendered next.
    if (RenderTarget.IsValid())
    {
        RenderTarget->ReleaseResource();
        RenderTarget.Reset();
    }
}

TSharedPtr<FOdysseySurfaceTexture2DEditable> FOdysseyTexture2DUpdater::GetSurface() const
{
    return Surface;
}

void FOdysseyTexture2DUpdater::SetRenderPreview(TSharedPtr<FOdysseyRenderPreview> Preview)
{
    if (RenderPreview == Preview)
    {
        return;
    }

    const bool bHadOverrides = HasPreviewOverrides();
    UnbindRenderPreview();
    RenderPreview = MoveTemp(Preview);
    if (RenderPreview)
    {
        RenderPreviewInvalidatedHandle = RenderPreview->OnInvalidated().AddRaw(this, &FOdysseyTexture2DUpdater::OnRenderPreviewInvalidated);
    }

    if (bHadOverrides || HasPreviewOverrides())
    {
        Invalidate({});
    }
}

void FOdysseyTexture2DUpdater::Invalidate(TConstArrayView<FIntRect> Rects)
{
    if (Rects.IsEmpty())
    {
        InvalidTileMap.Invalidate();
    }
    else
    {
        for (const FIntRect& Rect : Rects)
        {
            InvalidTileMap.Invalidate(Rect);
        }
    }

    if (UpdateMode == EOdysseyTexture2DUpdateMode::Instantaneous)
    {
        Update();
    }
}

void FOdysseyTexture2DUpdater::SetUpdateMode(EOdysseyTexture2DUpdateMode Mode)
{
    UpdateMode = Mode;
    if (UpdateMode == EOdysseyTexture2DUpdateMode::Instantaneous)
    {
        Update();
    }
}

EOdysseyTexture2DUpdateMode FOdysseyTexture2DUpdater::GetUpdateMode() const
{
    return UpdateMode;
}

void FOdysseyTexture2DUpdater::Update()
{
    const TArray<FIntPoint> InvalidTiles = InvalidTileMap.InvalidTiles();
    if (InvalidTiles.IsEmpty())
    {
        return;
    }

    UTexture2D* const TextureToRender = Texture.Get();
    if (!TextureToRender)
    {
        return;
    }

    PrepareRenderTarget(TextureToRender);

    const TArray<FIntRect> InvalidRects = InvalidTileMap.InvalidRects();
    if (Surface.IsValid())
    {
        UpdateDisplayedPixels(TextureToRender, InvalidRects);
    }
    else
    {
        // Not edited: the texture shows its source.
        const ETextureSourceFormat SourceFormat = TextureToRender->Source.GetFormat();
        const ::ULIS::eFormat Format = ULISFormatForTextureSourceFormat(SourceFormat);
        ::ULIS::FBlock* const NewBlock = NewBlockFromUTextureData(TextureToRender, Format);
        const TSharedPtr<::ULIS::FBlock, ESPMode::ThreadSafe> SourceBlock = MakeShareable(NewBlock);
        RenderFinalPixels(TextureToRender, InvalidRects, *SourceBlock);
        CopyBlockDataIntoUTexture(SourceBlock.Get(), TextureToRender);

        TextureToRender->UpdateResource();
    }

    InvalidTileMap.Clear();
}

bool FOdysseyTexture2DUpdater::HasRenderTarget() const
{
    return RenderTarget.IsValid();
}

void FOdysseyTexture2DUpdater::Tick(float DeltaTime)
{
    if (bUploadDisplayedPixels)
    {
        UploadDisplayedPixels();
    }

    if (UpdateMode != EOdysseyTexture2DUpdateMode::OnTick)
    {
        return;
    }

    Update();
}

TStatId FOdysseyTexture2DUpdater::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(FOdysseyTexture2DUpdater, STATGROUP_Tickables);
}

void FOdysseyTexture2DUpdater::PrepareRenderTarget(TNotNull<UTexture2D*> TextureToRender)
{
    if (!RenderTarget.IsValid())
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTextureRenderTarget2D* const NewRenderTarget = NewObject<UTextureRenderTarget2D>(TransientPackage, NAME_None, RF_Transient);
        RenderTarget.Reset(NewRenderTarget);
    }

    FTextureCompilingManager::Get().FinishCompilation({ TextureToRender });

    UTextureRenderTarget2D* const Target = RenderTarget.Get();
    const ETextureRenderTargetFormat Format = GetCompositingFormat();
    if (Target->RenderTargetFormat != Format)
    {
        Target->RenderTargetFormat = Format;
        Target->bForceLinearGamma = true;
        Target->PostEditChange();
        Target->UpdateResourceImmediate();
    }

    const int32 Width = TextureToRender->GetSizeX();
    const int32 Height = TextureToRender->GetSizeY();
    if (Target->SizeX != Width || Target->SizeY != Height)
    {
        Target->ResizeTarget(Width, Height);
        Target->UpdateResourceImmediate();
    }
}

void FOdysseyTexture2DUpdater::UncompressTexture()
{
    UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture)
    {
        return;
    }

    FTextureFormatSettings FormatSettings;
    EditedTexture->GetLayerFormatSettings(0, FormatSettings);
    SavedCompressionNone = FormatSettings.CompressionNone;
    SavedMipGenSettings = EditedTexture->MipGenSettings;

    FormatSettings.CompressionNone = 1;
    EditedTexture->MipGenSettings = TextureMipGenSettings::TMGS_NoMipmaps;
    EditedTexture->SetLayerFormatSettings(0, FormatSettings);

    // The texture resource must be uncompressed and ready before it is edited.
    EditedTexture->UpdateResource();
    FTextureCompilingManager::Get().FinishCompilation({ EditedTexture });
    // Needed to draw on previously streamed textures.
    EditedTexture->TemporarilyDisableStreaming();
}

void FOdysseyTexture2DUpdater::CompressTexture()
{
    UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture)
    {
        return;
    }

    FTextureFormatSettings FormatSettings;
    EditedTexture->GetLayerFormatSettings(0, FormatSettings);
    FormatSettings.CompressionNone = SavedCompressionNone;
    EditedTexture->SetLayerFormatSettings(0, FormatSettings);
    EditedTexture->MipGenSettings = SavedMipGenSettings;
    UpdateTextureSource();
}

void FOdysseyTexture2DUpdater::UpdateDisplayedPixels(TNotNull<UTexture2D*> TextureToRender, const TArray<FIntRect>& Rects)
{
    using namespace Odyssey::Texture2DUpdater::Private;

    FTextureCompilingManager::Get().FinishCompilation({ TextureToRender });

    // The context of the preview is copied: the edited render is asked without changing the request of the preview.
    FOdysseyRenderContext RenderContext;
    if (RenderPreview)
    {
        RenderContext = RenderPreview->GetContext();
    }
    RenderContext.Type = EOdysseyRenderingType::Editor;
    UTextureRenderTarget2D* const Target = RenderTarget.Get();
    for (const FIntRect& Rect : Rects)
    {
        Node.Render_GameThread(Target, RenderContext, Rect);
    }

    FRenderCommandFence Fence;
    Fence.BeginFence();
    Fence.Wait();

    // TODO(GPU-tools): the edited texture is read back to the CPU at each update; keep the texture source on the GPU while editing.
    const TSharedPtr<::ULIS::FBlock, ESPMode::ThreadSafe> DisplayedBlock = Surface->Block();
    for (const FIntRect& Rect : Rects)
    {
        ReadbackRect(Target, Rect, *DisplayedBlock);
    }

    const TArray<::ULIS::FRectI> ULISRects = ::ULISUtils::ToULISRectIs(Rects);
    Surface->Invalidate(ULISRects);
}

void FOdysseyTexture2DUpdater::RenderFinalPixels(TNotNull<UTexture2D*> TextureToRender, TConstArrayView<FIntRect> Rects, ::ULIS::FBlock& InOutDestination)
{
    using namespace Odyssey::Texture2DUpdater::Private;

    PrepareRenderTarget(TextureToRender);

    UTextureRenderTarget2D* const Target = RenderTarget.Get();
    const FOdysseyRenderContext RenderContext;
    for (const FIntRect& Rect : Rects)
    {
        Node.Render_GameThread(Target, RenderContext, Rect);
    }

    for (const FIntRect& Rect : Rects)
    {
        ReadbackRect(Target, Rect, InOutDestination);
    }
}

void FOdysseyTexture2DUpdater::UpdateTextureSource()
{
    UTexture2D* const TextureToRender = Texture.Get();
    if (!TextureToRender)
    {
        return;
    }

    // Rendered apart from the displayed pixels, which may show the view preview and the editor display options.
    const ETextureSourceFormat SourceFormat = TextureToRender->Source.GetFormat();
    const ::ULIS::eFormat Format = ULISFormatForTextureSourceFormat(SourceFormat);
    const FIntRect RenderRect = Node.GetDefaultRenderRect();
    ::ULIS::FBlock SourceBlock(RenderRect.Width(), RenderRect.Height(), Format);
    RenderFinalPixels(TextureToRender, { RenderRect }, SourceBlock);
    CopyBlockDataIntoUTexture(&SourceBlock, TextureToRender);
}

void FOdysseyTexture2DUpdater::UploadDisplayedPixels()
{
    bUploadDisplayedPixels = false;
    if (!Surface.IsValid())
    {
        return;
    }

    Surface->Invalidate();
}

bool FOdysseyTexture2DUpdater::HasPreviewOverrides() const
{
    if (!RenderPreview)
    {
        return false;
    }

    // The preview may also replace nodes of other assets.
    const TMap<FGuid, FOdysseyRenderOverride>& Overrides = RenderPreview->GetContext().Overrides;
    const TArray<FOdysseyRenderingCompositionEntry> Composition = Node.GetRenderingComposition(EOdysseyRenderingType::Editor, 0);
    for (const FOdysseyRenderingCompositionEntry& Entry : Composition)
    {
        if (Overrides.Contains(Entry.Id))
        {
            return true;
        }
    }
    return false;
}

void FOdysseyTexture2DUpdater::UnbindEditingEvents()
{
    FCoreUObjectDelegates::OnPreObjectPropertyChanged.RemoveAll(this);
    FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
    UPackage::PreSavePackageWithContextEvent.RemoveAll(this);
    UPackage::PackageSavedWithContextEvent.RemoveAll(this);
}

void FOdysseyTexture2DUpdater::UnbindRenderPreview()
{
    if (RenderPreview)
    {
        RenderPreview->OnInvalidated().Remove(RenderPreviewInvalidatedHandle);
    }
    RenderPreviewInvalidatedHandle.Reset();
}

void FOdysseyTexture2DUpdater::OnRenderPreviewInvalidated(const TArray<FIntRect>& Rects)
{
    Invalidate(Rects);
}

void FOdysseyTexture2DUpdater::OnPreObjectPropertyChanged(UObject* Object, const FEditPropertyChain& PropertyChain)
{
    const UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture || EditedTexture != Object)
    {
        return;
    }

    UpdateTextureSource();
}

void FOdysseyTexture2DUpdater::OnObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent)
{
    const UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture || EditedTexture != Object)
    {
        return;
    }

    // Broadcast before the texture rebuilds its resource from the source, which holds the final render.
    // Changes without property name are ignored: texture compilations send them, while no texture may be compiled.
    const FName PropertyName = PropertyChangedEvent.GetPropertyName();
    if (!PropertyName.IsNone() && PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive)
    {
        bUploadDisplayedPixels = true;
    }
}

void FOdysseyTexture2DUpdater::OnPackagePreSave(UPackage* Package, FObjectPreSaveContext ObjectSaveContext)
{
    const UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture || EditedTexture->GetOuter() != Package)
    {
        return;
    }

    CompressTexture();
}

void FOdysseyTexture2DUpdater::OnPackageSaved(const FString& PackageFilename, UPackage* Package, FObjectPostSaveContext ObjectSaveContext)
{
    const UTexture2D* const EditedTexture = Texture.Get();
    if (!EditedTexture || EditedTexture->GetOuter() != Package)
    {
        return;
    }

    UncompressTexture();
    UploadDisplayedPixels();
}
