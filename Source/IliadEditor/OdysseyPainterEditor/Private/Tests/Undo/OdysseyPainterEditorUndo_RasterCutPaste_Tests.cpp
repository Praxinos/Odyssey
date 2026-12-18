// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorRasterSelection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyMediaRaster.h"
#include "OdysseyPainterEditorAnimationSource.h"
#include "OdysseyPainterEditorTextureSource.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::RasterCutPasteUndoTests
{
using namespace Odyssey::PainterEditorTests::CutPaste;

/** The color of the square of the animation tests. */
const FColor Red(255, 0, 0, 255);
/** The square of the block that the animation tests paste and cut, away from the canvas origin. */
const FIntRect SquareRect(20, 10, 40, 30);

/** Returns the bounds of the selected pixels of the mask, scanned pixel by pixel. */
FIntRect MaskBounds(UOdysseyPainterEditorRasterSelection& Selection)
{
    FIntRect Bounds(MAX_int32, MAX_int32, MIN_int32, MIN_int32);
    TSharedPtr<::ULIS::FBlock> Mask = Selection.GetBlock();
    for (int32 Y = 0; Mask && Y < Mask->Height(); ++Y)
    {
        const float* Line = reinterpret_cast<const float*>(Mask->ScanlineBits(static_cast<uint16>(Y)));
        for (int32 X = 0; X < Mask->Width(); ++X)
        {
            if (Line[X] > 0.0f)
            {
                Bounds.Include(FIntPoint(X, Y));
                Bounds.Include(FIntPoint(X + 1, Y + 1));
            }
        }
    }
    return Bounds.Min.X <= Bounds.Max.X ? Bounds : FIntRect();
}

/** Returns the number of committed pixels that are not the background. */
int32 CountNonBackgroundPixels(FOdysseyRasterContent& Content)
{
    return CountWrongPixels(Content, [](FIntPoint) -> FColor
    {
        return Background;
    });
}

/**
 * Returns the number of committed pixels that are not cleared where the mask selects them, or not the background elsewhere;
 * the canvas pixel count (every pixel wrong) with a warning when the mask does not have the canvas size.
 */
int32 CountWrongPixelsAfterCut(FOdysseyRasterContent& Content, TNotNull<UOdysseyPainterEditorRasterSelection*> Selection)
{
    const TSharedPtr<::ULIS::FBlock> Mask = GetCanvasMask(Selection);
    if (!Mask)
    {
        return Width * Height;
    }
    return CountWrongPixels(Content, [&Mask](FIntPoint Position) -> FColor
    {
        if (IsMaskSelected(*Mask, Position))
        {
            return FColor(0, 0, 0, 0);
        }
        return Background;
    });
}

/**
 * Copies the pixels of the inner selection; null, with the failure added, when the selection does not hold its inner pixels
 * (a cut of an empty selection would change nothing) or the copy fails.
 */
TSharedPtr<::ULIS::FBlock> CopyInnerSelection(FAutomationTestBase& Test, TNotNull<UOdysseyPainterEditorRasterSelection*> Selection, FOdysseyRasterContent& Content)
{
    const FIntRect Selected = MaskBounds(*Selection);
    if (!Test.TestTrue(TEXT("The selection holds the inner pixels"), Selected.Contains(Inside)))
    {
        return nullptr;
    }
    TSharedPtr<::ULIS::FBlock> Copy = Selection->CopySelectedPixels(Content);
    Test.TestTrue(TEXT("The selected pixels are copied"), Copy.IsValid());
    return Copy;
}

/** Returns a new animation of the canvas size, in the transient package, with a current raster layer and its raster cell. */
[[nodiscard]] Odyssey::PainterEditorTests::FTestRasterAnimation MakeCanvasAnimation()
{
    UPackage* const TransientPackage = GetTransientPackage();
    return Odyssey::PainterEditorTests::MakeRasterAnimation(TransientPackage, FIntPoint(Width, Height));
}

/**
 * An animation of the canvas size with a current raster layer and its transparent raster cell, and the source of the painter
 * editor that edits it, its player showing the animation at the frame of the cell.
 */
struct FAnimationSourceFixture
{
    /** Creates the animation and its source. */
    FAnimationSourceFixture()
        : Test(MakeCanvasAnimation())
        , Animation(Test.Animation)
        , Source(Test.Animation)
    {
        UOdysseyAnimationPlayer* const Player = Source.GetAnimationPlayer();
        Player->SetAnimation(Test.Animation);
    }

    /** The objects of the animation, from MakeCanvasAnimation(). */
    const Odyssey::PainterEditorTests::FTestRasterAnimation Test;
    /** Keeps the animation alive for the test. */
    const TStrongObjectPtr<UOdysseyAnimation> Animation;
    /** The source that cuts and pastes in the animation. */
    FOdysseyPainterEditorAnimationSource Source;
};

/** Returns a new transparent BGRA8 block of the canvas size holding the opaque red square. */
[[nodiscard]] TSharedPtr<::ULIS::FBlock> MakeSquareBlock()
{
    TSharedPtr<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Width, Height, ::ULIS::Format_BGRA8);
    FMemory::Memzero(Block->Bits(), Block->BytesTotal());
    Odyssey::PainterEditorTests::FillBlockRect(*Block, SquareRect, Red);
    return Block;
}

