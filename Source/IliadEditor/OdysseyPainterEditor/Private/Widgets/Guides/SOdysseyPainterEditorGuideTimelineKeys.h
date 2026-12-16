// IDDN.FR.001.060015.015.S.X.2019.000.00000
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

    SOdysseyPainterEditorGuideTimelineKeys();
    virtual ~SOdysseyPainterEditorGuideTimelineKeys();

    void Construct(const FArguments& InArgs);

protected:
    virtual FVector2D ComputeDesiredSize(float InLayoutScaleMultiplier) const override;
    virtual int32 OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const override;
    virtual FReply OnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply OnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply OnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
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

    void PaintLane(const UOdysseyPainterEditorGuide& InGuide, int32 InRowIndex, const FGeometry& InAllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 InLayerId) const;
    void PaintKey(const FGeometry& InAllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 InLayerId, float InCenterX, float InCenterY, float InSize, const FLinearColor& InColor) const;

    void OpenContextMenu(const FPointerEvent& InMouseEvent, UOdysseyPainterEditorGuide* InGuide, int32 InKeyFrame, int32 InLaneFrame);
    void EndDrag();

    // Context menu actions. Guides are held weakly since the menu can outlive them.
    void AddKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame);
    void RemoveKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame);
    bool CanRemoveKey(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide) const;
    void SetKeyInterpolation(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide, int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation);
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

    TAttribute<UOdysseyPainterEditorGuideTree*> mGuideTree;
    TSharedPtr<FOdysseyPainterEditorAnimationTimelinePosition> mTimelinePosition;
    TAttribute<int> mCurrentFrame;
    float mRowHeight = 20.0f;
    FOnFrameRequested mOnFrameRequested;

    /** Key drawn as selected: the last one clicked. */
    TWeakObjectPtr<UOdysseyPainterEditorGuide> mSelectedGuide;
    int32 mSelectedFrame = INDEX_NONE;

    /** True between a left press on a key and its release; the press becomes a drag once the mouse moves. */
    bool mIsPressingKey = false;
    FVector2D mPressPosition = FVector2D::ZeroVector;
    /** Transaction kept open while a key is dragged; null when not dragging. */
    TUniquePtr<FScopedTransaction> mDragTransaction;
};
