// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationLayerStack.h"

#include "Misc/FeedbackContext.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"

#include "LayerFolder/OdysseyAnimationLayerFolder.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageVector.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerImageVector.h"

//===============================================

UOdysseyAnimationLayerStack::UOdysseyAnimationLayerStack()
{
    SupportedLayerClasses.Add(UOdysseyAnimationLayerFolder::StaticClass());
    SupportedLayerClasses.Add(UOdysseyAnimationLayerImageRaster::StaticClass());
    SupportedLayerClasses.Add(UOdysseyAnimationLayerImageVector::StaticClass());
}

void
UOdysseyAnimationLayerStack::PostInitProperties()
{
    Super::PostInitProperties();

    if (HasAnyFlags(RF_ClassDefaultObject))
        return;

    IOdysseyRenderingAbility::OnRenderingChangedDelegate().AddUObject(this, &UOdysseyAnimationLayerStack::OnRenderingChanged);
}

const IOdysseyTextureRenderingAbility*
UOdysseyAnimationLayerStack::GetRenderingAbility() const
{
    return this;
}

void
UOdysseyAnimationLayerStack::OnRefreshReferencedPalette(UOdysseyPalette* iPalette)
{
    UOdysseyAnimation* animation = GetAnimation();
    if (!animation)
        return;

    // The cells are redrawn before the save: the save renders the images of the content it finds changed, and
    // would otherwise write those drawn with the previous palette.
    const TArray<UOdysseyLayer*> layers = GetLayers();
    for (UOdysseyLayer* layer : layers)
    {
        UOdysseyAnimationLayer* animationLayer = Cast<UOdysseyAnimationLayer>(layer);
        if (!animationLayer)
            continue;

        for (UOdysseyAnimationCell* cell : animationLayer->GetCells())
        {
            UOdysseyAnimationCellImageVector* vectorCell = Cast<UOdysseyAnimationCellImageVector>(cell);
            if (!vectorCell)
                continue;

            vectorCell->OnRefreshReferencedPalette(iPalette);
        }
    }

    UPackage* package = animation->GetOutermost();
    FSavePackageArgs saveArgs;
    saveArgs.TopLevelFlags = RF_Standalone;
    saveArgs.Error = GWarn;
    saveArgs.SaveFlags = SAVE_NoError;
    FString packageFilename = FPackageName::LongPackageNameToFilename(package->GetName(), FPackageName::GetAssetPackageExtension());
    UPackage::SavePackage(package, animation, *packageFilename, saveArgs);
    FlushAsyncLoading();
}

UOdysseyAnimation*
UOdysseyAnimationLayerStack::GetAnimation() const
{
    UObject* outer = GetOuter();
    while(outer)
    {
        if (outer->GetClass() == UOdysseyAnimation::StaticClass())
            return Cast<UOdysseyAnimation>(outer);

        outer = outer->GetOuter();
    }

    return nullptr;
}

FIntRect
UOdysseyAnimationLayerStack::GetDefaultRenderRect() const
{
    UOdysseyAnimation* animation = GetAnimation();
    if (!animation)
        return FIntRect(0, 0, 0, 0);

    return animation->GetDefaultRenderRect();
}

void
UOdysseyAnimationLayerStack::OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimationLayerStack::OnRenderingChanged);
    if (!EnumHasAnyFlags(iEvent.GetFlags(), EOdysseyRenderingChangeFlags::Interactive))
    {
        const FGuid& eventId = iEvent.GetId();
        FInt32Range frameRange = GetFrameRange();
        int startFrame = frameRange.GetUpperBound().IsInclusive() ? frameRange.GetLowerBoundValue() : frameRange.GetLowerBoundValue() + 1;
        int endFrame = frameRange.GetUpperBound().IsInclusive() ? frameRange.GetUpperBoundValue() : frameRange.GetUpperBoundValue() - 1;
        for (int i = startFrame; i <= endFrame; i++)
        {
            TArray<FOdysseyRenderingCompositionEntry> composition = GetRenderingComposition(EOdysseyRenderingType::Editor, i);
            if (UE::OdysseyRendering::ContainsRenderingId(composition, eventId))
            {
                MarkPackageDirty();
                break;
            }
        }
    }
}

UTextureRenderTarget2D*
UOdysseyAnimationLayerStack::CreateRenderingRenderTarget() const
{
    check( GetAnimation() );

    return GetAnimation()->CreateRenderingRenderTarget();
}

UTexture2D*
UOdysseyAnimationLayerStack::CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory )
{
    check( GetAnimation() );

    return GetAnimation()->CreateExportTexture( iAssetName, iPackagePath, iAssetClass, iFactory );
}

EOdysseyColorConversion
UOdysseyAnimationLayerStack::GetDisplayColorConversion(const UOdysseyLayer* RenderedLayer) const
{
    // A stack without animation renders linear colors, which are shown encoded.
    const UOdysseyAnimation* Animation = GetAnimation();
    if (!Animation)
    {
        return EOdysseyColorConversion::Encode;
    }

    const FOdysseyCompositingColors Colors = Animation->GetCompositingColors();
    return RenderedLayer ? Colors.CompositingToDisplayed : Colors.SourceToDisplayed;
}

EOdysseyColorConversion
UOdysseyAnimationLayerStack::GetContentColorConversion(const FOdysseyRenderContext& RenderContext) const
{
    const UOdysseyAnimation* Animation = GetAnimation();
    if (!Animation)
    {
        return EOdysseyColorConversion::None;
    }

    return Animation->GetCompositingColors().CompositingToSource;
}
