// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPaintEngine.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"

#include "OdysseyBlendParameters.h"
#include "OdysseyRasterContent.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::PaintEngineUndoTests
{
using Odyssey::PainterEditorTests::EEncoding;
using namespace Odyssey::PainterEditorTests::PaintEngine;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineCommitUndoTest, "Odyssey.PainterEditor.PaintEngine.CommitIsUndoable", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineCommitUndoTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, a committed stroke is one undoable change: an undo restores the tiles. What a commit writes and ends is
 * tested by Odyssey.PainterEditor.PaintEngine.CommitWritesStrokeIntoTiles.
 */
bool FOdysseyPaintEngineCommitUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineUndoTests;
    // First local: the paint engines unbind from the transaction buffer they find when they are destroyed.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> Edit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!Edit.IsSet())
    {
        return false;
    }

    bool bCommitted = false;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "Commit", "Paint stroke"));
        bCommitted = Engine.Commit(Blend);
    }
    if (!TestTrue(TEXT("Commit the stroke"), bCommitted))
    {
        Engine.EndEdit();
        return false;
    }

    const TArray<FLinearColor> ExpectedStroke = MakeStrokeImage(Test.Size, Red);
    const TArray<FLinearColor> CommittedStroke = RenderCommitted(Test);
    const float CommittedDifference = MaxDifference(ExpectedStroke, CommittedStroke);
    if (!TestTrue(TEXT("The tiles hold the stroke and keep the pixels outside it"), CommittedDifference <= Tolerance))
    {
        Engine.EndEdit();
        return false;
    }

    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the stroke"), bUndone);
    const TArray<FLinearColor> ExpectedUndone = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> CommittedUndone = RenderCommitted(Test);
    const float UndoneDifference = MaxDifference(ExpectedUndone, CommittedUndone);
    TestTrue(TEXT("Undo restores the tiles"), UndoneDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineUndoOtherTextureTest, "Odyssey.PainterEditor.PaintEngine.UndoOfOtherTextureReleasesEdit", Odyssey::PainterEditorTests::TestFlags)
/**
 * An undo during a stroke releases the edit before it applies, even when it restores another texture and the stroke is not
 * composed yet: the stroke is not committed.
 */
bool FOdysseyPaintEngineUndoOtherTextureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineUndoTests;
    // First local: the paint engines unbind from the transaction buffer they find when they are destroyed.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FTestLayer Unrelated = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine UnrelatedEngine;
    FOdysseyRasterContent& UnrelatedContent = Unrelated.Layer->GetRasterContent();
    const bool bBegunUnrelated = BeginEdit(UnrelatedEngine, UnrelatedContent, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of another texture"), bBegunUnrelated))
    {
        return false;
    }

    PaintStroke(UnrelatedEngine);
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "Unrelated", "Paint another texture"));
        const bool bCommittedUnrelated = UnrelatedEngine.Commit(Blend);
        TestTrue(TEXT("Commit the stroke of the other texture"), bCommittedUnrelated);
    }
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    // The stroke is painted, not composed: the paint engine is not updated before the undo.
    PaintStroke(Engine);
    const bool bShownBeforeUndo = IsShown(Test.Layer);
    TestTrue(TEXT("The edit is shown before the undo"), bShownBeforeUndo);
    const bool bUndoneUnrelated = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the stroke of the other texture"), bUndoneUnrelated);
    const bool bEditAfterUnrelated = Engine.HasEdit();
    TestFalse(TEXT("An undo releases the edit, even of another texture"), bEditAfterUnrelated);
    const bool bShownAfterUnrelated = IsShown(Test.Layer);
    TestFalse(TEXT("An undo of another texture stops showing the edit"), bShownAfterUnrelated);
    const TArray<FLinearColor> ExpectedBackground = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> CommittedAfterUnrelated = RenderCommitted(Test);
    const float AfterUnrelatedDifference = MaxDifference(ExpectedBackground, CommittedAfterUnrelated);
    TestTrue(TEXT("The released stroke is not committed"), AfterUnrelatedDifference <= Tolerance);
    Engine.EndEdit();
    UnrelatedEngine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineUndoEditedLayerTest, "Odyssey.PainterEditor.PaintEngine.UndoOfEditedLayerReleasesEdit", Odyssey::PainterEditorTests::TestFlags)
/**
 * An undo of a committed stroke of a layer, while the next stroke of the layer shows, releases the edit of the next stroke
 * before it applies: the tiles are restored and the views show them without the next stroke.
 */
bool FOdysseyPaintEngineUndoEditedLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineUndoTests;
    // First local: the paint engines unbind from the transaction buffer they find when they are destroyed.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegunFirst = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegunFirst))
    {
        return false;
    }

    PaintStroke(Engine);
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "First", "Paint stroke"));
        const bool bCommittedFirst = Engine.Commit(Blend);
        TestTrue(TEXT("Commit the first stroke"), bCommittedFirst);
    }
    const TArray<FLinearColor> ExpectedFirst = MakeStrokeImage(Test.Size, Red);
    const TArray<FLinearColor> CommittedFirst = RenderCommitted(Test);
    const float FirstDifference = MaxDifference(ExpectedFirst, CommittedFirst);
    TestTrue(TEXT("The tiles hold the first stroke"), FirstDifference <= Tolerance);
    const bool bBegunNext = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint the next stroke into an edit of the layer"), bBegunNext))
    {
        return false;
    }

    PaintRect(Engine, FIntRect(40, 40, 50, 50), FColor::Green);
    Engine.Update(Blend);
    const bool bShownBeforeUndo = IsShown(Test.Layer);
    TestTrue(TEXT("The next stroke is shown before the undo"), bShownBeforeUndo);
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the first stroke"), bUndone);
    const bool bEditAfterUndo = Engine.HasEdit();
    TestFalse(TEXT("An undo releases the edit of the next stroke"), bEditAfterUndo);
    const bool bShownAfterUndo = IsShown(Test.Layer);
    TestFalse(TEXT("An undo stops showing the edit of the next stroke"), bShownAfterUndo);
    const TArray<FLinearColor> ExpectedBackground = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> CommittedUndone = RenderCommitted(Test);
    const float CommittedUndoneDifference = MaxDifference(ExpectedBackground, CommittedUndone);
    TestTrue(TEXT("The undo restores the tiles"), CommittedUndoneDifference <= Tolerance);
    const TArray<FLinearColor> ShownUndone = RenderShown(Test);
    const float ShownUndoneDifference = MaxDifference(ExpectedBackground, ShownUndone);
    TestTrue(TEXT("The views show the content without the released stroke"), ShownUndoneDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

#endif
