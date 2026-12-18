// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Elements/Framework/TypedElementSelectionSet.h"
#include "Framework/Commands/UICommandList.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "Selection.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageStagger.h"
#include "OdysseyAnimationCellsSelection.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStackEditorCommands.h"
#include "OdysseyAnimationLayerStackGlobalShortcuts.h"
#include "OdysseyLayerStackSelection.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/**
 * The selection of the cells of an animation, held by the shared selection object of the layers,
 * and the lighttable shortcuts of the layer stack, which act on the selected layers.
 */
namespace Odyssey::AnimationEditorCoreSelectionTests
{
using Odyssey::AnimationEditorTests::FCellInEachOfTwoLayers;
using Odyssey::AnimationEditorTests::FScopedAnimationSelection;

/**
 * An animation of three raster layers, none with an activated lighttable: the first one, current, and the second one are selected, the third one is not.
 * It replaces the selection: a test creates a FScopedAnimationSelection first, which restores the selection of the editor.
 */
struct FShortcutLayers
{
    /** Creates the animation and its three layers, makes the first one current, then selects the first two. */
    FShortcutLayers()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(TransientPackage);
        Animation.Reset(NewAnimation);
        NewAnimation->Init(16, 16, EOdysseyAnimationFormat::BGRA8, 24.f);
        Stack = OdysseyAnimationEditor::GetOrCreateLayerStack(NewAnimation);
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        UOdysseyLayer* const FirstAddedLayer = Stack->AddLayer(RasterLayerClass);
        UOdysseyLayer* const SecondAddedLayer = Stack->AddLayer(RasterLayerClass);
        UOdysseyLayer* const ThirdAddedLayer = Stack->AddLayer(RasterLayerClass);
        First = CastChecked<UOdysseyAnimationLayer>(FirstAddedLayer);
        Second = CastChecked<UOdysseyAnimationLayer>(SecondAddedLayer);
        Unselected = CastChecked<UOdysseyAnimationLayer>(ThirdAddedLayer);
        Stack->SetCurrentLayer(First);
        FScopedAnimationSelection::Select({First, Second});
    }

    /** The animation, kept alive for the lifetime of this object. */
    TStrongObjectPtr<UOdysseyAnimation> Animation;

    /** The layer stack of the animation. */
    UOdysseyLayerStack* Stack = nullptr;

    /** The current layer, selected. */
    UOdysseyAnimationLayer* First = nullptr;

    /** The other selected layer. */
    UOdysseyAnimationLayer* Second = nullptr;

    /** The layer that is neither selected nor current. */
    UOdysseyAnimationLayer* Unselected = nullptr;
};

/** Activates the lighttable of a layer, with no shortcut. */
void ActivateLighttable(const TNotNull<UOdysseyAnimationLayer*> Layer)
{
    FOdysseyLighttable Lighttable = Layer->GetLighttable();
    Lighttable.bIsActivated = true;
    Layer->SetLighttable(Lighttable);
}

/** Tells whether the lighttable of a layer is activated. */
bool IsLighttableActivated(const TNotNull<const UOdysseyAnimationLayer*> Layer)
{
    const FOdysseyLighttable Lighttable = Layer->GetLighttable();
    return Lighttable.bIsActivated;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationSelectedCellCursorTest, "Odyssey.Animation.Editor.CellSelection.SelectedCellBecomesCursor",
    Odyssey::AnimationEditorTests::Flags)

/** A cell selected through the shared selection object of the layers is selected, and becomes the cursor of the cell selection. */
bool FOdysseyAnimationSelectedCellCursorTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FCellInEachOfTwoLayers Fixture;

    FScopedAnimationSelection::Select({Fixture.First});
    const bool bIsSelected = Fixture.First->IsSelected();
    UOdysseyAnimationCell* const Cursor = OdysseyAnimationCellsSelection::GetCellSelectionCursor();
    TestTrue(TEXT("Cell editor selection uses the shared object"), bIsSelected);
    TestEqual(TEXT("Selected cell becomes cursor"), Cursor, Fixture.First);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationSelectedCellsLayerFilterTest, "Odyssey.Animation.Editor.CellSelection.LayerFilterKeepsCellsOfItsLayer",
    Odyssey::AnimationEditorTests::Flags)

