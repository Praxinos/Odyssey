// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingCompositionEntry.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/**
 * The display state of an animation (the dimming of every layer but the current one) is shown by editor renders only.
 * Undoing a change of it announces a change, so that the views refresh, and keeps the composition of the final renders.
 */
namespace Odyssey::AnimationEditorUndoDisplayStateTests
{
using namespace Odyssey::AnimationEditorTests;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDisplayCurrentLayerUndoTest, "Odyssey.Animation.Display.CurrentLayerUndoKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** While every layer but the current one is dimmed, undoing a change of the current layer refreshes the views and keeps the composition of the final render. */
bool FOdysseyAnimationDisplayCurrentLayerUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoDisplayStateTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyLayer* const SecondLayer = AddSecondLayer(AnimationObject);
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(AnimationObject);
    UOdysseyLayer* const FirstCurrentLayer = LayerStack->GetCurrentLayer();
    LayerStack->SetDisplayOnlyCurrentLayer(true);
    {
        const FText TransactionName = FText::FromStringView(TEXTVIEW("Set the current layer"));
        const FScopedTransaction Transaction(TransactionName);
        LayerStack->SetCurrentLayer(SecondLayer);
    }

    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);
    const FGuid LayerStackId = LayerStack->GetRenderingId();
    const FRenderingChangeCounter Changes(LayerStackId);

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the current layer"), bUndone))
    {
        return false;
    }

    UOdysseyLayer* const UndoneCurrentLayer = LayerStack->GetCurrentLayer();
    TestTrue(TEXT("The first layer is current again"), UndoneCurrentLayer == FirstCurrentLayer);
    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the layer stack"), Changes.GetNumValueChanges(), 1);
    return true;
}
#endif