/** Returns the raster content that the source edits, of its current layer at its current frame; null when there is none. */
TSharedPtr<FOdysseyRasterContent> GetCurrentContent(FOdysseyPainterEditorAnimationSource& Source)
{
    FOdysseyMediaProvider MediaProvider = Source.GetCurrentMediaProvider();
    if (!MediaProvider.HasMedia<FOdysseyMediaRaster>())
    {
        return nullptr;
    }
    const TArray<TSharedPtr<FOdysseyMediaRaster>> Medias = MediaProvider.GetOrCreateMedias<FOdysseyMediaRaster>();
    if (Medias.IsEmpty())
    {
        return nullptr;
    }
    return Medias[0]->GetContent();
}

/** Returns the number of committed pixels that are not red in the square, or not transparent elsewhere. */
int32 CountWrongPixelsOfSquare(FOdysseyRasterContent& Content)
{
    return CountWrongPixels(Content, [](FIntPoint Position) -> FColor
    {
        if (SquareRect.Contains(Position))
        {
            return Red;
        }
        return FColor(0, 0, 0, 0);
    });
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCutTest, "Odyssey.PainterEditor.RasterCutPaste.CutClearsSelectedPixelsOnly", Odyssey::PainterEditorTests::TestFlags)
/** The cut of a copied selection clears the selected pixels and leaves the others unchanged. */
bool FOdysseyRasterCutPasteCutTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteUndoTests;
    // First local: the cut and the paste record into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    FOdysseyPainterEditorTextureSource Source(Texture.Get());
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeInnerSelection();
    TSharedPtr<::ULIS::FBlock> Copy = CopyInnerSelection(*this, Selection.Get(), Content);
    if (!Copy)
    {
        return false;
    }

    Source.ClearFromCopyBlock(Copy);
    TestEqual(TEXT("The cut clears the selected pixels and keeps every other pixel"), CountWrongPixelsAfterCut(Content, Selection.Get()), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCutUndoTest, "Odyssey.PainterEditor.RasterCutPaste.CutIsUndoable", Odyssey::PainterEditorTests::TestFlags)
