// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/**
 * Chooses the tile buffers that leave the RAM under the budgets, the least recently used first.
 * TODO(tile-manager-split): S5b makes it an object holding the residency and the stats of the tile manager.
 */
class FOdysseyTileDataEviction
{
public:
    /**
     * Releases the least recently used uncompressed buffers until their size is at most InMaxUncompressedSize, then the
     * compressed ones until theirs is at most InMaxCompressedSize. A buffer is released only once the disk cache holds it.
     */
    static void EvictTiles(uint64 InMaxUncompressedSize, uint64 InMaxCompressedSize);
};
