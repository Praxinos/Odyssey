// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCell.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyBlendMode.h"
#include "OdysseyLighttable.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingCompositionEntry.h"
#include "OdysseyRenderingType.h"

#include "OdysseyAnimationEditorTestUtils.h"

/**
 * The display state of an animation (lighttable, dimming of the other layers, out of pegs) is shown by editor renders only.
 * Changing it announces a change, so that the views refresh, and keeps the composition of the final renders, revisions included,
 * so that the images rendered from it stay valid. Changing what a node itself draws in the final renders gives the node a new
 * revision; changing which nodes a frame shows keeps the revisions.
 */
namespace Odyssey::AnimationDisplayStateTests
{
using namespace Odyssey::AnimationEditorTests;

/** Creates an animation of MakeAnimation() in the transient package. */
TStrongObjectPtr<UOdysseyAnimation> MakeTransientAnimation()
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    return TStrongObjectPtr<UOdysseyAnimation>(NewAnimation);
}

/** Returns the layer of the cells of MakeAnimation(). */
UOdysseyAnimationLayer* FirstLayer(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationCellImageRaster* const First = Cell(Animation, 0);
    return First->GetLayer();
}

/** Returns the composition of the final render of the first frame of an animation, which shows the first cell of MakeAnimation(). */
TArray<FOdysseyRenderingCompositionEntry> FinalComposition(TNotNull<const UOdysseyAnimation*> Animation)
{
    return Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
}

/** Returns a lighttable showing the previous key. */
FOdysseyLighttable MakeLighttable()
{
    FOdysseyLighttable Lighttable;
    Lighttable.bIsActivated = true;
    Lighttable.PreviousKeys[0].bIsActivated = true;
    return Lighttable;
}

