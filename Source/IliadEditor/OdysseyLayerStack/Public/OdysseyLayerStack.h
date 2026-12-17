// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "OdysseyTextureRenderingAbility.h"
#include "Templates/SubclassOf.h"

#include "OdysseyLayerStack.generated.h"

class UOdysseyAnimation;
class UTexture2D;

UCLASS(Abstract, HideDropdown, BlueprintType, config=EditorPerProjectUserSettings, PerObjectConfig)
class ODYSSEYLAYERSTACK_API UOdysseyLayerStack
    : public UObject
    , public IOdysseyTextureRenderingAbility
{
    GENERATED_BODY()

public:
#if WITH_EDITOR
    /* Called when the current layer changed */
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnCurrentLayerChanged, UOdysseyLayerStack*)
#endif

    /* Called when the Layer hierarchy changed at some point */
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnHierarchyChanged, UOdysseyLayerStack*);

public:
    //Delegates

#if WITH_EDITOR
    /**
     * @brief Returns the CurrentLayerChanged delegate
     */
    static FOnCurrentLayerChanged& OnCurrentLayerChanged();
#endif

    /**
     * @brief Returns the HierarchyChanged delegate
     */
    static FOnHierarchyChanged& OnHierarchyChanged();

public:
    //Layers management
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    bool SupportsLayerClass(UClass* Class) const;

    /**
     * @brief Adds a Layer of LayerType to the LayerStack as child of ParentLayer at IndexInParent
     *
     * @param LayerType has to be a layer type compatible with this layerstack
     * @param ParentLayer has to be a layer from this layerstack or nullptr
     * @param IndexInParent
     * @return UOdysseyLayer*
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack", meta=(DeterminesOutputType="LayerType"))
    UOdysseyLayer* AddLayer(TSubclassOf<UOdysseyLayer> LayerType, UOdysseyLayer* ParentLayer = nullptr, int IndexInParent = 0);

    /**
     * Add Count layers of LayerType to the stack.
     *
     * The layers are added as children of ParentLayer (or of the root
     * if null) at IndexInParent.
     * Return the new layers.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack", meta=(DeterminesOutputType="LayerType"))
    TArray<UOdysseyLayer*> AddLayers(TSubclassOf<UOdysseyLayer> LayerType, UOdysseyLayer* ParentLayer = nullptr, int IndexInParent = 0, int Count = 1);

    /**
     * @brief Removes Layer from the LayerStack
     *
     * @param Layer has to be a layer from this layerstack
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    void RemoveLayer(UOdysseyLayer* Layer);

    /**
     * @brief Removes Layers from the LayerStack
     *
     * @param Layers has to be layers from this layerstack
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    void RemoveLayers(TArray<UOdysseyLayer*> Layers);

    /**
     * @brief Returns wether the given layer is contained in the layerstack
     *
     * @param Layer
     * @return bool
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|LayerStack")
    bool ContainsLayer(const UOdysseyLayer* Layer) const;

    /**
     * @brief Returns the root layers only
     *
     * @return TArray<UOdysseyLayer*>
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|LayerStack")
    const TArray<UOdysseyLayer*>& GetRootLayers() const;

    /**
     * @brief Returns all Layers
     *
     * @return TArray<UOdysseyLayer*>
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|LayerStack")
    TArray<UOdysseyLayer*> GetLayers() const;

    /**
     * @brief Duplicates Layer and position the resulting layer directly above Layer
     *
     * @param Layer has to be a layer from this layerstack
     * @return UOdysseyLayer*
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack", meta=(DeterminesOutputType="Layer"))
    UOdysseyLayer* DuplicateLayer(UOdysseyLayer* Layer);

    /**
     * @brief Duplicates Layers and position the resulting layers directly above each Layers
     *
     * @param Layers
     * @return UOdysseyLayer*
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack", meta=(DeterminesOutputType="Layer"))
    TArray<UOdysseyLayer*> DuplicateLayers(TArray<UOdysseyLayer*> Layers);

    /**
     * @brief Copies Layer and adds the resulting layer as child of ParentLayer at IndexInParent
     *
     * @param Layer can be a layer from another layerstack
     * @param ParentLayer has to be a layer from this layerstack or nullptr
     * @param IndexInParent
     * @return UOdysseyLayer*
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack", meta=(DeterminesOutputType="Layer"))
    UOdysseyLayer* CopyLayer(UOdysseyLayer* Layer, UOdysseyLayer* ParentLayer = nullptr, int IndexInParent = 0);

    /**
     * @brief Copies Layer and adds the resulting layer as child of ParentLayer at IndexInParent
     *
     * @param Layer can be a layer from another layerstack
     * @param ParentLayer has to be a layer from this layerstack or nullptr
     * @param IndexInParent
     * @return UOdysseyLayer*
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack", meta=(DeterminesOutputType="Layer"))
    TArray<UOdysseyLayer*> CopyLayers(TArray<UOdysseyLayer*> Layers, UOdysseyLayer* ParentLayer = nullptr, int IndexInParent = 0);

    /**
     * @brief Returns a set of layer classes that should be created when merging
     *
     * @param iLayers
     * @return TSet<UClass*>
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    TSet<UClass*> FindLayersMergeTypes(TArray<UOdysseyLayer*> Layers);

    /**
     * @brief Return wether the given layers can be merged together
     *
     * @param iLayers
     * @return true
     * @return false
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    bool CanMergeLayers(TArray<UOdysseyLayer*> Layers);

    /**
     * @brief Merges the given layers together
     *
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    UOdysseyLayer* MergeLayers(TArray<UOdysseyLayer*> Layers);

    /**
     * @brief Returns wether the given layer can be moved in the given ParentLayer
     *
     * @param Layer has to be a layer from this layerstack
     * @param ParentLayer has to be a layer from this layerstack or nullptr
     * @param IndexInParent
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    bool CanMoveLayer(UOdysseyLayer* Layer, UOdysseyLayer* ParentLayer) const;

    /**
     * @brief Returns wether the given layers can be moved in the given ParentLayer
     *
     * @param Layers
     * @param ParentLayer has to be a layer from this layerstack or nullptr
     * @param IndexInParent
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    bool CanMoveLayers(TArray<UOdysseyLayer*> Layers, UOdysseyLayer* ParentLayer) const;

    /**
     * @brief Moves Layer to become child of ParentLayer at IndexInParent
     *
     * @param Layer has to be a layer from this layerstack
     * @param ParentLayer has to be a layer from this layerstack or nullptr
     * @param IndexInParent
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    void MoveLayer(UOdysseyLayer* Layer, UOdysseyLayer* ParentLayer = nullptr, int IndexInParent = 0);

    /**
     * @brief Moves Layers to become children of ParentLayer at IndexInParent
     *
     * @param Layers
     * @param ParentLayer has to be a layer from this layerstack or nullptr
     * @param IndexInParent
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    void MoveLayers(TArray<UOdysseyLayer*> Layers, UOdysseyLayer* ParentLayer = nullptr, int IndexInParent = 0);

public:
    //virtual int GetWidth() const { return -1; };
    //virtual int GetHeight() const { return -1; };
    //Called by layers when there Parent or Children changed
    void HierarchyChanged();

public:
    // UObject overrides
    /**
     * @brief Allows us to know which property changed on an undo/redo
     * PostEditChangeProperty does not inform us of that on undo/redo
     *
     * @param TransactionEvent
     */
