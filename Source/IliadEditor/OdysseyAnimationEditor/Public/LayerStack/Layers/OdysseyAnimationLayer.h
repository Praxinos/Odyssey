// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "OdysseyAnimationLayerStack.h"
#include "OdysseyLayer.h"
#include "OdysseyLighttable.h"

#include "OdysseyAnimationLayer.generated.h"

class UOdysseyAnimationCell;

UENUM(BlueprintType)
enum class EOdysseyLayerImagePostBehaviour : uint8
{
    None,
    Hold,
    Loop,
    PingPong
};

/**
 * A layer of an animation layer stack: a sequence of cells over the frames of the animation.
 *
 * The cells are owned by the layer, in frame order, each one exposed for some frames. Before its first cell and after its
 * last one, the layer follows its pre and post behaviours (EOdysseyLayerImagePostBehaviour: none, hold, loop, ping-pong). The layer renders the cell of the frame
 * requested by FOdysseyAnimationRenderContext, and in the editor its lighttable (previous and next keys).
 * Editor only.
 */
UCLASS(Abstract, BlueprintType, HideDropdown)
class ODYSSEYANIMATIONEDITOR_API UOdysseyAnimationLayer
    : public UOdysseyLayer
{
    GENERATED_BODY()

public:
    DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCellsChanged, UOdysseyLayer*, bool);
    static bool AreCellsContiguous( const TArray<UOdysseyAnimationCell*>& iCellsToReverse );
    static bool AreCellsContiguous( const TArray<UOdysseyAnimationCell*>& iCellsToReverse
                                  , TArray<UOdysseyAnimationCell*>& oSortedCells  );
    /** Groups adjacent cells in ascending layer order. */
    static TArray<TArray<UOdysseyAnimationCell*>> GetCellsContiguousGroups( const TArray<UOdysseyAnimationCell*>& iCells );
    /** Called when cells change outside undo/redo. */
    static FOnCellsChanged& OnCellsChanged();
    virtual UOdysseyAnimationLayerStack* GetLayerStack() const override;
    virtual TArray<FOdysseyRenderingCompositionEntry> GetRenderingComposition(EOdysseyRenderingType iRenderType, int iFrame) const override;
    /** Renders the children of a folder, else the cell shown on the frame of the request, pre and post behaviours included. */
    virtual bool BuildContentRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& oRenderFunction) const override;
    /** Renders the lighttable when it is shown under the layer. */
    virtual bool BuildUnderlayRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& OutUnderlay) const override;
    /** Renders the lighttable when it is shown above the layer. */
    virtual bool BuildOverlayRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& OutOverlay) const override;

