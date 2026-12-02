// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTileAtlasLayout.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyTileAtlasLayout, Log, All);

FOdysseyTileAtlasLayout::FOdysseyTileAtlasLayout(int32 InTileSize, int32 InNumTiles)
    : TileSize(FMath::Max(InTileSize, 1))
    , NumTiles(FMath::Max(InNumTiles, 1))
    , NumColumns(1)
{
    if (InTileSize < 1 || InNumTiles < 1)
    {
        UE_LOGF(LogOdysseyTileAtlasLayout, Warning, "Invalid atlas of %d tiles of %d pixels: both are raised to at least 1.", InNumTiles, InTileSize);
    }
    const float Root = FMath::Sqrt(static_cast<float>(NumTiles));
    NumColumns = FMath::CeilToInt32(Root);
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

FIntPoint FOdysseyTileAtlasLayout::GetExtent() const
{
    const int32 NumRows = FMath::DivideAndRoundUp(NumTiles, NumColumns);
    return FIntPoint(NumColumns * TileSize, NumRows * TileSize);
}

FIntPoint FOdysseyTileAtlasLayout::GetSlotOrigin(int32 InIndex) const
{
    return FIntPoint(InIndex % NumColumns, InIndex / NumColumns) * TileSize;
}