#if WITH_EDITOR
    virtual void PostTransacted(const FTransactionObjectEvent& TransactionEvent) override;
#endif

    virtual void PostInitProperties() override;
    virtual void PostLoad() override;

public:
    /** Return the range of frames covered by all the layers of the stack. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    virtual FInt32Range GetFrameRange() const override;
    /** Returns the rect of the canvas of the stack: implemented by the stack of each kind of asset. */
    virtual FIntRect GetDefaultRenderRect() const override PURE_VIRTUAL(UOdysseyLayerStack::GetDefaultRenderRect, return FIntRect(););

#if WITH_EDITOR
    void SetTimelineSplitterPosition(float iValue);
    float GetTimelineSplitterPosition() const;
#endif
    UOdysseyLayer* GetLayerRoot() const;

public:
    virtual TArray<FOdysseyRenderingCompositionEntry> GetRenderingComposition(EOdysseyRenderingType iRenderType, int iFrameIndex) const override;
    virtual UTextureRenderTarget2D* CreateRenderingRenderTarget() const override;
#if WITH_EDITOR
    virtual UTexture2D* CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory ) override;
#endif
    virtual bool BuildContentRenderFunction(
        const FOdysseyRenderContext& RenderContext, IOdysseyTextureRenderingAbility::FRenderFunction& oRenderFunction
    ) const override;

    /**
     * Returns the conversion turning a render of this stack, or of one of its layers, into the colors the views display,
     * e.g. to compare colors as the user sees them.
     * @param RenderedLayer The rendered layer, or null for the whole stack.
     */
    virtual EOdysseyColorConversion GetDisplayColorConversion(const UOdysseyLayer* RenderedLayer) const { return EOdysseyColorConversion::None; }

