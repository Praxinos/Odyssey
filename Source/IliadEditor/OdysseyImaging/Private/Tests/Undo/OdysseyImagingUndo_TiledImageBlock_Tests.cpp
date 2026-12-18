// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTiledImageBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyTiledImage.h"
#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::ImagingUndoTiledImageBlockTests
{
using Odyssey::ImagingTests::CheckBlock;
using Odyssey::ImagingTests::MakeEmptyImage;
using Odyssey::ImagingTests::MakePatternBlock;
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockUndoTest, "Odyssey.Imaging.TiledImage.Block.NativeUndo", Odyssey::ImagingUndoTiledImageBlockTests::TestFlags)
/** A block copied within a transaction into an image created with RF_Transactional is undone and redone with the transaction. */
bool FOdysseyTiledImageBlockUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingUndoTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    if (!TestNotNull(TEXT("Editor"), GEditor))
    {
        return false;
    }
    TSharedPtr<::ULIS::FBlock> Before = MakePatternBlock(80, 48, ::ULIS::Format_RGBA8, 5);
    TSharedPtr<::ULIS::FBlock> After = MakePatternBlock(80, 48, ::ULIS::Format_RGBA8, 77);
    // The creator of the image makes its tiles undoable.
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>(GetTransientPackage(), NAME_None, RF_Transactional));
    Image->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    CopyFromBlock(*Image, *Before, FIntRect(0, 0, 80, 48), FIntPoint::ZeroValue);
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTiledImageBlockTests", "Edit", "Tiled image block edit"));
        // Only a part of the tiles change.
        CopyFromBlock(*Image, *After, FIntRect(0, 0, 40, 30), FIntPoint::ZeroValue);
    }
    const FIntRect Bounds(0, 0, 80, 48);

    TestTrue(TEXT("Undo"), GEditor->UndoTransaction());
    TSharedPtr<::ULIS::FBlock> Undone = CopyToBlock(*Image, Bounds, ::ULIS::Format_RGBA8);
    CheckBlock(*this, TEXT("After undo"), Undone.Get(), FIntPoint::ZeroValue, Before.Get(), FIntPoint::ZeroValue, Bounds.Size(), 0.0);

    TestTrue(TEXT("Redo"), GEditor->RedoTransaction());
    TSharedPtr<::ULIS::FBlock> Redone = CopyToBlock(*Image, Bounds, ::ULIS::Format_RGBA8);
    CheckBlock(*this, TEXT("After redo, edited part"), Redone.Get(), FIntPoint::ZeroValue, After.Get(), FIntPoint::ZeroValue, FIntPoint(40, 30), 0.0);
    CheckBlock(*this, TEXT("After redo, untouched part"), Redone.Get(), FIntPoint(40, 0), Before.Get(), FIntPoint(40, 0), FIntPoint(40, 48), 0.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTiledImageBlockNonTransactionalUndoTest, "Odyssey.Imaging.TiledImage.Block.NonTransactionalImageIsNotCapturedByUndo", Odyssey::ImagingUndoTiledImageBlockTests::TestFlags)
/**
 * An image created without RF_Transactional is not captured by a transaction: the undo of a transaction restoring a
 * transactional image edited in it leaves the block copied into the other image.
 */
bool FOdysseyTiledImageBlockNonTransactionalUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingUndoTiledImageBlockTests;
    using namespace Odyssey::TiledImage;
    if (!TestNotNull(TEXT("Editor"), GEditor))
    {
        return false;
    }

    const TSharedPtr<::ULIS::FBlock> Before = MakePatternBlock(80, 48, ::ULIS::Format_RGBA8, 5);
    const TSharedPtr<::ULIS::FBlock> After = MakePatternBlock(80, 48, ::ULIS::Format_RGBA8, 77);
    const FIntRect Bounds(0, 0, 80, 48);
    // Only a part of the tiles change.
    const FIntRect EditedRect(0, 0, 40, 30);
    // MakeEmptyImage() creates its image without RF_Transactional.
    const TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEmptyImage(EOdysseyTiledImageFormat::RGBA8);
    // A transaction recording no change is dropped, and the undo would then be the one of another transaction: the witness,
    // transactional and edited in the same transaction, proves that the undo is the one of this test.
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyTiledImage* const NewWitness = NewObject<UOdysseyTiledImage>(TransientPackage, NAME_None, RF_Transactional);
    const TStrongObjectPtr<UOdysseyTiledImage> Witness(NewWitness);
    Witness->Initialize(32, EOdysseyTiledImageFormat::RGBA8);
    const bool bImageFilled = CopyFromBlock(*Image, *Before, Bounds, FIntPoint::ZeroValue);
    if (!TestTrue(TEXT("Fill the image"), bImageFilled))
    {
        return false;
    }

    const bool bWitnessFilled = CopyFromBlock(*Witness, *Before, Bounds, FIntPoint::ZeroValue);
    if (!TestTrue(TEXT("Fill the witness"), bWitnessFilled))
    {
        return false;
    }

    bool bImageEdited = false;
    bool bWitnessEdited = false;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTiledImageBlockTests", "EditNonTransactional", "Tiled image block edit without undo"));
        bImageEdited = CopyFromBlock(*Image, *After, EditedRect, FIntPoint::ZeroValue);
        bWitnessEdited = CopyFromBlock(*Witness, *After, EditedRect, FIntPoint::ZeroValue);
    }

    if (!TestTrue(TEXT("Edit the image"), bImageEdited))
    {
        return false;
    }

    if (!TestTrue(TEXT("Edit the witness"), bWitnessEdited))
    {
        return false;
    }

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo"), bUndone))
    {
        return false;
    }

    const FIntPoint BoundsSize = Bounds.Size();
    const TSharedPtr<::ULIS::FBlock> WitnessPixels = CopyToBlock(*Witness, Bounds, ::ULIS::Format_RGBA8);
    const ::ULIS::FBlock* const BeforeBlock = Before.Get();
    if (!CheckBlock(*this, TEXT("The undo restores the transactional witness"), WitnessPixels.Get(), FIntPoint::ZeroValue, BeforeBlock, FIntPoint::ZeroValue, BoundsSize, 0.0))
    {
        return false;
    }

    const TSharedPtr<::ULIS::FBlock> ImagePixels = CopyToBlock(*Image, Bounds, ::ULIS::Format_RGBA8);
    const ::ULIS::FBlock* const ImageBlock = ImagePixels.Get();
    const FIntPoint EditedSize = EditedRect.Size();
    CheckBlock(*this, TEXT("The undo leaves the edited part"), ImageBlock, FIntPoint::ZeroValue, After.Get(), FIntPoint::ZeroValue, EditedSize, 0.0);
    CheckBlock(*this, TEXT("The undo leaves the part right of the edit"), ImageBlock, FIntPoint(40, 0), BeforeBlock, FIntPoint(40, 0), FIntPoint(40, 48), 0.0);
    CheckBlock(*this, TEXT("The undo leaves the part below the edit"), ImageBlock, FIntPoint(0, 30), BeforeBlock, FIntPoint(0, 30), FIntPoint(40, 18), 0.0);
    return true;
}

#endif
