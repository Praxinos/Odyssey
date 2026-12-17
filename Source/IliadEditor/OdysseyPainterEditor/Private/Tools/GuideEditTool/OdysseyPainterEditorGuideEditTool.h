// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "ScopedTransaction.h"

#include "OdysseyPainterEditorGuideTree.h"
#include "Tools/OdysseyPainterEditorTool.h"
#include "OdysseyPainterEditorGuideEditTool.generated.h"

class FOdysseyPainterEditorGuideVisualizer;

/** What dragging the current guide outside of its handles does. */
enum class EOdysseyPainterEditorGuideDrag : uint8
{
    /** Nothing: the guide has no edit outline. */
    None,
    /** Moves the guide: the drag started inside its outline. */
    Move,
    /** Rotates the guide around its center: the drag started outside its outline. */
    Rotate
};

/** Temporary tool for editing the selected guide's geometry through viewport handles, and by dragging guides that have an edit outline. */
UCLASS()
class ODYSSEYPAINTEREDITOR_API UOdysseyPainterEditorGuideEditTool : public UOdysseyPainterEditorTool
{
    GENERATED_BODY()

public:
    /** Marks the tool as temporary and adds the HUD element that draws the guide's outline and handles. */
    UOdysseyPainterEditorGuideEditTool();

    /** Sets the guide to edit and forgets any handle or guide drag in progress. */
    void SetGuide(UOdysseyPainterEditorGuide* InGuide);
    /** Returns the guide being edited, or null if none is set. */
    UOdysseyPainterEditorGuide* GetGuide() const;

    /** The tool can activate only when its guide is visible, unlocked, and has an editor source. */
    virtual bool IsActivable() const override;
    /** Ends any handle or guide drag in progress and closes its transaction. */
    virtual void Inactivate() override;
    /** Describes the tool as editing the selected guide in the viewport. */
    virtual FText GetTooltip() const override;

protected:
    //OdysseyPainterEditorTool overrides
    /** Enter or Escape inactivates this temporary tool; other keys are left unhandled. */
    virtual bool OnKeyDown(const FKey& Key) override;
    /** A left press on a visible, unlocked guide starts moving or rotating it, as FindDragAt decides, inside a transaction. Returns false when no drag starts. */
    virtual bool OnMouseDown(const FOdysseyPoint& InPointInTexture, const FKey& InKey) override;
    /** Shows a grab cursor inside the guide's edit outline, a rotation cursor outside it, and the default tool cursor when the guide has no outline. */
    virtual void OnMouseHover(const FOdysseyPoint& InPointInTexture) override;
    /** Moves or rotates the guide at the displayed frame by the step since the last drag position. */
    virtual void OnMouseDrag(const FOdysseyPoint& InPointInTexture) override;
    /** Ends the guide drag in progress: notifies the guide change and closes the transaction. Returns false when no drag was in progress. */
    virtual bool OnMouseUp(const FOdysseyPoint& InPointInTexture, const FKey& InKey) override;

private:
    friend class FOdysseyPainterEditorGuideEditHUD;

    /** Starts, updates, and commits a drag initiated by one of the HUD handles. */
    void BeginHandleDrag(int32 HandleIndex);
    /** Moves the dragged handle to TexturePosition, updating the guide at the displayed frame. Does nothing without a handle drag. */
    void DragHandle(const FVector2D& TexturePosition);
    /** Ends the handle drag: notifies the guide change and closes the transaction. */
    void EndHandleDrag();

    /**
     * Gathers what editing the guide needs: the displayed frame, the texture size and the guide type's visualizer.
     * Returns false when the guide cannot be edited, such as without source or without animation frame.
     */
    bool FindEditContext(int32& OutFrame, FVector2D& OutTextureSize, const FOdysseyPainterEditorGuideVisualizer*& OutVisualizer) const;
    /** Returns the drag that a press at InTexturePosition would start. */
    EOdysseyPainterEditorGuideDrag FindDragAt(const FVector2D& InTexturePosition) const;

    /** Guide held while this temporary tool is active. */
    UPROPERTY(Transient)
    TObjectPtr<UOdysseyPainterEditorGuide> Guide;

    /** Index of the handle currently being dragged, or INDEX_NONE when idle. */
    int32 ActiveHandle = INDEX_NONE;

    /** Drag of the guide outside of its handles in progress. */
    EOdysseyPainterEditorGuideDrag ActiveDrag = EOdysseyPainterEditorGuideDrag::None;

    /** Last texture position of the drag in progress, from which the next move or rotation step is measured. */
    FVector2D LastDragPosition = FVector2D::ZeroVector;

    /** Transaction kept open for the duration of a handle or guide drag. */
    TUniquePtr<FScopedTransaction> Transaction;
};
