// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorRasterSelection.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Logging/StructuredLog.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyRasterContent.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::RasterCutPasteCoreTests
{
using namespace Odyssey::PainterEditorTests::CutPaste;

/** Unselected pixels, on both sides of the selection. */
const FIntPoint Before(5, 5);
const FIntPoint After(70, 50);
/** The last pixel of the canvas, inside the selection that crosses the bottom right corner of the canvas. */
const FIntPoint Corner(Width - 1, Height - 1);

/** Returns a selection of a rectangle that crosses the bottom right corner of the canvas. */
[[nodiscard]] TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeBorderSelection()
{
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    Selection->Add({ FVector2D(60, 40), FVector2D(Width + 5, 40), FVector2D(Width + 5, Height + 5), FVector2D(60, Height + 5) });
    return Selection;
}

/** Returns true when the mask of a selection selects a pixel; false outside the mask or, with a warning, without mask. */
bool IsSelected(TNotNull<UOdysseyPainterEditorRasterSelection*> Selection, FIntPoint Position)
{
    const TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!Mask)
    {
        UE_LOGFMT(LogTemp, Warning, "The selection has no mask.");
        return false;
    }

    const FIntRect MaskRect(0, 0, Mask->Width(), Mask->Height());
    if (!MaskRect.Contains(Position))
    {
        return false;
    }
    return IsMaskSelected(*Mask, Position);
}

/**
 * Returns the number of pixels of the copy of a selection over the background that are not the background where the mask
 * selects them, or not transparent elsewhere; the canvas pixel count (every pixel wrong) with a warning when the mask does
 * not have the canvas size. The mask of the selections of these tests is binary: they are drawn without antialiasing nor feather.
 */
int32 CountWrongPixelsOfCopy(const ::ULIS::FBlock& Copy, TNotNull<UOdysseyPainterEditorRasterSelection*> Selection)
{
    const TSharedPtr<::ULIS::FBlock> Mask = GetCanvasMask(Selection);
    if (!Mask)
    {
        return Width * Height;
    }
    return CountWrongPixels(Copy, [&Mask](FIntPoint Position) -> FColor
    {
        if (IsMaskSelected(*Mask, Position))
        {
            return Background;
        }
        return FColor(0, 0, 0, 0);
    });
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCopyTest, "Odyssey.PainterEditor.RasterCutPaste.CopyHoldsSelectedPixelsOnly", Odyssey::PainterEditorTests::TestFlags)
/** The copy of a raster selection covers the canvas and holds the selected pixels alone, all of them. */
bool FOdysseyRasterCutPasteCopyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteCoreTests;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeInnerSelection();
    // The mask is checked against literal pixels first: an empty or misplaced mask must not pass as a copy that matches it.
    // The selected rectangle is (10, 10) to (40, 30): (20, 20) is strictly inside, (5, 5) and (70, 50) strictly outside.
    const bool bInsideSelected = IsSelected(Selection.Get(), Inside);
    const bool bBeforeSelected = IsSelected(Selection.Get(), Before);
    const bool bAfterSelected = IsSelected(Selection.Get(), After);
    TestTrue(TEXT("The mask selects the pixels inside the selection"), bInsideSelected);
    TestFalse(TEXT("The mask does not select the pixels before the selection"), bBeforeSelected);
    TestFalse(TEXT("The mask does not select the pixels after the selection"), bAfterSelected);
    if (!bInsideSelected || bBeforeSelected || bAfterSelected)
    {
        return false;
    }

    TSharedPtr<::ULIS::FBlock> Copy = Selection->CopySelectedPixels(Content);
    if (!TestTrue(TEXT("The selected pixels are copied"), Copy.IsValid()))
    {
        return false;
    }
    TestEqual(TEXT("The copy covers the canvas width"), int32(Copy->Width()), Width);
    TestEqual(TEXT("The copy covers the canvas height"), int32(Copy->Height()), Height);
    // Over the opaque background, the whole copy is known: the background where the mask selects, transparent elsewhere.
    const int32 WrongPixels = CountWrongPixelsOfCopy(*Copy, Selection.Get());
    TestEqual(TEXT("The copy holds every selected pixel and is transparent elsewhere"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCopyBorderTest, "Odyssey.PainterEditor.RasterCutPaste.CopyAlongCanvasBorder", Odyssey::PainterEditorTests::TestFlags)
/** A selection that crosses the canvas border is copied whole, clipped to the canvas. */
bool FOdysseyRasterCutPasteCopyBorderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteCoreTests;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Border = MakeBorderSelection();
    // The selected rectangle, (60, 40) to (95, 75), is clipped to the canvas of 90x70: its last pixel (89, 69) is strictly
    // inside, (5, 5) strictly outside. An empty mask must not pass as a copy that matches it.
    const bool bCornerSelected = IsSelected(Border.Get(), Corner);
    const bool bBeforeSelected = IsSelected(Border.Get(), Before);
    TestTrue(TEXT("The mask selects the last pixel of the canvas"), bCornerSelected);
    TestFalse(TEXT("The mask does not select the pixels before the selection"), bBeforeSelected);
    if (!bCornerSelected || bBeforeSelected)
    {
        return false;
    }

    TSharedPtr<::ULIS::FBlock> BorderCopy = Border->CopySelectedPixels(Content);
    if (!TestTrue(TEXT("A selection along the canvas border is copied"), BorderCopy.IsValid()))
    {
        return false;
    }
    const int32 WrongPixels = CountWrongPixelsOfCopy(*BorderCopy, Border.Get());
    TestEqual(TEXT("A selection along the canvas border is copied whole, and the copy is transparent elsewhere"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterCutPasteCopyInvertedTest, "Odyssey.PainterEditor.RasterCutPaste.CopyInvertedSelection", Odyssey::PainterEditorTests::TestFlags)
/** An inverted selection, which holds the canvas origin, is copied whole. */
bool FOdysseyRasterCutPasteCopyInvertedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterCutPasteCoreTests;
    TStrongObjectPtr<UTexture2D> Texture;
    UOdysseyTextureLayerImageRaster* Layer = MakeLayer(Texture);
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Border = MakeBorderSelection();
    Border->Invert();
    // The inverse of the rectangle (60, 40) to the canvas corner selects the canvas origin and not the last pixel (89, 69).
    const bool bOriginSelected = IsSelected(Border.Get(), FIntPoint::ZeroValue);
    const bool bCornerSelected = IsSelected(Border.Get(), Corner);
    TestTrue(TEXT("The inverted mask selects the canvas origin"), bOriginSelected);
    TestFalse(TEXT("The inverted mask does not select the last pixel of the canvas"), bCornerSelected);
    if (!bOriginSelected || bCornerSelected)
    {
        return false;
    }

    TSharedPtr<::ULIS::FBlock> InvertedCopy = Border->CopySelectedPixels(Content);
    if (!TestTrue(TEXT("An inverted selection is copied"), InvertedCopy.IsValid()))
    {
        return false;
    }
    const int32 WrongPixels = CountWrongPixelsOfCopy(*InvertedCopy, Border.Get());
    TestEqual(TEXT("An inverted selection is copied whole, and the copy is transparent elsewhere"), WrongPixels, 0);
    return true;
}

#endif
