// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Shapes/OdysseyPainterEditorGridGuide.h"

#define LOCTEXT_NAMESPACE "OdysseyGuides"

FOdysseyPainterEditorGridGuideState FOdysseyPainterEditorGridGuideState::Interpolate(const FOdysseyPainterEditorGridGuideState& InA, const FOdysseyPainterEditorGridGuideState& InB, double InAlpha)
{
    const float Alpha = static_cast<float>(InAlpha);
    FOdysseyPainterEditorGridGuideState Result;
    Result.Origin = FMath::Lerp(InA.Origin, InB.Origin, InAlpha);
    Result.Width = FMath::Lerp(InA.Width, InB.Width, Alpha);
    Result.Height = FMath::Lerp(InA.Height, InB.Height, Alpha);
    Result.Angle = FMath::Lerp(InA.Angle, InB.Angle, Alpha);
    return Result;
}

void FOdysseyPainterEditorGridGuideState::GetAxes(FVector2D& OutAxisX, FVector2D& OutAxisY) const
{
    const double AngleRadians = FMath::DegreesToRadians(Angle);
    OutAxisX = FVector2D(FMath::Cos(AngleRadians), FMath::Sin(AngleRadians));
    OutAxisY = FVector2D(-OutAxisX.Y, OutAxisX.X);
}

UOdysseyPainterEditorGridGuide::UOdysseyPainterEditorGridGuide()
{
    Name = LOCTEXT("grid-guide-name", "Grid");
}

EOdysseyPainterEditorGuideType UOdysseyPainterEditorGridGuide::GetGuideType() const
{
    return EOdysseyPainterEditorGuideType::Grid;
}

FOdysseyPainterEditorGridGuideState UOdysseyPainterEditorGridGuide::Evaluate(int32 InFrame) const
{
    return EvaluateKeys(Keys, State, InFrame);
}

FOdysseyPainterEditorGridGuideState& UOdysseyPainterEditorGridGuide::FindOrAddStateAt(int32 InFrame)
{
    return FindOrAddKeyState(Keys, State, InFrame);
}

void UOdysseyPainterEditorGridGuide::GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const
{
    CollectKeyTimes(Keys, OutKeyTimes);
}

void UOdysseyPainterEditorGridGuide::AddKey(int32 InFrame)
{
    InsertKey(Keys, State, InFrame);
}

void UOdysseyPainterEditorGridGuide::RemoveKey(int32 InFrame)
{
    EraseKey(Keys, State, InFrame);
}

bool UOdysseyPainterEditorGridGuide::MoveKey(int32 InFromFrame, int32 InToFrame)
{
    return MoveKeyFrame(Keys, InFromFrame, InToFrame);
}

void UOdysseyPainterEditorGridGuide::SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
{
    SetKeyInterpolationAt(Keys, InFrame, InInterpolation);
}

const UScriptStruct* UOdysseyPainterEditorGridGuide::GetStateStruct() const
{
    return FOdysseyPainterEditorGridGuideState::StaticStruct();
}

void UOdysseyPainterEditorGridGuide::CopyStateAt(int32 InFrame, FStructOnScope& OutState) const
{
    WriteState(Evaluate(InFrame), OutState);
}

void UOdysseyPainterEditorGridGuide::SetStateAt(int32 InFrame, const FStructOnScope& InState)
{
    FindOrAddStateAt(InFrame) = ReadState<FOdysseyPainterEditorGridGuideState>(InState);
}

void UOdysseyPainterEditorGridGuide::GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    TArray<FOdysseyPainterEditorGridGuideSegment> Segments;
    GetSegments(InFrame, InTextureSize, Segments);
    OutPaths.Reserve(OutPaths.Num() + Segments.Num());
    for (const FOdysseyPainterEditorGridGuideSegment& Segment : Segments)
    {
        const FVector2D Points[] = { Segment.Start, Segment.End };
        OutPaths.Emplace(Points, EOdysseyPainterEditorGuidePathClosure::Open);
    }
}

void UOdysseyPainterEditorGridGuide::GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    FVector2D AxisX;
    FVector2D AxisY;
    Evaluate(InFrame).GetAxes(AxisX, AxisY);

    // Long enough on both sides to cross the whole texture from any start point on it.
    const double HalfLength = InTextureSize.Size();
    const FVector2D PointsAlongX[] = { InStart - AxisX * HalfLength, InStart + AxisX * HalfLength };
    const FVector2D PointsAlongY[] = { InStart - AxisY * HalfLength, InStart + AxisY * HalfLength };
    OutPaths.Emplace(PointsAlongX, EOdysseyPainterEditorGuidePathClosure::Open);
    OutPaths.Emplace(PointsAlongY, EOdysseyPainterEditorGuidePathClosure::Open);
}

bool UOdysseyPainterEditorGridGuide::SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const
{
    return true;
}

