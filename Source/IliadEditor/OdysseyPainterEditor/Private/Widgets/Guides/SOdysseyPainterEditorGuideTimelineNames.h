// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Widgets/SLeafWidget.h"

class UOdysseyPainterEditorGuideTree;

/** Left column of the timeline's guides section: one row per guide or folder with its color and name, indented by depth. Collapsed folders hide their content. */
class SOdysseyPainterEditorGuideTimelineNames : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SOdysseyPainterEditorGuideTimelineNames)
        : _RowHeight(20.0f)
        {}
        /** Guides of the edited asset, or nullptr if it has none yet. */
        SLATE_ATTRIBUTE(UOdysseyPainterEditorGuideTree*, GuideTree)
        /** Height of one guide row, shared with the keys track. */
        SLATE_ARGUMENT(float, RowHeight)
    SLATE_END_ARGS()

    /** Stores the arguments and makes the widget volatile, since it reads the guides directly on each paint. */
    void Construct(const FArguments& InArgs);

protected:
    /** One row height per visible row of the tree; no desired width. */
    virtual FVector2D ComputeDesiredSize(float InLayoutScaleMultiplier) const override;
    /** Paints each row's color swatch and name, dimmed when the guide or one of its folders is hidden. */
    virtual int32 OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const override;

private:
    /** Guides of the edited asset, or nullptr if it has none yet. */
    TAttribute<UOdysseyPainterEditorGuideTree*> mGuideTree;
    /** Height of one guide row. */
    float mRowHeight = 20.0f;

    /** Indentation in pixels per folder depth. */
    static constexpr float IndentPerDepth = 12.0f;
};
