// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "UObject/AssetRegistryTagsContext.h"
#include "BaseMediaSource.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "UObject/SoftObjectPath.h"

#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookCache.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImageSet.h"
#include "OdysseyAnimationRunTable.h"
#include "OdysseyAnimationSource.h"
#include "OdysseyCompositingColors.h"
#include "OdysseyPaletteReferencer.h"
#include "OdysseyTextureRenderingAbility.h"

#include "OdysseyAnimation.generated.h"

class UAssetUserData;
class UTexture2D;
class UOdysseyPaletteSet;

UENUM()
enum class EOdysseyAnimationFormat : uint8
{
    BGRA8 UMETA(DisplayName = "BGRA 8"),
    RGBAF UMETA(DisplayName = "RGBA F")
};

#if WITH_EDITORONLY_DATA
UENUM()
enum class EOdysseyAnimationBoundMode : uint8
{
    Automatic,
    Manual
};
#endif

USTRUCT()
struct FOdysseyAnimationFrame
{
    GENERATED_BODY()

    UPROPERTY()
    UTexture2D* Texture = nullptr;

    UPROPERTY()
    int Exposure = 0;

    UPROPERTY()
    TArray<FGuid> RenderingComposition;
};

/** Animated media rendered from its editable content in the editor, whose cooked runtime plays the images its runs of frames show. */
UCLASS(HideCategories=(Platforms))
class ODYSSEYANIMATION_API UOdysseyAnimation
    : public UBaseMediaSource
    , public IOdysseyTextureRenderingAbility
    , public IOdysseyPaletteReferencer
    , public IInterface_AssetUserData
{
    GENERATED_BODY()

public:
#if WITH_EDITOR
    /** Broadcast when an animation saved before its palettes and tool collections moved to asset user data is loaded */
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnLegacyEditorDataLoaded, UOdysseyAnimation*);

    /**
     * @brief Delegate used by the OdysseyTiledImageMigration module to migrate the legacy editor content of a loaded animation
     *
     * @return The delegate broadcast from PostLoad when HasLegacyEditorData() is true
     */
    static FOnLegacyEditorDataLoaded& OnLegacyEditorDataLoaded();

    /** Broadcast when an animation saved with one texture per frame is loaded: its images are dirty until it is saved. */
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnLegacyFramesLoaded, UOdysseyAnimation*);

    /** Returns the delegate broadcast at the end of PostLoad, once the frame textures of the animation became images. */
    static FOnLegacyFramesLoaded& OnLegacyFramesLoaded();
#endif

public:
    //~ Begin IInterface_AssetUserData Interface
    virtual void AddAssetUserData(UAssetUserData* InUserData) override;
    virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass) override;
    virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass) override;
    virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const override;
    //~ End IInterface_AssetUserData Interface

#if WITH_EDITOR
    /**
     * @brief Returns the source this animation renders, composes and bounds itself through in editor
     *
     * @return The source of the animation, or nullptr when it has none: it then only plays its saved images
     */
    IOdysseyAnimationSource* GetSource() const;

    /**
     * @brief Sets the source this animation renders, composes and bounds itself through in editor
     *
     * The source is saved with the animation: its outer must be the animation. Announces a change of the composition.
     *
     * @param InSource The new source, or nullptr to leave the animation without source
     */
    void SetSource(TScriptInterface<IOdysseyAnimationSource> InSource);
#endif

#if WITH_EDITORONLY_DATA
    /** Tells if this animation still holds palettes or tool collections saved before they moved to asset user data */
    bool HasLegacyEditorData() const;

    /** Tells if this animation still holds legacy palette sets */
    bool HasLegacyPalettes() const;

    /** Tells if this animation still holds legacy tool collection paths */
    bool HasLegacyToolCollections() const;

    /**
     * @brief Moves the legacy palette sets out of this animation
     *
     * @return The legacy palette sets
     */
    TArray<UOdysseyPaletteSet*> TakeLegacyPalettes();

    /**
     * @brief Moves the legacy tool collection paths out of this animation
     *
     * @return The legacy tool collection paths
     */
    TArray<FSoftObjectPath> TakeLegacyToolCollections();

    /** Returns the distinct images the editor saves write, each up to date or dirty; the runs of GetRunTable() index them. */
    TConstArrayView<FOdysseyAnimationImage> GetImages() const;
#endif

