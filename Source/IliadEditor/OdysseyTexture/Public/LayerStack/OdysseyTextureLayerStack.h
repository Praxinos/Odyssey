// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "Engine/TextureRenderTarget2D.h"

#include "OdysseyLayerStack.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "TickableEditorObject.h"
#include "OdysseyInvalidTileMap.h"
#include "OdysseyRenderingAbility.h"

#include <ULIS>

#include "OdysseyTextureLayerStack.generated.h"

class FOdysseyRenderPreview;
class UOdysseyTextureLayer;
class IOdysseyImageRenderer;
class UTextureRenderTarget2D;

UENUM()
enum class EOdysseyTextureLayerStackTextureUpdateMode
{
    Manually,
    OnTick,
    Instantaneous
};

/**
 * The layers of a texture, edited in the painter editor.
 *
 * Owned by the UOdysseyTextureLayerStackUserData of the texture (asset user data). The stack renders its layers into the texture:
 * - The source of the texture, which is saved, holds the final render (EOdysseyRenderingType::Render).
 * - While the texture is edited, the texture displays the edited render (EOdysseyRenderingType::Editor), which shows
 *   the view preview and the editor display options of the layers.
 * Layers are blended with encoded colors unless UOdysseyTextureLayerStackUserData::bLinearCompositing is set; the raster
 * layers store linear colors (see Documentation/Doxygen/manual/Architecture/ColorManagement.md).
 */
UCLASS(BlueprintType)
class ODYSSEYTEXTURE_API UOdysseyTextureLayerStack
    : public UOdysseyLayerStack
    , public FTickableEditorObject //Allows us to react to Tick events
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
    //virtual int GetWidth() const override;
    //virtual int GetHeight() const override;

    virtual void PostInitProperties() override;
    virtual void PostLoad() override;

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

    /** Returns the conversion of the linear colors of a layer into the colors this stack blends. */
    EOdysseyColorConversion GetLayerColorConversion() const;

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
     * @brief Uncompresses the texture to disallow realtime editing
     * Writes the committed pixels into the texture source, and releases the render target of the layers.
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
    void SetTextureUpdateMode(EOdysseyTextureLayerStackTextureUpdateMode iMode);

    /**
     * @brief Set the Texture Update Mode
     * Manually = does not update the text automatically
     * OnTick = refreshed the texture at each engine tick if needed
     * Instantaneous = refreshes the texture as soon as anything has changed in the layerstack
     *
     * Default is OnTick
     */
    EOdysseyTextureLayerStackTextureUpdateMode GetTextureUpdateMode();

    /**
     * @brief Set the Texture Update Mode
     * Forces the texture to be updated now
     */
    void UpdateTexture(bool iForceRefresh = false);

protected:
    /** Encodes the blended colors when they are linear: the texture holds encoded colors. */
    virtual EOdysseyColorConversion GetContentColorConversion(const FOdysseyRenderContext* RenderContext) const override;

public:
    //IOdysseyRenderingAbility overrides
    virtual UTextureRenderTarget2D* CreateRenderingRenderTarget() const override;
    virtual UTexture2D* CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory ) override;
    virtual FIntRect GetDefaultRenderRect() const override;

private:
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT( UOdysseyTextureLayerStack, STATGROUP_Tickables); }

private:
    void CreateRenderTarget();
    void UpdateRenderTargetFormat();

    void CompressTexture();
    void UncompressTexture();
    /** Renders Rects of the edited render (EOdysseyRenderingType::Editor) into the fast-updated texture, which displays it. */
    void FastUpdateTexture(const TArray<FIntRect>& Rects);
    void OnRenderPreviewInvalidated(const TArray<FIntRect>& Rects);
    bool HasPreviewOverrides() const;
    /** Renders Rects of the final render (EOdysseyRenderingType::Render) into the same areas of OutDestination. */
    void RenderFinalPixels(TConstArrayView<FIntRect> Rects, ::ULIS::FBlock& OutDestination);
    /** Writes the final render of the whole texture into its source; the displayed pixels are kept. */
    void UpdateTextureSource();
    /**
     * Uploads the edited render the surface holds into the texture resource, without rendering it again.
     * Called once the texture resource was rebuilt from the source, which holds the final render.
     */
    void UploadDisplayedPixels();

    //React to Texture property changes, updating texture source if we are in fast update
    void OnPreGlobalObjectPropertyChanged(UObject* iObject, const FEditPropertyChain& iEditPropertyChain);
    void OnPackagePreSave(UPackage* iPackage, FObjectPreSaveContext ObjectSaveContext);
    void OnPackageSaved(const FString& iPackageFilename, UPackage* iPackage, FObjectPostSaveContext ObjectSaveContext);
    void OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent);
    void OnObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent);
    /** Returns the render target format blending the layers. */
    ETextureRenderTargetFormat GetCompositingFormat() const;

private:
    TSharedPtr<FOdysseySurfaceTexture2DEditable> mTextureFastUpdateSurface;
    int mTextureCompressionNone;
    TextureMipGenSettings mPreviousMipSettings;

    EOdysseyTextureLayerStackTextureUpdateMode mTextureUpdateMode = EOdysseyTextureLayerStackTextureUpdateMode::OnTick;
    FOdysseyInvalidTileMap mInvalidTileMap;
    TSharedPtr<FOdysseyRenderPreview> mRenderPreview;
    FDelegateHandle mRenderPreviewInvalidatedHandle;
    /** True when a property change rebuilds the texture resource from the source: the next tick uploads the displayed pixels. */
    bool bUploadDisplayedPixels = false;

public:
    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> RenderTarget;
};
