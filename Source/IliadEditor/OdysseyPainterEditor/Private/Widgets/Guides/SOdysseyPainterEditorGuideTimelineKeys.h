// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Widgets/SLeafWidget.h"
#include "OdysseyPainterEditorGuide.h"

class FOdysseyPainterEditorAnimationTimelinePosition;
class FScopedTransaction;
class UOdysseyPainterEditorGuideTree;

/**
 * Right column of the timeline's guides section: a dope sheet with one lane per guide or folder, folders without keys.
 * Shows each key as a diamond and each span as a line (Linear) or a bar (Hold).
 * Click a key to jump to its frame, drag it to retime it, right-click for key actions, double-click a lane to add a key.
 */
class SOdysseyPainterEditorGuideTimelineKeys : public SLeafWidget
{
public:
    /** Asks to move the player to a frame. */
    DECLARE_DELEGATE_OneParam(FOnFrameRequested, int /*Frame*/)

    SLATE_BEGIN_ARGS(SOdysseyPainterEditorGuideTimelineKeys)
        : _RowHeight(20.0f)
        {}
        /** Guides of the edited asset, or nullptr if it has none yet. */
        SLATE_ATTRIBUTE(UOdysseyPainterEditorGuideTree*, GuideTree)
        /** Frame-to-pixel mapping shared with the rest of the timeline. */
        SLATE_ARGUMENT(TSharedPtr<FOdysseyPainterEditorAnimationTimelinePosition>, TimelinePosition)
        /** Frame shown by the editor, used by "Add Key at Current Frame". */
        SLATE_ATTRIBUTE(int, CurrentFrame)
        /** Height of one guide lane, shared with the names column. */
        SLATE_ARGUMENT(float, RowHeight)
        /** Called to move the player to a frame, when a key is clicked. */
        SLATE_EVENT(FOnFrameRequested, OnFrameRequested)
    SLATE_END_ARGS()

    /** Creates an empty dope sheet; Construct sets it up. */
    SOdysseyPainterEditorGuideTimelineKeys();
    /** Destroys the dope sheet, ending any key drag transaction. */
    virtual ~SOdysseyPainterEditorGuideTimelineKeys();

    /** Stores the arguments; lanes are read from the guide tree on each paint. */
    void Construct(const FArguments& InArgs);

protected:
    /** One lane height per visible row of the tree; no desired width. */
    virtual FVector2D ComputeDesiredSize(float InLayoutScaleMultiplier) const override;
    /** Paints one lane per visible row; paints nothing without a guide tree or timeline position. */
    virtual int32 OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const override;
    /** Left press on a key selects it and captures the mouse; elsewhere in a lane it clears the key selection. */
    virtual FReply OnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    /** Past the drag threshold, moves the pressed key to the frame under the mouse, unless the guide is locked or the frame is taken. */
    virtual FReply OnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    /** Right release opens the context menu; left release ends a drag, or jumps to the key's frame after a click. */
    virtual FReply OnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    /** Adds a key to the lane's guide at the frame under the mouse. */
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    /** Ends any press or drag in progress. */
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& InCaptureLostEvent) override;

private:
    /** Guide of the lane under a local Y position, or nullptr. */
    UOdysseyPainterEditorGuide* FindGuideAt(float InLocalY) const;
    /** Frame of the key of InGuide under a local X position, or INDEX_NONE. */
    int32 FindKeyFrameAt(const UOdysseyPainterEditorGuide& InGuide, float InLocalX) const;
    /** Frame whose column contains a local X position. */
    int32 LocalXToFrame(float InLocalX) const;
    /** Local X of the center of a frame's column. */
    float FrameToLocalX(int32 InFrame) const;

    /** Paints a lane's alternating background, its spans, and its keys, the selected key highlighted. Uses four layers from InLayerId. */
    void PaintLane(const UOdysseyPainterEditorGuide& InGuide, int32 InRowIndex, const FGeometry& InAllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 InLayerId) const;
    /** Paints a diamond of InSize pixels centered on a local position. */
    void PaintKey(const FGeometry& InAllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 InLayerId, float InCenterX, float InCenterY, float InSize, const FLinearColor& InColor) const;

    /** Opens the key menu for InKeyFrame, or the Add Key menu for InLaneFrame when InKeyFrame is INDEX_NONE. */
    void OpenContextMenu(const FPointerEvent& InMouseEvent, UOdysseyPainterEditorGuide* InGuide, int32 InKeyFrame, int32 InLaneFrame);
    /** Clears the press state and closes the drag transaction, if any. */
    void EndDrag();

    // Context menu actions. Guides are held weakly since the menu can outlive them.

    /** Adds a key to InGuide at InFrame, in a transaction, and selects it. Does nothing if InGuide cannot be edited or InFrame is negative. */
    void AddKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame);
    /** Removes InGuide's key at InFrame, in a transaction, unless CanRemoveKey refuses it. */
    void RemoveKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame);
    /** Whether a key of InGuide can be removed: the guide can be edited and keeps at least one other key. */
    bool CanRemoveKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide) const;
    /** Sets how InGuide's key at InFrame reaches the next key, in a transaction. */
    void SetKeyInterpolation(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation);
    /** Whether InGuide's key at InFrame uses InInterpolation, to check the matching menu entry. */
    bool IsKeyInterpolation(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation) const;
    /** Whether InGuide's keys can be added, moved, removed or changed: false when the guide is gone or locked. */
    bool CanEditGuide(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide) const;

private:
    /** Diamond size in pixels. */
    static constexpr float KeySize = 10.0f;
    /** Distance in pixels from a key's center within which a click hits the key. */
    static constexpr float KeyHitRadius = 7.0f;
    /** Mouse travel in pixels before a press on a key becomes a drag. */
    static constexpr float DragThreshold = 3.0f;
    /** Height of the bar drawn for a Hold span. */
    static constexpr float HoldBarHeight = 6.0f;

    /** Guides of the edited asset, or nullptr if it has none yet. */
    TAttribute<UOdysseyPainterEditorGuideTree*> mGuideTree;
    /** Frame-to-pixel mapping shared with the rest of the timeline. */
    TSharedPtr<FOdysseyPainterEditorAnimationTimelinePosition> mTimelinePosition;
    /** Frame shown by the editor, used by "Add Key at Current Frame". */
    TAttribute<int> mCurrentFrame;
    /** Height of one guide lane. */
    float mRowHeight = 20.0f;
    /** Called with a key's frame when the key is clicked without being dragged. */
    FOnFrameRequested mOnFrameRequested;

    /** Key drawn as selected: the last one clicked. */
    TWeakObjectPtr<UOdysseyPainterEditorGuide> mSelectedGuide;
    /** Frame of the selected key, or INDEX_NONE. */
    int32 mSelectedFrame = INDEX_NONE;

    /** True between a left press on a key and its release; the press becomes a drag once the mouse moves. */
    bool mIsPressingKey = false;
    /** Local position of the press on a key, to measure the drag threshold. */
    FVector2D mPressPosition = FVector2D::ZeroVector;
    /** Transaction kept open while a key is dragged; null when not dragging. */
    TUniquePtr<FScopedTransaction> mDragTransaction;
};
