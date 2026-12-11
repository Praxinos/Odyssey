// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"
#include "UObject/ObjectMacros.h"
#include "UObject/ScriptMacros.h"
#include "OdysseyTextureLayerStack.h"
#include "Engine/AssetUserData.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "UObject/ObjectSaveContext.h"
#include "Palette/OdysseyPalette.h"
#include "UObject/SoftObjectPath.h"
#include "OdysseyPaletteReferencer.h"

#include "OdysseyTextureLayerStackUserData.generated.h"

/** What the layers keep when the sRGB setting of their texture changes. */
UENUM()
enum class EOdysseyTextureSRGBChangePolicy : uint8
{
    /** The bytes of the layers are kept: the displayed colors change. */
    KeepBytes,
    /** The colors of the layers are kept: their bytes change. */
    KeepColors,
};

/**
 * The editor data of a texture painted with Odyssey (asset user data): its layer stack and color settings
 * (bLinearCompositing, SRGBChangePolicy).
 */
UCLASS(BlueprintType)
class ODYSSEYTEXTURE_API UOdysseyTextureLayerStackUserData
    : public UAssetUserData
    , public IOdysseyPaletteReferencer
{
    GENERATED_BODY()

public:
    void InitWithEmptyLayerStack();
    void InitWithDefaultLayerStack();
    void InitWithDuplicateLayerStack(UOdysseyTextureLayerStack* iLayerStack);
    void InitWithEmptyVectorLayer();
    void InitWithEmptyRasterLayer();


    /**
     * @brief Get the Layer Stack object
     * If there is no layerStack, creates it from the texture, with a single raster layer
     *
     * @return UOdysseyTextureLayerStack*
     */
    UOdysseyTextureLayerStack* GetLayerStack();

    /**
     * @brief Replace the Layer Stack by a single raster layer built from the texture source, keeping palettes and tool collections
     * Use it when the texture source was replaced outside of the layer stack, e.g. by an import.
     */
    void ResetLayerStack();

    UTexture2D* GetTexture();

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
#if WITH_EDITOR
    virtual void OnRefreshReferencedPalette(UOdysseyPalette* iPalette) override;
#endif

public:
    /** Layer Stack holding the layers of the texture. */
    UPROPERTY(BlueprintReadOnly, Category="Odyssey|LayerStack")
    TObjectPtr<UOdysseyTextureLayerStack> LayerStack;

    /**
     * Blends the layers of an sRGB texture with linear colors, as 3D and compositing applications do.
     * Otherwise they are blended with sRGB encoded colors, as painting applications such as Photoshop do.
     */
    UPROPERTY(EditAnywhere, Category="Odyssey|Color")
    bool bLinearCompositing = false;

    /** What the layers keep when the sRGB setting of the texture changes. */
    UPROPERTY(EditAnywhere, Category="Odyssey|Color")
    EOdysseyTextureSRGBChangePolicy SRGBChangePolicy = EOdysseyTextureSRGBChangePolicy::KeepBytes;

    UPROPERTY()
    TArray<UOdysseyPaletteSet*> Palettes;

    // We store the path to the Tool Collections Assets, so that we don't have to include the painterEditorModule (where the tools and tool collections are) in the build.cs
    UPROPERTY()
    TArray<FSoftObjectPath> ToolCollections;
};
