// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Layout/Margin.h"
#include "Templates/SubclassOf.h"
#include "Textures/SlateIcon.h"

#include "OdysseyBlendingMode.h"
#include "OdysseyMediaProvider.h"
#include "OdysseyTextureRenderingAbility.h"

#include "OdysseyLayer.generated.h"

class UOdysseyLayerStack;

UENUM(BlueprintType)
enum  class  EGetLayerChildrenMethod : uint8
{
    DepthFirst,
    BreadthFirst
};

UCLASS(Abstract, HideDropdown, BlueprintType, config=EditorPerProjectUserSettings, PerObjectConfig)
class ODYSSEYLAYERSTACK_API UOdysseyLayer
    : public UObject
    , public IOdysseyTextureRenderingAbility
{
    GENERATED_BODY()

public:
#if WITH_EDITOR
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnDisplayChildrenChanged, UOdysseyLayer*);
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnDisplayOptionsChanged, UOdysseyLayer*);

    static FOnDisplayChildrenChanged& OnDisplayChildrenChanged();
    static FOnDisplayOptionsChanged& OnDisplayOptionsChanged();
#endif


public:
    /**
     * Return true if this layer can be edited.
     *
     * A layer is editable when neither it nor any of its parents is
     * locked, and when it and all of its parents are visible.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    bool IsEditable() const;

    /**
     * Lock or unlock this layer.
     *
     * Once locked, the layer can not be edited.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetIsLocked(bool Value);

    /** Return true if this layer itself is locked. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool IsLocked() const;

    /** Return true if this layer or any of its parents is locked. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool IsLockedRecursively() const;

#if WITH_EDITOR
    /** Return true if the children of this layer are expanded. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool ShouldDisplayChildren() const;

    /**
     * Return true if more details about this layer are shown.
     *
     * This is the state of the + / - icon of the layer.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool ShouldDisplayOptions() const;

    /** Expand or collapse the children of this layer in the Layer Stack. */
    UFUNCTION( BlueprintCallable, Category = "Odyssey|Layer" )
    void SetDisplayChildren( bool Value );

    /**
     * Show more or less details about this layer in the Layer Stack.
     *
     * This is the same as clicking the + / - icon of the layer.
     */
    UFUNCTION( BlueprintCallable, Category = "Odyssey|Layer" )
    void SetDisplayOptions( bool Value );
#endif

