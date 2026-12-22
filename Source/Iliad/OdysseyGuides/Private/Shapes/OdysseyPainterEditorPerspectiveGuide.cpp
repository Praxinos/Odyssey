// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Shapes/OdysseyPainterEditorPerspectiveGuide.h"

#define LOCTEXT_NAMESPACE "OdysseyGuides"

FOdysseyPainterEditorPerspectiveGuideState FOdysseyPainterEditorPerspectiveGuideState::Interpolate(const FOdysseyPainterEditorPerspectiveGuideState& InA, const FOdysseyPainterEditorPerspectiveGuideState& InB, double InAlpha)
{
    FOdysseyPainterEditorPerspectiveGuideState Result;
    Result.NumVanishingPoints = InA.NumVanishingPoints;
    for (int32 Index = 0; Index < MaxVanishingPointCount; ++Index)
        Result.GetVanishingPoint(Index) = FMath::Lerp(InA.GetVanishingPoint(Index), InB.GetVanishingPoint(Index), InAlpha);
    return Result;
}

int32 FOdysseyPainterEditorPerspectiveGuideState::GetVanishingPointCount() const
{
    return FMath::Clamp(NumVanishingPoints, 1, MaxVanishingPointCount);
}

const FVector2D& FOdysseyPainterEditorPerspectiveGuideState::GetVanishingPoint(int32 InIndex) const
{
    check(InIndex >= 0 && InIndex < MaxVanishingPointCount);
    switch (InIndex)
    {
    case 0:
        return VanishingPoint1;
    case 1:
        return VanishingPoint2;
    default:
        return VanishingPoint3;
    }
}

FVector2D& FOdysseyPainterEditorPerspectiveGuideState::GetVanishingPoint(int32 InIndex)
{
    return const_cast<FVector2D&>(static_cast<const FOdysseyPainterEditorPerspectiveGuideState*>(this)->GetVanishingPoint(InIndex));
}

UOdysseyPainterEditorPerspectiveGuide::UOdysseyPainterEditorPerspectiveGuide()
{
    Name = LOCTEXT("perspective-guide-name", "Perspective");
}

EOdysseyPainterEditorGuideType UOdysseyPainterEditorPerspectiveGuide::GetGuideType() const
{
    return EOdysseyPainterEditorGuideType::Perspective;
}

FOdysseyPainterEditorPerspectiveGuideState UOdysseyPainterEditorPerspectiveGuide::Evaluate(int32 InFrame) const
{
    return EvaluateKeys(Keys, State, InFrame);
}

FOdysseyPainterEditorPerspectiveGuideState& UOdysseyPainterEditorPerspectiveGuide::FindOrAddStateAt(int32 InFrame)
{
    return FindOrAddKeyState(Keys, State, InFrame);
}

void UOdysseyPainterEditorPerspectiveGuide::GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const
{
    CollectKeyTimes(Keys, OutKeyTimes);
}

void UOdysseyPainterEditorPerspectiveGuide::AddKey(int32 InFrame)
{
    InsertKey(Keys, State, InFrame);
}

void UOdysseyPainterEditorPerspectiveGuide::RemoveKey(int32 InFrame)
{
    EraseKey(Keys, State, InFrame);
}

bool UOdysseyPainterEditorPerspectiveGuide::MoveKey(int32 InFromFrame, int32 InToFrame)
{
    return MoveKeyFrame(Keys, InFromFrame, InToFrame);
}

void UOdysseyPainterEditorPerspectiveGuide::SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
{
    SetKeyInterpolationAt(Keys, InFrame, InInterpolation);
}

const UScriptStruct* UOdysseyPainterEditorPerspectiveGuide::GetStateStruct() const
{
    return FOdysseyPainterEditorPerspectiveGuideState::StaticStruct();
}

void UOdysseyPainterEditorPerspectiveGuide::CopyStateAt(int32 InFrame, FStructOnScope& OutState) const
{
    WriteState(Evaluate(InFrame), OutState);
}

void UOdysseyPainterEditorPerspectiveGuide::SetStateAt(int32 InFrame, const FStructOnScope& InState)
{
    FindOrAddStateAt(InFrame) = ReadState<FOdysseyPainterEditorPerspectiveGuideState>(InState);
}

void UOdysseyPainterEditorPerspectiveGuide::GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    // Strokes follow what is drawn on the texture: the rays, and the horizon and parallel lines when they are displayed.
    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    GetSegments(InFrame, InTextureSize, FBox2D(FVector2D::ZeroVector, InTextureSize), Segments);
    OutPaths.Reserve(OutPaths.Num() + Segments.Num());
    for (const FOdysseyPainterEditorGuideSegment& Segment : Segments)
    {
        const FVector2D Points[] = { Segment.Start, Segment.End };
        OutPaths.Emplace(Points, EOdysseyPainterEditorGuidePathClosure::Open);
    }
}

