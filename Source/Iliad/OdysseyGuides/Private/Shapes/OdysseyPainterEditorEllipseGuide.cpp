// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Shapes/OdysseyPainterEditorEllipseGuide.h"

#define LOCTEXT_NAMESPACE "OdysseyGuides"

FOdysseyPainterEditorEllipseGuideState FOdysseyPainterEditorEllipseGuideState::Interpolate(const FOdysseyPainterEditorEllipseGuideState& InA, const FOdysseyPainterEditorEllipseGuideState& InB, double InAlpha)
{
    FOdysseyPainterEditorEllipseGuideState Result;
    Result.Center = FMath::Lerp(InA.Center, InB.Center, InAlpha);
    Result.Radius = FMath::Lerp(InA.Radius, InB.Radius, InAlpha);
    Result.Angle = FMath::Lerp(InA.Angle, InB.Angle, static_cast<float>(InAlpha));
    return Result;
}

void FOdysseyPainterEditorEllipseGuideState::GetAxes(FVector2D& OutAxisX, FVector2D& OutAxisY) const
{
    const double AngleRadians = FMath::DegreesToRadians(Angle);
    OutAxisX = FVector2D(FMath::Cos(AngleRadians), FMath::Sin(AngleRadians));
    OutAxisY = FVector2D(-OutAxisX.Y, OutAxisX.X);
}

UOdysseyPainterEditorEllipseGuide::UOdysseyPainterEditorEllipseGuide()
{
    Name = LOCTEXT("ellipse-guide-name", "Ellipse");
}

EOdysseyPainterEditorGuideType UOdysseyPainterEditorEllipseGuide::GetGuideType() const
{
    return EOdysseyPainterEditorGuideType::Ellipse;
}

FOdysseyPainterEditorEllipseGuideState UOdysseyPainterEditorEllipseGuide::Evaluate(int32 InFrame) const
{
    return EvaluateKeys(Keys, State, InFrame);
}

FOdysseyPainterEditorEllipseGuideState& UOdysseyPainterEditorEllipseGuide::FindOrAddStateAt(int32 InFrame)
{
    return FindOrAddKeyState(Keys, State, InFrame);
}

void UOdysseyPainterEditorEllipseGuide::GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const
{
    CollectKeyTimes(Keys, OutKeyTimes);
}

void UOdysseyPainterEditorEllipseGuide::AddKey(int32 InFrame)
{
    InsertKey(Keys, State, InFrame);
}

void UOdysseyPainterEditorEllipseGuide::RemoveKey(int32 InFrame)
{
    EraseKey(Keys, State, InFrame);
}

bool UOdysseyPainterEditorEllipseGuide::MoveKey(int32 InFromFrame, int32 InToFrame)
{
    return MoveKeyFrame(Keys, InFromFrame, InToFrame);
}

void UOdysseyPainterEditorEllipseGuide::SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
{
    SetKeyInterpolationAt(Keys, InFrame, InInterpolation);
}

const UScriptStruct* UOdysseyPainterEditorEllipseGuide::GetStateStruct() const
{
    return FOdysseyPainterEditorEllipseGuideState::StaticStruct();
}

void UOdysseyPainterEditorEllipseGuide::CopyStateAt(int32 InFrame, FStructOnScope& OutState) const
{
    WriteState(Evaluate(InFrame), OutState);
}

void UOdysseyPainterEditorEllipseGuide::SetStateAt(int32 InFrame, const FStructOnScope& InState)
{
    FindOrAddStateAt(InFrame) = ReadState<FOdysseyPainterEditorEllipseGuideState>(InState);
}

