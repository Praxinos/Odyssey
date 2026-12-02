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

/**
 * Provides the GPU textures of tiles designated by their id. Game thread only. Holds the FOdysseyTile::Mutex of one tile
 * at a time, and releases it before it uses the GPU cache or the buffers of the tile data.
 */
class FOdysseyTileReader
{
public:
    /** Creates a reader of the tiles of InTable; InTable, InGPUCache and InStats must outlive it. */
    FOdysseyTileReader(const FOdysseyTileTable& InTable, FOdysseyTileGPUCache& InGPUCache, FOdysseyTileManagerStats& InStats);

    /** Returns the textures of InTileIds, as FOdysseyTileManager::GetTileTextures() states. */
    TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>> GetTileTextures(TConstArrayView<FOdysseyTileId> InTileIds, uint32 InTileSize, EPixelFormat InTileFormat) const;

private:
    /** Whether a step of GetTileTextures settled the promise or future of a request. */
    enum class ETextureRequest : uint8
    {
        /** The request is settled: its future gets its value without a further step. */
        Resolved,
        /** The request still needs the next step. */
        Unresolved,
        /** The request is settled with a null handle: the texture found is not of the requested size or format. */
        Mismatched,
    };

    /**
     * Resolves the request of InTile from its creation texture, if any. InOutTileLock must hold InTile's mutex; it is
     * released when the request is resolved on the render thread, and held otherwise.
     * Returns Resolved when the creation texture is still pending or holds a texture of InTileSize pixels of InTileFormat,
     * Mismatched when it holds a texture of another size or format, Unresolved when InTile has no creation texture or it
     * holds a null handle. A pending creation texture of another size or format resolves to a null handle, with an error
     * logged on the render thread.
     */
    static ETextureRequest ResolveFromCreationTexture(const FOdysseyTile& InTile, uint32 InTileSize, EPixelFormat InTileFormat, FScopeLock& InOutTileLock, TPromise<TSharedPtr<FOdysseyTileTextureHandle>>& InOutPromise);

    /** Returns whether InHandle designates a slot of InTileSize pixels in a texture of InTileFormat. */
    static bool HasGeometry(const FOdysseyTileTextureHandle& InHandle, uint32 InTileSize, EPixelFormat InTileFormat);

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
