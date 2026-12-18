// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "Engine/TextureRenderTarget2D.h"
#include "Templates/PimplPtr.h"

#include "OdysseyCompositingColors.h"
#include "OdysseyLayerStack.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyTexture2DUpdateMode.h"

#include <ULIS>

#include "OdysseyTextureLayerStack.generated.h"

class FOdysseyRenderPreview;
class FOdysseyTexture2DUpdater;
class UOdysseyTextureLayer;
class UTextureRenderTarget2D;

/**
 * The layers of a texture, edited in the painter editor.
 *
 * Owned by the UOdysseyTextureLayerStackUserData of the texture (asset user data). The stack decides which layers are
 * rendered and with which colors, and keeps the texture up to date with this render:
 * - The source of the texture, which is saved, holds the final render (EOdysseyRenderingType::Render).
 * - While the texture is edited, the texture displays the edited render (EOdysseyRenderingType::Editor), which shows
 *   the view preview and the editor display options of the layers.
 * A stack without texture, or moved out of its texture, renders its layers but updates nothing.
 * Layers are blended with encoded colors unless UOdysseyTextureLayerStackUserData::bLinearCompositing is set; the raster
 * layers store linear colors (see Documentation/Doxygen/manual/Architecture/ColorManagement.md).
 */
UCLASS(BlueprintType)
class ODYSSEYTEXTURE_API UOdysseyTextureLayerStack
    : public UOdysseyLayerStack
{
    GENERATED_BODY()

public:
    static UOdysseyTextureLayerStack* CreateEmptyFromTexture(UTexture2D* iTexture, UObject* iOuter);
    static UOdysseyTextureLayerStack* CreateFromTexture(UTexture2D* iTexture, UObject* iOuter);
    static UOdysseyTextureLayerStack* CreateWithEmptyVectorLayer(UTexture2D* iTexture, UObject* iOuter);
    static UOdysseyTextureLayerStack* CreateWithEmptyRasterLayer(UTexture2D* iTexture, UObject* iOuter);
    ~UOdysseyTextureLayerStack();
    UOdysseyTextureLayerStack();

public:
    virtual void PostLoad() override;
    /** Destroys what keeps the texture up to date before the stack is torn down. */
    virtual void BeginDestroy() override;
    /** Stops updating the texture when the stack is moved out of it. */
    virtual void PostRename(UObject* OldOuter, const FName OldName) override;

public:
    /** Return the Texture 2D owning this Layer Stack. */
    UFUNCTION(BlueprintPure, Category="Odyssey|LayerStack")
    UTexture2D* GetTexture() const;

    /** Returns true when the texture holds 8-bit sRGB encoded colors, which the layers hold decoded. */
    bool IsSRGB() const;

    /** Returns true when the layers of an sRGB texture are blended with linear colors rather than encoded colors. */
    bool UsesLinearCompositing() const;

    /** Returns true when the sRGB setting of the texture keeps the bytes of its raster layers (the default), false when it keeps their colors. */
    bool KeepsBytesOnSRGBChange() const;

    /** Returns the color policy of the compositing of the layers of the texture. */
    FOdysseyCompositingColors GetCompositingColors() const;

    /** The views display the bytes of the texture: the stack renders them, a layer blended with linear colors renders them decoded. */
    virtual EOdysseyColorConversion GetDisplayColorConversion(const UOdysseyLayer* RenderedLayer) const override;

    /** Applies a change of the color settings of the texture or of the layer stack to the layers and the texture. */
    void ColorSettingsChanged();

public:
    /**
     * @brief Returns the surface used for fast update (see ActivateTextureFastUpdate)
     *
     * @return TSharedPtr<FOdysseySurfaceTexture2DEditable>
     */
    TSharedPtr<FOdysseySurfaceTexture2DEditable> GetSurface() const;

    /**
     * @brief Uncompresses the texture to allow realtime update
     */
    void ActivateTextureFastUpdate();

    /**
     * @brief Compresses the texture again, which ends the realtime update
     * Writes the committed pixels into the texture source.
     */
    void InactivateTextureFastUpdate();

    /**
     * Sets the view preview rendered into the texture while it is fast updated, e.g. the uncommitted edits of a tool.
     * The texture source, which is saved, never holds the preview.
     *
     * @param Preview The preview; null to render without preview.
     */
    void SetRenderPreview(TSharedPtr<FOdysseyRenderPreview> Preview);

    /**
     * @brief Defines when the texture should be updated, and how frequently
     * Manually = does not update the texture automatically
     * OnTick = refresh the texture at each engine tick if needed
     * Instantaneous = refresh the texture as soon as anything has changed in the layerstack
     *
     * Default is OnTick
     *
     * This is a transient setter, it goes back to OnTick at each new Unreal session
     */
    void SetTextureUpdateMode(EOdysseyTexture2DUpdateMode iMode);

    /**
     * @brief Set the Texture Update Mode
     * Manually = does not update the text automatically
     * OnTick = refreshed the texture at each engine tick if needed
     * Instantaneous = refreshes the texture as soon as anything has changed in the layerstack
     *
     * Default is OnTick
     */
    EOdysseyTexture2DUpdateMode GetTextureUpdateMode();

    /**
     * @brief Set the Texture Update Mode
     * Forces the texture to be updated now
     */
    void UpdateTexture(bool iForceRefresh = false);

protected:
    /** Encodes the blended colors when they are linear: the texture holds encoded colors. */
    virtual EOdysseyColorConversion GetContentColorConversion(const FOdysseyRenderContext& RenderContext) const override;

public:
    //IOdysseyRenderingAbility overrides
    virtual UTextureRenderTarget2D* CreateRenderingRenderTarget() const override;
    virtual UTexture2D* CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory ) override;
    virtual FIntRect GetDefaultRenderRect() const override;

private:
    /** Returns the updater of the texture the stack belongs to, created at the first call; null when the stack has no texture. */
    FOdysseyTexture2DUpdater* GetOrCreateUpdater();

    /** Tells the updater which areas of the texture changed, when the change concerns a node the stack renders. */
    void OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent);
    /** Applies a change of the sRGB setting of the texture to the layers. */
    void OnObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent);

private:
    /** Keeps the texture up to date with the render of the stack; null while the stack has no texture. */
    TPimplPtr<FOdysseyTexture2DUpdater> Updater;
};