void UOdysseyPainterEditorGridGuide::GetSegments(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGridGuideSegment>& OutSegments) const
{
    const FOdysseyPainterEditorGridGuideState GridState = Evaluate(InFrame);
    FVector2D AxisX;
    FVector2D AxisY;
    GridState.GetAxes(AxisX, AxisY);
    const FVector2D Origin = GridState.Origin * InTextureSize;

    // Lines spaced by Width along the X axis run along the Y axis, and the other way around.
    int32 First = 0;
    int32 Last = 0;
    if (FindLineIndexRange(Origin, AxisX, GridState.Width, InTextureSize, First, Last))
    {
        for (int32 Index = First; Index <= Last; ++Index)
            AddClippedSegment(Origin + AxisX * (Index * GridState.Width), AxisY, InTextureSize, OutSegments);
    }

    if (FindLineIndexRange(Origin, AxisY, GridState.Height, InTextureSize, First, Last))
    {
        for (int32 Index = First; Index <= Last; ++Index)
            AddClippedSegment(Origin + AxisY * (Index * GridState.Height), AxisX, InTextureSize, OutSegments);
    }
}

void UOdysseyPainterEditorGridGuide::GetIntersections(int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutIntersections) const
{
    const FOdysseyPainterEditorGridGuideState GridState = Evaluate(InFrame);
    FVector2D AxisX;
    FVector2D AxisY;
    GridState.GetAxes(AxisX, AxisY);
    const FVector2D Origin = GridState.Origin * InTextureSize;

    int32 FirstX = 0;
    int32 LastX = 0;
    int32 FirstY = 0;
    int32 LastY = 0;
    if (!FindLineIndexRange(Origin, AxisX, GridState.Width, InTextureSize, FirstX, LastX) || !FindLineIndexRange(Origin, AxisY, GridState.Height, InTextureSize, FirstY, LastY))
        return;

    const int64 Count = static_cast<int64>(LastX - FirstX + 1) * static_cast<int64>(LastY - FirstY + 1);
    if (Count > MaxIntersectionCount)
        return;

    const FBox2D TextureBounds(FVector2D::ZeroVector, InTextureSize);
    for (int32 IndexX = FirstX; IndexX <= LastX; ++IndexX)
    {
        for (int32 IndexY = FirstY; IndexY <= LastY; ++IndexY)
        {
            const FVector2D Intersection = Origin + AxisX * (IndexX * GridState.Width) + AxisY * (IndexY * GridState.Height);
            if (TextureBounds.IsInsideOrOn(Intersection))
                OutIntersections.Add(Intersection);
        }
    }
}

bool UOdysseyPainterEditorGridGuide::FindLineIndexRange(const FVector2D& InOrigin, const FVector2D& InAxis, double InSpacing, const FVector2D& InTextureSize, int32& OutFirst, int32& OutLast)
{
    if (InSpacing <= UE_DOUBLE_KINDA_SMALL_NUMBER)
        return false;

    // Offsets of the texture corners along InAxis bound the offsets of the lines crossing the texture.
    const FVector2D Corners[] = { FVector2D::ZeroVector, FVector2D(InTextureSize.X, 0.0), FVector2D(0.0, InTextureSize.Y), InTextureSize };
    double MinOffset = UE_DOUBLE_BIG_NUMBER;
    double MaxOffset = -UE_DOUBLE_BIG_NUMBER;
    for (const FVector2D& Corner : Corners)
    {
        const double Offset = (Corner - InOrigin).Dot(InAxis);
        MinOffset = FMath::Min(MinOffset, Offset);
        MaxOffset = FMath::Max(MaxOffset, Offset);
    }

    const double First = FMath::CeilToDouble(MinOffset / InSpacing);
    const double Last = FMath::FloorToDouble(MaxOffset / InSpacing);
    if (Last < First || Last - First + 1.0 > MaxLineCountPerAxis)
        return false;

    OutFirst = static_cast<int32>(First);
    OutLast = static_cast<int32>(Last);
    return true;
}

void UOdysseyPainterEditorGridGuide::AddClippedSegment(const FVector2D& InPoint, const FVector2D& InDirection, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGridGuideSegment>& OutSegments)
{
    // Clips InPoint + InDirection * T against each pair of texture edges in turn.
    double MinT = -UE_DOUBLE_BIG_NUMBER;
    double MaxT = UE_DOUBLE_BIG_NUMBER;
    for (int32 Axis = 0; Axis < 2; ++Axis)
    {
        const double Point = InPoint[Axis];
        const double Direction = InDirection[Axis];
        if (FMath::IsNearlyZero(Direction))
        {
            if (Point < 0.0 || Point > InTextureSize[Axis])
                return;
            continue;
        }

        const double T0 = -Point / Direction;
        const double T1 = (InTextureSize[Axis] - Point) / Direction;
        MinT = FMath::Max(MinT, FMath::Min(T0, T1));
        MaxT = FMath::Min(MaxT, FMath::Max(T0, T1));
    }

    if (MaxT <= MinT)
        return;

    FOdysseyPainterEditorGridGuideSegment Segment;
    Segment.Start = InPoint + InDirection * MinT;
    Segment.End = InPoint + InDirection * MaxT;
    OutSegments.Add(Segment);
}

#undef LOCTEXT_NAMESPACE