/** Adds a second raster layer to an animation of MakeAnimation(), without making it current. */
UOdysseyLayer* AddSecondLayer(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    return LayerStack->AddLayer(RasterLayerClass);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderingAbilityEditorOnlyChangeTest, "Odyssey.Rendering.Ability.EditorOnlyChangeKeepsRevision", Odyssey::AnimationEditorTests::Flags)
/** An editor-only change of a node is announced as a change of its image and keeps its revision. */
bool FOdysseyRenderingAbilityEditorOnlyChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const Node = Cell(AnimationObject, 0);
    const FOdysseyRenderingCompositionEntry Before = Node->GetRenderingCompositionEntry();
    const FGuid NodeId = Node->GetRenderingId();
    const FRenderingChangeCounter Changes(NodeId);

    Node->RenderingChanged(EOdysseyRenderingChangeType::Pixels, EOdysseyRenderingChangeFlags::EditorOnly);

    const FOdysseyRenderingCompositionEntry After = Node->GetRenderingCompositionEntry();
    TestTrue(TEXT("The revision is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image"), Changes.GetNumValueChanges(), 1);
    TestEqual(TEXT("Announced changes of the composition"), Changes.GetNumCompositionChanges(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderingAbilityCompositionChangeTest, "Odyssey.Rendering.Ability.CompositionChangeKeepsRevision", Odyssey::AnimationEditorTests::Flags)
/** A change of the nodes a node is rendered from is announced and keeps the revision of the node. */
bool FOdysseyRenderingAbilityCompositionChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const Node = Cell(AnimationObject, 0);
    const FOdysseyRenderingCompositionEntry Before = Node->GetRenderingCompositionEntry();
    const FGuid NodeId = Node->GetRenderingId();
    const FRenderingChangeCounter Changes(NodeId);

    Node->RenderingChanged(EOdysseyRenderingChangeType::Composition);

    const FOdysseyRenderingCompositionEntry After = Node->GetRenderingCompositionEntry();
    TestTrue(TEXT("The revision is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the composition"), Changes.GetNumCompositionChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderingAbilityEditorOnlyCompositionChangeTest, "Odyssey.Rendering.Ability.EditorOnlyCompositionChangeKeepsRevision", Odyssey::AnimationEditorTests::Flags)
/** An editor-only change of the composition of a node is announced as a change of its composition and keeps its revision. */
bool FOdysseyRenderingAbilityEditorOnlyCompositionChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const Node = Cell(AnimationObject, 0);
    const FOdysseyRenderingCompositionEntry Before = Node->GetRenderingCompositionEntry();
    const FGuid NodeId = Node->GetRenderingId();
    const FRenderingChangeCounter Changes(NodeId);

    Node->RenderingChanged(EOdysseyRenderingChangeType::Composition, EOdysseyRenderingChangeFlags::EditorOnly);

    const FOdysseyRenderingCompositionEntry After = Node->GetRenderingCompositionEntry();
    TestTrue(TEXT("The revision is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the composition"), Changes.GetNumCompositionChanges(), 1);
    TestEqual(TEXT("Announced changes of the image"), Changes.GetNumValueChanges(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderingAbilityEditorOnlyEventTest, "Odyssey.Rendering.Ability.EditorOnlyChangeIsAnnouncedEditorOnly", Odyssey::AnimationEditorTests::Flags)
/** Listeners are told that an editor-only change of a node is editor-only. */
bool FOdysseyRenderingAbilityEditorOnlyEventTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const Node = Cell(AnimationObject, 0);
    const FGuid NodeId = Node->GetRenderingId();
    const FRenderingChangeCounter Changes(NodeId);

    Node->RenderingChanged(EOdysseyRenderingChangeType::Pixels, EOdysseyRenderingChangeFlags::EditorOnly);

    TestEqual(TEXT("Announced changes of the image"), Changes.GetNumValueChanges(), 1);
    TestEqual(TEXT("Changes announced as editor-only"), Changes.GetNumEditorOnlyChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderingAbilityPlainEventTest, "Odyssey.Rendering.Ability.ChangeIsNotAnnouncedEditorOnly", Odyssey::AnimationEditorTests::Flags)
/** Listeners are told that a change of what the final renders show is not editor-only. */
bool FOdysseyRenderingAbilityPlainEventTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const Node = Cell(AnimationObject, 0);
    const FGuid NodeId = Node->GetRenderingId();
    const FRenderingChangeCounter Changes(NodeId);

    Node->RenderingChanged(EOdysseyRenderingChangeType::Pixels);

    TestEqual(TEXT("Announced changes of the image"), Changes.GetNumValueChanges(), 1);
    TestEqual(TEXT("Changes announced as editor-only"), Changes.GetNumEditorOnlyChanges(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderingAbilityPixelsChangeTest, "Odyssey.Rendering.Ability.PixelsChangeRevises", Odyssey::AnimationEditorTests::Flags)
/** A change of what a node itself draws in the final renders gives the node a new revision. */
bool FOdysseyRenderingAbilityPixelsChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const Node = Cell(AnimationObject, 0);
    const FOdysseyRenderingCompositionEntry Before = Node->GetRenderingCompositionEntry();

    Node->RenderingChanged(EOdysseyRenderingChangeType::Pixels);

    const FOdysseyRenderingCompositionEntry After = Node->GetRenderingCompositionEntry();
    TestFalse(TEXT("The revision is kept"), After == Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDisplayLighttableTest, "Odyssey.Animation.Display.LighttableKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** Setting the lighttable of a layer refreshes the views and keeps the composition of the final render. */
bool FOdysseyAnimationDisplayLighttableTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationLayer* const Layer = FirstLayer(AnimationObject);
    const bool bHasLighttable = Layer->HasLighttable();
    if (!TestTrue(TEXT("A raster layer has a lighttable"), bHasLighttable))
    {
        return false;
    }

    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);
    const FGuid LayerId = Layer->GetRenderingId();
    const FRenderingChangeCounter Changes(LayerId);

    const FOdysseyLighttable Lighttable = MakeLighttable();
    Layer->SetLighttable(Lighttable);

    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the layer"), Changes.GetNumValueChanges(), 1);
    TestEqual(TEXT("Announced changes of the composition of the layer"), Changes.GetNumCompositionChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDisplayOtherLayersOpacityTest, "Odyssey.Animation.Display.OtherLayersOpacityKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** Setting the opacity the other layers are dimmed with refreshes the views and keeps the composition of the final render. */
bool FOdysseyAnimationDisplayOtherLayersOpacityTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(AnimationObject);
    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);
    const FGuid LayerStackId = LayerStack->GetRenderingId();
    const FRenderingChangeCounter Changes(LayerStackId);

    LayerStack->SetOtherLayersOpacity(50.0f);

    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the layer stack"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDisplayOnlyCurrentLayerTest, "Odyssey.Animation.Display.OnlyCurrentLayerKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** Dimming every layer but the current one refreshes the views and keeps the composition of the final render. */
bool FOdysseyAnimationDisplayOnlyCurrentLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(AnimationObject);
    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);
    const FGuid LayerStackId = LayerStack->GetRenderingId();
    const FRenderingChangeCounter Changes(LayerStackId);

    LayerStack->SetDisplayOnlyCurrentLayer(true);

    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the layer stack"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDisplayCurrentLayerTest, "Odyssey.Animation.Display.CurrentLayerKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** While every layer but the current one is dimmed, changing the current layer refreshes the views and keeps the composition of the final render. */
bool FOdysseyAnimationDisplayCurrentLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyLayer* const SecondLayer = AddSecondLayer(AnimationObject);
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(AnimationObject);
    LayerStack->SetDisplayOnlyCurrentLayer(true);
    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);
    const FGuid LayerStackId = LayerStack->GetRenderingId();
    const FRenderingChangeCounter Changes(LayerStackId);

    LayerStack->SetCurrentLayer(SecondLayer);

    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the layer stack"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDisplayCurrentLayerUndoTest, "Odyssey.Animation.Display.CurrentLayerUndoKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** While every layer but the current one is dimmed, undoing a change of the current layer refreshes the views and keeps the composition of the final render. */
bool FOdysseyAnimationDisplayCurrentLayerUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDisplayOutOfPegsTest, "Odyssey.Animation.Display.OutOfPegsKeepsFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** Moving a cell out of pegs refreshes the views and keeps the composition of the final render, which ignores the move. */
bool FOdysseyAnimationDisplayOutOfPegsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const MovedCell = Cell(AnimationObject, 0);
    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);
    const FGuid CellId = MovedCell->GetRenderingId();
    const FRenderingChangeCounter Changes(CellId);

    FOdysseyAnimationCellOutOfPegs Pegs;
    Pegs.Pan = FVector2D(3, -2);
    MovedCell->SetOutOfPegs(Pegs);

    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the cell"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationContentLayerOpacityTest, "Odyssey.Animation.Content.LayerOpacityRevisesFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** The opacity of a layer shows in the final render: setting it gives the composition a new revision. */
