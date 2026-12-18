// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorViewportOverlay.h"

#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Engine.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

#include "OdysseyHUDLineSet.h"
#include "OdysseyPainterEditorSettings.h"
#include "OdysseyPainterEditorViewportOverlayGeometry.h"

FOdysseyPainterEditorViewportOverlay::FOdysseyPainterEditorViewportOverlay()
    : Lines(MakeShared<FOdysseyHUDLineSet>())
{
    AddElement(Lines);
}

void FOdysseyPainterEditorViewportOverlay::DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& Params)
{
    FOdysseyHUDElement::DrawHUD(Params);

    const UOdysseyPainterEditorSettings* Settings = GetDefault<UOdysseyPainterEditorSettings>();
    const FVector2D TextureSize(Params.mTextureWidth, Params.mTextureHeight);
    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    switch (Settings->ViewportOverlay)
    {
    case EOdysseyPainterEditorViewportOverlay::FieldChart:
        FOdysseyPainterEditorViewportOverlayGeometry::GetFieldChartSegments(TextureSize, Segments);
        break;
    case EOdysseyPainterEditorViewportOverlay::SafeArea:
        FOdysseyPainterEditorViewportOverlayGeometry::GetSafeAreaSegments(TextureSize, Segments);
        break;
    case EOdysseyPainterEditorViewportOverlay::AnimatorField:
        FOdysseyPainterEditorViewportOverlayGeometry::GetAnimatorFieldSegments(TextureSize, Segments);
        break;
    default:
        break;
    }

    TArray<FOdysseyHUDLineSet::FLine> OverlayLines;
    OverlayLines.Reserve(Segments.Num());
    for (const FOdysseyPainterEditorGuideSegment& Segment : Segments)
        OverlayLines.Add({ Segment.Start, Segment.End });
    Lines->SetLines(MoveTemp(OverlayLines));
    Lines->SetColor(Settings->ViewportOverlayColor);
    Lines->SetOpacity(Settings->ViewportOverlayOpacity);
    Lines->SetThickness(1.f);

    // Text has no hit proxy to draw.
    if (Settings->ViewportOverlay == EOdysseyPainterEditorViewportOverlay::AnimatorField && Params.mCanvas && !Params.mCanvas->IsHitTesting())
    {
        FLinearColor LabelColor = Settings->ViewportOverlayColor;
        LabelColor.A *= FMath::Clamp(Settings->ViewportOverlayOpacity, 0.f, 1.f);
        DrawAnimatorFieldLabels(Params, TextureSize, LabelColor);
    }
}

void FOdysseyPainterEditorViewportOverlay::DrawAnimatorFieldLabels(const FOdysseyHUDElement::FDrawHUDParams& Params, const FVector2D& TextureSize, const FLinearColor& Color)
{
    if (!GEngine || !Params.mTextureToHUD.IsBound() || !FSlateApplication::IsInitialized())
        return;

    TArray<FOdysseyPainterEditorViewportOverlayGeometry::FLabel> Labels;
    FOdysseyPainterEditorViewportOverlayGeometry::GetAnimatorFieldLabels(TextureSize, Labels);
    const FSlateFontInfo Font(GEngine->GetSmallFont(), LabelFontSize);
    const TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    for (const FOdysseyPainterEditorViewportOverlayGeometry::FLabel& Label : Labels)
    {
        // The text goes into the grid cell's corner, clear of both lines, wherever the canvas is turned.
        const FText Text = FText::AsNumber(Label.Number);
        const FVector2D HUDCorner = Params.mTextureToHUD.Execute(Label.Corner);
        const FVector2D HUDInward = Params.mTextureToHUD.Execute(Label.Corner + Label.Inward) - HUDCorner;
        const FVector2D HalfTextSize = FVector2D(FontMeasure->Measure(Text, Font)) * 0.5;
        const FVector2D Offset(FMath::Sign(HUDInward.X) * (HalfTextSize.X + LabelMargin), FMath::Sign(HUDInward.Y) * (HalfTextSize.Y + LabelMargin));
        FCanvasTextItem TextItem(HUDCorner + Offset, Text, Font, Color);
        TextItem.bCentreX = true;
        TextItem.bCentreY = true;
        Params.mCanvas->DrawItem(TextItem);
    }
}
