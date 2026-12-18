// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Editor/Transactor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageVector.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorContent.h"
#include "OdysseyVectorLayer.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** Undoing and redoing the clear of a vector cell, and a change of the cells of a vector layer, restore what the animation shows. */
namespace Odyssey::AnimationEditorUndoVectorTests
{
using Odyssey::AnimationEditorTests::CheckUniform;
using Odyssey::AnimationEditorTests::FirstVectorCell;
using Odyssey::AnimationEditorTests::MakeAnimation;
using Odyssey::AnimationEditorTests::MakeVectorAnimation;
using Odyssey::AnimationEditorTests::Render;
using Odyssey::AnimationEditorTests::VectorFill;
using Odyssey::AnimationEditorTests::VectorLinear;
using Odyssey::AnimationEditorTests::VectorTolerance;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorUndoClearAfterTransactionTest, "Odyssey.Animation.Vector.UndoClear.DisplayedAfterTransaction", Odyssey::AnimationEditorTests::Flags)

/**
 * Undoing the clear of a vector cell displayed after its transaction shows the previous render, and redoing it renders nothing again.
 * Recorded in the transaction buffer of the editor: the undo of a scene redraws it through FOdysseyUndoDelegates,
 * which only follows the buffer the editor had when it was first used.
 */
bool FOdysseyAnimationVectorUndoClearAfterTransactionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = VectorTolerance(Format);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const Cell = FirstVectorCell(NewAnimation);
    const TArray<FLinearColor> Rendered = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The scene is rendered"), Rendered, ExpectedFill, Precision);

    {
        // The clear is undoable within a transaction.
        const FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "Clear", "Clear the cell"));
        Cell->Clear();
    }
    const TArray<FLinearColor> Cleared = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The cleared cell renders nothing"), Cleared, FLinearColor::Transparent, Precision);
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the clear"), bUndone);
    const TArray<FLinearColor> Undone = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The undone clear shows the previous render"), Undone, ExpectedFill, Precision);
    const bool bRedone = GEditor->RedoTransaction();
    TestTrue(TEXT("Redo the clear"), bRedone);
    const TArray<FLinearColor> Redone = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The redone clear renders nothing"), Redone, FLinearColor::Transparent, Precision);
    const bool bUndoneAgain = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the clear again"), bUndoneAgain);
    const TArray<FLinearColor> UndoneAgain = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The clear undone again shows the previous render"), UndoneAgain, ExpectedFill, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorUndoClearWithinTransactionTest, "Odyssey.Animation.Vector.UndoClear.DisplayedWithinTransaction", Odyssey::AnimationEditorTests::Flags)

/**
 * Undoing the clear of a vector cell displayed within its transaction shows the previous render: the tiles are not recorded
 * in the transaction, the undo redraws the scene.
 * Recorded in the transaction buffer of the editor: the undo of a scene redraws it through FOdysseyUndoDelegates,
 * which only follows the buffer the editor had when it was first used.
 */
bool FOdysseyAnimationVectorUndoClearWithinTransactionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = VectorTolerance(Format);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, VectorFill);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const Cell = FirstVectorCell(NewAnimation);
    // The tiles of the render exist before the transaction: it could record them.
    const TArray<FLinearColor> Rendered = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The scene is rendered"), Rendered, ExpectedFill, Precision);

    {
        const FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "ClearDisplayed", "Clear and display the cell"));
        Cell->Clear();
        const TArray<FLinearColor> Cleared = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
        CheckUniform(*this, TEXT("The clear displayed within its transaction renders nothing"), Cleared, FLinearColor::Transparent, Precision);
    }
    // The transaction just closed is the last of the queue of the editor.
    const UTransactor* const Transactor = GEditor->Trans;
    const int32 QueueLength = Transactor->GetQueueLength();
    const FTransaction* const Displayed = Transactor->GetTransaction(QueueLength - 1);
    const FOdysseyVectorContent& DisplayedContent = Cell->GetVectorContent();
    const UOdysseyTiledImage* const DisplayedImage = DisplayedContent.GetTiledImage();
    const bool bHasTransaction = TestNotNull(TEXT("The displayed clear is recorded in a transaction"), Displayed);
    const bool bHasImage = TestNotNull(TEXT("The displayed clear renders into a tiled image"), DisplayedImage);
    if (bHasTransaction && bHasImage)
    {
        const bool bRecordsTiles = Displayed->ContainsObject(DisplayedImage);
        TestFalse(TEXT("The transaction does not record the tiles"), bRecordsTiles);
    }
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the displayed clear"), bUndone);
    const TArray<FLinearColor> Undone = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The undone displayed clear shows the previous render"), Undone, ExpectedFill, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorUndoCellsTest, "Odyssey.Animation.Vector.UndoCells", Odyssey::AnimationEditorTests::Flags)