public:
    //Setters
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void AddChild(UOdysseyLayer* Layer, int IndexInParent = -1);

    /**
     * Add the given layers as children of this layer.
     *
     * Layers are inserted at IndexInParent, or at the end if it is -1.
     * Layers that already have a parent are ignored.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void AddChildren(TArray<UOdysseyLayer*> Layers, int IndexInParent = -1);

    /** Remove the given child layer from this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void RemoveChild(UOdysseyLayer* Layer);

    /** Remove the given child layers from this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void RemoveChildren(TArray<UOdysseyLayer*> Layers);

    /** Set the name of this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetLayerName(FText Value);

    /**
     * Show or hide this layer.
     *
     * This is the same as clicking the eye icon of the layer.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetIsActivated(bool Value);

    /**
     * Return true if the given Blending mode can be applied to this layer.
     *
     * Stencil and Erase modes can not be set while Alpha inheritance
     * is enabled. Always false if the layer is not editable.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool CanSetBlendMode(EOdysseyBlendMode Value) const;

    /**
     * Set the Blending mode of this layer.
     *
     * Blending modes alter the way colors, tones and pixels of this layer
     * interact with those of the layers beneath.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetBlendMode(EOdysseyBlendMode Value);

    /** Set the opacity of this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetOpacity(float Value);

    /**
     * Return true if Alpha inheritance can be changed on this layer.
     *
     * Not possible while the layer uses the Stencil or Erase Blending
     * mode, or when the layer is not editable.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool CanSetInheritsAlpha() const;

    /**
     * Enable or disable Alpha inheritance on this layer.
     *
     * When enabled, the content of the layer is affected by the alpha
     * channel of the layers underneath (clipping mask).
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetInheritsAlpha(bool InheritsAlpha = true);

public:
    //Getters
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    virtual UOdysseyLayerStack* GetLayerStack() const;

    /** Return the display name of this layer type. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    FText GetLayerTypeName() const;

    /** Return the description of this layer type. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    FText GetDescription() const;

    /** Return the default name given to new layers of this type. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    FText GetDefaultName() const;

    /** Return the parent layer of this layer, if any. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    UOdysseyLayer* GetParent() const;

    /**
     * Return all the ancestors of this layer.
     *
     * The direct parent comes first, followed by its own parents
     * up to the root of the stack.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    TArray<UOdysseyLayer*> GetParents() const;

    /** Return true if this layer can contain child layers (e.g. Folder). */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool CanHaveChildren() const;

    /** Return the direct children of this layer. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    const TArray<UOdysseyLayer*>& GetChildren() const;

    /**
     * Return all the descendants of this layer.
     *
     * Method selects whether the hierarchy is traversed depth first
     * or breadth first.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    TArray<UOdysseyLayer*> GetChildrenRecursively(EGetLayerChildrenMethod Method = EGetLayerChildrenMethod::DepthFirst) const;

    /** Return the index of this layer among the children of its parent. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    int GetIndexInParent() const;

    /**
     * Return true if the given layer is a parent of this layer.
     *
     * Check all ancestors, not only the direct parent.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool IsChildOf(UOdysseyLayer* Layer) const;

    /**
     * Return the range of frames covered by this layer.
     *
     * Include the Cells of the layer and of all its children.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    virtual FInt32Range GetFrameRange() const override;

    /** Return the name of this layer. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    FText GetLayerName() const;

    /** Return true if this layer itself is visible. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool IsActivated() const;

    /** Return true if this layer and all of its parents are visible. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool IsActivatedRecursively() const;

    /** Return the Blending mode of this layer. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    EOdysseyBlendMode GetBlendMode() const;

    /** Return the opacity of this layer. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    float GetOpacity() const;

    /**
     * Return true if Alpha inheritance is enabled on this layer.
     *
     * When enabled, the layer is clipped by the alpha channel of the
     * layers underneath.
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool GetInheritsAlpha() const;

public:
    //Merge

    /**
     * @brief Returns the layer types generated by this layer if a merge is called on it right now
     * Can change depending on the layer content or configuration (ex: layer folder children layer types)
     *
     * @return TSet<UClass*>
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer" )
    virtual TSet<UClass*> GetMergeDefaultLayerTypes() const;

    /**
     * @brief Returns the layer types generated by this layer if it is merged as part of one of the given layer types
     * Can change depending on the layer content or configuration (ex: layer folder children layer types)
     *
     * @return TSet<UClass*>
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer" )
    virtual TSet<UClass*> GetMergeLayerTypesFromTypes(TSet<UClass*> LayerTypes) const;

    /**
     * @brief Merges the given layers into this layer
     * Only works with Layer class being a child of classes returned by GetMergeLayerTypes()
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    virtual void Merge(const TArray<UOdysseyLayer*>& Layers);

public:
#if WITH_EDITOR
    const FSlateIcon& GetIcon() const;
    const FSlateIcon& GetIconExpanded() const;
    void SetOpacityInteractive(float Value);
#endif


public:
#if WITH_EDITOR
    virtual TArray<FName> GetRows() const;
    virtual int GetRowHeight(FName iSubRowName) const;
    virtual bool IsRowVisible(FName iSubRowName) const;
    virtual FMargin GetRowPadding(FName iSubRowName) const;
    virtual FOdysseyMediaProvider GetMediaProvider(uint32 iFrameIndex) const;
#endif

    virtual void PostLoad() override;
    virtual void PostDuplicate(EDuplicateMode::Type iDuplicateMode) override;
    virtual TArray<FOdysseyRenderingCompositionEntry> GetRenderingComposition(uint64 iRenderType, int iFrame) const override;
    virtual FIntRect GetDefaultRenderRect() const override;

    virtual UTextureRenderTarget2D* CreateRenderingRenderTarget() const override;
#if WITH_EDITOR
    virtual UTexture2D* CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory ) override;
#endif
    virtual bool BuildRenderPipelineInternal(IOdysseyTextureRenderingAbility::FRenderFunction& oRenderFunction, const TArray<const IOdysseyTextureRenderingAbility*>& iParents, const FOdysseyRenderContext* RenderContext) const override;

protected:
    virtual bool BuildsCompositeContent() const override { return true; }

    /**
     * Appends to a rendering composition the lists of the children this layer shows on a frame, in order, then the
     * entry of this layer again: the two entries of the layer bracket its children, so the list tells which layer
     * holds which.
     */
    void AppendChildrenRenderingComposition(TArray<FOdysseyRenderingCompositionEntry>& InOutComposition, uint64 RenderType, int32 Frame) const;

    bool BuildRenderChildrenPipeline( IOdysseyTextureRenderingAbility::FRenderFunction& oRenderFunction, const TArray<const IOdysseyTextureRenderingAbility*>& iParents, const FOdysseyRenderContext* RenderContext) const;

#if WITH_EDITOR
    // UObject overrides
    virtual void PostTransacted(const FTransactionObjectEvent& iTransactionEvent) override;
    // overide for UObject::IsSelected() which calls IsSelectedInEditor()
    virtual bool IsSelectedInEditor() const override;
#endif

protected:
    //Default properties
#if WITH_EDITORONLY_DATA
    FSlateIcon Icon;
    FSlateIcon IconExpanded;
#endif
    UPROPERTY()
    FText LayerTypeName = FText::FromString(TEXT("Unnamed Layer Type"));

    UPROPERTY()
    FText Description = FText::FromString(TEXT(""));

    UPROPERTY()
    FText DefaultName = FText::FromString(TEXT("Layer"));

    //Defaults Properties
    UPROPERTY()
    bool bCanHaveChildren = false;

    UPROPERTY(Transient, DuplicateTransient)
    UOdysseyLayer* Parent = nullptr;

    UPROPERTY()
    TArray<TObjectPtr<UOdysseyLayer>> Children;

protected:
//Instance properties

#if WITH_EDITORONLY_DATA
    UPROPERTY(NonTransactional)
    bool bDisplayChildren = true;

    UPROPERTY(NonTransactional)
    bool bDisplayOptions = true;

#endif

    UPROPERTY()
    FText Name;

    UPROPERTY()
    bool bIsActivated = true;

    UPROPERTY()
    bool bIsLocked = false;

    UPROPERTY()
    EOdysseyBlendingMode BlendMode_DEPRECATED = EOdysseyBlendingMode::kBlendingMode_Count;

    UPROPERTY()
    EOdysseyBlendMode LayerBlendMode = EOdysseyBlendMode::Normal;

    UPROPERTY()
    float Opacity = 1.0f;

    UPROPERTY()
    bool bInheritsAlpha = false;

};