/** The selected cells asked for a layer are those of this layer: the selected cell of a layer is not one of another layer. */
bool FOdysseyAnimationSelectedCellsLayerFilterTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FCellInEachOfTwoLayers Fixture;

    FScopedAnimationSelection::Select({Fixture.First});
    const TArray<UOdysseyAnimationCell*> FirstLayerCells = OdysseyAnimationCellsSelection::GetSelectedCells(Fixture.FirstLayer);
    const TArray<UOdysseyAnimationCell*> SecondLayerCells = OdysseyAnimationCellsSelection::GetSelectedCells(Fixture.SecondLayer);
    TestEqual(TEXT("Layer filter includes its cells"), FirstLayerCells.Num(), 1);
    TestTrue(TEXT("Layer filter excludes other cells"), SecondLayerCells.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationSelectedCellNotLayerTest, "Odyssey.Animation.Editor.CellSelection.SelectedCellIsNotASelectedLayer",
    Odyssey::AnimationEditorTests::Flags)

/** A selected cell, held by the selection object of the layers, is not reported as a selected layer. */
bool FOdysseyAnimationSelectedCellNotLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FCellInEachOfTwoLayers Fixture;

    FScopedAnimationSelection::Select({Fixture.First});
    const TArray<UOdysseyLayer*> SelectedLayers = OdysseyLayerStackSelection::GetSelectedLayers(nullptr, false);
    TestTrue(TEXT("Cell selection contains no selected layers"), SelectedLayers.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellSelectionCurrentLayerTest, "Odyssey.Animation.Editor.CellSelection.CurrentLayerChangeClearsCells",
    Odyssey::AnimationEditorTests::Flags)

/** Making another layer current deselects the selected cell, and leaves the cell selection without cursor. */
bool FOdysseyAnimationCellSelectionCurrentLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FCellInEachOfTwoLayers Fixture;
    FScopedAnimationSelection::Select({Fixture.First});

    Fixture.Stack->SetCurrentLayer(Fixture.SecondLayer);
    const TArray<UOdysseyAnimationCell*> SelectedCells = OdysseyAnimationCellsSelection::GetSelectedCells(nullptr);
    UOdysseyAnimationCell* const Cursor = OdysseyAnimationCellsSelection::GetCellSelectionCursor();
    TestTrue(TEXT("Current layer changes clear cells"), SelectedCells.IsEmpty());
    TestNull(TEXT("Current layer changes clear cursor"), Cursor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRemovedCellSelectionTest, "Odyssey.Animation.Editor.CellSelection.RemovedCellLeavesSelection",
    Odyssey::AnimationEditorTests::Flags)

/** Removing a selected cell from its layer deselects it, releases its selection element, and leaves the cell selection without cursor. */
bool FOdysseyAnimationRemovedCellSelectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    // The selection is shared with the editor: the removal also releases the garbage objects left selected before the test, which are released first not to be counted.
    OdysseyLayerStackSelection::DeselectGarbageObjects();
    USelection* const Selection = OdysseyLayerStackSelection::Get();
    const UTypedElementSelectionSet* const SelectionSet = Selection->GetElementSelectionSet();
    const int32 NumElementsBefore = SelectionSet->GetNumSelectedElements();
    const FCellInEachOfTwoLayers Fixture;
    FScopedAnimationSelection::Select({Fixture.Second});

    Fixture.SecondLayer->RemoveCell(Fixture.Second);
    const TArray<UOdysseyAnimationCell*> SelectedCells = OdysseyAnimationCellsSelection::GetSelectedCells(nullptr);
    UOdysseyAnimationCell* const Cursor = OdysseyAnimationCellsSelection::GetCellSelectionCursor();
    const int32 NumElementsAfter = SelectionSet->GetNumSelectedElements();
    TestTrue(TEXT("Removed cells leave selection"), SelectedCells.IsEmpty());
    TestNull(TEXT("Removed cells leave cursor"), Cursor);
    TestEqual(TEXT("Removed garbage cells release their selection element"), NumElementsAfter, NumElementsBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationGarbageSelectionTest, "Odyssey.Animation.Editor.GarbageSelection",
    Odyssey::AnimationEditorTests::Flags)

