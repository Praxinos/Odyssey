// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "Misc/AutomationTest.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationRunTable.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/**
 * The bounds of an animation trim what a save of its package stores.
 * The animations of MakeAnimation() expose their first cell on frames 0 and 1, and their second cell on frames 2 to 4.
 */
namespace Odyssey::AnimationEditorAssetsBoundsTests
{
using namespace Odyssey::AnimationEditorTests;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationBoundsManualTrimSavedRunsTest, "Odyssey.Animation.Bounds.ManualBoundsTrimSavedRuns", Odyssey::AnimationEditorTests::Flags)
/** A save of an animation with manual bounds stores the runs of the frames between the bounds only, starting at the left bound. */
bool FOdysseyAnimationBoundsManualTrimSavedRunsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsBoundsTests;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    SetManualBoundModes(SavedAnimation);
    SavedAnimation->SetLeftBoundValue(1);
    SavedAnimation->SetRightBoundValue(3);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save animation with editor bounds"), bSaved))
    {
        return false;
    }

    // Frames 1 to 3 of the cells exposed on frames 0-1 and 2-4: frame 1 of the first cell, then frames 2 and 3 of the second.
    const TConstArrayView<FOdysseyAnimationImage> Images = SavedAnimation->GetImages();
    const FOdysseyAnimationRunTable& RunTable = SavedAnimation->GetRunTable();
    const FInt32Range SavedRange = RunTable.GetFrameRange();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    TestTrue(TEXT("The saved runs cover frames 1 to 3"), SavedRange == FInt32Range::Inclusive(1, 3));
    TestEqual(TEXT("Trimmed animation saves both images"), Images.Num(), 2);
    if (!TestEqual(TEXT("Trimmed animation saves a run per image"), Runs.Num(), 2))
    {
        return false;
    }

    TestEqual(TEXT("First exposure is trimmed by the left bound"), Runs[0].Exposure, 1);
    TestEqual(TEXT("Second exposure is trimmed by the right bound"), Runs[1].Exposure, 2);
    return true;
}

#endif
