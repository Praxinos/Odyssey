// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorRasterSelection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Logging/StructuredLog.h"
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

namespace Odyssey::RasterCutPasteTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
constexpr int32 Width = 90;
constexpr int32 Height = 70;
const FColor Background(64, 128, 191, 255);
/** Selected pixels, away from the canvas origin so that the area offsets matter. */
const FIntPoint Inside(20, 20);
/** Unselected pixels, on both sides of the selection. */
const FIntPoint Before(5, 5);
const FIntPoint After(70, 50);

/** Returns a raster layer of a new BGRA8 texture filled with the background color. */
UOdysseyTextureLayerImageRaster* MakeLayer(TStrongObjectPtr<UTexture2D>& OutTexture)
{
    using namespace Odyssey::PainterEditorTests;
    FTestTexture Test = MakeFilledTestTexture(FIntPoint(Width, Height), Background, EEncoding::Linear, TC_VectorDisplacementmap);
    OutTexture = MoveTemp(Test.Texture);
    return Test.Layer;
}

/** Returns a new selection of the canvas size. */
[[nodiscard]] TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeSelection()
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyPainterEditorRasterSelection* const NewSelection = NewObject<UOdysseyPainterEditorRasterSelection>(TransientPackage, NAME_None, RF_Transactional);
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection(NewSelection);
    Selection->Init(Width, Height);
    return Selection;
}

/** Returns a selection of a rectangle holding Inside, between Before and After. */
[[nodiscard]] TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeInnerSelection()
{
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    Selection->Add({ FVector2D(10, 10), FVector2D(40, 10), FVector2D(40, 30), FVector2D(10, 30) });
    return Selection;
}

/** Returns a selection of a rectangle that crosses the bottom right corner of the canvas. */
[[nodiscard]] TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeBorderSelection()
{
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    Selection->Add({ FVector2D(60, 40), FVector2D(Width + 5, 40), FVector2D(Width + 5, Height + 5), FVector2D(60, Height + 5) });
    return Selection;
}

/** Returns the BGRA8 pixel of a block. */
FColor PixelAt(const ::ULIS::FBlock& Block, FIntPoint Position)
{
    const uint8* Pixel = Block.PixelBits(static_cast<uint16>(Position.X), static_cast<uint16>(Position.Y));
    return FColor(Pixel[2], Pixel[1], Pixel[0], Pixel[3]);
}

/** Returns the committed pixel of the content. */
FColor ContentAt(FOdysseyRasterContent& Content, FIntPoint Position)
{
    TSharedPtr<::ULIS::FBlock> Block = Odyssey::RasterContentBlocks::ReadBlock(Content);
    return Block ? PixelAt(*Block, Position) : FColor(0, 0, 0, 0);
}

/** Returns the bounds of the pixels of a BGRA8 block whose alpha is not zero, scanned pixel by pixel. */
FIntRect VisibleBounds(const ::ULIS::FBlock& Block)
{
    FIntRect Bounds(MAX_int32, MAX_int32, MIN_int32, MIN_int32);
    for (int32 Y = 0; Y < Block.Height(); ++Y)
    {
        for (int32 X = 0; X < Block.Width(); ++X)
        {
            if (PixelAt(Block, FIntPoint(X, Y)).A > 0)
            {
                Bounds.Include(FIntPoint(X, Y));
                Bounds.Include(FIntPoint(X + 1, Y + 1));
            }
        }
    }
    return Bounds.Min.X <= Bounds.Max.X ? Bounds : FIntRect();
}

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

bool NearlyEqual(const FColor& A, const FColor& B)
{
    return FMath::Abs(A.R - B.R) <= 1 && FMath::Abs(A.G - B.G) <= 1 && FMath::Abs(A.B - B.B) <= 1 && FMath::Abs(A.A - B.A) <= 1;
}

/** Returns true when an actual pixel matches the expected one; any transparent pixel matches a transparent expected pixel. */
bool MatchesPixel(FColor Actual, FColor Expected)
{
    if (Expected.A == 0)
    {
        return Actual.A == 0;
    }
    return NearlyEqual(Actual, Expected);
}

/**
 * Reads the whole committed content once and returns the number of its pixels that differ from the expected image,
 * or the canvas pixel count (every pixel wrong) with a warning when the content cannot be read at the canvas size.
 */