/** The cut is recorded by a transaction: undo restores the selected pixels and redo clears them again. */
bool FOdysseyRasterCutPasteCutUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteUndoTests;
    // First local: the cut and the paste record into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    FOdysseyPainterEditorTextureSource Source(Texture.Get());
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeInnerSelection();
    TSharedPtr<::ULIS::FBlock> Copy = CopyInnerSelection(*this, Selection.Get(), Content);
    if (!Copy)
    {
        return false;
    }

    // Baseline of the private undo history, then its delta: without a recorded cut, an undo would undo something else.
    const UTransactor* const Transactor = GEditor->Trans;
    const int32 QueueLengthBeforeCut = Transactor->GetQueueLength();
    Source.ClearFromCopyBlock(Copy);
    const int32 QueueLengthAfterCut = Transactor->GetQueueLength();
    if (!TestEqual(TEXT("The cut records one transaction"), QueueLengthAfterCut - QueueLengthBeforeCut, 1))
    {
        return false;
    }
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the cut"), bUndone);
    TestEqual(TEXT("Undo restores every pixel"), CountNonBackgroundPixels(Content), 0);
    const bool bRedone = GEditor->RedoTransaction();
    TestTrue(TEXT("Redo the cut"), bRedone);
    TestEqual(TEXT("Redo clears the selected pixels again and keeps every other pixel"), CountWrongPixelsAfterCut(Content, Selection.Get()), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPastePasteTest, "Odyssey.PainterEditor.RasterCutPaste.PasteRestoresCutPixels", Odyssey::PainterEditorTests::TestFlags)
/** Pasting the copy of a cut selection puts the selected pixels back and leaves the others unchanged. */
bool FOdysseyRasterCutPastePasteTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteUndoTests;
    // First local: the cut and the paste record into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    FOdysseyPainterEditorTextureSource Source(Texture.Get());
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeInnerSelection();
    TSharedPtr<::ULIS::FBlock> Copy = CopyInnerSelection(*this, Selection.Get(), Content);
    if (!Copy)
    {
        return false;
    }

    Source.ClearFromCopyBlock(Copy);
    Source.PasteBlockToCurrentLayer(Copy);
    TestEqual(TEXT("The paste restores the selected pixels and keeps every other pixel"), CountNonBackgroundPixels(Content), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteTransparentTest, "Odyssey.PainterEditor.RasterCutPaste.TransparentPasteChangesNothing", Odyssey::PainterEditorTests::TestFlags)
/** A transparent block has no area to read nor write: pasting it leaves the content unchanged. */
bool FOdysseyRasterCutPasteTransparentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteUndoTests;
    // First local: the cut and the paste record into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    FOdysseyPainterEditorTextureSource Source(Texture.Get());

    TSharedPtr<::ULIS::FBlock> Transparent = MakeShared<::ULIS::FBlock>(Width, Height, ::ULIS::Format_BGRA8);
    FMemory::Memzero(Transparent->Bits(), Transparent->BytesTotal());
    Source.PasteBlockToCurrentLayer(Transparent);
    TestEqual(TEXT("A transparent paste changes no pixel"), CountNonBackgroundPixels(Content), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCutPastePasteToNewLayerTest, "Odyssey.PainterEditor.AnimationCutPaste.PasteToNewLayerWritesBlockIntoNewCell", Odyssey::PainterEditorTests::TestFlags)
