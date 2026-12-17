// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorLineGuideVisualizer.h"

#include "OdysseyHUDLine.h"
#include "OdysseyPainterEditorGuideSegment.h"
#include "Shapes/OdysseyPainterEditorLineGuide.h"

TSharedRef<FOdysseyHUDElement> FOdysseyPainterEditorLineGuideVisualizer::CreateShape() const
{
    return MakeShared<FOdysseyHUDLine>(FVector2D::ZeroVector, FVector2D::ZeroVector);
}

void FOdysseyPainterEditorLineGuideVisualizer::UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const
{
    const UOdysseyPainterEditorLineGuide* LineGuide = CastChecked<UOdysseyPainterEditorLineGuide>(&InGuide);
    const FOdysseyPainterEditorLineGuideState State = LineGuide->Evaluate(InFrame);
    FVector2D Start = State.Start * InTextureSize;
    FVector2D End = State.End * InTextureSize;
    // The infinite line is cut at the edges of the visible area: drawing a very long line instead would cost one dash per
    // pattern length along it. Coincident points give no line, so they keep the segment.
    const FVector2D Direction = End - Start;
    if (LineGuide->DisplayMode == EOdysseyPainterEditorLineGuideDisplayMode::InfiniteLine && !Direction.IsNearlyZero())
    {
        FOdysseyPainterEditorGuideSegment Segment;
        if (FOdysseyPainterEditorGuideSegment::ClipToRect(Start, Direction, -UE_DOUBLE_BIG_NUMBER, InVisibleBounds.Min, InVisibleBounds.Max, Segment))
        {
            Start = Segment.Start;
            End = Segment.End;
        }
        else
        {
            // The line misses the visible area: coincident points draw nothing.
            End = Start;
        }
    }

    FOdysseyHUDLine& Line = static_cast<FOdysseyHUDLine&>(InOutShape);
    Line.SetStartPoint(Start);
    Line.SetEndPoint(End);
    Line.SetColor(InGuide.Color);
    Line.SetOpacity(InGuide.Opacity);
    Line.SetThickness(InGuide.Thickness);
}

void FOdysseyPainterEditorLineGuideVisualizer::GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const
{
    const FOdysseyPainterEditorLineGuideState State = CastChecked<UOdysseyPainterEditorLineGuide>(&InGuide)->Evaluate(InFrame);
    OutPositions.Add(State.Start * InTextureSize);
    OutPositions.Add(State.End * InTextureSize);
    OutPositions.Add((State.Start + State.End) * 0.5 * InTextureSize);
}

void FOdysseyPainterEditorLineGuideVisualizer::SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const
{
    UOdysseyPainterEditorLineGuide* LineGuide = CastChecked<UOdysseyPainterEditorLineGuide>(&InOutGuide);
    const FVector2D Position = InPosition / InTextureSize;
    if (InHandleIndex == CenterHandleIndex)
    {
        LineGuide->MoveCenterTo(InFrame, Position);
        return;
    }

    FOdysseyPainterEditorLineGuideState& State = LineGuide->FindOrAddStateAt(InFrame);
    if (InHandleIndex == 0)
        State.Start = Position;
    else
        State.End = Position;
}
