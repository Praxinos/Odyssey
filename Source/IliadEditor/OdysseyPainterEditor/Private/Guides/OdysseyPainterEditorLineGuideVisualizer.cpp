// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorLineGuideVisualizer.h"

#include "OdysseyPainterEditorLineGuideShape.h"
#include "Shapes/OdysseyPainterEditorLineGuide.h"

TSharedRef<FOdysseyHUDElement> FOdysseyPainterEditorLineGuideVisualizer::CreateShape() const
{
    return MakeShared<FOdysseyPainterEditorLineGuideShape>();
}

void FOdysseyPainterEditorLineGuideVisualizer::UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize) const
{
    const UOdysseyPainterEditorLineGuide* LineGuide = CastChecked<UOdysseyPainterEditorLineGuide>(&InGuide);
    const FOdysseyPainterEditorLineGuideState State = LineGuide->Evaluate(InFrame);
    FOdysseyPainterEditorLineGuideShape& Line = static_cast<FOdysseyPainterEditorLineGuideShape&>(InOutShape);
    Line.SetGuidePoints(State.Start * InTextureSize, State.End * InTextureSize);
    Line.SetDisplayMode(LineGuide->DisplayMode);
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
    const FVector2D ClampedPosition = Position.ClampAxes(0.0, 1.0);
    if (InHandleIndex == 0)
        State.Start = ClampedPosition;
    else
        State.End = ClampedPosition;
}
