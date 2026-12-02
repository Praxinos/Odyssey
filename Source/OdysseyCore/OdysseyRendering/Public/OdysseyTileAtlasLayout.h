// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** Places tiles of the same size in an atlas, row after row; the slot of a tile is its index in a list of tiles. */
class ODYSSEYRENDERING_API FOdysseyTileAtlasLayout
{
public:
    /**
     * @param InTileSize The size of a tile, in pixels; at least 1, a smaller value is logged and replaced by 1.
     * @param InNumTiles The number of slots; at least 1, a smaller value is logged and replaced by 1.
     */
    FOdysseyTileAtlasLayout(int32 InTileSize, int32 InNumTiles);

    /** Returns the size of a side of a tile, in pixels. */
    int32 GetTileSize() const;
    /** Returns the number of slots. */
    int32 GetNumTiles() const;
    /** Returns the number of slots in a row of the atlas. */
    int32 GetNumColumns() const;
    /** Returns the size of the atlas, in pixels. */
    FIntPoint GetExtent() const;
    /** Returns the top-left corner of a slot in the atlas, in pixels; InIndex is in [0, GetNumTiles()). */
    FIntPoint GetSlotOrigin(int32 InIndex) const;

private:
    /** The size of a tile, in pixels. */
    int32 TileSize;
    /** Sets the number of rows of the atlas. */
    int32 NumTiles;
    /** Set at construction so that the atlas is close to a square; the extent and the slot origins derive from it. */
    int32 NumColumns;
};