void UOdysseyPainterEditorPerspectiveGuide::GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    const FOdysseyPainterEditorPerspectiveGuideState PerspectiveState = Evaluate(InFrame);
    const int32 VanishingPointCount = PerspectiveState.GetVanishingPointCount();
    for (int32 Index = 0; Index < VanishingPointCount; ++Index)
    {
        // A stroke starting on the vanishing point has no line towards it.
        const FVector2D Direction = (PerspectiveState.GetVanishingPoint(Index) - InStart).GetSafeNormal();
        if (!Direction.IsZero())
            AddLinePath(InStart, Direction, InTextureSize, OutPaths);
    }

    if (ShowsHorizontalLines(VanishingPointCount))
        AddLinePath(InStart, FVector2D(1.0, 0.0), InTextureSize, OutPaths);
    if (ShowsVerticalLines(VanishingPointCount))
        AddLinePath(InStart, FVector2D(0.0, 1.0), InTextureSize, OutPaths);
}

bool UOdysseyPainterEditorPerspectiveGuide::SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const
{
    return true;
}

void UOdysseyPainterEditorPerspectiveGuide::InitializeForTexture(const FVector2D& InTextureSize)
{
    State.VanishingPoint1 = InTextureSize * FVector2D(0.25, 0.5);
    State.VanishingPoint2 = InTextureSize * FVector2D(0.75, 0.5);
    State.VanishingPoint3 = InTextureSize * FVector2D(0.5, 0.25);
}

void UOdysseyPainterEditorPerspectiveGuide::GetSegments(int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InBounds, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments) const
{
    const FOdysseyPainterEditorPerspectiveGuideState PerspectiveState = Evaluate(InFrame);
    const int32 VanishingPointCount = PerspectiveState.GetVanishingPointCount();
    const int32 RayCount = FMath::Max(1, NumRays);
    FOdysseyPainterEditorGuideSegment Segment;

    for (int32 PointIndex = 0; PointIndex < VanishingPointCount; ++PointIndex)
    {
        const FVector2D& VanishingPoint = PerspectiveState.GetVanishingPoint(PointIndex);
        for (int32 RayIndex = 0; RayIndex < RayCount; ++RayIndex)
        {
            const double Angle = UE_DOUBLE_TWO_PI * RayIndex / RayCount;
            if (FOdysseyPainterEditorGuideSegment::ClipToRect(VanishingPoint, FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)), 0.0, InBounds.Min, InBounds.Max, Segment))
                OutSegments.Add(Segment);
        }
    }

    // Lines splitting the texture into RayCount bands, along the directions that have no vanishing point, running across InBounds.
    const bool bShowsHorizontalLines = ShowsHorizontalLines(VanishingPointCount);
    const bool bShowsVerticalLines = ShowsVerticalLines(VanishingPointCount);
    for (int32 LineIndex = 1; LineIndex < RayCount; ++LineIndex)
    {
        const double Fraction = static_cast<double>(LineIndex) / RayCount;
        const double LineY = InTextureSize.Y * Fraction;
        const double LineX = InTextureSize.X * Fraction;
        if (bShowsHorizontalLines && LineY >= InBounds.Min.Y && LineY <= InBounds.Max.Y)
            OutSegments.Add({ FVector2D(InBounds.Min.X, LineY), FVector2D(InBounds.Max.X, LineY) });
        if (bShowsVerticalLines && LineX >= InBounds.Min.X && LineX <= InBounds.Max.X)
            OutSegments.Add({ FVector2D(LineX, InBounds.Min.Y), FVector2D(LineX, InBounds.Max.Y) });
    }

    FVector2D HorizonPoint;
    FVector2D HorizonDirection;
    if (bDisplayHorizonLine && FindHorizon(PerspectiveState, HorizonPoint, HorizonDirection))
    {
        if (FOdysseyPainterEditorGuideSegment::ClipToRect(HorizonPoint, HorizonDirection, -UE_DOUBLE_BIG_NUMBER, InBounds.Min, InBounds.Max, Segment))
            OutSegments.Add(Segment);
    }
}

bool UOdysseyPainterEditorPerspectiveGuide::ShowsHorizontalLines(int32 InVanishingPointCount) const
{
    return bDisplayParallelLines && InVanishingPointCount < 2;
}

bool UOdysseyPainterEditorPerspectiveGuide::ShowsVerticalLines(int32 InVanishingPointCount) const
{
    return bDisplayParallelLines && InVanishingPointCount < 3;
}

bool UOdysseyPainterEditorPerspectiveGuide::FindHorizon(const FOdysseyPainterEditorPerspectiveGuideState& InState, FVector2D& OutPoint, FVector2D& OutDirection)
{
    OutPoint = InState.VanishingPoint1;
    if (InState.GetVanishingPointCount() < 2)
    {
        OutDirection = FVector2D(1.0, 0.0);
        return true;
    }

    OutDirection = (InState.VanishingPoint2 - OutPoint).GetSafeNormal();
    return !OutDirection.IsZero();
}

void UOdysseyPainterEditorPerspectiveGuide::AddLinePath(const FVector2D& InPoint, const FVector2D& InDirection, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths)
{
    // The point may lie outside the texture, such as a vanishing point: reach the texture's far side from it.
    const FVector2D TextureCenter = InTextureSize * 0.5;
    const double HalfLength = FVector2D::Distance(InPoint, TextureCenter) + InTextureSize.Size();
    const FVector2D Points[] = { InPoint - InDirection * HalfLength, InPoint + InDirection * HalfLength };
    OutPaths.Emplace(Points, EOdysseyPainterEditorGuidePathClosure::Open);
}

#undef LOCTEXT_NAMESPACE
