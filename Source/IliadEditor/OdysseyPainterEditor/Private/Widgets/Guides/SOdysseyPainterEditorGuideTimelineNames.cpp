// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "SOdysseyPainterEditorGuideTimelineNames.h"

#include "OdysseyPainterEditorGuideCollection.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void SOdysseyPainterEditorGuideTimelineNames::Construct(const FArguments& InArgs)
{
    mGuideCollection = InArgs._GuideCollection;
    mRowHeight = InArgs._RowHeight;

    // Guides are read directly while painting, so the rows follow undo/redo and panel edits without notifications.
    ForceVolatile(true);
}

FVector2D SOdysseyPainterEditorGuideTimelineNames::ComputeDesiredSize(float InLayoutScaleMultiplier) const
{
    const UOdysseyPainterEditorGuideCollection* Collection = mGuideCollection.Get();
    const int32 RowCount = Collection ? Collection->Guides.Num() : 0;
    return FVector2D(0.0f, RowCount * mRowHeight);
}

int32 SOdysseyPainterEditorGuideTimelineNames::OnPaint(const FPaintArgs& InArgs, const FGeometry& InAllottedGeometry, const FSlateRect& InCullingRect, FSlateWindowElementList& OutDrawElements, int32 InLayerId, const FWidgetStyle& InWidgetStyle, bool bInParentEnabled) const
{
    const UOdysseyPainterEditorGuideCollection* Collection = mGuideCollection.Get();
    if (!Collection)
        return InLayerId;

    const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
    const FSlateFontInfo Font = FCoreStyle::Get().GetFontStyle("SmallFont");
    const float Width = InAllottedGeometry.GetLocalSize().X;
    const float SwatchSize = 8.0f;
    const float Margin = 6.0f;

    for (int32 RowIndex = 0; RowIndex < Collection->Guides.Num(); ++RowIndex)
    {
        const UOdysseyPainterEditorGuide* Guide = Collection->Guides[RowIndex];
        if (!Guide)
            continue;

        const float RowTop = RowIndex * mRowHeight;
        if (RowIndex % 2 == 1)
        {
            FSlateDrawElement::MakeBox(OutDrawElements, InLayerId,
                InAllottedGeometry.ToPaintGeometry(FVector2D(Width, mRowHeight), FSlateLayoutTransform(FVector2D(0.0f, RowTop))),
                WhiteBrush, ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 0.03f));
        }

        FLinearColor SwatchColor = Guide->Color;
        SwatchColor.A = 1.0f;
        FSlateDrawElement::MakeBox(OutDrawElements, InLayerId + 1,
            InAllottedGeometry.ToPaintGeometry(FVector2D(SwatchSize, SwatchSize), FSlateLayoutTransform(FVector2D(Margin, RowTop + (mRowHeight - SwatchSize) * 0.5f))),
            WhiteBrush, ESlateDrawEffect::None, SwatchColor);

        const float TextLeft = Margin * 2.0f + SwatchSize;
        FSlateDrawElement::MakeText(OutDrawElements, InLayerId + 1,
            InAllottedGeometry.ToPaintGeometry(FVector2D(FMath::Max(Width - TextLeft, 0.0f), mRowHeight), FSlateLayoutTransform(FVector2D(TextLeft, RowTop + 3.0f))),
            Guide->Name, Font, ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, Guide->bVisible ? 0.9f : 0.4f));
    }

    return InLayerId + 2;
}
