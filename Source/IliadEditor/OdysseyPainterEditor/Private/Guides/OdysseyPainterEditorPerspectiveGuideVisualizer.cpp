// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorPerspectiveGuideVisualizer.h"

#include "OdysseyHUDLineSet.h"
#include "Shapes/OdysseyPainterEditorPerspectiveGuide.h"

TSharedRef<FOdysseyHUDElement> FOdysseyPainterEditorPerspectiveGuideVisualizer::CreateShape() const
{
    return MakeShared<FOdysseyHUDLineSet>();
}

void FOdysseyPainterEditorPerspectiveGuideVisualizer::UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const
{
    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    CastChecked<UOdysseyPainterEditorPerspectiveGuide>(&InGuide)->GetSegments(InFrame, InTextureSize, InVisibleBounds, Segments);
    TArray<FOdysseyHUDLineSet::FLine> Lines;
    Lines.Reserve(Segments.Num());
    for (const FOdysseyPainterEditorGuideSegment& Segment : Segments)
        Lines.Add({ Segment.Start, Segment.End });

    FOdysseyHUDLineSet& LineSet = static_cast<FOdysseyHUDLineSet&>(InOutShape);
    LineSet.SetLines(MoveTemp(Lines));
    LineSet.SetColor(InGuide.Color);
    LineSet.SetOpacity(InGuide.Opacity);
    LineSet.SetThickness(InGuide.Thickness);
}

void FOdysseyPainterEditorPerspectiveGuideVisualizer::GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const
{
    const FOdysseyPainterEditorPerspectiveGuideState State = CastChecked<UOdysseyPainterEditorPerspectiveGuide>(&InGuide)->Evaluate(InFrame);
    const int32 VanishingPointCount = State.GetVanishingPointCount();
    for (int32 Index = 0; Index < VanishingPointCount; ++Index)
        OutPositions.Add(State.GetVanishingPoint(Index) * InTextureSize);
}

void FOdysseyPainterEditorPerspectiveGuideVisualizer::SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const
{
    FOdysseyPainterEditorPerspectiveGuideState& State = CastChecked<UOdysseyPainterEditorPerspectiveGuide>(&InOutGuide)->FindOrAddStateAt(InFrame);
    if (InHandleIndex < 0 || InHandleIndex >= FOdysseyPainterEditorPerspectiveGuideState::MaxVanishingPointCount)
        return;

    // Not clamped to the texture: vanishing points often lie outside the frame.
    State.GetVanishingPoint(InHandleIndex) = InPosition / InTextureSize;
}
