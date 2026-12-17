// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorLineGuideShape.h"

#include "CanvasTypes.h"
#include "UnrealClient.h"

#include "OdysseyPainterEditorGuideSegment.h"

FOdysseyPainterEditorLineGuideShape::FOdysseyPainterEditorLineGuideShape()
    : FOdysseyHUDLine(FVector2D::ZeroVector, FVector2D::ZeroVector)
{
}

void FOdysseyPainterEditorLineGuideShape::SetGuidePoints(const FVector2D& InStart, const FVector2D& InEnd)
{
    GuideStart = InStart;
    GuideEnd = InEnd;
}

void FOdysseyPainterEditorLineGuideShape::SetDisplayMode(EOdysseyPainterEditorLineGuideDisplayMode InDisplayMode)
{
    DisplayMode = InDisplayMode;
}

void FOdysseyPainterEditorLineGuideShape::DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& InParams)
{
    SetStartPoint(GuideStart);
    SetEndPoint(GuideEnd);

    // Coincident points give no line: the segment, a single point, is drawn instead.
    const FVector2D Direction = GuideEnd - GuideStart;
    FVector2D VisibleMin;
    FVector2D VisibleMax;
    if (DisplayMode == EOdysseyPainterEditorLineGuideDisplayMode::InfiniteLine && !Direction.IsNearlyZero() && GetVisibleTextureBounds(InParams, VisibleMin, VisibleMax))
    {
        // Drawing a very long line instead would cost one dash per pattern length along it.
        FOdysseyPainterEditorGuideSegment Segment;
        if (!FOdysseyPainterEditorGuideSegment::ClipToRect(GuideStart, Direction, -UE_DOUBLE_BIG_NUMBER, VisibleMin, VisibleMax, Segment))
            return;

        SetStartPoint(Segment.Start);
        SetEndPoint(Segment.End);
    }

    FOdysseyHUDLine::DrawHUD(InParams);
}

bool FOdysseyPainterEditorLineGuideShape::GetVisibleTextureBounds(const FOdysseyHUDElement::FDrawHUDParams& InParams, FVector2D& OutMin, FVector2D& OutMax)
{
    if (!InParams.mCanvas || !InParams.mHUDToTexture.IsBound())
        return false;

    // While hit testing, the canvas view rect is empty: the render target gives the viewport size in both cases.
    const FRenderTarget* RenderTarget = InParams.mCanvas->GetRenderTarget();
    if (!RenderTarget)
        return false;

    // The viewport can be rotated relative to the texture: its bounds enclose all four mapped corners.
    const FIntPoint ViewportSize = RenderTarget->GetSizeXY();
    const FVector2D Corners[] = {
        FVector2D(0.0, 0.0),
        FVector2D(ViewportSize.X, 0.0),
        FVector2D(0.0, ViewportSize.Y),
        FVector2D(ViewportSize.X, ViewportSize.Y)
    };
    OutMin = FVector2D(UE_DOUBLE_BIG_NUMBER);
    OutMax = FVector2D(-UE_DOUBLE_BIG_NUMBER);
    for (const FVector2D& Corner : Corners)
    {
        const FVector2D TextureCorner = InParams.mHUDToTexture.Execute(Corner);
        OutMin = FVector2D::Min(OutMin, TextureCorner);
        OutMax = FVector2D::Max(OutMax, TextureCorner);
    }
    return true;
}
