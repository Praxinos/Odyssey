// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ITableRow;

/**
 * Tree cell of a row of the guides panel: the guide's icon, indented by its depth, with the wires that link each guide to
 * its folder, as in the texture layer stack. Clicking the icon of a folder that has content opens or closes it.
 */
class SOdysseyPainterEditorGuideTreeIcon : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SOdysseyPainterEditorGuideTreeIcon)
        : _IndentAmount(16.f)
    {}
        /** The guide's type icon, open or closed for folders. */
        SLATE_ATTRIBUTE(const FSlateBrush*, Image)
        /** Indentation in pixels per folder depth. */
        SLATE_ARGUMENT(float, IndentAmount)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs, const TSharedRef<ITableRow>& InRow);

    virtual int32 OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const override;

private:
    FMargin GetIconPadding() const;
    EVisibility GetButtonVisibility() const;
    FReply ToggleExpansion();

    /** Weak because the row owns this widget. */
    TWeakPtr<ITableRow> mRow;
    float mIndentAmount = 16.f;

    static constexpr float IconSize = 16.f;
    static constexpr float WireThickness = 2.f;
};
