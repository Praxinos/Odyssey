// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorImageGuideVisualizer.h"

#include "Engine/Texture2D.h"
#include "OdysseyHUDImage.h"
#include "Shapes/OdysseyPainterEditorImageGuide.h"

TSharedRef<FOdysseyHUDElement> FOdysseyPainterEditorImageGuideVisualizer::CreateShape() const
{
    return MakeShared<FOdysseyHUDImage>();
}

void FOdysseyPainterEditorImageGuideVisualizer::UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const
{
    const UOdysseyPainterEditorImageGuide* ImageGuide = CastChecked<UOdysseyPainterEditorImageGuide>(&InGuide);
    FOdysseyHUDImage& Image = static_cast<FOdysseyHUDImage&>(InOutShape);
    Image.SetTexture(ImageGuide->GetImage());
    Image.SetCorners(ImageGuide->GetCorners(InFrame, InTextureSize));
    Image.SetOpacity(InGuide.Opacity);
}

void FOdysseyPainterEditorImageGuideVisualizer::GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const
{
    GetEditOutline(InGuide, InFrame, InTextureSize, OutPositions);
}

void FOdysseyPainterEditorImageGuideVisualizer::SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const
{
    // Every corner scales the image uniformly around its center, to the scale that puts the corner under InPosition.
    UOdysseyPainterEditorImageGuide* ImageGuide = CastChecked<UOdysseyPainterEditorImageGuide>(&InOutGuide);
    const double HalfDiagonal = ImageGuide->GetImageSize().Size() * 0.5;
    FOdysseyPainterEditorImageGuideState& State = ImageGuide->FindOrAddStateAt(InFrame);
    const double Distance = FVector2D::Distance(InPosition, State.Center * InTextureSize);
    State.Scale = static_cast<float>(FMath::Max(0.01, Distance / HalfDiagonal));
}

void FOdysseyPainterEditorImageGuideVisualizer::GetEditOutline(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutOutline) const
{
    const TStaticArray<FVector2D, 4> Corners = CastChecked<UOdysseyPainterEditorImageGuide>(&InGuide)->GetCorners(InFrame, InTextureSize);
    OutOutline.Append(Corners.GetData(), Corners.Num());
}

void FOdysseyPainterEditorImageGuideVisualizer::Translate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InDelta, const FVector2D& InTextureSize) const
{
    // Not clamped to the texture, so that a reference image can lie partly outside it.
    FOdysseyPainterEditorImageGuideState& State = CastChecked<UOdysseyPainterEditorImageGuide>(&InOutGuide)->FindOrAddStateAt(InFrame);
    State.Center += InDelta / InTextureSize;
}

void FOdysseyPainterEditorImageGuideVisualizer::Rotate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InFrom, const FVector2D& InTo, const FVector2D& InTextureSize) const
{
    FOdysseyPainterEditorImageGuideState& State = CastChecked<UOdysseyPainterEditorImageGuide>(&InOutGuide)->FindOrAddStateAt(InFrame);
    const FVector2D Center = State.Center * InTextureSize;
    const FVector2D From = InFrom - Center;
    const FVector2D To = InTo - Center;
    if (From.IsNearlyZero() || To.IsNearlyZero())
        return;

    const double DeltaRadians = FMath::Atan2(To.Y, To.X) - FMath::Atan2(From.Y, From.X);
    // Unwrap the step to the shortest turn, and keep the angle continuous so that keys interpolate the way the user turned.
    const double DeltaDegrees = FRotator::NormalizeAxis(FMath::RadiansToDegrees(DeltaRadians));
    State.Angle += static_cast<float>(DeltaDegrees);
}
