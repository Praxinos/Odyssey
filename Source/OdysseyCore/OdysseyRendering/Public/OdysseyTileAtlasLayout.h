// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/**
 * Places tiles of the same size in an atlas, row after row; the slot of a tile is its index in a list of tiles.
 * A power-of-two number of tiles up to MaxColumns * MaxColumns fills the atlas without an empty slot.
 */
class ODYSSEYRENDERING_API FOdysseyTileAtlasLayout
{
public:
    /** The largest atlas is a square of this many tiles per side. */
    static constexpr int32 MaxColumns = 64;

public:
    /**
     * @param InTileSize The size of a tile, in pixels; at least 1, a smaller value is logged and replaced by 1.
     * @param InNumTiles The number of slots; at least 1, a smaller value is logged and replaced by 1.
     */
    FOdysseyTileAtlasLayout(int32 InTileSize, int32 InNumTiles);

    /** Returns the size of a side of a tile, in pixels. */
    int32 GetTileSize() const;
    /** Returns the number of slots asked for at construction. */
    int32 GetNumTiles() const;
    /** Returns the number of slots in a row of the atlas; at most MaxColumns. */
    int32 GetNumColumns() const;
    /** Returns the number of rows of the atlas; a power of two. */
    int32 GetNumRows() const;
    /** Returns the number of slots the atlas holds, GetNumColumns() * GetNumRows(); at least GetNumTiles(). */
    int32 GetCapacity() const;
    /** Returns the size of the atlas, in pixels. */
    FIntPoint GetExtent() const;
    /** Returns the top-left corner of a slot in the atlas, in pixels; InIndex is in [0, GetCapacity()). */
    FIntPoint GetSlotOrigin(int32 InIndex) const;

private:
    /** The size of a tile, in pixels. */
    int32 TileSize;
    /** The number of slots asked for; the rows and columns derive from it. */
    int32 NumTiles;
    /** The number of rows, set at construction; the extent derives from it. */
    int32 NumRows;
    /** The number of slots per row, set at construction; the extent and the slot origins derive from it. */
    int32 NumColumns;
};
