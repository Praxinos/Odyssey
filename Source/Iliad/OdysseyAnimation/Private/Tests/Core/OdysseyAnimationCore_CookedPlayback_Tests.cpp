// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/Timespan.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"

#include "Tests/OdysseyAnimationTestUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimeBoundsEmptyTest, "Odyssey.Animation.Bounds.RuntimeWithoutRunsIsEmpty",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, an animation without runs has no frame. */
bool FOdysseyAnimationRuntimeBoundsEmptyTest::RunTest(const FString& Parameters)
{
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>();
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const int32 FrameCount = NewAnimation->GetFrameCount();
    TestEqual(TEXT("Animation without runs is empty"), FrameCount, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimeBoundsRunsTest, "Odyssey.Animation.Bounds.RuntimeFollowsRunExposures",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, the frame range, count and duration of an animation follow the exposures of its runs. */
bool FOdysseyAnimationRuntimeBoundsRunsTest::RunTest(const FString& Parameters)
{
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>();
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    // A rate that is not the default one: the duration has to follow it.
    NewAnimation->FramesPerSecond = 10.0f;
    Odyssey::AnimationTests::SetTwoRuns(NewAnimation);

    const FInt32Range FrameRange = NewAnimation->GetFrameRange();
    const int32 FrameCount = NewAnimation->GetFrameCount();
    const FTimespan Duration = NewAnimation->GetDuration();
    const int64 DurationTicks = Duration.GetTicks();
    // Runs of 2 then 3 frames from frame 0: frames 0 to 4. 5 frames at 10 frames per second last 0.5 s, which is 5 000 000 ticks
    // of 100 ns; the duration stops one tick before, for the end of the last frame is exclusive.
    const int64 ExpectedDurationTicks = 4999999;
    TestTrue(TEXT("Runtime frame range follows the exposures of the runs"), FrameRange == FInt32Range::Inclusive(0, 4));
    TestEqual(TEXT("Runtime frame count follows the exposures of the runs"), FrameCount, 5);
    TestEqual(TEXT("Runtime duration follows the exposures of the runs"), DurationTicks, ExpectedDurationTicks);
    return true;
}
#endif
