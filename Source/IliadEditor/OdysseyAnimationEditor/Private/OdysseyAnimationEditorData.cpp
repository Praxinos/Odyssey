// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationEditorData.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationPalettesUserData.h"
#include "OdysseyAnimationToolCollectionsUserData.h"

namespace OdysseyAnimationEditor
{

UOdysseyAnimationLayerStack*
GetLayerStack(const UOdysseyAnimation* Animation)
{
    IOdysseyAnimationSource* Source = Animation ? Animation->GetSource() : nullptr;
    return Cast<UOdysseyAnimationLayerStack>(Source);
}

UOdysseyAnimationLayerStack*
GetOrCreateLayerStack(const UOdysseyAnimation* Animation)
{
    if (!Animation)
    {
        return nullptr;
    }

    IOdysseyAnimationSource* Source = Animation->GetSource();
    if (Source)
    {
        return Cast<UOdysseyAnimationLayerStack>(Source);
    }

    // Creating the editor content lazily does not change the animation content, so it is allowed from const accessors
    UOdysseyAnimation* MutableAnimation = const_cast<UOdysseyAnimation*>(Animation);
    UClass* const LayerStackClass = UOdysseyAnimationLayerStack::StaticClass();
    const FName LayerStackName = MakeUniqueObjectName(MutableAnimation, LayerStackClass, TEXT("LayerStack"));
    UOdysseyAnimationLayerStack* LayerStack = NewObject<UOdysseyAnimationLayerStack>(MutableAnimation, LayerStackName, RF_Public | RF_Transactional);
    MutableAnimation->SetSource(LayerStack);
    return LayerStack;
}

TArray<UOdysseyPaletteSet*>&
GetPalettes(UOdysseyAnimation& Animation)
{
    return UOdysseyAnimationPalettesUserData::FindOrCreate(&Animation)->Palettes;
}

TArray<FSoftObjectPath>&
GetToolCollections(UOdysseyAnimation& Animation)
{
    return UOdysseyAnimationToolCollectionsUserData::FindOrCreate(&Animation)->ToolCollections;
}

} // namespace OdysseyAnimationEditor
