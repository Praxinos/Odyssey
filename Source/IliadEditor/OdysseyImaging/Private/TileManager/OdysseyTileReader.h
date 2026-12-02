// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "PixelFormat.h"

#include "OdysseyTileId.h"

class FOdysseyTileGPUCache;
class FOdysseyTileManagerStats;
class FOdysseyTileTable;
class FOdysseyTileTextureHandle;

/** Provides the GPU textures of tiles designated by their id. */
class FOdysseyTileReader
{
public:
    /** Creates a reader of the tiles of InTable; InTable, InGPUCache and InStats must outlive it. */
    FOdysseyTileReader(const FOdysseyTileTable& InTable, FOdysseyTileGPUCache& InGPUCache, FOdysseyTileManagerStats& InStats);

    /**
     * Returns a future of the texture of each id of InTileIds at InTileSize and InTileFormat, in order. A future holds a
     * null handle for an empty tile or an id that designates none. Game thread only.
     * Does not wait for queued render commands: consume the futures in a render command queued after this call, or once
     * IsReady(). Resident CPU data may be loaded synchronously from the disk cache.
     */
    TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>> GetTileTextures(TConstArrayView<FOdysseyTileId> InTileIds, uint32 InTileSize, EPixelFormat InTileFormat) const;

private:
    /** The tiles to read. */
    const FOdysseyTileTable& Table;
    /** Caches the textures and uploads the missing ones. */
    FOdysseyTileGPUCache& GPUCache;
    /** Counts the texture requests. */
    FOdysseyTileManagerStats& Stats;
};