int32 CountWrongPixels(FOdysseyRasterContent& Content, TFunctionRef<FColor(FIntPoint Position)> Expected)
{
    TSharedPtr<::ULIS::FBlock> Block = Odyssey::RasterContentBlocks::ReadBlock(Content);
    if (!Block)
    {
        UE_LOGFMT(LogTemp, Warning, "Cannot read the committed content: every pixel is counted as wrong.");
        return Width * Height;
    }

    if (Block->Width() != Width || Block->Height() != Height)
    {
        UE_LOGF(LogTemp, Warning, "The committed content is %dx%d instead of the canvas size %dx%d: every pixel is counted as wrong.",
            static_cast<int32>(Block->Width()), static_cast<int32>(Block->Height()), Width, Height);
        return Width * Height;
    }
    int32 WrongPixels = 0;
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            const FIntPoint Position(PixelX, PixelY);
            const FColor ActualPixel = PixelAt(*Block, Position);
            const FColor ExpectedPixel = Expected(Position);
            if (!MatchesPixel(ActualPixel, ExpectedPixel))
            {
                ++WrongPixels;
            }
        }
    }
    return WrongPixels;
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
    TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!Mask)
    {
        UE_LOGFMT(LogTemp, Warning, "The selection has no mask: every pixel is counted as wrong.");
        return Width * Height;
    }

    if (Mask->Width() != Width || Mask->Height() != Height)
    {
        UE_LOGF(LogTemp, Warning, "The selection mask is %dx%d instead of the canvas size %dx%d: every pixel is counted as wrong.",
            static_cast<int32>(Mask->Width()), static_cast<int32>(Mask->Height()), Width, Height);
        return Width * Height;
    }
    return CountWrongPixels(Content, [&Mask](FIntPoint Position) -> FColor
    {
        const uint8* Scanline = Mask->ScanlineBits(static_cast<uint16>(Position.Y));
        const float* Line = reinterpret_cast<const float*>(Scanline);
        if (Line[Position.X] > 0.0f)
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCopyTest, "Odyssey.PainterEditor.RasterCutPaste.CopyHoldsSelectedPixelsOnly", Odyssey::RasterCutPasteTests::TestFlags)
/** The copy of a raster selection covers the canvas and holds the selected pixels alone, all of them. */
bool FOdysseyRasterCutPasteCopyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeInnerSelection();

    TSharedPtr<::ULIS::FBlock> Copy = Selection->CopySelectedPixels(Content);
    if (!TestTrue(TEXT("The selected pixels are copied"), Copy.IsValid()))
    {
        return false;
    }
    TestEqual(TEXT("The copy covers the canvas width"), int32(Copy->Width()), Width);
    TestEqual(TEXT("The copy covers the canvas height"), int32(Copy->Height()), Height);
    TestTrue(TEXT("The copy holds the selected pixels"), NearlyEqual(PixelAt(*Copy, Inside), Background));
    TestEqual(TEXT("The copy is transparent before the selection"), int32(PixelAt(*Copy, Before).A), 0);
    TestEqual(TEXT("The copy is transparent after the selection"), int32(PixelAt(*Copy, After).A), 0);
    // Over an opaque content, the copy holds every selected pixel.
    TestEqual(TEXT("The copy holds every selected pixel"), VisibleBounds(*Copy).ToString(), MaskBounds(*Selection).ToString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCopyBorderTest, "Odyssey.PainterEditor.RasterCutPaste.CopyAlongCanvasBorder", Odyssey::RasterCutPasteTests::TestFlags)
/** A selection that crosses the canvas border is copied whole, clipped to the canvas. */
bool FOdysseyRasterCutPasteCopyBorderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Border = MakeBorderSelection();

    TSharedPtr<::ULIS::FBlock> BorderCopy = Border->CopySelectedPixels(Content);
    if (!TestTrue(TEXT("A selection along the canvas border is copied"), BorderCopy.IsValid()))
    {
        return false;
    }
    TestEqual(TEXT("A selection along the canvas border is copied whole"), VisibleBounds(*BorderCopy).ToString(), MaskBounds(*Border).ToString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCopyInvertedTest, "Odyssey.PainterEditor.RasterCutPaste.CopyInvertedSelection", Odyssey::RasterCutPasteTests::TestFlags)
/** An inverted selection, which holds the canvas origin, is copied whole. */
bool FOdysseyRasterCutPasteCopyInvertedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Border = MakeBorderSelection();
    Border->Invert();

    TSharedPtr<::ULIS::FBlock> InvertedCopy = Border->CopySelectedPixels(Content);
    if (!TestTrue(TEXT("An inverted selection is copied"), InvertedCopy.IsValid()))
    {
        return false;
    }
    TestEqual(TEXT("An inverted selection is copied whole"), VisibleBounds(*InvertedCopy).ToString(), MaskBounds(*Border).ToString());
    TestTrue(TEXT("An inverted selection copies the canvas origin"), NearlyEqual(PixelAt(*InvertedCopy, FIntPoint::ZeroValue), Background));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCutTest, "Odyssey.PainterEditor.RasterCutPaste.CutClearsSelectedPixelsOnly", Odyssey::RasterCutPasteTests::TestFlags)
