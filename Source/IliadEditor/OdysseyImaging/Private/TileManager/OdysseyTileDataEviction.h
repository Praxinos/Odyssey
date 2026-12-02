// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

class FOdysseyTileManagerStats;
class FOdysseyTileResidency;

/** Chooses the tile buffers that leave the RAM under the budgets. Game thread; holds the residency lock while it evicts. */
class FOdysseyTileDataEviction
{
public:
    /** Creates an eviction over InResidency and InStats, which must outlive it. */
    FOdysseyTileDataEviction(FOdysseyTileResidency& InResidency, FOdysseyTileManagerStats& InStats);

    /**
     * Releases the least recently used uncompressed buffers until their size is at most InMaxUncompressedSize, then the
     * compressed ones until theirs is at most InMaxCompressedSize, in bytes. Only the buffers that
     * FOdysseyTileData::TryEvictUncompressed() and TryEvictCompressed() may release leave the RAM; a compressed buffer
     * kept after a failed disk write still counts against InMaxCompressedSize.
     */
    void EvictTiles(uint64 InMaxUncompressedSize, uint64 InMaxCompressedSize);

private:
    /** Orders the buffers to evict. */
    FOdysseyTileResidency& Residency;
    /** Measures the buffers held in RAM. */
    FOdysseyTileManagerStats& Stats;
};
