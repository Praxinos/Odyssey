// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTileAtlasLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "TileManager/OdysseyTileAtlasTexture.h"

namespace Odyssey::TileAtlasLayoutTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** A number of tiles and the columns and rows the layout gives it. */
struct FLayoutCase
{
    /** The number of tiles the layout is built for. */
    int32 NumTiles;
    /** The slots per row the layout must give NumTiles. */
    int32 NumColumns;
    /** The rows the layout must give NumTiles. */
    int32 NumRows;
};

/** The tile counts to check, with the columns and rows the layout must give each. */
const FLayoutCase LayoutCases[] = {
    {1, 1, 1},
    {8, 8, 1},
    {17, 17, 1},
    {32, 32, 1},
    {64, 64, 1},
    {65, 33, 2},
    {128, 64, 2},
    {205, 52, 4},
    {256, 64, 4},
    {512, 64, 8},
    {4096, 64, 64},
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileAtlasLayoutRuleTest, "Odyssey.Rendering.TileAtlasLayout.Rule", Odyssey::TileAtlasLayoutTests::TestFlags)
bool FOdysseyTileAtlasLayoutRuleTest::RunTest(const FString& Parameters)
{
    constexpr int32 TileSize = 64;
    for (const Odyssey::TileAtlasLayoutTests::FLayoutCase& Case : Odyssey::TileAtlasLayoutTests::LayoutCases)
    {
        const FOdysseyTileAtlasLayout Layout(TileSize, Case.NumTiles);
        const FString Prefix = FString::Printf(TEXT("%d tiles"), Case.NumTiles);
        TestEqual(Prefix + TEXT(": columns"), Layout.GetNumColumns(), Case.NumColumns);
        TestEqual(Prefix + TEXT(": rows"), Layout.GetNumRows(), Case.NumRows);
        TestTrue(Prefix + TEXT(": at most MaxColumns columns"), Layout.GetNumColumns() <= FOdysseyTileAtlasLayout::MaxColumns);
        TestTrue(Prefix + TEXT(": rows are a power of two"), FMath::IsPowerOfTwo(Layout.GetNumRows()));
        TestTrue(Prefix + TEXT(": capacity holds every tile"), Layout.GetCapacity() >= Case.NumTiles);
        if (FMath::IsPowerOfTwo(Case.NumTiles))
        {
            TestEqual(Prefix + TEXT(": a power of two has no empty slot"), Layout.GetCapacity(), Case.NumTiles);
        }
        const FIntPoint Extent = Layout.GetExtent();
        TestEqual(Prefix + TEXT(": extent"), Extent, FIntPoint(Case.NumColumns, Case.NumRows) * TileSize);
        const FIntPoint LastSlot = Layout.GetSlotOrigin(Case.NumTiles - 1);
        const FIntRect Atlas(FIntPoint::ZeroValue, Extent);
        const FIntPoint LastTexel = LastSlot + FIntPoint(TileSize - 1, TileSize - 1);
        const bool bFirstTexelInside = Atlas.Contains(LastSlot);
        const bool bLastTexelInside = Atlas.Contains(LastTexel);
        TestTrue(Prefix + TEXT(": the last slot lies inside the atlas"), bFirstTexelInside && bLastTexelInside);
    }

    for (int32 NumTiles = 1; NumTiles <= FOdysseyTileAtlasLayout::MaxColumns * FOdysseyTileAtlasLayout::MaxColumns; NumTiles *= 2)
    {
        const FOdysseyTileAtlasLayout Layout(TileSize, NumTiles);
        TestEqual(FString::Printf(TEXT("%d tiles: a power of two has no empty slot"), NumTiles), Layout.GetCapacity(), NumTiles);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTileAtlasDescMatchesLayoutTest, "Odyssey.Imaging.GPUCache.AtlasDescMatchesLayout", Odyssey::TileAtlasLayoutTests::TestFlags)
bool FOdysseyTileAtlasDescMatchesLayoutTest::RunTest(const FString& Parameters)
{
    constexpr int32 TileSize = 64;
    for (const Odyssey::TileAtlasLayoutTests::FLayoutCase& Case : Odyssey::TileAtlasLayoutTests::LayoutCases)
    {
        const FRHITextureCreateDesc Desc = FOdysseyTileAtlasTexture::GetTextureDesc(uint32(TileSize), PF_R8G8B8A8, uint32(Case.NumTiles), EOdysseyTileAtlasUsage::Cache);
        const FOdysseyTileAtlasLayout Layout(TileSize, Case.NumTiles);
        TestEqual(FString::Printf(TEXT("%d tiles: texture extent"), Case.NumTiles), Desc.Extent, Layout.GetExtent());
    }
    return true;
}

#endif