#if WITH_EDITOR
    /** Returns the number of images the saves rendered from the content since this animation was created or loaded. */
    int32 GetNumRenderedImages() const;

    /**
     * Marks every image dirty, for the next save to render it again, and marks the package as modified.
     *
     * For a content that changed without this animation knowing, such as a palette edited while it was not loaded.
     */
    void MarkImagesDirty();

    /**
     * Returns true when every frame has a saved image, and the last save or load left none of them to render again:
     * a cook accepts the animation as long as its content does not change. Compares nothing with the content and
     * loads no pixels.
     */
    bool AreAllImagesUpToDate() const;
#endif

    /** Returns the runs of frames a cooked runtime plays, as the last editor save left them. */
    const FOdysseyAnimationRunTable& GetRunTable() const;

    /** Returns the images a cooked animation plays, indexed by the runs of GetRunTable(); none in an animation that was not loaded cooked. */
    const FOdysseyAnimationCookedImages& GetCookedImages() const;

#if WITH_EDITOR
    /** Returns the images a cook in progress built for a platform, or null when it built none. */
    const FOdysseyAnimationCookedImages* FindCookedImages(const ITargetPlatform* TargetPlatform) const;
#endif

public:
    virtual void PostLoad() override;
    virtual void Serialize(FArchive& Ar) override;

#if WITH_EDITOR
    //Property changed methods
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent) override;
    virtual void PostTransacted(const FTransactionObjectEvent& iTransactionEvent) override;
    virtual void PropertyChanged(const FName& iPropertyName);

#if WITH_EDITOR
    /** Returns true when the layers are blended with linear colors, false when with sRGB encoded colors. */
    bool UsesLinearCompositing() const;

    /**
     * Returns the color policy of the compositing of the layers.
     * An animation displays sRGB encoded colors and its source renders linear ones, whatever its format; Format does not apply to it.
     */
    FOdysseyCompositingColors GetCompositingColors() const;

    /** Sets whether the layers are blended with linear colors, and renders the animation again. */
    void SetLinearCompositing(bool bValue);
#endif
    /**
     * Renders the images of the runs whose content changed since they were rendered or loaded, and writes the runs.
     *
     * An autosave renders as any save does. A procedural save and a save without a GPU render nothing: the image of a
     * changed run is saved dirty.
     */
    virtual void PreSave(FObjectPreSaveContext SaveContext) override;

    /** Empties the runs of a duplicate, which has no image to show: its first save renders them. */
    virtual void PostDuplicate(bool bDuplicateForPIE) override;

    /**
     * Builds the cooked images of TargetPlatform from the saved images, once.
     *
     * A cook renders nothing: an animation whose content changed since its images were saved, or that cannot be
     * cooked for another reason, logs an error and gets no image.
     */
    virtual void BeginCacheForCookedPlatformData(const ITargetPlatform* TargetPlatform) override;

    /** Discards the cooked images of TargetPlatform. */
    virtual void ClearCachedCookedPlatformData(const ITargetPlatform* TargetPlatform) override;

    /** Discards the cooked images of every platform. */
    virtual void ClearAllCachedCookedPlatformData() override;

    virtual void GetAssetRegistryTagMetadata( TMap<FName, FAssetRegistryTagMetadata>& OutMetadata ) const override;
    virtual void GetAssetRegistryTags( FAssetRegistryTagsContext ioContext ) const override;
#endif

public:
    //~ UMediaSource interface
    virtual FString GetUrl() const override;
    virtual bool Validate() const override;

    //Size and Format
    int GetWidth() const;
    int GetHeight() const;
    /** Compute the width corresponding to given height and respecting the animation ratio */
    int GetWidthFromHeightKeepingRatio( int iHeight );
    /** Compute the height corresponding to given width and respecting the animation ratio */
    int GetHeightFromWidthKeepingRatio( int iWidth );
    EOdysseyAnimationFormat GetFormat() const;
    float GetFramesPerSecond() const;

    /**
     * Return the duration of the animation.
     *
     * Computed from its frame count and its frames per second.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Animation")
    FTimespan GetDuration() const;

    /**
     * Return the range of frames of the animation.
     *
     * From the left bound to the right bound, both included.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Animation")
    virtual FInt32Range GetFrameRange() const override;

    /** Return the number of frames between the left and right bounds. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Animation")
    int GetFrameCount() const;

    /** Returns the index, among the distinct images of the animation, of the image a frame shows; INDEX_NONE when it shows none. */
    int GetFrameIndexAtFrame(int iFrameIndex) const;

    //Time range of the frame at iFrameIndex
    TRange<FTimespan> GetFrameTimeRange(int iFrameIndex) const; //TODO: find a better way to have this function, only used by Media and ViewportDrawingEditor

