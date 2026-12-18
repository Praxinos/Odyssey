// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/**
 * The bounds of an animation give its frame range: automatic bounds follow the cells, manual bounds trim them.
 * The animations of MakeAnimation() expose their first cell on frames 0 and 1, and their second cell on frames 2 to 4.
 */
namespace Odyssey::AnimationEditorCoreBoundsTests
{
using namespace Odyssey::AnimationEditorTests;

/** Creates an animation of MakeAnimation() in the transient package, with both bounds manual: on frames 0 and 4. */
TStrongObjectPtr<UOdysseyAnimation> MakeAnimationWithManualBounds()
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    SetManualBoundModes(NewAnimation);
    return Animation;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationBoundsAutomaticTest, "Odyssey.Animation.Bounds.AutomaticFollowsCellExposures", Odyssey::AnimationEditorTests::Flags)
/** With automatic bounds, the frame range of an animation goes from the first frame of its first cell to the last frame of its last cell. */
bool FOdysseyAnimationBoundsAutomaticTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreBoundsTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    // Two cells exposed on 2 then 3 frames from frame 0: frames 0 to 4.
    const FInt32Range FrameRange = NewAnimation->GetFrameRange();
    TestTrue(TEXT("Automatic bounds follow cell exposures"), FrameRange == FInt32Range::Inclusive(0, 4));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationBoundsLeftClampsToRightTest, "Odyssey.Animation.Bounds.LeftBoundClampsToRightBound", Odyssey::AnimationEditorTests::Flags)
/** A manual left bound set after the manual right bound is brought back to the right bound. */
bool FOdysseyAnimationBoundsLeftClampsToRightTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreBoundsTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithManualBounds();
    Animation->SetLeftBoundValue(99);
    // The right bound became manual on the last frame of the cells: 4.
    const int32 LeftBound = Animation->GetLeftBoundValue();
    TestEqual(TEXT("Left bound is clamped to the right bound"), LeftBound, 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationBoundsLeftClampsToZeroTest, "Odyssey.Animation.Bounds.LeftBoundClampsToZero", Odyssey::AnimationEditorTests::Flags)
/** A manual left bound set before frame 0 is brought back to frame 0. */
bool FOdysseyAnimationBoundsLeftClampsToZeroTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreBoundsTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithManualBounds();
    // Moved away from frame 0 first, so that a negative value that is ignored does not read as clamped.
    Animation->SetLeftBoundValue(2);
    Animation->SetLeftBoundValue(-1);
    const int32 LeftBound = Animation->GetLeftBoundValue();
    TestEqual(TEXT("Left bound is clamped to zero"), LeftBound, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationBoundsManualTrimRangeTest, "Odyssey.Animation.Bounds.ManualBoundsTrimFrameRange", Odyssey::AnimationEditorTests::Flags)
/** With manual bounds inside the frames of its cells, the frame range of an animation goes from its left bound to its right bound. */
bool FOdysseyAnimationBoundsManualTrimRangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreBoundsTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithManualBounds();
    Animation->SetLeftBoundValue(1);
    Animation->SetRightBoundValue(3);
    const FInt32Range FrameRange = Animation->GetFrameRange();
    TestTrue(TEXT("Manual bounds trim the animation"), FrameRange == FInt32Range::Inclusive(1, 3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationBoundsAutomaticRestoresTest, "Odyssey.Animation.Bounds.AutomaticModeRestoresRange", Odyssey::AnimationEditorTests::Flags)
/** Bounds made automatic again after manual bounds trimmed the animation give back the frame range of the cells. */
bool FOdysseyAnimationBoundsAutomaticRestoresTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreBoundsTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithManualBounds();
    Animation->SetLeftBoundValue(1);
    Animation->SetRightBoundValue(3);
    // Without a trim, the range of the cells would read as restored.
    const FInt32Range TrimmedRange = Animation->GetFrameRange();
    if (TrimmedRange != FInt32Range::Inclusive(1, 3))
    {
        AddError(TEXT("The manual bounds did not trim the animation to frames 1 to 3"));
        return false;
    }

    Animation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Automatic);
    Animation->SetRightBoundMode(EOdysseyAnimationBoundMode::Automatic);
    // Two cells exposed on 2 then 3 frames from frame 0: frames 0 to 4.
    const FInt32Range FrameRange = Animation->GetFrameRange();
    TestTrue(TEXT("Automatic bounds restore the complete animation"), FrameRange == FInt32Range::Inclusive(0, 4));
    return true;
}

#endif
