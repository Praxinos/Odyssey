// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "PixelFormat.h"

#include "OdysseyTileGPUCache.h"
#include "OdysseyTileId.h"

class FOdysseyTile;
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
    /** Whether a step of GetTileTextures settled the promise or future of a request. */
    enum class ETextureRequest : uint8
    {
        /** The request is settled: its future gets its value without a further step. */
        Resolved,
        /** The request still needs the next step. */
        Unresolved,
    };

    /**
     * Resolves the request of InTile from its creation texture, if any. InOutTileLock must hold InTile's mutex; it is
     * released when the request is resolved on the render thread, and held otherwise.
     * Returns Resolved when the creation texture is still pending or holds a texture, Unresolved when InTile has no
     * creation texture or it holds a null handle.
     */
    static ETextureRequest ResolveFromCreationTexture(const FOdysseyTile& InTile, FScopeLock& InOutTileLock, TPromise<TSharedPtr<FOdysseyTileTextureHandle>>& InOutPromise);

    /**
     * Resolves the request of InKey from GPUCache: fulfils InOutPromise with a cached texture, or replaces
     * OutRequestFuture by the future of an upload already pending for InKey. Returns Unresolved when neither exists.
     */
    ETextureRequest ResolveFromGPUCache(const FOdysseyTileGPUCache::FKey& InKey, TPromise<TSharedPtr<FOdysseyTileTextureHandle>>& InOutPromise, TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>& OutRequestFuture) const;

    /**
     * Adds the upload of InBuffer for InKey to OutUploads with InPromise, and registers InRequestFuture in GPUCache as
     * pending for InKey, so later requests of InKey share it.
     */
    void QueueUpload(const FOdysseyTileGPUCache::FKey& InKey, const FSharedBuffer& InBuffer, TPromise<TSharedPtr<FOdysseyTileTextureHandle>>&& InPromise, const TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>& InRequestFuture, TArray<FOdysseyTileGPUCache::FUpload>& OutUploads) const;

    /** The tiles to read. */
    const FOdysseyTileTable& Table;
    /** Caches the textures and uploads the missing ones. */
    FOdysseyTileGPUCache& GPUCache;
    /** Counts the texture requests. */
    FOdysseyTileManagerStats& Stats;
};
