// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "SOdysseyPainterEditorGuideTreeIcon.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Views/ITableRow.h"

void SOdysseyPainterEditorGuideTreeIcon::Construct(const FArguments& InArgs, const TSharedRef<ITableRow>& InRow)
{
    mRow = InRow;
    mIndentAmount = InArgs._IndentAmount;

    ChildSlot
    .Padding(TAttribute<FMargin>(this, &SOdysseyPainterEditorGuideTreeIcon::GetIconPadding))
    .VAlign(VAlign_Center)
    [
        SNew(SButton)
        .ButtonStyle(FCoreStyle::Get(), "NoBorder")
        .ContentPadding(0.f)
        .ClickMethod(EButtonClickMethod::MouseDown)
        .Visibility(this, &SOdysseyPainterEditorGuideTreeIcon::GetButtonVisibility)
        .OnClicked(this, &SOdysseyPainterEditorGuideTreeIcon::ToggleExpansion)
        [
            SNew(SBox)
            .WidthOverride(IconSize)
            .HeightOverride(IconSize)
            [
                SNew(SImage)
                .Image(InArgs._Image)
                .ColorAndOpacity(FSlateColor::UseForeground())
            ]
        ]
    ];
}

int32 SOdysseyPainterEditorGuideTreeIcon::OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const
{
    // Wires per row, where each bit of the needs-wire array tells whether the ancestor at that depth (or the row itself,
    // for the last bit) has siblings below it:
    //   [A]           {0}
    //   |--[B]        {1,1}
    //   |  '--[C]     {1,1,0}
    //   '--[D]        {1,0}
    const TSharedPtr<ITableRow> Row = mRow.Pin();
    if (Row)
    {
        const FSlateBrush* WireBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
        const FLinearColor WireTint = InWidgetStyle.GetForegroundColor();
        const FVector2D Size = InAllottedGeometry.GetLocalSize();
        const float IconLeft = GetIconPadding().Left;
        const float IconTop = (Size.Y - IconSize) * 0.5f;
        const float HalfIcon = IconSize * 0.5f;
        const float HalfWire = WireThickness * 0.5f;

        const TFunction<void(const FVector2D&, const FVector2D&)> DrawWire = [&](const FVector2D& InPosition, const FVector2D& InSize)
        {
            FSlateDrawElement::MakeBox(OutDrawElements, InLayerId, InAllottedGeometry.ToPaintGeometry(InSize, FSlateLayoutTransform(InPosition)), WireBrush, ESlateDrawEffect::None, WireTint);
        };

        const TBitArray<>& NeedsWireByDepth = Row->GetWiresNeededByDepth();
        const int32 Depth = NeedsWireByDepth.Num() - 1;

        // Full height wires going past this row, toward the next siblings of this row and of its ancestors.
        for (int32 Level = 1; Level <= Depth; ++Level)
        {
            if (NeedsWireByDepth[Level])
                DrawWire(FVector2D(mIndentAmount * (Level - 1) + HalfIcon - HalfWire, 0.f), FVector2D(WireThickness, Size.Y));
        }

        if (Depth > 0)
        {
            const float ParentWireX = mIndentAmount * (Depth - 1) + HalfIcon - HalfWire;
            // The last child ends its parent's wire: the vertical half of the L.
            if (Row->IsLastChild())
                DrawWire(FVector2D(ParentWireX, 0.f), FVector2D(WireThickness, Size.Y * 0.5f + HalfWire));
            // The horizontal half, from the parent's wire to the icon.
            const float ConnectorLeft = ParentWireX + WireThickness;
            DrawWire(FVector2D(ConnectorLeft, Size.Y * 0.5f - HalfWire), FVector2D(FMath::Max(0.f, IconLeft - 1.f - ConnectorLeft), WireThickness));
        }

        // An open folder starts the wire to its first child under its icon.
        if (Row->IsItemExpanded() && Row->DoesItemHaveChildren())
        {
            const float WireTop = IconTop + IconSize + 1.f;
            DrawWire(FVector2D(IconLeft + HalfIcon - HalfWire, WireTop), FVector2D(WireThickness, FMath::Max(0.f, Size.Y - WireTop)));
        }
    }

    return SCompoundWidget::OnPaint(InArgs, InAllottedGeometry, InCullingRect, OutDrawElements, InLayerId, InWidgetStyle, bInParentEnabled);
}

FMargin SOdysseyPainterEditorGuideTreeIcon::GetIconPadding() const
{
    const TSharedPtr<ITableRow> Row = mRow.Pin();
    return FMargin(Row ? Row->GetIndentLevel() * mIndentAmount : 0.f, 0.f, 0.f, 0.f);
}

EVisibility SOdysseyPainterEditorGuideTreeIcon::GetButtonVisibility() const
{
    // Only a folder with content can open; other rows let the click through to select the row.
    const TSharedPtr<ITableRow> Row = mRow.Pin();
    return Row && Row->DoesItemHaveChildren() ? EVisibility::Visible : EVisibility::HitTestInvisible;
}

FReply SOdysseyPainterEditorGuideTreeIcon::ToggleExpansion()
{
    if (const TSharedPtr<ITableRow> Row = mRow.Pin())
        Row->ToggleExpansion();
    return FReply::Handled();
}
