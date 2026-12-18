// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

#include "OdysseyInvalidTileMap.h"

namespace Odyssey::InvalidTileMapTests
{
/**
 * Checks that a rect touches exactly the expected tiles, in any order: the documentation of GetTileIndexesForRect() promises no order.
 * @param Test The running test, which receives the assertions.
 * @param What The start of the assertion messages.
 * @param Map The tile map asked for the tiles.
 * @param Rect The rect, in pixels.
 * @param Expected The indexes of the tiles the rect must touch, all different.
 */
void TestTouchedTiles(FAutomationTestBase& Test, const FString& What, const FOdysseyInvalidTileMap& Map, const FIntRect& Rect, const TArray<FIntPoint>& Expected)
{
    const TArray<FIntPoint> Touched = Map.GetTileIndexesForRect(Rect);
    // The same count and every expected index present: the two sets are equal, since the expected indexes are all different.
    const int32 NumTouched = Touched.Num();
    const int32 NumExpected = Expected.Num();
    Test.TestEqual(What + TEXT(": number of tiles"), NumTouched, NumExpected);
    for (const FIntPoint& Index : Expected)
    {
        const bool bTouched = Touched.Contains(Index);
        Test.TestTrue(FString::Printf(TEXT("%s: touches tile (%d, %d)"), *What, Index.X, Index.Y), bTouched);
    }
}
}

// To move to OdysseyCore, which owns FOdysseyInvalidTileMap, once that module has automation tests.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyInvalidTileMapTileIndexesTest, "Odyssey.Core.InvalidTileMap.TileIndexes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The tiles a rect touches: Max is exclusive, so a rect ending on a tile boundary does not touch the next tile. */
bool FOdysseyInvalidTileMapTileIndexesTest::RunTest(const FString& Parameters)
{
    // 3 x 2 tiles of 64 pixels, the last column and row partial.
    const FOdysseyInvalidTileMap Map(64, 150, 100);

    using Odyssey::InvalidTileMapTests::TestTouchedTiles;
    // Tile (X, Y) covers the pixels [64 X, 64 X + 64) x [64 Y, 64 Y + 64): the expected indexes are read from the pixels each rect covers.
    // Pixels [0, 64) x [0, 64): tile (0, 0).
    TestTouchedTiles(*this, TEXT("An aligned rect touches its tile only"), Map, FIntRect(0, 0, 64, 64), {FIntPoint(0, 0)});
    // Columns [64, 192) are the tile columns 1 and 2, rows [0, 64) the tile row 0.
    TestTouchedTiles(*this, TEXT("An aligned rect of 2 x 1 tiles"), Map, FIntRect(64, 0, 192, 64), {FIntPoint(1, 0), FIntPoint(2, 0)});
    // Columns [60, 70) cross the boundary at 64 between the tile columns 0 and 1, rows [10, 20) stay in the tile row 0.
    TestTouchedTiles(*this, TEXT("A rect crossing a boundary touches both tiles"), Map, FIntRect(60, 10, 70, 20), {FIntPoint(0, 0), FIntPoint(1, 0)});
    // The pixel (63, 63) is the last one of tile (0, 0).
    TestTouchedTiles(*this, TEXT("A one-pixel rect touches one tile"), Map, FIntRect(63, 63, 64, 64), {FIntPoint(0, 0)});
    // Inside the canvas the rect covers the pixels [0, 10) x [0, 10): tile (0, 0).
    TestTouchedTiles(*this, TEXT("A rect with a negative min is clipped"), Map, FIntRect(-10, -10, 10, 10), {FIntPoint(0, 0)});
    TestEqual(TEXT("An empty rect touches no tile"), Map.GetTileIndexesForRect(FIntRect(10, 10, 10, 20)).Num(), 0);
    TestEqual(TEXT("A rect before the canvas touches no tile"), Map.GetTileIndexesForRect(FIntRect(-20, -20, 0, 0)).Num(), 0);
    TestEqual(TEXT("A rect after the canvas touches no tile"), Map.GetTileIndexesForRect(FIntRect(150, 0, 200, 10)).Num(), 0);
    // 150 x 100 pixels are 3 columns and 2 rows of tiles.
    TestTouchedTiles(*this, TEXT("The canvas touches every tile"), Map, FIntRect(0, 0, 150, 100),
        {FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(2, 0), FIntPoint(0, 1), FIntPoint(1, 1), FIntPoint(2, 1)});

    const TArray<FIntPoint> Corner = Map.GetTileIndexesForRect(FIntRect(128, 64, 150, 100));
    if (TestEqual(TEXT("The last partial tile"), Corner.Num(), 1))
    {
        TestEqual(TEXT("The last partial tile index"), Corner[0], FIntPoint(2, 1));
    }
    return true;
}

// To move to OdysseyCore, which owns FOdysseyInvalidTileMap, once that module has automation tests.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyInvalidTileMapInvalidateAlignedRectTest, "Odyssey.Core.InvalidTileMap.InvalidateAlignedRectInvalidatesItsTileOnly", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Invalidating a rect that covers exactly one tile invalidates this tile and no neighbour. */
bool FOdysseyInvalidTileMapInvalidateAlignedRectTest::RunTest(const FString& Parameters)
{
    // 3 x 2 tiles of 64 pixels, the last column and row partial.
    FOdysseyInvalidTileMap Invalid(64, 150, 100);
    Invalid.Invalidate(FIntRect(0, 0, 64, 64));
    const TArray<FIntRect> InvalidRects = Invalid.InvalidRects();
    if (TestEqual(TEXT("Invalidating an aligned tile gives one rect"), InvalidRects.Num(), 1))
    {
        TestEqual(TEXT("Invalidating an aligned tile invalidates this tile only"), InvalidRects[0], FIntRect(0, 0, 64, 64));
    }
    return true;
}

#endif