/** The cut of a copied selection clears the selected pixels and leaves the others unchanged. */
bool FOdysseyRasterCutPasteCutTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCutUndoTest, "Odyssey.PainterEditor.RasterCutPaste.CutIsUndoable", Odyssey::RasterCutPasteTests::TestFlags)
/** The cut is recorded by a transaction: undo restores the selected pixels and redo clears them again. */
bool FOdysseyRasterCutPasteCutUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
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
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the cut"), bUndone);
    TestEqual(TEXT("Undo restores every pixel"), CountNonBackgroundPixels(Content), 0);
    const bool bRedone = GEditor->RedoTransaction();
    TestTrue(TEXT("Redo the cut"), bRedone);
    TestEqual(TEXT("Redo clears the selected pixels again and keeps every other pixel"), CountWrongPixelsAfterCut(Content, Selection.Get()), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPastePasteTest, "Odyssey.PainterEditor.RasterCutPaste.PasteRestoresCutPixels", Odyssey::RasterCutPasteTests::TestFlags)
/** Pasting the copy of a cut selection puts the selected pixels back and leaves the others unchanged. */
bool FOdysseyRasterCutPastePasteTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteTransparentTest, "Odyssey.PainterEditor.RasterCutPaste.TransparentPasteChangesNothing", Odyssey::RasterCutPasteTests::TestFlags)
/** A transparent block has no area to read nor write: pasting it leaves the content unchanged. */
bool FOdysseyRasterCutPasteTransparentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCutPasteTest, "Odyssey.PainterEditor.AnimationCutPaste", Odyssey::RasterCutPasteTests::TestFlags)
/**
 * The animation source pastes a block into a new layer by writing its visible area into the new cell,
 * cuts the pixels of a copied block from the current cell, and pastes them back over it.
 */
bool FOdysseyAnimationCutPasteTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewObject<UOdysseyAnimation>(GetTransientPackage(), NAME_None, RF_Public | RF_Transactional));
    Animation->Init(Width, Height, EOdysseyAnimationFormat::BGRA8, 24.0f);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation.Get());
    if (!TestNotNull(TEXT("The animation has a layer stack"), LayerStack))
    {
        return false;
    }
    // Pasting into a new layer needs a current raster layer.
    UOdysseyAnimationLayer* FirstLayer = CastChecked<UOdysseyAnimationLayer>(LayerStack->AddLayer(UOdysseyAnimationLayerImageRaster::StaticClass()));
    LayerStack->SetCurrentLayer(FirstLayer);
    FirstLayer->AddCell(UOdysseyAnimationCellImageRaster::StaticClass());
    FOdysseyPainterEditorAnimationSource Source(Animation.Get());
    Source.GetAnimationPlayer()->SetAnimation(Animation.Get());

    // A block holding an opaque red square, away from the canvas origin.
    const FColor Red(255, 0, 0, 255);
    const FIntRect Square(20, 10, 40, 30);
    TSharedPtr<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Width, Height, ::ULIS::Format_BGRA8);
    FMemory::Memzero(Block->Bits(), Block->BytesTotal());
    for (int32 Y = Square.Min.Y; Y < Square.Max.Y; ++Y)
    {
        for (int32 X = Square.Min.X; X < Square.Max.X; ++X)
        {
            uint8* Pixel = Block->PixelBits(static_cast<uint16>(X), static_cast<uint16>(Y));
            Pixel[0] = Red.B;
            Pixel[1] = Red.G;
            Pixel[2] = Red.R;
            Pixel[3] = Red.A;
        }
    }

    Source.PasteBlockToNewLayer(Block);
    FOdysseyMediaProvider MediaProvider = Source.GetCurrentMediaProvider();
    TArray<TSharedPtr<FOdysseyMediaRaster>> Medias;
    if (MediaProvider.HasMedia<FOdysseyMediaRaster>())
    {
        Medias = MediaProvider.GetOrCreateMedias<FOdysseyMediaRaster>();
    }
    TSharedPtr<FOdysseyRasterContent> Content = Medias.Num() > 0 ? Medias[0]->GetContent() : nullptr;
    if (!TestTrue(TEXT("The paste creates a raster cell in a new layer"), Content.IsValid()))
    {
        return false;
    }
    TestTrue(TEXT("The paste makes the new layer current"), LayerStack->GetCurrentLayer() != FirstLayer);
    TestTrue(TEXT("The new cell holds the pasted pixels"), NearlyEqual(ContentAt(*Content, FIntPoint(30, 20)), Red));
    TestEqual(TEXT("The new cell is transparent elsewhere"), int32(ContentAt(*Content, FIntPoint(5, 5)).A), 0);

    Source.ClearFromCopyBlock(Block);
    TestEqual(TEXT("The cut clears the copied pixels"), int32(ContentAt(*Content, FIntPoint(30, 20)).A), 0);

    Source.PasteBlockToCurrentLayer(Block);
    TestTrue(TEXT("The paste puts the pixels back"), NearlyEqual(ContentAt(*Content, FIntPoint(30, 20)), Red));
    TestEqual(TEXT("The paste leaves the other pixels transparent"), int32(ContentAt(*Content, FIntPoint(70, 50)).A), 0);
    return true;
}

#endif
