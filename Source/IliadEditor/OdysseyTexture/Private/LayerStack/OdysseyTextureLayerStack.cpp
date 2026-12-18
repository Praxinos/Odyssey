// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTextureLayerStack.h"

#include "Engine/TextureRenderTarget2D.h"
#include "TextureCompiler.h"
#include "UObject/Package.h"

#include "OdysseyPixelFormat.h"
#include "OdysseyRenderContext.h"
#include "OdysseyTexture2DUpdater.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTextureLayer.h"
#include "OdysseyTextureLayerFolder.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyRasterContentBlocks.h"

UOdysseyTextureLayerStack*
UOdysseyTextureLayerStack::CreateEmptyFromTexture(UTexture2D* iTexture, UObject* iOuter)
{
    UOdysseyTextureLayerStack* layerStack = NewObject<UOdysseyTextureLayerStack>(iOuter, "LayerStack", RF_Public | RF_Transactional);
    layerStack->GetOrCreateUpdater();
    return layerStack;
}

UOdysseyTextureLayerStack*
UOdysseyTextureLayerStack::CreateFromTexture(UTexture2D* iTexture, UObject* iOuter)
{
    UOdysseyTextureLayerStack* layerStack = NewObject<UOdysseyTextureLayerStack>(iOuter, "LayerStack", RF_Public | RF_Transactional);
    layerStack->GetOrCreateUpdater();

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
    layerStack->GetOrCreateUpdater();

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
    layerStack->GetOrCreateUpdater();

    //Add first layer image
    UOdysseyTextureLayerImageVector* layer = Cast<UOdysseyTextureLayerImageVector>(layerStack->CreateLayer(UOdysseyTextureLayerImageVector::StaticClass()));

    //Set the layer as Current Layer
    layerStack->GetLayerRoot()->AddChild(layer);
    layerStack->SetCurrentLayer(layer);

    return layerStack;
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

FOdysseyCompositingColors
UOdysseyTextureLayerStack::GetCompositingColors() const
{
    // The stack is the source of the texture: it renders the colors the texture stores, which are those it displays.
    const EOdysseyColorEncoding storedColors = IsSRGB() ? EOdysseyColorEncoding::SRGB : EOdysseyColorEncoding::Linear;
    const EOdysseyCompositingMode mode = UsesLinearCompositing() ? EOdysseyCompositingMode::Linear : EOdysseyCompositingMode::Encoded;
    const UTexture2D* texture = GetTexture();
    const ETextureSourceFormat sourceFormat = texture ? texture->Source.GetFormat() : TSF_BGRA8;
    return Odyssey::Rendering::MakeCompositingColors(storedColors, mode, storedColors, sourceFormat);
}

EOdysseyColorConversion
UOdysseyTextureLayerStack::GetDisplayColorConversion(const UOdysseyLayer* RenderedLayer) const
{
    const FOdysseyCompositingColors colors = GetCompositingColors();
    return RenderedLayer ? colors.CompositingToDisplayed : colors.SourceToDisplayed;
}

EOdysseyColorConversion
UOdysseyTextureLayerStack::GetContentColorConversion(const FOdysseyRenderContext& RenderContext) const
{
    return GetCompositingColors().CompositingToSource;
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
    const FName PropertyName = PropertyChangedEvent.GetPropertyName();
    if (PropertyName == GET_MEMBER_NAME_CHECKED(UTexture, SRGB))
    {
        ColorSettingsChanged();
    }
}

void
UOdysseyTextureLayerStack::PostLoad()
{
    Super::PostLoad();
    GetOrCreateUpdater();
}

void
UOdysseyTextureLayerStack::BeginDestroy()
{
    // The updater renders the stack: it must not outlive it.
    Updater.Reset();
    Super::BeginDestroy();
}

void
UOdysseyTextureLayerStack::PostRename(UObject* OldOuter, const FName OldName)
{
    Super::PostRename(OldOuter, OldName);
    // A stack moved out of its texture, e.g. replaced at reimport, must not write it any more.
    if (GetOuter() != OldOuter)
        Updater.Reset();
}

FOdysseyTexture2DUpdater*
UOdysseyTextureLayerStack::GetOrCreateUpdater()
{
    UTexture2D* texture = GetTexture();
    if (!texture)
    {
        Updater.Reset();
        return nullptr;
    }

    if (Updater.IsValid())
        return Updater.Get();

    // The format is read at each update: it follows the color settings of the texture and of the stack.
    FOdysseyTexture2DUpdater::FGetCompositingFormat getCompositingFormat = [this]() -> ETextureRenderTargetFormat
    {
        return GetCompositingColors().Format;
    };
    Updater = MakePimpl<FOdysseyTexture2DUpdater>(*this, texture, MoveTemp(getCompositingFormat));
    return Updater.Get();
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

    FOdysseyTexture2DUpdater* updater = GetOrCreateUpdater();
    if (!updater)
        return;

    if (iEvent.GetType() == EOdysseyRenderingChangeType::Pixels)
    {
        // Without area, nothing changed: an empty list would ask the updater for the whole texture.
        const TConstArrayView<FIntRect> rects = iEvent.GetRects();
        if (!rects.IsEmpty())
            updater->Invalidate(rects);
    }
    else if (iEvent.GetType() == EOdysseyRenderingChangeType::Composition)
    {
        updater->Invalidate({});
    }
}

TSharedPtr<FOdysseySurfaceTexture2DEditable>
UOdysseyTextureLayerStack::GetSurface() const
{
    if (!Updater.IsValid())
        return nullptr;

    return Updater->GetSurface();
}

void
UOdysseyTextureLayerStack::InactivateTextureFastUpdate()
{
    if (FOdysseyTexture2DUpdater* updater = GetOrCreateUpdater())
        updater->EndEditing();
}

void
UOdysseyTextureLayerStack::ActivateTextureFastUpdate()
{
    if (FOdysseyTexture2DUpdater* updater = GetOrCreateUpdater())
        updater->BeginEditing();
}

void
UOdysseyTextureLayerStack::SetRenderPreview(TSharedPtr<FOdysseyRenderPreview> Preview)
{
    if (FOdysseyTexture2DUpdater* updater = GetOrCreateUpdater())
        updater->SetRenderPreview(MoveTemp(Preview));
}

void
UOdysseyTextureLayerStack::SetTextureUpdateMode(EOdysseyTexture2DUpdateMode iMode)
{
    if (FOdysseyTexture2DUpdater* updater = GetOrCreateUpdater())
        updater->SetUpdateMode(iMode);
}

EOdysseyTexture2DUpdateMode
UOdysseyTextureLayerStack::GetTextureUpdateMode()
{
    if (FOdysseyTexture2DUpdater* updater = GetOrCreateUpdater())
        return updater->GetUpdateMode();

    return EOdysseyTexture2DUpdateMode::OnTick;
}

void
UOdysseyTextureLayerStack::UpdateTexture(bool iForceRefresh)
{
    FOdysseyTexture2DUpdater* updater = GetOrCreateUpdater();
    if (!updater)
        return;

    if (iForceRefresh)
        updater->Invalidate({});

    updater->Update();
}

UTextureRenderTarget2D*
UOdysseyTextureLayerStack::CreateRenderingRenderTarget() const
{
    UTexture2D* texture = GetTexture();
    if ( !texture )
        return nullptr;

    FTextureCompilingManager::Get().FinishCompilation({ texture });

    const ETextureRenderTargetFormat format = GetCompositingColors().Format;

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