bool FOdysseyAnimationContentLayerOpacityTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationLayer* const Layer = FirstLayer(AnimationObject);
    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);

    Layer->SetOpacity(0.5f);

    TestEqual(TEXT("The opacity is set"), Layer->GetOpacity(), 0.5f);
    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestFalse(TEXT("The composition of the final render is revised"), After == Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationContentBlendModeTest, "Odyssey.Animation.Content.BlendModeRevisesFinalComposition", Odyssey::AnimationEditorTests::Flags)
/** The blend mode of a layer shows in the final render: setting it gives the composition a new revision. */
bool FOdysseyAnimationContentBlendModeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationLayer* const Layer = FirstLayer(AnimationObject);
    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);

    Layer->SetBlendMode(EOdysseyBlendMode::Multiply);

    TestEqual(TEXT("The blend mode is set"), Layer->GetBlendMode(), EOdysseyBlendMode::Multiply);
    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestFalse(TEXT("The composition of the final render is revised"), After == Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationContentExposureTest, "Odyssey.Animation.Content.ExposureKeepsFinalCompositionOfShownCell", Odyssey::AnimationEditorTests::Flags)
/** The exposure of a cell decides the frames showing it, not what it draws: a frame still showing the cell keeps its composition. */
bool FOdysseyAnimationContentExposureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationDisplayStateTests;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();
    UOdysseyAnimationCellImageRaster* const ExposedCell = Cell(AnimationObject, 0);
    const TArray<FOdysseyRenderingCompositionEntry> Before = FinalComposition(AnimationObject);

    ExposedCell->SetExposure(4);

    const TArray<FOdysseyRenderingCompositionEntry> After = FinalComposition(AnimationObject);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    return true;
}
#endif
