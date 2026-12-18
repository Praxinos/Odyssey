// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyRasterContentBlocks.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::RasterContentBlocksTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
const FIntPoint CanvasSize(90, 70);
const FColor Background(64, 128, 191, 255);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterContentBlocksEditBlockClipTest, "Odyssey.Imaging.RasterContentBlocks.EditBlockClipsToCanvas", Odyssey::RasterContentBlocksTests::TestFlags)
/** EditBlock() clips an area partly outside the canvas, writes the clipped area and keeps every other pixel. */
bool FOdysseyRasterContentBlocksEditBlockClipTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingTests;
    using namespace Odyssey::RasterContentBlocksTests;
    const TSharedPtr<FTestRasterContent> Test = CreateFilledRasterContent(CanvasSize, Background);
    if (!TestTrue(TEXT("The test content is created"), Test.IsValid()))
    {
        return false;
    }

    const FIntRect Requested(CanvasSize.X - 10, CanvasSize.Y - 10, CanvasSize.X + 10, CanvasSize.Y + 10);
    const FIntRect Clipped(CanvasSize.X - 10, CanvasSize.Y - 10, CanvasSize.X, CanvasSize.Y);
    FIntRect Edited;
    const bool bEdited = Odyssey::RasterContentBlocks::EditBlock(*Test->Content, Requested,
        [&Edited](::ULIS::FBlock& Block, const FIntRect& Area) -> void
        {
            Edited = Area;
            uint8* const Bits = Block.Bits();
            const uint64 BytesTotal = Block.BytesTotal();
            FMemory::Memzero(Bits, BytesTotal);
        });
    TestTrue(TEXT("An area across the canvas border is edited"), bEdited);
    TestEqual(TEXT("The edited area is clipped to the canvas"), Edited.ToString(), Clipped.ToString());

    const TSharedPtr<::ULIS::FBlock> Pixels = Odyssey::RasterContentBlocks::ReadBlock(*Test->Content);
    if (!TestTrue(TEXT("The content is read"), Pixels.IsValid()))
    {
        return false;
    }

    int32 WrongPixels = 0;
    for (int32 PixelY = 0; PixelY < CanvasSize.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < CanvasSize.X; ++PixelX)
        {
            const FIntPoint Position(PixelX, PixelY);
            const FColor Pixel = GetBlockPixel(*Pixels, Position);
            bool bExpected = false;
            if (Clipped.Contains(Position))
            {
                bExpected = Pixel.A == 0;
            }
            else
            {
                bExpected = IsNearlyEqualColor(Background, Pixel);
            }

            if (!bExpected)
            {
                ++WrongPixels;
            }
        }
    }
    TestEqual(TEXT("The clipped area is cleared and every other pixel is kept"), WrongPixels, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterContentBlocksVisibleRectTest, "Odyssey.Imaging.RasterContentBlocks.FindVisibleRectBoundsVisiblePixels", Odyssey::RasterContentBlocksTests::TestFlags)
/** FindVisibleRect() returns the smallest area holding every pixel whose alpha is not zero, however small the alpha. */
bool FOdysseyRasterContentBlocksVisibleRectTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingTests;
    using namespace Odyssey::RasterContentBlocksTests;
    const TSharedRef<::ULIS::FBlock> Block = CreateTransparentBlock(CanvasSize);
    // An opaque rectangle away from the block origin, and a single faint pixel beyond its bottom right corner.
    for (int32 PixelY = 7; PixelY < 19; ++PixelY)
    {
        for (int32 PixelX = 12; PixelX < 30; ++PixelX)
        {
            SetBlockPixel(*Block, FIntPoint(PixelX, PixelY), Background);
        }
    }
    SetBlockPixel(*Block, FIntPoint(45, 33), FColor(0, 0, 0, 1));

    TestEqual(TEXT("The visible area holds the visible pixels only"), Odyssey::RasterContentBlocks::FindVisibleRect(*Block).ToString(), FIntRect(12, 7, 46, 34).ToString());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterContentBlocksTransparentRectTest, "Odyssey.Imaging.RasterContentBlocks.FindVisibleRectEmptyForTransparentBlock", Odyssey::RasterContentBlocksTests::TestFlags)
/** FindVisibleRect() returns an empty area for a block whose pixels are all transparent. */
bool FOdysseyRasterContentBlocksTransparentRectTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingTests;
    using namespace Odyssey::RasterContentBlocksTests;
    const TSharedRef<::ULIS::FBlock> Block = CreateTransparentBlock(CanvasSize);
    TestEqual(TEXT("A transparent block has no visible area"), Odyssey::RasterContentBlocks::FindVisibleRect(*Block).ToString(), FIntRect().ToString());
    return true;
}

#endif
