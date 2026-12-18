// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorRasterSelection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "ScopedTransaction.h"
#include "UObject/StrongObjectPtr.h"

#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::RasterSelectionUndoTests
{
using namespace Odyssey::PainterEditorTests::Selection;

/** Adds the polygon to a selection within a transaction of its own. */
void AddPolygonInTransaction(TNotNull<UOdysseyPainterEditorRasterSelection*> Selection)
{
    const FScopedTransaction Transaction(NSLOCTEXT("OdysseyRasterSelectionTests", "Add", "Select"));
    Selection->Add(MakePolygon());
}

/** Inverts a selection within a transaction of its own. */
void InvertInTransaction(TNotNull<UOdysseyPainterEditorRasterSelection*> Selection)
{
    const FScopedTransaction Transaction(NSLOCTEXT("OdysseyRasterSelectionTests", "Invert", "Invert selection"));
    Selection->Invert();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionUndoOfAddEmptiesMaskTest, "Odyssey.PainterEditor.RasterSelection.UndoOfAddEmptiesMask", Odyssey::PainterEditorTests::TestFlags)
/** Undoing the addition of a polygon to a new selection leaves a mask that selects no pixel. */
bool FOdysseyRasterSelectionUndoOfAddEmptiesMaskTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionUndoTests;
    // First local: the selection records into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    const TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask"), Mask.IsValid()))
    {
        return false;
    }
    AddPolygonInTransaction(Selection.Get());
    if (!TestFalse(TEXT("The selection holds the polygon"), Selection->IsEmpty()))
    {
        return false;
    }
    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the selection"), bUndone))
    {
        return false;
    }
    TestTrue(TEXT("Undo empties the selection"), Selection->IsEmpty());
    const TSharedPtr<::ULIS::FBlock> UndoneMask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask after the undo"), UndoneMask.IsValid()))
    {
        return false;
    }
    const int32 WrongPixels = CountWrongMaskPixels(*this, *UndoneMask, &SelectsNothing);
    TestEqual(TEXT("Undo clears the mask"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionMaskKeepsIdentityThroughUndoTest, "Odyssey.PainterEditor.RasterSelection.MaskKeepsIdentityThroughUndo", Odyssey::PainterEditorTests::TestFlags)
/** An undo updates the mask in place: the block that the tools hold stays the mask of the selection. */
bool FOdysseyRasterSelectionMaskKeepsIdentityThroughUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionUndoTests;
    // First local: the selection records into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    const TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask"), Mask.IsValid()))
    {
        return false;
    }
    AddPolygonInTransaction(Selection.Get());
    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the selection"), bUndone))
    {
        return false;
    }
    const TSharedPtr<::ULIS::FBlock> UndoneMask = Selection->GetBlock();
    TestTrue(TEXT("The mask keeps its identity, which tools hold"), UndoneMask == Mask);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionRedoOfAddRestoresMaskTest, "Odyssey.PainterEditor.RasterSelection.RedoOfAddRestoresMask", Odyssey::PainterEditorTests::TestFlags)
/** Redoing the undone addition of a polygon selects the pixels of the polygon again, and no other pixel. */
bool FOdysseyRasterSelectionRedoOfAddRestoresMaskTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionUndoTests;
    // First local: the selection records into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    AddPolygonInTransaction(Selection.Get());
    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the selection"), bUndone))
    {
        return false;
    }

    if (!TestTrue(TEXT("Undo empties the selection"), Selection->IsEmpty()))
    {
        return false;
    }
    const bool bRedone = GEditor->RedoTransaction();
    if (!TestTrue(TEXT("Redo the selection"), bRedone))
    {
        return false;
    }
    TestFalse(TEXT("Redo restores the selection"), Selection->IsEmpty());
    const TSharedPtr<::ULIS::FBlock> RedoneMask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask"), RedoneMask.IsValid()))
    {
        return false;
    }
    const int32 WrongPixels = CountWrongMaskPixels(*this, *RedoneMask, &SelectsPolygon);
    TestEqual(TEXT("Redo restores the mask"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterSelectionUndoOfInvertRestoresSelectionTest, "Odyssey.PainterEditor.RasterSelection.UndoOfInvertRestoresSelection", Odyssey::PainterEditorTests::TestFlags)
/** Undoing the inversion of a selection selects the pixels it held before the inversion again, and no other pixel. */
bool FOdysseyRasterSelectionUndoOfInvertRestoresSelectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterSelectionUndoTests;
    // First local: the selection records into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    // The polygon is added outside any transaction: the inversion is the only step of the undo history.
    const TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakePolygonSelection();
    InvertInTransaction(Selection.Get());
    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the inversion"), bUndone))
    {
        return false;
    }
    const TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!TestTrue(TEXT("The selection has a mask"), Mask.IsValid()))
    {
        return false;
    }
    const int32 WrongPixels = CountWrongMaskPixels(*this, *Mask, &SelectsPolygon);
    TestEqual(TEXT("Undone inversion"), WrongPixels, 0);
    return true;
}

#endif