#if WITH_EDITOR
    /** Return how the left bound (first frame) of the animation is defined. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|Animation")
    EOdysseyAnimationBoundMode GetLeftBoundMode() const;

    /** Return how the right bound (last frame) of the animation is defined. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|Animation")
    EOdysseyAnimationBoundMode GetRightBoundMode() const;

    /**
     * Return the first frame of the animation.
     *
     * In Automatic mode, this is the first frame of the layer stack;
     * in Manual mode, it is the Left Bound value.
     */
    UFUNCTION(BlueprintPure, Category = "Odyssey|Animation")
    int GetLeftBoundValue() const;

    /**
     * Return the last frame of the animation.
     *
     * In Automatic mode, this is the last frame of the layer stack;
     * in Manual mode, it is the Right Bound value.
     */
    UFUNCTION(BlueprintPure, Category = "Odyssey|Animation")
    int GetRightBoundValue() const;

    /** Set how the left bound (first frame) of the animation is defined. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|Animation")
    void SetLeftBoundMode(EOdysseyAnimationBoundMode iMode);

    /** Set how the right bound (last frame) of the animation is defined. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|Animation")
    void SetRightBoundMode(EOdysseyAnimationBoundMode iMode);

    /** Set the first frame of the animation, used in Manual mode. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|Animation")
    void SetLeftBoundValue(int iValue);

    /** Set the last frame of the animation, used in Manual mode. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|Animation")
    void SetRightBoundValue(int iValue);

public:
    void OnLeftBoundModeChanged();
    void OnRightBoundModeChanged();
    void OnLeftBoundChanged();
    void OnRightBoundChanged();

public:
    /**
     * @brief Sets the size, format and frame rate of a new animation
     *
     * The editable content is created separately, as the source of the animation, by the editor module.
     */
    void Init(int iWidth, int iHeight, EOdysseyAnimationFormat iFormat, float iFramesPerSecond);
#endif

public:
    virtual TArray<FOdysseyRenderingCompositionEntry> GetRenderingComposition(EOdysseyRenderingType iRenderType, int iFrameIndex) const override;
    virtual bool BuildContentRenderFunction(
        const FOdysseyRenderContext& RenderContext, IOdysseyTextureRenderingAbility::FRenderFunction& oRenderFunction
    ) const override;
    virtual FIntRect GetDefaultRenderRect() const override;
    virtual UTextureRenderTarget2D* CreateRenderingRenderTarget() const override;

#if WITH_EDITOR
    virtual UTexture2D* CreateExportTexture(const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory) override;
#endif

public:
    //~ Begin Access for the automation tests only: nothing else must call these functions

    /**
     * Replaces the runs of GetRunTable(); changes neither the saved images nor the cooked ones.
     * For the automation tests only.
     *
     * @param InRunTable The runs of frames the animation plays from now on
     */
    void SetRunTableForTests(FOdysseyAnimationRunTable InRunTable);

    //~ End Access for the automation tests only

private:
#if WITH_EDITOR
    virtual void OnRefreshReferencedPalette(UOdysseyPalette* iPalette) override;

    /** Returns the rendering ability of the source, or nullptr when the animation has no source or its source has none. */
    const IOdysseyTextureRenderingAbility* GetSourceRenderingAbility() const;

    /** Makes the layer stack saved before the animation had a source its source; drops it with a warning when it is not a source. */
    void MigrateLegacyLayerStack();
#endif

#if WITH_EDITORONLY_DATA
    /** Turns each frame saved as a texture, before images were saved as pixels, into a dirty image shown by one run, and drops the textures. */
    void MigrateLegacyFrameTextures();

    /** Serializes Images in the archive of a package file that keeps editor-only data; no other archive carries them. */
    void SerializeImages(FArchive& Ar);
#endif

#if WITH_EDITOR
    /** Initializes the references of the loaded images from the loaded content, once every object of the content is ready to render. */
    void InitializeImageReferences();

    /** Returns whether the saved runs are those of the content, none of them known to show another content than its image was rendered from. */
    bool AreImagesOfContent() const;
#endif

    /**
     * Serializes the cooked images in the archive of a package file without editor-only data; no other archive carries them.
     *
     * A cook writes the images built for the platform of the archive, and a load reads them into CookedImages.
     */
    void SerializeCookedImages(FArchive& Ar);

