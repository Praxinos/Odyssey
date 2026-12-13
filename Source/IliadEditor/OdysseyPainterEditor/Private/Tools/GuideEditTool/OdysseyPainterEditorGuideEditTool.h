// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Tools/OdysseyPainterEditorTool.h"
#include "OdysseyPainterEditorGuideCollection.h"
#include "ScopedTransaction.h"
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
    UOdysseyPainterEditorGuideEditTool();

    void SetGuide(UOdysseyPainterEditorGuide* InGuide);
    UOdysseyPainterEditorGuide* GetGuide() const;

    /** The tool can activate only when its guide is visible, unlocked, and has an editor source. */
    virtual bool IsActivable() const override;
    virtual void Inactivate() override;
    virtual FText GetTooltip() const override;

protected:
    //OdysseyPainterEditorTool overrides
    virtual bool OnKeyDown(const FKey& Key) override;
    virtual bool OnMouseDown(const FOdysseyPoint& InPointInTexture, const FKey& InKey) override;
    virtual void OnMouseHover(const FOdysseyPoint& InPointInTexture) override;
    virtual void OnMouseDrag(const FOdysseyPoint& InPointInTexture) override;
    virtual bool OnMouseUp(const FOdysseyPoint& InPointInTexture, const FKey& InKey) override;

private:
    friend class FOdysseyPainterEditorGuideEditHUD;

    /** Starts, updates, and commits a drag initiated by one of the HUD handles. */
    void BeginHandleDrag(int32 HandleIndex);
    void DragHandle(const FVector2D& TexturePosition);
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