protected:
    //Internal
    UOdysseyLayer* CreateLayer(UClass* iLayerType);
    UOdysseyLayer* CopyLayerInternal(UOdysseyLayer* iLayer, UOdysseyLayer* iParent, int iIndexInParent);
    void GetLayersUniqueParents(TArray<UOdysseyLayer*> iLayers, TArray<UOdysseyLayer*>& oParents);

public:
#if WITH_EDITOR
    /** Set the current layer of the stack. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    void SetCurrentLayer(UOdysseyLayer* Layer);

    /** Return the current layer of the stack. */
    UFUNCTION(BlueprintPure, Category="Odyssey|LayerStack")
    UOdysseyLayer* GetCurrentLayer() const;

    /** Return true if "Display only current layer" is enabled. */
    UFUNCTION( BlueprintPure, Category="Odyssey|LayerStack")
    bool GetDisplayOnlyCurrentLayer() const;

    /**
     * Enable or disable "Display only current layer".
     *
     * When enabled, only the current layer is displayed; the other
     * layers use the Other Layers Opacity.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    void SetDisplayOnlyCurrentLayer(bool iDisplayOnlyCurrentLayer);

    /** Toggle "Display only current layer". */
    UFUNCTION(BlueprintCallable, Category="Odyssey|LayerStack")
    void ToggleDisplayOnlyCurrentLayer();

    /**
     * Return the opacity of the other layers, from 0 to 100.
     *
     * Used when "Display only current layer" is enabled.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|LayerStack")
    float GetOtherLayersOpacity() const;

    float GetOtherLayersOpacityNormalized() const;

    /**
     * Set the opacity of the other layers, from 0 to 100.
     *
     * Used when "Display only current layer" is enabled, to add an
     * opacity nuance on the other layers of the stack.
     */
    UFUNCTION( BlueprintCallable, Category="Odyssey|LayerStack")
    void SetOtherLayersOpacity(float iOtherLayersOpacity);
#endif

    /** Return the layer types that can be added to this stack. */
    UFUNCTION(BlueprintPure, Category="Odyssey|LayerStack")
    TArray<TSubclassOf<UOdysseyLayer>> GetSupportedLayerClasses() const;

protected:
    //Default properties
    UPROPERTY(Transient)
    TArray<TSubclassOf<UOdysseyLayer>> SupportedLayerClasses; //Contains compatible C++ layer types

#if WITH_EDITORONLY_DATA
    UPROPERTY()
    TObjectPtr<UOdysseyLayer> CurrentLayer;

    UPROPERTY()
    bool bDisplayOnlyCurrentLayer = false;

    /** Opacity of other layers when only the current layer is displayed */
    UPROPERTY(meta=(ClampMin="0", ClampMax="100", UIMin="0", UIMax="100", Delta="1", Units="Percent", EditCondition="bDisplayOnlyCurrentLayer"))
    float OtherLayersOpacity = 0.f; // 0 -> 100

#endif

    UPROPERTY()
    TObjectPtr<UOdysseyLayer> LayerRoot;

#if WITH_EDITORONLY_DATA
    UPROPERTY(config)
    float TimelineSplitterPosition = 0.2f; //TODO: Move To Editor Only class
#endif
};
