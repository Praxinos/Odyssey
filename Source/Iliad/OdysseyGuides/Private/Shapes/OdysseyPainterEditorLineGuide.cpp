// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Shapes/OdysseyPainterEditorLineGuide.h"

#include "OdysseyPainterEditorGuideSegment.h"

#define LOCTEXT_NAMESPACE "OdysseyGuides"

FOdysseyPainterEditorLineGuideState FOdysseyPainterEditorLineGuideState::Interpolate(const FOdysseyPainterEditorLineGuideState& InA, const FOdysseyPainterEditorLineGuideState& InB, double InAlpha)
{
    FOdysseyPainterEditorLineGuideState Result;
    Result.Start = FMath::Lerp(InA.Start, InB.Start, InAlpha);
    Result.End = FMath::Lerp(InA.End, InB.End, InAlpha);
    return Result;
}

UOdysseyPainterEditorLineGuide::UOdysseyPainterEditorLineGuide()
{
    Name = LOCTEXT("line-guide-name", "Line");
}

EOdysseyPainterEditorGuideType UOdysseyPainterEditorLineGuide::GetGuideType() const
{
    return EOdysseyPainterEditorGuideType::Line;
}

FOdysseyPainterEditorLineGuideState UOdysseyPainterEditorLineGuide::Evaluate(int32 InFrame) const
{
    return EvaluateKeys(Keys, State, InFrame);
}

FOdysseyPainterEditorLineGuideState& UOdysseyPainterEditorLineGuide::FindOrAddStateAt(int32 InFrame)
{
    return FindOrAddKeyState(Keys, State, InFrame);
}

void UOdysseyPainterEditorLineGuide::MoveCenterTo(int32 InFrame, const FVector2D& InCenter)
{
    FOdysseyPainterEditorLineGuideState& LineState = FindOrAddStateAt(InFrame);
    const FVector2D Offset = InCenter - (LineState.Start + LineState.End) * 0.5;
    const FVector2D MinPoint = FVector2D::Min(LineState.Start, LineState.End);
    const FVector2D MaxPoint = FVector2D::Max(LineState.Start, LineState.End);
    FVector2D ClampedOffset;
    for (int32 Axis = 0; Axis < 2; ++Axis)
        ClampedOffset[Axis] = FMath::Clamp(Offset[Axis], FMath::Min(-MinPoint[Axis], 0.0), FMath::Max(1.0 - MaxPoint[Axis], 0.0));

    LineState.Start += ClampedOffset;
    LineState.End += ClampedOffset;
}

void UOdysseyPainterEditorLineGuide::GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const
{
    CollectKeyTimes(Keys, OutKeyTimes);
}

void UOdysseyPainterEditorLineGuide::AddKey(int32 InFrame)
{
    InsertKey(Keys, State, InFrame);
}

void UOdysseyPainterEditorLineGuide::RemoveKey(int32 InFrame)
{
    EraseKey(Keys, State, InFrame);
}

bool UOdysseyPainterEditorLineGuide::MoveKey(int32 InFromFrame, int32 InToFrame)
{
    return MoveKeyFrame(Keys, InFromFrame, InToFrame);
}

void UOdysseyPainterEditorLineGuide::SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
{
    SetKeyInterpolationAt(Keys, InFrame, InInterpolation);
}

const UScriptStruct* UOdysseyPainterEditorLineGuide::GetStateStruct() const
{
    return FOdysseyPainterEditorLineGuideState::StaticStruct();
}

void UOdysseyPainterEditorLineGuide::CopyStateAt(int32 InFrame, FStructOnScope& OutState) const
{
    WriteState(Evaluate(InFrame), OutState);
}

void UOdysseyPainterEditorLineGuide::SetStateAt(int32 InFrame, const FStructOnScope& InState)
{
    FindOrAddStateAt(InFrame) = ReadState<FOdysseyPainterEditorLineGuideState>(InState);
}

void UOdysseyPainterEditorLineGuide::GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    const FOdysseyPainterEditorLineGuideState LineState = Evaluate(InFrame);
    const FVector2D Start = LineState.Start * InTextureSize;
    const FVector2D End = LineState.End * InTextureSize;
    const FVector2D Direction = End - Start;
    // Strokes only lie on the texture: the infinite line is cut at its edges. Coincident points give no line, so they keep the segment.
    if (DisplayMode == EOdysseyPainterEditorLineGuideDisplayMode::InfiniteLine && !Direction.IsNearlyZero())
    {
        FOdysseyPainterEditorGuideSegment Segment;
        if (FOdysseyPainterEditorGuideSegment::ClipToTexture(Start, Direction, -UE_DOUBLE_BIG_NUMBER, InTextureSize, Segment))
        {
            const FVector2D Points[] = { Segment.Start, Segment.End };
            OutPaths.Emplace(Points, EOdysseyPainterEditorGuidePathClosure::Open);
        }
        return;
    }

    const FVector2D Points[] = { Start, End };
    OutPaths.Emplace(Points, EOdysseyPainterEditorGuidePathClosure::Open);
}

void UOdysseyPainterEditorLineGuide::GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
    const FOdysseyPainterEditorLineGuideState LineState = Evaluate(InFrame);
    const FVector2D Direction = ((LineState.End - LineState.Start) * InTextureSize).GetSafeNormal();
    if (Direction.IsZero())
        return;

    // Long enough on both sides to cross the whole texture from any start point on it.
    const double HalfLength = InTextureSize.Size();
    const FVector2D Points[] = { InStart - Direction * HalfLength, InStart + Direction * HalfLength };
    OutPaths.Emplace(Points, EOdysseyPainterEditorGuidePathClosure::Open);
}

bool UOdysseyPainterEditorLineGuide::SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const
{
    return true;
}

#undef LOCTEXT_NAMESPACE
