// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Shapes/OdysseyPainterEditorLineGuide.h"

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
    const FVector2D Points[] = { LineState.Start * InTextureSize, LineState.End * InTextureSize };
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