/** Collects a selected object marked as garbage, which USelection can neither report nor deselect, and checks the selection releases it first. */
bool FOdysseyAnimationGarbageSelectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    // The selection is shared with the editor: the collection also releases the garbage objects left selected before the test, which are released first not to be counted.
    OdysseyLayerStackSelection::DeselectGarbageObjects();
    UTypedElementSelectionSet* SelectionSet = OdysseyLayerStackSelection::Get()->GetElementSelectionSet();
    const int32 NumElementsBefore = SelectionSet->GetNumSelectedElements();
    UOdysseyAnimationCell* Cell = NewObject<UOdysseyAnimationCellImageStagger>(GetTransientPackage());
    FScopedAnimationSelection::Select({Cell});
    TestEqual(TEXT("Selected cell becomes cursor"), OdysseyAnimationCellsSelection::GetCellSelectionCursor(), Cell);

    Cell->MarkAsGarbage();
    TestTrue(TEXT("Garbage cell is hidden from USelection"), OdysseyAnimationCellsSelection::GetSelectedCells(nullptr).IsEmpty());
    TestEqual(TEXT("Garbage cell is still held by the selection set"), SelectionSet->GetNumSelectedElements(), NumElementsBefore + 1);

    /** The engine destroys the element of the collected cell at the end of the frame; it must not be referenced anymore by then. */
    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
    TestEqual(TEXT("Garbage collection releases the garbage cell selection"), SelectionSet->GetNumSelectedElements(), NumElementsBefore);
    TestNull(TEXT("Garbage collection clears the cell cursor"), OdysseyAnimationCellsSelection::GetCellSelectionCursor());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerShortcutsActivationTest, "Odyssey.Animation.Editor.LayerShortcuts.ActivationAffectsSelectedLayers",
    Odyssey::AnimationEditorTests::Flags)

/** The lighttable activation command, mapped by the shortcuts, activates the lighttable of the selected layers, and of no other layer. */
bool FOdysseyAnimationLayerShortcutsActivationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FShortcutLayers Layers;
    UOdysseyLayerStack* const Stack = Layers.Stack;
    FOdysseyAnimationLayerStackGlobalShortcuts Shortcuts{TAttribute<UOdysseyLayerStack*>(Stack)};
    const TSharedRef<FUICommandList> Commands = MakeShared<FUICommandList>();
    Shortcuts.MapActionsToCommandList(Commands);
    const FOdysseyAnimationLayerStackEditorCommands& AnimationCommands = FOdysseyAnimationLayerStackEditorCommands::Get();
    const TSharedRef<FUICommandInfo> ActivateCommand = AnimationCommands.ActivateLayerLighttable.ToSharedRef();

    const bool bExecuted = Commands->ExecuteAction(ActivateCommand);
    const bool bFirstActivated = IsLighttableActivated(Layers.First);
    const bool bSecondActivated = IsLighttableActivated(Layers.Second);
    const bool bUnselectedActivated = IsLighttableActivated(Layers.Unselected);
    TestTrue(TEXT("Execute mapped lighttable activation"), bExecuted);
    TestTrue(TEXT("Activation affects the first selected layer"), bFirstActivated);
    TestTrue(TEXT("Activation affects the second selected layer"), bSecondActivated);
    TestFalse(TEXT("Unselected layer stays unchanged"), bUnselectedActivated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerShortcutsToggleTest, "Odyssey.Animation.Editor.LayerShortcuts.ToggleFollowsCurrentLayer",
    Odyssey::AnimationEditorTests::Flags)

/** The lighttable toggle command, mapped by the shortcuts with no focused layer, gives the selected layers the opposite of the state of the current layer. */
bool FOdysseyAnimationLayerShortcutsToggleTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FShortcutLayers Layers;
    // The current layer, First, is activated: the toggle deactivates the selected layers.
    ActivateLighttable(Layers.First);
    ActivateLighttable(Layers.Second);
    UOdysseyLayerStack* const Stack = Layers.Stack;
    FOdysseyAnimationLayerStackGlobalShortcuts Shortcuts{TAttribute<UOdysseyLayerStack*>(Stack)};
    const TSharedRef<FUICommandList> Commands = MakeShared<FUICommandList>();
    Shortcuts.MapActionsToCommandList(Commands);
    const FOdysseyAnimationLayerStackEditorCommands& AnimationCommands = FOdysseyAnimationLayerStackEditorCommands::Get();
    const TSharedRef<FUICommandInfo> ToggleCommand = AnimationCommands.ToggleLayerLighttable.ToSharedRef();

    const bool bExecuted = Commands->ExecuteAction(ToggleCommand);
    const bool bFirstActivated = IsLighttableActivated(Layers.First);
    const bool bSecondActivated = IsLighttableActivated(Layers.Second);
    TestTrue(TEXT("Execute mapped lighttable toggle"), bExecuted);
    TestFalse(TEXT("Toggle follows the current layer: the first selected layer is deactivated"), bFirstActivated);
    TestFalse(TEXT("Toggle follows the current layer: the second selected layer is deactivated"), bSecondActivated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerShortcutsFocusedActivationTest, "Odyssey.Animation.Editor.LayerShortcuts.FocusedLayerOutsideSelectionIsActivated",
    Odyssey::AnimationEditorTests::Flags)