TStaticArray<FVector2D, 4> UOdysseyPainterEditorEllipseGuide::GetBoxCorners(int32 InFrame) const
{
    const FOdysseyPainterEditorEllipseGuideState EllipseState = Evaluate(InFrame);
    FVector2D AxisX;
    FVector2D AxisY;
    EllipseState.GetAxes(AxisX, AxisY);
    const FVector2D HalfX = AxisX * EllipseState.Radius.X;
    const FVector2D HalfY = AxisY * EllipseState.Radius.Y;
    TStaticArray<FVector2D, 4> Corners;
    Corners[0] = EllipseState.Center - HalfX - HalfY;
    Corners[1] = EllipseState.Center + HalfX - HalfY;
    Corners[2] = EllipseState.Center + HalfX + HalfY;
    Corners[3] = EllipseState.Center - HalfX + HalfY;
    return Corners;
}

void UOdysseyPainterEditorEllipseGuide::GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    const FOdysseyPainterEditorEllipseGuideState EllipseState = Evaluate(InFrame);
    FVector2D AxisX;
    FVector2D AxisY;
    EllipseState.GetAxes(AxisX, AxisY);
    AddEllipsePath(EllipseState.Center, AxisX, AxisY, EllipseState.Radius, OutPaths);
}

void UOdysseyPainterEditorEllipseGuide::GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    const FOdysseyPainterEditorEllipseGuideState EllipseState = Evaluate(InFrame);
    const FVector2D Radius = EllipseState.Radius;
    if (Radius.X <= UE_DOUBLE_KINDA_SMALL_NUMBER || Radius.Y <= UE_DOUBLE_KINDA_SMALL_NUMBER)
        return;

    FVector2D AxisX;
    FVector2D AxisY;
    EllipseState.GetAxes(AxisX, AxisY);
    const FVector2D Center = EllipseState.Center;

    // The concentric ellipse keeps the guide's center, rotation and aspect ratio, scaled so that it passes through InStart.
    const FVector2D Offset = InStart - Center;
    const double Scale = FVector2D(Offset.Dot(AxisX) / Radius.X, Offset.Dot(AxisY) / Radius.Y).Size();
    if (Scale <= UE_DOUBLE_KINDA_SMALL_NUMBER)
        return;

    AddEllipsePath(Center, AxisX, AxisY, Radius * Scale, OutPaths);
}

bool UOdysseyPainterEditorEllipseGuide::SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const
{
    return true;
}

void UOdysseyPainterEditorEllipseGuide::InitializeForTexture(const FVector2D& InTextureSize)
{
    State.Center = InTextureSize * 0.5;
    State.Radius = FVector2D(InTextureSize.GetMin() * 0.25);
}

void UOdysseyPainterEditorEllipseGuide::AddEllipsePath(const FVector2D& InCenter, const FVector2D& InAxisX, const FVector2D& InAxisY, const FVector2D& InRadius, TArray<FOdysseyPainterEditorGuidePath>& OutPaths)
{
    // Enough segments for the chords to stay within PathTolerance of the curve at its widest radius.
    const double MaxRadius = FMath::Max(InRadius.X, InRadius.Y);
    int32 SegmentCount = MinPathSegmentCount;
    if (MaxRadius > PathTolerance)
    {
        const double SegmentAngle = 2.0 * FMath::Acos(1.0 - PathTolerance / MaxRadius);
        SegmentCount = FMath::Clamp(FMath::CeilToInt32(UE_DOUBLE_TWO_PI / SegmentAngle), MinPathSegmentCount, MaxPathSegmentCount);
    }

    TArray<FVector2D> Points;
    Points.Reserve(SegmentCount);
    for (int32 Index = 0; Index < SegmentCount; ++Index)
    {
        const double Angle = UE_DOUBLE_TWO_PI * Index / SegmentCount;
        Points.Add(InCenter + InAxisX * (InRadius.X * FMath::Cos(Angle)) + InAxisY * (InRadius.Y * FMath::Sin(Angle)));
    }
    OutPaths.Emplace(Points, EOdysseyPainterEditorGuidePathClosure::Closed);
}

#undef LOCTEXT_NAMESPACE
