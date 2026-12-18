// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationTimelineSectionEditorData.h"
#include "Tests/OdysseyAnimationTracksEditorTestUtils.h"

/** Declarations local to the Undo tests of the cuts of the timeline sections. */
namespace Odyssey::AnimationTracksEditorUndoCutsTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/**
 * Replaces the editor transaction buffer with a private one for its lifetime,
 * so that a test neither records into the user's undo history nor depends on it.
 */
class FScopedTestTransactionBuffer
{
public:
    /** Installs a new private buffer as the editor transaction buffer. */
    FScopedTestTransactionBuffer()
        : TestBuffer(MakeBuffer())
        , OriginalBuffer(GEditor->Trans.Get())
        , Guard(GEditor->Trans, TestBuffer.Get())
    {
    }

private:
    /** Creates an initialized transaction buffer in the transient package. */
    static UTransBuffer* MakeBuffer()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTransBuffer* Buffer = NewObject<UTransBuffer>(TransientPackage);
        Buffer->Initialize(1024 * 1024);
        return Buffer;
    }

    /** The buffer the editor records into during the test. */
    TStrongObjectPtr<UTransBuffer> TestBuffer;
    /** Keeps the user's buffer alive while it is not referenced by the editor. */
    TStrongObjectPtr<UTransactor> OriginalBuffer;
    /** Swaps GEditor->Trans for TestBuffer and restores the user's buffer on destruction. */
    TGuardValue<TObjectPtr<UTransactor>> Guard;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsUndoTest, "Odyssey.Animation.Timeline.Cuts.RebuildOnUndo",
    Odyssey::AnimationTracksEditorUndoCutsTests::Flags)

/** Undoing an exposure edit restores the exposure and moves the cuts back. */
bool FOdysseyAnimationTimelineCutsUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    using namespace Odyssey::AnimationTracksEditorUndoCutsTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    FCutsFixture Fixture;
    Fixture.First->SetExposure(5);
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3))
    {
        return false;
    }

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationEditorDataTests", "EditExposure", "Edit exposure for cut test"));
        Fixture.First->Modify();
        Fixture.First->SetExposure(3);
    }

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the exposure edit"), bUndone))
    {
        return false;
    }

    TestEqual(TEXT("Undo restores exposure"), Fixture.First->GetExposure(), 5);
    TestEqual(TEXT("Undo rebuilds cuts"), Channel.GetTimes()[1], FFrameNumber(5));
    return true;
}
#endif