public:
    /** Return the Animation 2D asset that owns this layer. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    UOdysseyAnimation* GetAnimation() const;

#if WITH_EDITOR
    FSimpleMulticastDelegate& OnLighttableChanged();
    /** Return true if the Cells' names and exposure count are displayed. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool ShouldDisplayCellNames() const;

    /** Show or hide the Cells' names and exposure count. */
    UFUNCTION( BlueprintCallable, Category = "Odyssey|Layer" )
    void SetDisplayCellNames( bool Value );

    /**
     * Return the Light Table settings of this layer.
     *
     * The Light Table displays by transparency the content of
     * previous and next Cells (also called onion skin).
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    FOdysseyLighttable GetLighttable() const;

    /** Return true if this layer supports the Light Table. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    bool HasLighttable() const;

    /**
     * Set the Light Table settings of this layer.
     *
     * Has no effect if the layer does not support the Light Table.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetLighttable(FOdysseyLighttable Value);
#endif

    /**
     * Set the frame at which the first Cell of this layer starts.
     *
     * Move the whole animation of the layer, so it starts sooner or
     * later, like the Moving tool of the Timeline.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetCellsOffset(int Value);

    /**
     * Set the Pre Behavior of this layer.
     *
     * Force a specific behavior before the animation starts:
     * - None
     * - Hold
     * - Loop
     * - Ping-pong
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetPreBehaviour(EOdysseyLayerImagePostBehaviour Value);

    /**
     * Set the Post Behavior of this layer.
     *
     * Force a specific behavior after the animation finishes:
     * - None
     * - Hold
     * - Loop
     * - Ping-pong
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void SetPostBehaviour(EOdysseyLayerImagePostBehaviour Value);

    /** Return the type of Cell created by default in this layer. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    TSubclassOf<UOdysseyAnimationCell> GetDefaultCellClass() const;

    /** Return the frame at which the first Cell of this layer starts. */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    int GetCellsOffset() const;

    /**
     * Return the Pre Behavior of this layer.
     *
     * The behavior applied before the animation starts:
     * - None
     * - Hold
     * - Loop
     * - Ping-pong
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    EOdysseyLayerImagePostBehaviour GetPreBehaviour() const;

    /**
     * Return the Post Behavior of this layer.
     *
     * The behavior applied after the animation finishes:
     * - None
     * - Hold
     * - Loop
     * - Ping-pong
     */
    UFUNCTION(BlueprintPure, Category="Odyssey|Layer")
    EOdysseyLayerImagePostBehaviour GetPostBehaviour() const;

    /** Return the types of Cells that can be added to this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    const TArray<TSubclassOf<UOdysseyAnimationCell>>& GetSupportedCellTypes() const;

    /** Return the Cells of this layer, in timeline order. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    const TArray<UOdysseyAnimationCell*>& GetCells() const;

    /**
     * Return the frame displayed at Frame by the given Pre Behavior.
     *
     * Use it for frames located before the start of the layer.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    int GetPreBehaviourFrame(EOdysseyLayerImagePostBehaviour Behaviour, int Frame) const;

    /**
     * Return the frame displayed at Frame by the given Post Behavior.
     *
     * Use it for frames located after the end of the layer.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    int GetPostBehaviourFrame(EOdysseyLayerImagePostBehaviour Behaviour, int Frame) const;

    /** Return the Cell displayed at the given frame, if any. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    UOdysseyAnimationCell* GetCellAtFrame(int Frame) const;

    /**
     * Return the index of the Cell displayed at the given frame.
     *
     * Return -1 if there is no Cell at this frame.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    int GetCellIndexAtFrame(int Frame) const;

    /** Return true if a Cell is displayed at the given frame. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    bool HasCellAtFrame(int Frame) const;

    /**
     * Add a new Cell of the given type to this layer.
     *
     * The Cell is inserted at Index, or at the end if Index is -1.
     * Return the new Cell.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer", meta=(DeterminesOutputType = "CellType"))
    UOdysseyAnimationCell* AddCell(TSubclassOf<UOdysseyAnimationCell> CellType, int Index = -1 );

    /**
     * Add Count new Cells of the given type to this layer.
     *
     * The Cells are inserted at Index, or at the end if Index is -1.
     * Return the new Cells.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer", meta=(DeterminesOutputType = "CellType"))
    TArray<UOdysseyAnimationCell*> AddCells(TSubclassOf<UOdysseyAnimationCell> CellType, int Index = -1, int Count = 1 );

    /** Remove the given Cell from this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void RemoveCell(UOdysseyAnimationCell* Cell); //Prevent Empty Layer ?

    /** Remove the given Cells from this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void RemoveCells(const TArray<UOdysseyAnimationCell*>& Cells); //Prevent Empty Layer ?

    /** Remove the Cell at the given index from this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void RemoveCellAtIndex(int Index);

    /** Remove all the Cells of this layer. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    void RemoveAllCells();

    /**
     * Duplicate the given Cell into this layer.
     *
     * The copy is inserted at Index, or at the end if Index is -1.
     * Return the new Cell.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    UOdysseyAnimationCell* CopyCell(UOdysseyAnimationCell* Cell, int Index = -1);

    /**
     * Duplicate the given Cell into another layer.
     *
     * The copy is inserted in ToLayer at Index, or at the end if
     * Index is -1. Return the new Cell.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    UOdysseyAnimationCell* CopyCellToLayer(UOdysseyAnimationCell* Cell, UOdysseyAnimationLayer* ToLayer, int Index = -1) const;

    /**
     * Duplicate the given Cells into this layer.
     *
     * The copies are inserted at Index, or at the end if Index is -1.
     * Return the new Cells.
     */
    UFUNCTION(BlueprintCallable, Category="Odyssey|Layer")
    TArray<UOdysseyAnimationCell*> CopyCells(TArray<UOdysseyAnimationCell*> Cells, int Index = -1);