public:
    /** The framerate of the animation, in frames per second. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Odyssey|Animation", meta=(ClampMin=1, UIMin=1))
    float FramesPerSecond = 24.0f;

protected:
    /** Width of the animation, in pixels. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, meta=(DisplayName="Width"), Category="Odyssey|Animation")
    int mWidth = -1;

    /** Height of the animation, in pixels. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, meta=(DisplayName="Height"), Category="Odyssey|Animation")
    int mHeight = -1;

    /** Image format of the animation: BGRA8 (8 bit) or RGBA F (16 bit). */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Odyssey|Animation")
    EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;

    /**
     * Asset user data attached to this animation, among which its editor-only palettes and tool collections.
     * Not editable from the details panel: removing them there would silently lose the palettes and tool collections.
     */
    UPROPERTY(Instanced)
    TArray<TObjectPtr<UAssetUserData>> AssetUserData;

#if WITH_EDITORONLY_DATA
    /** The frames saved as textures before images were saved as pixels; turned into images on load, and empty since. */
    UPROPERTY()
    TArray<FOdysseyAnimationFrame> Frames;

    /**
     * The source this animation renders through in editor: its editable content, owned by an editor module.
     * Not editable from the details panel: removing it there would silently lose the drawing.
     */
    UPROPERTY()
    TScriptInterface<IOdysseyAnimationSource> Source;

    /** The layer stack as saved before the animation had a source; becomes the source on load */
    UPROPERTY()
    TObjectPtr<UObject> mLayerStack_DEPRECATED;

    /** Legacy palette sets, moved to the palettes user data on load */
    UPROPERTY()
    TArray<UOdysseyPaletteSet*> Palettes_DEPRECATED;

    /** Legacy tool collection paths, moved to the tool collections user data on load */
    UPROPERTY()
    TArray<FSoftObjectPath> ToolCollections_DEPRECATED;

    /**
     * How the first frame of the animation is defined.
     *
     * Automatic: the first frame of the layer stack.
     * Manual: the frame set in Left Bound.
     */
    UPROPERTY(EditAnywhere, Category="Odyssey|Animation")
    EOdysseyAnimationBoundMode LeftBoundMode = EOdysseyAnimationBoundMode::Automatic;

    /** First frame of the animation, when Left Bound Mode is Manual. */
    UPROPERTY(EditAnywhere, Category="Odyssey|Animation", meta=(EditCondition="LeftBoundMode != EOdysseyAnimationBoundMode::Automatic", EditConditionHides))
    int LeftBound = 0;

    /**
     * How the last frame of the animation is defined.
     *
     * Automatic: the last frame of the layer stack.
     * Manual: the frame set in Right Bound.
     */
    UPROPERTY(EditAnywhere, Category="Odyssey|Animation")
    EOdysseyAnimationBoundMode RightBoundMode = EOdysseyAnimationBoundMode::Automatic;

    /** Last frame of the animation, when Right Bound Mode is Manual. */
    UPROPERTY(EditAnywhere, Category="Odyssey|Animation", meta=(EditCondition="RightBoundMode != EOdysseyAnimationBoundMode::Automatic", EditConditionHides))
    int RightBound = 0;

    /**
     * Blends the layers with linear colors, as 3D and compositing applications do.
     * Otherwise they are blended with sRGB encoded colors, as painting applications such as Photoshop do.
     * Animations created before this option blend linear colors.
     */
    UPROPERTY(EditAnywhere, Category="Odyssey|Animation")
    bool bLinearCompositing = false;
#endif

private:
    /** Value of GetRunTable(); written at each editor save. */
    UPROPERTY(NonTransactional)
    FOdysseyAnimationRunTable RunTable;

#if WITH_EDITORONLY_DATA
    /** The images of GetImages(); updated at each editor save and serialized by Serialize(). */
    FOdysseyAnimationImageSet Images;

    /** Value of GetNumRenderedImages(). */
    int32 NumRenderedImages = 0;

    /**
     * The texture compression the images are cooked with on the platforms that are not in a list: neither in
     * Platform Compression, nor in the Platform Compression of the project settings (Odyssey - Animation Cook).
     */
    UPROPERTY(EditAnywhere, Category="Odyssey|Animation|Compression")
    FOdysseyAnimationCompression DefaultCompression;

    /**
     * The texture compression the images are cooked with on some platforms.
     *
     * A key is the name of a platform, such as Windows or Android, or of a group of platforms, such as Desktop or Mobile.
     * The entry of a platform is used before the entry of its group, and both before the Platform Compression of
     * the project settings (Odyssey - Animation Cook).
     */
    UPROPERTY(EditAnywhere, Category="Odyssey|Animation|Compression")
    TMap<FName, FOdysseyAnimationCompression> PlatformCompression;
#endif

    /** Value of GetCookedImages(); serialized by Serialize(). */
    FOdysseyAnimationCookedImages CookedImages;

#if WITH_EDITOR
    /** The images a cook in progress built from Images, for each of its platforms. */
    FOdysseyAnimationCookCache CookCache;
#endif
};
