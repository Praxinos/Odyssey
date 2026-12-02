// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTileAtlasLayout.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyTileAtlasLayout, Log, All);

FOdysseyTileAtlasLayout::FOdysseyTileAtlasLayout(int32 InTileSize, int32 InNumTiles)
    : TileSize(FMath::Max(InTileSize, 1))
    , NumTiles(FMath::Max(InNumTiles, 1))
    , NumRows(1)
    , NumColumns(1)
{
    if (InTileSize < 1 || InNumTiles < 1)
    {
        UE_LOGF(LogOdysseyTileAtlasLayout, Warning, "Invalid atlas of %d tiles of %d pixels: both are raised to at least 1.", InNumTiles, InTileSize);
    }
    // The fewest power-of-two rows that keep a row within MaxColumns slots, then the fewest columns for those rows.
    const int32 MinRows = FMath::DivideAndRoundUp(NumTiles, MaxColumns);
    NumRows = static_cast<int32>(FMath::RoundUpToPowerOfTwo(static_cast<uint32>(MinRows)));
    NumColumns = FMath::DivideAndRoundUp(NumTiles, NumRows);
}

int32 FOdysseyTileAtlasLayout::GetTileSize() const
{
    return TileSize;
}

int32 FOdysseyTileAtlasLayout::GetNumTiles() const
{
    return NumTiles;
}

int32 FOdysseyTileAtlasLayout::GetNumColumns() const
{
    return NumColumns;
}

int32 FOdysseyTileAtlasLayout::GetNumRows() const
{
    return NumRows;
}

int32 FOdysseyTileAtlasLayout::GetCapacity() const
{
    return NumColumns * NumRows;
}

FIntPoint FOdysseyTileAtlasLayout::GetExtent() const
{
    return FIntPoint(NumColumns, NumRows) * TileSize;
}

FIntPoint FOdysseyTileAtlasLayout::GetSlotOrigin(int32 InIndex) const
{
    return FIntPoint(InIndex % NumColumns, InIndex / NumColumns) * TileSize;
}