/**
 * Undoing a change of the cells of a vector layer, e.g. in the timeline, gives its vector layer the restored cells,
 * from which the inbetweens of the cells are drawn.
 */
bool FOdysseyAnimationVectorUndoCellsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoVectorTests;
    // The cells are restored by the transaction itself, which no vector undo of FOdysseyUndoDelegates joins: a private buffer records it.
    const Odyssey::AnimationEditorTests::FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8, LayerClass, CellClass);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* First = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayerImageVector* Layer = CastChecked<UOdysseyAnimationLayerImageVector>(First->GetLayer());
    TSharedPtr<FOdysseyVectorLayer> VectorLayer = Layer->GetVectorLayer();

    UOdysseyAnimationCellImageVector* Added = nullptr;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "AddCell", "Add a cell"));
        Layer->Modify();
        Added = Cast<UOdysseyAnimationCellImageVector>(Layer->AddCell(UOdysseyAnimationCellImageVector::StaticClass()));
    }
    if (!TestNotNull(TEXT("A vector cell is added"), Added))
    {
        return false;
    }
    TestTrue(TEXT("The vector layer holds the added cell"), VectorLayer->Contains(Added->GetVectorCell()));

    TestTrue(TEXT("Undo the added cell"), GEditor->UndoTransaction());
    TestEqual(TEXT("The layer holds its cell again"), Layer->GetCells().Num(), 1);
    TestFalse(TEXT("The vector layer no longer holds the removed cell"), VectorLayer->Contains(Added->GetVectorCell()));
    TestTrue(TEXT("The vector layer still holds the remaining cell"), VectorLayer->Contains(First->GetVectorCell()));

    TestTrue(TEXT("Redo the added cell"), GEditor->RedoTransaction());
    TestEqual(TEXT("The layer holds both cells"), Layer->GetCells().Num(), 2);
    TestTrue(TEXT("The vector layer holds the restored cell"), VectorLayer->Contains(Added->GetVectorCell()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorUndoCellsRevisionTest, "Odyssey.Animation.Vector.UndoCellsRevisesLayer", Odyssey::AnimationEditorTests::Flags)

/** Undoing a cell added to a vector layer may change the inbetweens of the other cells, as adding it did: the layer takes a new revision. */
bool FOdysseyAnimationVectorUndoCellsRevisionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorUndoVectorTests;
    // The cells are restored by the transaction itself, which no vector undo of FOdysseyUndoDelegates joins: a private buffer records it.
    const Odyssey::AnimationEditorTests::FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8, LayerClass, CellClass);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const First = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayer* const Layer = First->GetLayer();
    {
        const FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "AddCellToUndo", "Add a cell"));
        Layer->Modify();
        Layer->AddCell(CellClass);
    }
    const FOdysseyRenderingCompositionEntry Before = Layer->GetRenderingCompositionEntry();

    const bool bUndone = GEditor->UndoTransaction();

    TestTrue(TEXT("Undo the added cell"), bUndone);
    const FOdysseyRenderingCompositionEntry After = Layer->GetRenderingCompositionEntry();
    TestFalse(TEXT("The revision of the layer is kept"), After == Before);
    return true;
}
#endif
