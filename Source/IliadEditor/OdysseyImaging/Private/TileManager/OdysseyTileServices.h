// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class FOdysseyTileDiskCacheFile;
class FOdysseyTileManagerStats;
class FOdysseyTileResidency;

/** What a tile data reaches outside itself, all owned by the tile manager, which outlives its tile data. */
struct FOdysseyTileServices
{
    /** Counts the buffers the tile data hold. */
    FOdysseyTileManagerStats* Stats = nullptr;
    /** Orders the buffers of the tile data resident in RAM. */
    FOdysseyTileResidency* Residency = nullptr;
    /** Returns the disk cache of the session, starting the session if needed. */
    TFunction<FOdysseyTileDiskCacheFile&()> GetDiskCacheFile;
};
