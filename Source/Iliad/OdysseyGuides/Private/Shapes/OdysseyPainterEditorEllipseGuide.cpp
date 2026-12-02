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

#undef LOCTEXT_NAMESPACE
