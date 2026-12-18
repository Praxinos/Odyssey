// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageStagger.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** Undoing a change of a stagger cell announces the change of the frames it replicates. */
namespace Odyssey::AnimationEditorUndoRenderContextTests
{
using namespace Odyssey::AnimationEditorTests;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationStaggerUndoBehaviourTest, "Odyssey.Animation.Stagger.UndoBehaviourNotifies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Undoing a change of the behaviour of a stagger cell announces the change of the frames it replicates. */
bool FOdysseyAnimationStaggerUndoBehaviourTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoRenderContextTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimationCellImageStagger* const Stagger = AddStagger(Animation.Get());
    {
        const FText TransactionName = FText::FromStringView(TEXTVIEW("Set the stagger behaviour"));
        const FScopedTransaction Transaction(TransactionName);
        Stagger->SetBehaviour(EOdysseyAnimationCellImageStaggerBehaviour::PingPong);
    }

    const FGuid StaggerId = Stagger->GetRenderingId();
    const FRenderingChangeCounter Changes(StaggerId);

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the behaviour"), bUndone))
    {
        return false;
    }

    TestEqual(TEXT("The behaviour is the one from before the change"), Stagger->GetBehaviour(), EOdysseyAnimationCellImageStaggerBehaviour::Loop);
    TestEqual(TEXT("Announced changes of the composition of the stagger cell"), Changes.GetNumCompositionChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationStaggerUndoReachTest, "Odyssey.Animation.Stagger.UndoReachNotifies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Undoing a change of the reach of a stagger cell announces the change of the frames it replicates. */
bool FOdysseyAnimationStaggerUndoReachTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoRenderContextTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimationCellImageStagger* const Stagger = AddStagger(Animation.Get());
    {
        const FText TransactionName = FText::FromStringView(TEXTVIEW("Set the stagger reach"));
        const FScopedTransaction Transaction(TransactionName);
        Stagger->SetReach(3, false);
    }

    const FGuid StaggerId = Stagger->GetRenderingId();
    const FRenderingChangeCounter Changes(StaggerId);

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the reach"), bUndone))
    {
        return false;
    }

    TestEqual(TEXT("The reach is the one from before the change"), Stagger->GetReach(), 0);
    TestEqual(TEXT("Announced changes of the composition of the stagger cell"), Changes.GetNumCompositionChanges(), 1);
    return true;
}
#endif
