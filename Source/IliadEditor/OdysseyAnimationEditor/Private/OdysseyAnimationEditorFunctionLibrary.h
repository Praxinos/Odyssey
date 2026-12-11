// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationEditorFunctionLibrary.generated.h"

class UOdysseyAnimationLayerStack;
class UOdysseyLayerStack;
class UOdysseyLayer;
class UOdysseyAnimationCell;
class UOdysseyAnimationCellImageRaster;

UCLASS()
class UOdysseyAnimationEditorFunctionLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /**
     * Create a new Animation 2D asset.
     *
     * Create it at the given path with the given size, format, frames
     * per second and default layer type (Raster Layer if not set).
     * Return null if a parameter is invalid.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Animation")
    static UOdysseyAnimation* CreateAnimationAsset(FString AssetName="Animation", FString PackagePath="/Game/", int Width=1920, int Height=1080, EOdysseyAnimationFormat Format=EOdysseyAnimationFormat::BGRA8, float FramesPerSecond=24.f, TSubclassOf<UOdysseyAnimationLayer> DefaultLayerClass=nullptr);

    /**
     * @brief Returns the layer stack of an Animation 2D, creating an empty one if needed
     *
     * @param Animation The animation owning the layer stack
     * @return The layer stack of the animation, or nullptr if Animation is null or invalid
     */
    UFUNCTION(BlueprintPure, Category = "Odyssey|Animation", meta=(DisplayName="Get Layer Stack"))
    static UOdysseyAnimationLayerStack* GetLayerStack(const UOdysseyAnimation* Animation);

    /** Return the Animation 2D that owns the given layer stack. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|LayerStack", meta=(DisplayName="Get Animation", HidePin="Layerstack", DefaultToSelf="Layerstack"))
    static UOdysseyAnimation* GetLayerStackAnimation(UOdysseyLayerStack* Layerstack);

    /** Return the Animation 2D that owns the given layer. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|Layer", meta=(DisplayName="Get Animation", HidePin="Layer", DefaultToSelf="Layer"))
    static UOdysseyAnimation* GetLayerAnimation(UOdysseyLayer* Layer);

    /** Return the Animation 2D that owns the given cell. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|Cell", meta=(DisplayName="Get Animation", HidePin="Cell", DefaultToSelf="Cell"))
    static UOdysseyAnimation* GetCellAnimation(UOdysseyAnimationCell* Cell);

    /** Fill the cell content by a single color
      *
      * Warning: This function is temporary until a better way will be in place
      */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|Cell")
    static void Fill( UOdysseyAnimationCellImageRaster* Cell, const FLinearColor& Color);
};