#if WITH_EDITOR
    void SetLighttableInteractive(FOdysseyLighttable Value);
    void AddCellsInteractive(int Index = -1, int Count = 1 );
    void SetCellsOffsetInteractive(float Value);
    void CellsChangedInteractive();
#endif
    /** Invalidates the cached frame ranges after exposure or offset changes. */
    void InvalidateCellsFrameRanges();
    const TArray<FInt32Range>& GetCellsFrameRanges() const;
    void UpdateCellsIndexInLayer();
    bool ReverseCells( const TArray<UOdysseyAnimationCell*>& iCellsToReverse );
    virtual void PostInitProperties() override;
    virtual FInt32Range GetFrameRange() const override;
#if WITH_EDITOR
    virtual TArray<FName> GetRows() const override;
    virtual int GetRowHeight(FName iSubRowName) const override;
    virtual bool IsRowVisible(FName iSubRowName) const override;
    virtual void PostTransacted(const FTransactionObjectEvent& iTransactionEvent) override;
private:
    /**
     * Builds the lighttable of an editor render when it is shown at a position. The request may override the lighttable of the layer.
     * @return false, leaving the function empty, when the lighttable is not shown at this position or has no key to show.
     */
    bool BuildLighttableRenderFunctionAt(EOdysseyLighttableDisplayPosition Position, const FOdysseyRenderContext& RenderContext,
        FRenderFunction& OutRenderFunction) const;
    /**
     * Builds the surrounding animation keys using the request's frame. The keys are rendered with the overrides of the request.
     * @param EffectiveLighttable The lighttable to render: the one of the request when it overrides it, else the one of the layer.
     */
    bool BuildLighttableRenderFunction(const FOdysseyRenderContext& RenderContext, const FOdysseyLighttable& EffectiveLighttable,
        FRenderFunction& oRenderFunction) const;
    TArray<FOdysseyRenderingCompositionEntry> GetLighttableImageRenderingComposition(int iFrameIndex) const;

protected:
    friend class FOdysseyAnimationCellsContainerImport;
#endif
protected:
    /** Updates cell indices, cached exposures and rendering after an edit. */
    virtual void CellsChanged();

protected:
#if WITH_EDITORONLY_DATA

    UPROPERTY(NonTransactional)
    bool bDisplayCellNames = false;

    UPROPERTY(NonTransactional)
    FOdysseyLighttable Lighttable;

    UPROPERTY(NonTransactional)
    bool bHasLighttable = true;
#endif

    UPROPERTY()
    TSubclassOf<UOdysseyAnimationCell> DefaultCellClass = nullptr;

    UPROPERTY()
    int CellsOffset = 0;

    UPROPERTY()
    EOdysseyLayerImagePostBehaviour PreBehaviour = EOdysseyLayerImagePostBehaviour::None;

    UPROPERTY()
    EOdysseyLayerImagePostBehaviour PostBehaviour = EOdysseyLayerImagePostBehaviour::None;

    UPROPERTY()
    TArray<TSubclassOf<UOdysseyAnimationCell>> SupportedCellTypes;

    UPROPERTY()
    TArray<TObjectPtr<UOdysseyAnimationCell>> Cells;
#if WITH_EDITORONLY_DATA
    FSimpleMulticastDelegate mOnLighttableChanged;
#endif
private:
    mutable TArray<FInt32Range> mCellsFrameRanges;

};
