// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Editor/Transactor.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorContent.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorLayer.h"
#include "Tests/OdysseyTextureTestUtils.h"
#include "Undo/OdysseyVectorUndoSceneClear.h"

namespace Odyssey::TextureUndoVectorTests
{
using TextureTests::AddVectorLayer;
using TextureTests::CheckUniform;
using TextureTests::FScopedTestTransactionBuffer;
using TextureTests::Fill;
using TextureTests::GetLayerStack;
using TextureTests::Linear;
using TextureTests::MakeTexture;
using TextureTests::ReadNode;
using TextureTests::SetSceneColor;
using TextureTests::Tolerance;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Clears the scene as an undoable vector edit, as the clear of a vector cell does. Needs a transaction. */
void ClearScene(UOdysseyTextureLayerImageVector* Layer)
{
    FOdysseyVectorCell* Cell = Layer->GetVectorCell().Get();
    GUndo->StoreUndo(GEditor, MakeUnique<FOdysseyVectorUndoSceneClear>(Cell->GetScene()));
    Cell->SetScene(new FOdysseyVectorGroupPaint(TEXT("Scene")));
    Cell->GetLayer()->RequestRedraw(Cell, 0);
    Cell->GetLayer()->Update(FOdysseyVectorObject::UPDATE_PAINTGROUPS);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorDisplayOptionsUndoTest, "Odyssey.Texture.Vector.DisplayOptionsRecordNoUndo", Odyssey::TextureUndoVectorTests::Flags)

/** The wireframe and colored flags are display options: toggling them within a transaction records nothing to undo. */
bool FOdysseyTextureVectorDisplayOptionsUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoVectorTests;
    const FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(TransientPackage, false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    // The scene is rendered, as the display options of a displayed layer are toggled.
    ReadNode(Layer);

    UTransactor* const Transactor = GEditor->Trans;
    const int32 QueueLength = Transactor->GetQueueLength();
    const int32 UndoCount = Transactor->GetUndoCount();
    const int32 DoneTransactions = QueueLength - UndoCount;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerVectorTests", "Flags", "Toggle the display options"));
        Layer->SetIsWireframe(true);
        Layer->SetIsColored(false);
    }
    const int32 QueueLengthAfterToggles = Transactor->GetQueueLength();
    const int32 UndoCountAfterToggles = Transactor->GetUndoCount();
    const int32 DoneTransactionsAfterToggles = QueueLengthAfterToggles - UndoCountAfterToggles;
    TestEqual(TEXT("Toggling the display options adds nothing to the undo history"), DoneTransactionsAfterToggles, DoneTransactions);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorUndoTest, "Odyssey.Texture.Vector.Undo", Odyssey::TextureUndoVectorTests::Flags)

/**
 * Undoing a vector edit shows the previous render, whether the edit was displayed after its transaction,
 * or within it. The tiles are not recorded in the transaction: the undo redraws the scene.
 */
bool FOdysseyTextureVectorUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoVectorTests;
    // This test records into the transaction buffer of the editor, not into a FScopedTestTransactionBuffer: the undo of
    // a vector edit redraws through FOdysseyUndoDelegates, which stays bound to the buffer it first saw.
    const float Precision = Tolerance(false);
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniform(*this, TEXT("The scene is rendered"), ReadNode(Layer), Linear(Fill, false), Precision);

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerVectorTests", "Clear", "Clear the scene"));
        ClearScene(Layer);
    }
    CheckUniform(*this, TEXT("The cleared scene renders nothing"), ReadNode(Layer), FLinearColor::Transparent, Precision);
    TestTrue(TEXT("Undo the clear"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The undone clear shows the previous render"), ReadNode(Layer), Linear(Fill, false), Precision);
    TestTrue(TEXT("Redo the clear"), GEditor->RedoTransaction());
    CheckUniform(*this, TEXT("The redone clear renders nothing"), ReadNode(Layer), FLinearColor::Transparent, Precision);
    TestTrue(TEXT("Undo the clear again"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The clear undone again shows the previous render"), ReadNode(Layer), Linear(Fill, false), Precision);

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerVectorTests", "ClearDisplayed", "Clear and display the scene"));
        ClearScene(Layer);
        CheckUniform(*this, TEXT("The clear displayed within its transaction renders nothing"), ReadNode(Layer), FLinearColor::Transparent, Precision);
    }
    const FTransaction* Displayed = GEditor->Trans->GetTransaction(GEditor->Trans->GetQueueLength() - 1);
    if (TestNotNull(TEXT("The displayed clear is in the undo history"), Displayed))
    {
        TestFalse(TEXT("The transaction does not record the tiles"), Displayed->ContainsObject(Layer->GetVectorContent().GetTiledImage()));
    }
    TestTrue(TEXT("Undo the displayed clear"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The undone displayed clear shows the previous render"), ReadNode(Layer), Linear(Fill, false), Precision);
    return true;
}

#endif
