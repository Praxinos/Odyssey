// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationLayerStack.h"
#include "LayerFolder/OdysseyAnimationLayerFolder.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyAnimation.h"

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
    // A layer renders encoded colors when its cells encode their colors, i.e. when the animation blends encoded colors.
    const UOdysseyAnimation* Animation = GetAnimation();
    if (RenderedLayer && Animation && !Animation->UsesLinearCompositing())
    {
        return EOdysseyColorConversion::None;
    }
    return EOdysseyColorConversion::Encode;
}

EOdysseyColorConversion
UOdysseyAnimationLayerStack::GetContentColorConversion(const FOdysseyRenderContext* RenderContext) const
{
    const UOdysseyAnimation* Animation = GetAnimation();
    if (Animation && !Animation->UsesLinearCompositing())
    {
        return EOdysseyColorConversion::Decode;
    }
    return EOdysseyColorConversion::None;
}