/** With a focused layer that is not selected, the lighttable activation activates the lighttable of the focused layer only. */
bool FOdysseyAnimationLayerShortcutsFocusedActivationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FShortcutLayers Layers;
    UOdysseyLayerStack* const Stack = Layers.Stack;
    UOdysseyAnimationLayer* const Focused = Layers.Unselected;
    const TAttribute<UOdysseyLayer*> FocusedAttribute = TAttribute<UOdysseyLayer*>::CreateLambda([Focused]() -> UOdysseyLayer*
    {
        return Focused;
    });
    FOdysseyAnimationLayerStackGlobalShortcuts FocusedShortcuts(TAttribute<UOdysseyLayerStack*>(Stack), FocusedAttribute);

    FocusedShortcuts.Action_ActivateLayerLighttable();
    const bool bFocusedActivated = IsLighttableActivated(Focused);
    const bool bFirstActivated = IsLighttableActivated(Layers.First);
    const bool bSecondActivated = IsLighttableActivated(Layers.Second);
    TestTrue(TEXT("Focused layer outside selection is activated"), bFocusedActivated);
    TestFalse(TEXT("Focus preserves the first selected layer"), bFirstActivated);
    TestFalse(TEXT("Focus preserves the second selected layer"), bSecondActivated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerShortcutsFocusedInactivationTest, "Odyssey.Animation.Editor.LayerShortcuts.InactivationDeactivatesFocusedLayer",
    Odyssey::AnimationEditorTests::Flags)

/** With a focused layer that is not selected, the lighttable inactivation deactivates the activated lighttable of the focused layer. */
bool FOdysseyAnimationLayerShortcutsFocusedInactivationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FShortcutLayers Layers;
    UOdysseyLayerStack* const Stack = Layers.Stack;
    UOdysseyAnimationLayer* const Focused = Layers.Unselected;
    ActivateLighttable(Focused);
    const TAttribute<UOdysseyLayer*> FocusedAttribute = TAttribute<UOdysseyLayer*>::CreateLambda([Focused]() -> UOdysseyLayer*
    {
        return Focused;
    });
    FOdysseyAnimationLayerStackGlobalShortcuts FocusedShortcuts(TAttribute<UOdysseyLayerStack*>(Stack), FocusedAttribute);

    FocusedShortcuts.Action_InactivateLayerLighttable();
    const bool bFocusedActivated = IsLighttableActivated(Focused);
    TestFalse(TEXT("Focused layer is deactivated"), bFocusedActivated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerShortcutsMissingStackTest, "Odyssey.Animation.Editor.LayerShortcuts.MissingStackChangesNoLayer",
    Odyssey::AnimationEditorTests::Flags)

/** Shortcuts without layer stack change no layer: the lighttable activation and toggle leave the selected layers as they are. */
bool FOdysseyAnimationLayerShortcutsMissingStackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FShortcutLayers Layers;
    FOdysseyAnimationLayerStackGlobalShortcuts EmptyShortcuts{TAttribute<UOdysseyLayerStack*>(nullptr)};

    EmptyShortcuts.Action_ActivateLayerLighttable();
    EmptyShortcuts.Action_ToggleLayerLighttable();
    const bool bFirstActivated = IsLighttableActivated(Layers.First);
    const bool bSecondActivated = IsLighttableActivated(Layers.Second);
    TestFalse(TEXT("Missing stack changes no layer: the first selected layer stays deactivated"), bFirstActivated);
    TestFalse(TEXT("Missing stack changes no layer: the second selected layer stays deactivated"), bSecondActivated);
    return true;
}
#endif
