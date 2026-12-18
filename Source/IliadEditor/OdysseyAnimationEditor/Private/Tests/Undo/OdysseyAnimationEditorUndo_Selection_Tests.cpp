// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "ScopedTransaction.h"

#include "OdysseyAnimationCell.h"
#include "OdysseyAnimationCellsSelection.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** Undoing and redoing a recorded change of the selected cell of an animation restores the selection and its cursor. */
namespace Odyssey::AnimationEditorUndoSelectionTests
{
using Odyssey::AnimationEditorTests::FCellInEachOfTwoLayers;
using Odyssey::AnimationEditorTests::FScopedAnimationSelection;

/** Replaces a selected cell by another one in a transaction that records the change of selection, as the editor does. */
void SelectInTransaction(const TNotNull<UOdysseyAnimationCell*> OldCell, const TNotNull<UOdysseyAnimationCell*> NewCell)
{
    UOdysseyAnimationCell* const OldSelectedCell = OldCell;
    UOdysseyAnimationCell* const NewSelectedCell = NewCell;
    const FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationSelectionTests", "Selection", "Change cell selection"));
    FScopedAnimationSelection::Select({NewSelectedCell});
    OdysseyAnimationCellsSelection::RegisterUndo({OldSelectedCell}, {NewSelectedCell});
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellSelectionUndoTest, "Odyssey.Animation.Editor.CellSelection.UndoRestoresSelection",
    Odyssey::AnimationEditorTests::Flags)

/** Undoing a recorded change of the selected cell selects the cell of before again, and makes it the cursor. */
bool FOdysseyAnimationCellSelectionUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FCellInEachOfTwoLayers Fixture;
    FScopedAnimationSelection::Select({Fixture.First});
    // Keep the user's transaction history intact by exercising a separate transaction buffer.
    Odyssey::AnimationEditorTests::FScopedTestTransactionBuffer TransactionBuffer;
    SelectInTransaction(Fixture.First, Fixture.Second);

    const bool bUndone = GEditor->UndoTransaction();
    const TArray<UOdysseyAnimationCell*> SelectedCells = OdysseyAnimationCellsSelection::GetSelectedCells(nullptr);
    const TArray<UOdysseyAnimationCell*> ExpectedCells = {Fixture.First};
    UOdysseyAnimationCell* const Cursor = OdysseyAnimationCellsSelection::GetCellSelectionCursor();
    TestTrue(TEXT("Undo cell selection"), bUndone);
    TestTrue(TEXT("Undo restores the first cell"), SelectedCells == ExpectedCells);
    TestEqual(TEXT("Undo restores the cursor"), Cursor, Fixture.First);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellSelectionRedoTest, "Odyssey.Animation.Editor.CellSelection.RedoRestoresCursor",
    Odyssey::AnimationEditorTests::Flags)

/** Redoing an undone change of the selected cell makes the cell the change selected the cursor again. */
bool FOdysseyAnimationCellSelectionRedoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoSelectionTests;
    FScopedAnimationSelection RestoreSelection;
    const FCellInEachOfTwoLayers Fixture;
    FScopedAnimationSelection::Select({Fixture.First});
    // Keep the user's transaction history intact by exercising a separate transaction buffer.
    Odyssey::AnimationEditorTests::FScopedTestTransactionBuffer TransactionBuffer;
    SelectInTransaction(Fixture.First, Fixture.Second);
    const bool bUndone = GEditor->UndoTransaction();
    if (!bUndone)
    {
        AddError(TEXT("The change of the selected cell cannot be undone: there is nothing to redo."));
        return false;
    }

    const bool bRedone = GEditor->RedoTransaction();
    UOdysseyAnimationCell* const Cursor = OdysseyAnimationCellsSelection::GetCellSelectionCursor();
    TestTrue(TEXT("Redo cell selection"), bRedone);
    TestEqual(TEXT("Redo restores the cursor"), Cursor, Fixture.Second);
    return true;
}
#endif