/** The animation source pastes a block into a new layer, made current, by writing the block into the new raster cell of this layer. */
bool FOdysseyAnimationCutPastePasteToNewLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteUndoTests;
    // First local: the paste records into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    FAnimationSourceFixture Fixture;
    if (!TestNotNull(TEXT("The animation has a layer stack"), Fixture.Test.LayerStack))
    {
        return false;
    }
    const TSharedPtr<::ULIS::FBlock> Block = MakeSquareBlock();

    // Pasting into a new layer needs a current raster layer: the first layer of the fixture.
    Fixture.Source.PasteBlockToNewLayer(Block);
    const TSharedPtr<FOdysseyRasterContent> Content = GetCurrentContent(Fixture.Source);
    if (!TestTrue(TEXT("The paste creates a raster cell in a new layer"), Content.IsValid()))
    {
        return false;
    }
    const UOdysseyLayer* const CurrentLayer = Fixture.Test.LayerStack->GetCurrentLayer();
    TestTrue(TEXT("The paste makes the new layer current"), CurrentLayer != Fixture.Test.Layer);
    // The whole new cell is known: the block, which is red in the square (20, 10) to (40, 30) and transparent elsewhere.
    const int32 WrongPixels = CountWrongPixelsOfSquare(*Content);
    TestEqual(TEXT("The new cell holds the pasted pixels and is transparent elsewhere"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCutPasteCutTest, "Odyssey.PainterEditor.AnimationCutPaste.CutClearsCopiedPixelsOfCurrentCell", Odyssey::PainterEditorTests::TestFlags)
/** The animation source cuts the pixels of a copied block from the current cell and leaves its other pixels unchanged. */
bool FOdysseyAnimationCutPasteCutTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteUndoTests;
    // First local: the cut records into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    FAnimationSourceFixture Fixture;
    if (!TestNotNull(TEXT("The animation has a layer stack"), Fixture.Test.LayerStack))
    {
        return false;
    }
    const TSharedPtr<FOdysseyRasterContent> Content = GetCurrentContent(Fixture.Source);
    if (!Content)
    {
        AddError(TEXT("The current cell of the animation has no raster content to cut from"));
        return false;
    }
    // The current cell holds an opaque red rect larger than the square, so that the pixels the cut must keep are visible.
    const FIntRect Filled(10, 5, 60, 45);
    const auto ExpectedBeforeCut = [&Filled](FIntPoint Position) -> FColor
    {
        if (Filled.Contains(Position))
        {
            return Red;
        }
        return FColor(0, 0, 0, 0);
    };
    const bool bFilled = Odyssey::RasterContentBlocks::EditBlock(*Content, [&Filled](::ULIS::FBlock& CellBlock) -> void
    {
        Odyssey::PainterEditorTests::FillBlockRect(CellBlock, Filled, Red);
    });
    const int32 WrongPixelsBeforeCut = CountWrongPixels(*Content, ExpectedBeforeCut);
    if (!bFilled)
    {
        AddError(TEXT("The current cell could not be written before the cut"));
        return false;
    }

    if (WrongPixelsBeforeCut != 0)
    {
        const FString WrongFill = FString::Printf(TEXT("The current cell does not hold the red rect before the cut: %d wrong pixels"), WrongPixelsBeforeCut);
        AddError(WrongFill);
        return false;
    }
    const TSharedPtr<::ULIS::FBlock> Block = MakeSquareBlock();

    Fixture.Source.ClearFromCopyBlock(Block);
    // The cut subtracts the alpha of the block, opaque in the square (20, 10) to (40, 30): the cell is transparent in the
    // square, still red in the rest of the rect (10, 5) to (60, 45), and transparent outside the rect as before.
    const int32 WrongPixels = CountWrongPixels(*Content, [&Filled](FIntPoint Position) -> FColor
    {
        if (Filled.Contains(Position) && !SquareRect.Contains(Position))
        {
            return Red;
        }
        return FColor(0, 0, 0, 0);
    });
    TestEqual(TEXT("The cut clears the copied pixels and keeps every other pixel"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCutPastePasteToCurrentLayerTest, "Odyssey.PainterEditor.AnimationCutPaste.PasteToCurrentLayerWritesBlockIntoCurrentCell", Odyssey::PainterEditorTests::TestFlags)
/** The animation source pastes a block over the current cell: a transparent cell then holds the pixels of the block alone. */
bool FOdysseyAnimationCutPastePasteToCurrentLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteUndoTests;
    // First local: the paste records into this private undo history instead of the one of the user.
    const Odyssey::PainterEditorTests::FScopedPrivateTransactionBuffer TransactionBuffer;
    FAnimationSourceFixture Fixture;
    if (!TestNotNull(TEXT("The animation has a layer stack"), Fixture.Test.LayerStack))
    {
        return false;
    }
    const TSharedPtr<FOdysseyRasterContent> Content = GetCurrentContent(Fixture.Source);
    if (!Content)
    {
        AddError(TEXT("The current cell of the animation has no raster content to paste into"));
        return false;
    }
    const TSharedPtr<::ULIS::FBlock> Block = MakeSquareBlock();

    Fixture.Source.PasteBlockToCurrentLayer(Block);
    // The cell was transparent: it now is the block, red in the square (20, 10) to (40, 30) and transparent elsewhere.
    const int32 WrongPixels = CountWrongPixelsOfSquare(*Content);
    TestEqual(TEXT("The current cell holds the pasted pixels and is transparent elsewhere"), WrongPixels, 0);
    return true;
}

#endif
