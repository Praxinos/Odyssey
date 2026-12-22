// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorEllipseGuideVisualizer.h"

#include "OdysseyHUDEllipse.h"
#include "Shapes/OdysseyPainterEditorEllipseGuide.h"

TSharedRef<FOdysseyHUDElement> FOdysseyPainterEditorEllipseGuideVisualizer::CreateShape() const
{
    return MakeShared<FOdysseyHUDEllipse>(FVector2D::ZeroVector, FVector2D::ZeroVector);
}

void FOdysseyPainterEditorEllipseGuideVisualizer::UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const
{
    const FOdysseyPainterEditorEllipseGuideState State = CastChecked<UOdysseyPainterEditorEllipseGuide>(&InGuide)->Evaluate(InFrame);
    FOdysseyHUDEllipse& Ellipse = static_cast<FOdysseyHUDEllipse&>(InOutShape);
    Ellipse.SetCenter(State.Center);
    Ellipse.SetRadius(State.Radius);
    Ellipse.SetRotation(State.Angle);
    Ellipse.SetColor(InGuide.Color);
    Ellipse.SetOpacity(InGuide.Opacity);
    Ellipse.SetThickness(InGuide.Thickness);
}

void FOdysseyPainterEditorEllipseGuideVisualizer::GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const
{
    const FOdysseyPainterEditorEllipseGuideState State = CastChecked<UOdysseyPainterEditorEllipseGuide>(&InGuide)->Evaluate(InFrame);
    FVector2D AxisX;
    FVector2D AxisY;
    State.GetAxes(AxisX, AxisY);

    const FVector2D& Center = State.Center;
    OutPositions.Add(Center);
    OutPositions.Add(Center + AxisX * State.Radius.X);
    OutPositions.Add(Center + AxisY * State.Radius.Y);
}

void FOdysseyPainterEditorEllipseGuideVisualizer::SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const
{
    FOdysseyPainterEditorEllipseGuideState& State = CastChecked<UOdysseyPainterEditorEllipseGuide>(&InOutGuide)->FindOrAddStateAt(InFrame);
    if (InHandleIndex == 0)
    {
        State.Center = InPosition;
        return;
    }

    // Each radius handle only changes its own radius, measured along its rotated axis.
    FVector2D AxisX;
    FVector2D AxisY;
    State.GetAxes(AxisX, AxisY);
    const FVector2D Delta = InPosition - State.Center;
    if (InHandleIndex == 1)
        State.Radius.X = FMath::Abs(FVector2D::DotProduct(Delta, AxisX));
    else
        State.Radius.Y = FMath::Abs(FVector2D::DotProduct(Delta, AxisY));
}

void FOdysseyPainterEditorEllipseGuideVisualizer::GetEditOutline(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutOutline) const
{
    const TStaticArray<FVector2D, 4> Corners = CastChecked<UOdysseyPainterEditorEllipseGuide>(&InGuide)->GetBoxCorners(InFrame);
    OutOutline.Append(Corners.GetData(), Corners.Num());
}

void FOdysseyPainterEditorEllipseGuideVisualizer::Translate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InDelta, const FVector2D& InTextureSize) const
{
    CastChecked<UOdysseyPainterEditorEllipseGuide>(&InOutGuide)->FindOrAddStateAt(InFrame).Center += InDelta;
}

void FOdysseyPainterEditorEllipseGuideVisualizer::Rotate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InFrom, const FVector2D& InTo, const FVector2D& InTextureSize) const
{
    FOdysseyPainterEditorEllipseGuideState& State = CastChecked<UOdysseyPainterEditorEllipseGuide>(&InOutGuide)->FindOrAddStateAt(InFrame);
    State.Angle += UOdysseyPainterEditorGuide::ComputeTurnDegrees(State.Center, InFrom, InTo);
}
