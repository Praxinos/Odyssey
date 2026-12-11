// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "UObject/Object.h"
#include "UObject/Package.h"

#include "OdysseyAnimationPlayer.h"
#include "OdysseyAnimationViewers.h"
#include "OdysseyAnimationViewerState.h"

#include "OdysseyAnimationTestUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationViewersNoViewerTest, "Odyssey.Animation.Viewers.NoViewerIsNotOffScreen", Odyssey::AnimationTests::EditorFlags)

/** A record without viewer is not off screen: its reader is shown by objects it does not know. */
bool FOdysseyAnimationViewersNoViewerTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationViewers Viewers;

    const bool bAreAllOffScreen = Viewers.AreAllOffScreen();

    TestFalse(TEXT("A record without viewer is off screen"), bAreAllOffScreen);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationViewersOffScreenViewerTest, "Odyssey.Animation.Viewers.OffScreenViewerIsOffScreen", Odyssey::AnimationTests::EditorFlags)

/** A record whose only viewer is off screen is off screen. */
bool FOdysseyAnimationViewersOffScreenViewerTest::RunTest(const FString& Parameters)
{
    const UObject* const Viewer = GetTransientPackage();
    FOdysseyAnimationViewers Viewers;

    Viewers.SetState(Viewer, EOdysseyAnimationViewerState::OffScreen);

    const bool bAreAllOffScreen = Viewers.AreAllOffScreen();
    TestTrue(TEXT("A record whose only viewer is off screen is off screen"), bAreAllOffScreen);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationViewersOnScreenViewerTest, "Odyssey.Animation.Viewers.OneOnScreenViewerIsEnough", Odyssey::AnimationTests::EditorFlags)

/** A record is not off screen while one of its viewers is on screen. */
bool FOdysseyAnimationViewersOnScreenViewerTest::RunTest(const FString& Parameters)
{
    const UObject* const Viewer = GetTransientPackage();
    const UObject* const OtherViewer = UObject::StaticClass();
    FOdysseyAnimationViewers Viewers;
    Viewers.SetState(Viewer, EOdysseyAnimationViewerState::OffScreen);

    Viewers.SetState(OtherViewer, EOdysseyAnimationViewerState::OnScreen);

    const bool bAreAllOffScreen = Viewers.AreAllOffScreen();
    TestFalse(TEXT("A record with a viewer on screen is off screen"), bAreAllOffScreen);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationViewersReplacedStateTest, "Odyssey.Animation.Viewers.StateReplacesFormerState", Odyssey::AnimationTests::EditorFlags)

/** The state a viewer reports replaces the state it reported before: the viewer counts once. */
bool FOdysseyAnimationViewersReplacedStateTest::RunTest(const FString& Parameters)
{
    const UObject* const Viewer = GetTransientPackage();
    FOdysseyAnimationViewers Viewers;
    Viewers.SetState(Viewer, EOdysseyAnimationViewerState::OnScreen);

    Viewers.SetState(Viewer, EOdysseyAnimationViewerState::OffScreen);

    const bool bAreAllOffScreen = Viewers.AreAllOffScreen();
    TestTrue(TEXT("A record whose only viewer went off screen is off screen"), bAreAllOffScreen);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationViewersRemovedOnScreenViewerTest, "Odyssey.Animation.Viewers.RemovedOnScreenViewerCountsNoMore", Odyssey::AnimationTests::EditorFlags)

/** A removed viewer counts no more: the record is off screen once its only viewer on screen is removed. */
bool FOdysseyAnimationViewersRemovedOnScreenViewerTest::RunTest(const FString& Parameters)
{
    const UObject* const Viewer = GetTransientPackage();
    const UObject* const OtherViewer = UObject::StaticClass();
    FOdysseyAnimationViewers Viewers;
    Viewers.SetState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    Viewers.SetState(OtherViewer, EOdysseyAnimationViewerState::OnScreen);
    const bool bWereAllOffScreen = Viewers.AreAllOffScreen();
    if (!TestFalse(TEXT("The record is off screen before the removal"), bWereAllOffScreen))
    {
        return false;
    }

    Viewers.Remove(OtherViewer);

    const bool bAreAllOffScreen = Viewers.AreAllOffScreen();
    TestTrue(TEXT("The record is off screen once its viewer on screen is removed"), bAreAllOffScreen);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationViewersRemovedLastViewerTest, "Odyssey.Animation.Viewers.RemovedLastViewerIsNotOffScreen", Odyssey::AnimationTests::EditorFlags)

/** A record whose last viewer is removed is a record without viewer: it is not off screen. */
bool FOdysseyAnimationViewersRemovedLastViewerTest::RunTest(const FString& Parameters)
{
    const UObject* const Viewer = GetTransientPackage();
    FOdysseyAnimationViewers Viewers;
    Viewers.SetState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    const bool bWereAllOffScreen = Viewers.AreAllOffScreen();
    if (!TestTrue(TEXT("The record is off screen before the removal"), bWereAllOffScreen))
    {
        return false;
    }

    Viewers.Remove(Viewer);

    const bool bAreAllOffScreen = Viewers.AreAllOffScreen();
    TestFalse(TEXT("The record is off screen once its last viewer is removed"), bAreAllOffScreen);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationViewersDestroyedViewerTest, "Odyssey.Animation.Viewers.DestroyedViewerCountsNoMore", Odyssey::AnimationTests::EditorFlags)

/** A viewer destroyed while off screen counts no more: a record with no other viewer is not off screen. */
bool FOdysseyAnimationViewersDestroyedViewerTest::RunTest(const FString& Parameters)
{
    UOdysseyAnimationPlayer* const Viewer = NewObject<UOdysseyAnimationPlayer>();
    FOdysseyAnimationViewers Viewers;
    Viewers.SetState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    const bool bWereAllOffScreen = Viewers.AreAllOffScreen();
    if (!TestTrue(TEXT("The record is off screen while its viewer lives"), bWereAllOffScreen))
    {
        return false;
    }

    Viewer->MarkAsGarbage();

    const bool bAreAllOffScreen = Viewers.AreAllOffScreen();
    TestFalse(TEXT("The record is off screen once its viewer is destroyed"), bAreAllOffScreen);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
