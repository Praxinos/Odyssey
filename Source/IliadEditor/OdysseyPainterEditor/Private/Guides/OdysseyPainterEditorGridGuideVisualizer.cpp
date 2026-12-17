// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGridGuideVisualizer.h"

#include "OdysseyHUDLineSet.h"
#include "Shapes/OdysseyPainterEditorGridGuide.h"

TSharedRef<FOdysseyHUDElement> FOdysseyPainterEditorGridGuideVisualizer::CreateShape() const
{
    return MakeShared<FOdysseyHUDLineSet>();
}

void FOdysseyPainterEditorGridGuideVisualizer::UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const
{
    const UOdysseyPainterEditorGridGuide* GridGuide = CastChecked<UOdysseyPainterEditorGridGuide>(&InGuide);
    FOdysseyHUDLineSet& LineSet = static_cast<FOdysseyHUDLineSet&>(InOutShape);
    if (GridGuide->Display == EOdysseyPainterEditorGridGuideDisplay::Marks)
    {
        FVector2D AxisX;
        FVector2D AxisY;
        GridGuide->Evaluate(InFrame).GetAxes(AxisX, AxisY);
        TArray<FVector2D> Intersections;
        GridGuide->GetIntersections(InFrame, InTextureSize, InVisibleBounds, Intersections);
        LineSet.SetMarks(MoveTemp(Intersections), AxisX, AxisY);
    }
    else
    {
        TArray<FOdysseyPainterEditorGuideSegment> Segments;
        GridGuide->GetSegments(InFrame, InTextureSize, InVisibleBounds, Segments);
        TArray<FOdysseyHUDLineSet::FLine> Lines;
        Lines.Reserve(Segments.Num());
        for (const FOdysseyPainterEditorGuideSegment& Segment : Segments)
            Lines.Add({ Segment.Start, Segment.End });
        LineSet.SetLines(MoveTemp(Lines));
    }

    LineSet.SetColor(InGuide.Color);
    LineSet.SetOpacity(InGuide.Opacity);
    LineSet.SetThickness(InGuide.Thickness);
}

void FOdysseyPainterEditorGridGuideVisualizer::GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const
{
    const FOdysseyPainterEditorGridGuideState State = CastChecked<UOdysseyPainterEditorGridGuide>(&InGuide)->Evaluate(InFrame);
    FVector2D AxisX;
    FVector2D AxisY;
    State.GetAxes(AxisX, AxisY);

    const FVector2D Origin = State.Origin * InTextureSize;
    OutPositions.Add(Origin);
    OutPositions.Add(Origin + AxisX * State.Width + AxisY * State.Height);
}

void FOdysseyPainterEditorGridGuideVisualizer::SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const
{
    FOdysseyPainterEditorGridGuideState& State = CastChecked<UOdysseyPainterEditorGridGuide>(&InOutGuide)->FindOrAddStateAt(InFrame);
    if (InHandleIndex == 0)
    {
        State.Origin = InPosition / InTextureSize;
        return;
    }

    // The cell handle sets the spacing measured along each rotated axis, at least one pixel like the Details clamp.
    FVector2D AxisX;
    FVector2D AxisY;
    State.GetAxes(AxisX, AxisY);
    const FVector2D Delta = InPosition - State.Origin * InTextureSize;
    State.Width = static_cast<float>(FMath::Max(1.0, FMath::Abs(Delta.Dot(AxisX))));
    State.Height = static_cast<float>(FMath::Max(1.0, FMath::Abs(Delta.Dot(AxisY))));
}
