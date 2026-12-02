// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Widgets/SLeafWidget.h"

class UOdysseyPainterEditorGuideCollection;

/** Left column of the timeline's guides section: one row per guide with its color and name. */
class SOdysseyPainterEditorGuideTimelineNames : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SOdysseyPainterEditorGuideTimelineNames)
        : _RowHeight(20.0f)
        {}
        /** Guides of the edited asset, or nullptr if it has none yet. */
        SLATE_ATTRIBUTE(UOdysseyPainterEditorGuideCollection*, GuideCollection)
        /** Height of one guide row, shared with the keys track. */
        SLATE_ARGUMENT(float, RowHeight)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

protected:
    virtual FVector2D ComputeDesiredSize(float InLayoutScaleMultiplier) const override;
    virtual int32 OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const override;

private:
    TAttribute<UOdysseyPainterEditorGuideCollection*> mGuideCollection;
    float mRowHeight = 20.0f;
};
