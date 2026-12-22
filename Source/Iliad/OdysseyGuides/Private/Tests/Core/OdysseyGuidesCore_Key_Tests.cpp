// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "Tests/OdysseyGuidesTestUtils.h"
#include "Shapes/OdysseyPainterEditorLineGuide.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

// The key helpers are shared by every guide type. They are tested through the line guide, whose state is the simplest.

namespace Odyssey
{
namespace Guides
{
namespace Tests
{

namespace
{

/** Returns a line state from InStart to InEnd. */
FOdysseyPainterEditorLineGuideState MakeLineState(FVector2D InStart, FVector2D InEnd)
{
    FOdysseyPainterEditorLineGuideState LineState;
    LineState.Start = InStart;
    LineState.End = InEnd;
    return LineState;
}

/** State of the key at frame 0 of CreateTwoKeyLine. */
const FOdysseyPainterEditorLineGuideState FirstKeyState = MakeLineState(FVector2D(0.0, 0.0), FVector2D(1.0, 0.0));
/** State of the key at frame 10 of CreateTwoKeyLine. */
const FOdysseyPainterEditorLineGuideState SecondKeyState = MakeLineState(FVector2D(1.0, 1.0), FVector2D(0.0, 1.0));

/** Creates a line guide with a linear key at frame 0 holding FirstKeyState and a key at frame 10 holding SecondKeyState. */
UOdysseyPainterEditorLineGuide* CreateTwoKeyLine()
{
    UOdysseyPainterEditorLineGuide* Line = NewObject<UOdysseyPainterEditorLineGuide>(GetTransientPackage());
    Line->State = FirstKeyState;
    Line->AddKey(0);
    Line->FindOrAddStateAt(10) = SecondKeyState;
    return Line;
}

/** Reports an error unless InActual equals InExpected within PositionTolerance. */
void TestLineState(FAutomationTestBase& InTest, const TCHAR* InWhat, const FOdysseyPainterEditorLineGuideState& InActual, const FOdysseyPainterEditorLineGuideState& InExpected)
{
    TestPosition(InTest, *FString::Printf(TEXT("%s start"), InWhat), InActual.Start, InExpected.Start);
    TestPosition(InTest, *FString::Printf(TEXT("%s end"), InWhat), InActual.End, InExpected.End);
}

/** Returns the frames of InGuide's keys, in their order. */
TArray<int32> GetKeyFrames(const UOdysseyPainterEditorGuide& InGuide)
{
    TArray<FOdysseyPainterEditorGuideKeyTime> KeyTimes;
    InGuide.GetKeyTimes(KeyTimes);

    TArray<int32> Frames;
    Frames.Reserve(KeyTimes.Num());
    for (const FOdysseyPainterEditorGuideKeyTime& KeyTime : KeyTimes)
        Frames.Add(KeyTime.Frame);
    return Frames;
}

} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesKeyLinearTest, "Odyssey.Guides.Keys.LinearKeyInterpolatesTowardsNextKey", TestFlags)
bool FOdysseyGuidesKeyLinearTest::RunTest(const FString& InParameters)
{
    const UOdysseyPainterEditorLineGuide* Line = CreateTwoKeyLine();

    TestLineState(*this, TEXT("Halfway"), Line->Evaluate(5), MakeLineState(FVector2D(0.5, 0.5), FVector2D(0.5, 0.5)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesKeyHoldTest, "Odyssey.Guides.Keys.HoldKeyKeepsItsStateUntilNextKey", TestFlags)
bool FOdysseyGuidesKeyHoldTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorLineGuide* Line = CreateTwoKeyLine();
    Line->SetKeyInterpolation(0, EOdysseyPainterEditorGuideKeyInterpolation::Hold);

    TestLineState(*this, TEXT("Frame before the next key"), Line->Evaluate(9), FirstKeyState);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesKeyOutsideTest, "Odyssey.Guides.Keys.NearestKeyHoldsOutsideKeyRange", TestFlags)
bool FOdysseyGuidesKeyOutsideTest::RunTest(const FString& InParameters)
{
    const UOdysseyPainterEditorLineGuide* Line = CreateTwoKeyLine();

    TestLineState(*this, TEXT("Before the first key"), Line->Evaluate(-5), FirstKeyState);
    TestLineState(*this, TEXT("After the last key"), Line->Evaluate(20), SecondKeyState);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesKeyAddTest, "Odyssey.Guides.Keys.AddedKeyKeepsStateEvaluatedAtItsFrame", TestFlags)
bool FOdysseyGuidesKeyAddTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorLineGuide* Line = CreateTwoKeyLine();
    Line->AddKey(5);

    // Once frame 5 has its own key, changing the key at frame 10 no longer moves it.
    Line->FindOrAddStateAt(10) = MakeLineState(FVector2D(1.0, 0.0), FVector2D(1.0, 0.0));
    TestLineState(*this, TEXT("Added key"), Line->Evaluate(5), MakeLineState(FVector2D(0.5, 0.5), FVector2D(0.5, 0.5)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesKeyRemoveLastTest, "Odyssey.Guides.Keys.RemovingLastKeyKeepsItsState", TestFlags)
bool FOdysseyGuidesKeyRemoveLastTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorLineGuide* Line = NewObject<UOdysseyPainterEditorLineGuide>(GetTransientPackage());
    Line->State = FirstKeyState;
    Line->AddKey(3);
    Line->FindOrAddStateAt(3) = SecondKeyState;

    Line->RemoveKey(3);

    TestEqual(TEXT("Key count"), GetKeyFrames(*Line).Num(), 0);
    TestLineState(*this, TEXT("Static state"), Line->Evaluate(0), SecondKeyState);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesKeyMoveTakenTest, "Odyssey.Guides.Keys.MoveKeyRefusesTakenFrame", TestFlags)
bool FOdysseyGuidesKeyMoveTakenTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorLineGuide* Line = CreateTwoKeyLine();

    TestFalse(TEXT("Moved"), Line->MoveKey(0, 10));
    TestEqual(TEXT("Key frames"), GetKeyFrames(*Line), TArray<int32>({ 0, 10 }));
    TestLineState(*this, TEXT("Kept key"), Line->Evaluate(10), SecondKeyState);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesKeyMoveSortedTest, "Odyssey.Guides.Keys.MovedKeyStaysSortedByFrame", TestFlags)
bool FOdysseyGuidesKeyMoveSortedTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorLineGuide* Line = CreateTwoKeyLine();

    TestTrue(TEXT("Moved"), Line->MoveKey(0, 20));
    TestEqual(TEXT("Key frames"), GetKeyFrames(*Line), TArray<int32>({ 10, 20 }));
    TestLineState(*this, TEXT("Moved key"), Line->Evaluate(20), FirstKeyState);
    return true;
}

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
