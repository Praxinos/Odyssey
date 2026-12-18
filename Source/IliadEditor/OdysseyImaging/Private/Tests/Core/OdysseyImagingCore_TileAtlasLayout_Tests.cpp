// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTileAtlasLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace Odyssey::TileAtlasLayoutTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** A number of tiles, the columns and rows the layout gives it and the slot of its last tile. */
struct FLayoutCase
{
    /** The number of tiles the layout is built for. */
    int32 NumTiles;
    /** The slots per row the layout must give NumTiles. */
    int32 NumColumns;
    /** The rows the layout must give NumTiles. */
    int32 NumRows;
    /** The column and row, in slots, of the tile of index NumTiles - 1. */
    FIntPoint LastSlot;
};

/**
 * The tile counts to check, with the columns and rows the layout must give each.
 * The tiles fill the atlas row after row, so the last tile, of index NumTiles - 1, lies at the column and row that give
 * NumTiles - 1 = row * NumColumns + column, with column < NumColumns: 64 = 1 * 33 + 31, 127 = 1 * 64 + 63,
 * 204 = 3 * 52 + 48, 255 = 3 * 64 + 63, 511 = 7 * 64 + 63, 4095 = 63 * 64 + 63.
 */
const FLayoutCase LayoutCases[] = {
    {1, 1, 1, {0, 0}},
    {8, 8, 1, {7, 0}},
    {17, 17, 1, {16, 0}},
    {32, 32, 1, {31, 0}},
    {64, 64, 1, {63, 0}},
    {65, 33, 2, {31, 1}},
    {128, 64, 2, {63, 1}},
    {205, 52, 4, {48, 3}},
    {256, 64, 4, {63, 3}},
    {512, 64, 8, {63, 7}},
    {4096, 64, 64, {63, 63}},
};
}

// To move to OdysseyRendering, which owns FOdysseyTileAtlasLayout, once that module has automation tests.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileAtlasLayoutRuleTest, "Odyssey.Rendering.TileAtlasLayout.Rule", Odyssey::TileAtlasLayoutTests::TestFlags)
/** The layout of an atlas places the tiles row after row; the columns, rows and last slot of the table are the current rule, as a spec. */
bool FOdysseyTileAtlasLayoutRuleTest::RunTest(const FString& Parameters)
{
    constexpr int32 TileSize = 64;
    for (const Odyssey::TileAtlasLayoutTests::FLayoutCase& Case : Odyssey::TileAtlasLayoutTests::LayoutCases)
    {
        const FOdysseyTileAtlasLayout Layout(TileSize, Case.NumTiles);
        const FString Prefix = FString::Printf(TEXT("%d tiles"), Case.NumTiles);
        TestEqual(Prefix + TEXT(": columns"), Layout.GetNumColumns(), Case.NumColumns);
        TestEqual(Prefix + TEXT(": rows"), Layout.GetNumRows(), Case.NumRows);
        const FIntPoint Extent = Layout.GetExtent();
        TestEqual(Prefix + TEXT(": extent"), Extent, FIntPoint(Case.NumColumns, Case.NumRows) * TileSize);
        const FIntPoint FirstSlotOrigin = Layout.GetSlotOrigin(0);
        TestEqual(Prefix + TEXT(": origin of the first slot"), FirstSlotOrigin, FIntPoint(0, 0));
        const FIntPoint LastSlotOrigin = Layout.GetSlotOrigin(Case.NumTiles - 1);
        TestEqual(Prefix + TEXT(": origin of the last slot"), LastSlotOrigin, Case.LastSlot * TileSize);
    }

    for (int32 NumTiles = 1; NumTiles <= FOdysseyTileAtlasLayout::MaxColumns * FOdysseyTileAtlasLayout::MaxColumns; NumTiles *= 2)
    {
        const FOdysseyTileAtlasLayout Layout(TileSize, NumTiles);
        TestEqual(FString::Printf(TEXT("%d tiles: a power of two has no empty slot"), NumTiles), Layout.GetCapacity(), NumTiles);
    }
    return true;
}

#endif
