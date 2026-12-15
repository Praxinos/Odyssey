// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Compression/CompressedBuffer.h"
#include "IO/IoHash.h"
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"
#include "RenderGraphBuilder.h"
#include "RHIGPUReadback.h"
#include "TickableEditorObject.h"
#include "TileManager/OdysseyTileDiskCacheDirectory.h"
#include "TileManager/OdysseyTileDiskCacheFile.h"
#include "OdysseyTileId.h"
#include "TileManager/OdysseyTile.h"
#include "TileManager/OdysseyTileAtlasTexture.h"
#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileDataEviction.h"
#include "TileManager/OdysseyTileDataStore.h"
#include "TileManager/OdysseyTileGPUCache.h"
#include "TileManager/OdysseyTileResidency.h"
#include "TileManager/OdysseyTileServices.h"
#include "TileManager/OdysseyTileTable.h"
#include "TileManager/OdysseyTileManagerStats.h"
#include "TileManager/OdysseyTileReader.h"
#include "TileManager/OdysseyTileTextureHandle.h"
#include "TileManager/OdysseyTileWriteSource.h"
#include "TileManager/OdysseyTileWriteTypes.h"
#include "TileManager/OdysseyTileWriter.h"

class UTexture;

/**
 * Holds every tile of the editor session: the pixels of all the UOdysseyTiledImage, deduplicated, compressed and cached
 * on the GPU, in RAM and on disk within the budgets of UOdysseyTileManagerSettings.
 * Started (Initialize()) and finalized by the OdysseyImaging module; no tile may be created before Initialize(). See Documentation/Doxygen/manual/Architecture/TiledImage.md.
 *
 * Pipeline of a write (CreateOrUpdateTiles, served by FOdysseyTileWriter):
 *   1. render thread: the writer draws the old tile and the source into a GPU atlas (the creation texture of each new
 *      FOdysseyTile), tests the empty tiles (AddAreTextureTilesEmptyPass) and enqueues a readback of the atlas;
 *   2. Tick (game thread) polls the readbacks; once one is ready, a render command processes it: an empty tile frees its
 *      slot in FOdysseyTileTable (Generation + 1); otherwise its pixels are hashed and deduplicated by FOdysseyTileDataStore,
 *      or become a new FOdysseyTileData, and the creation texture moves to FOdysseyTileGPUCache;
 *   3. thread pool: the data is compressed, then queued to the disk cache of the manager (FOdysseyTileDiskCacheFile, in
 *      the directory of FOdysseyTileDiskCacheDirectory);
 *   4. Tick: FOdysseyTileDataEviction releases the uncompressed buffers beyond MaxUncompressedSize, then the compressed
 *      buffers already on disk beyond MaxCompressedSize (least recently used first); they are reloaded when needed.
 * Reads (GetTileTextures, served by FOdysseyTileReader): pending creation texture, GPU cache hit, or an upload batched into
 * an atlas. FOdysseyTileGPUCache keeps the most recently used tiles within MaxGPUSize.
 *
 * Lock order: a lock is only taken while holding locks that precede it in one of these chains:
 *   - store lock -> FOdysseyTile::Mutex -> GPU cache lock;
 *   - table lock -> FOdysseyTile::Mutex;
 *   - store lock -> residency lock -> CacheStateMutex of FOdysseyTileData;
 *   - store lock -> disk file queue lock (QueueMutex of FOdysseyTileDiskCacheFile).
 * The store lock and the table lock are never held together.
 *
 * Known limitation: tiles are never released during an editor session; only their buffers are evicted.
 */
class FOdysseyTileManager
    : public FTickableEditorObject
{
public:
    static FOdysseyTileManager& Get();
    /** Returns the path of the manager's disk cache file; empty before Initialize(). */
    static FString GetDiskCachePath();

private:
    /**
     * Returns the disk cache of the manager. Any thread. The manager must be started (Initialize()); it stays valid,
     * closed, after Finalize().
     */
    static FOdysseyTileDiskCacheFile& GetDiskCacheFile();

public:
    //Public structs/classes
    using FCreatedTile = FOdysseyCreatedTile;

    using FTileTextureHandle = FOdysseyTileTextureHandle;

private:
    //Private structs/classes

    using FTileData = FOdysseyTileData;

    using FTile = FOdysseyTile;

public:
    /** Starts the manager and creates its disk cache. Does nothing once started or finalized. Game thread. */
    void Initialize();
    /**
     * Ends the manager: blocks until the pending tiles are written, then releases its disk and GPU caches. Does nothing
     * unless started. Game thread.
     */
    void Finalize();

    /**
     * Forces Tile Eviction
     * Will respect TileManager Settings
     */
    void EvictTiles();

    /** Used for debug purposes
     * Evicts ALL Tiles from memory
     * Does not respect TileManager Settings
     */
    void EvictAllTiles();

public:

    using FGetExistingTileId = FOdysseyGetExistingTileId;

    /** Single-rect texture form of CreateOrUpdateTiles(const FOdysseyTileWriteSource&, ...): InRect lands at InPosition in the tile space. */
    TArray<FCreatedTile> CreateOrUpdateTiles(
        UTexture* InTexture,
        FIntRect InRect,
        FIntPoint InPosition,
        uint32 InTileSize,
        EPixelFormat InTileFormat,
        const FGetExistingTileId& InGetExistingTileId = FGetExistingTileId()
    );

    /** Texture form of CreateOrUpdateTiles(const FOdysseyTileWriteSource&, ...); nothing is created for a null texture. */
    TArray<FCreatedTile> CreateOrUpdateTiles(
        UTexture* InTexture,
        TConstArrayView<FIntRect> InRects,
        FIntPoint InOffset,
        uint32 InTileSize,
        EPixelFormat InTileFormat,
        const FGetExistingTileId& InGetExistingTileId = FGetExistingTileId()
    );

    /**
     * Creates tiles from areas of a source; prefer it to one call per rect.
     * @param InSource The pixels to copy from; nothing is created when it is invalid
     * @param InRects The source rects to copy from, clipped to the source; areas that touch the same tile are all written into its new tile
     * @param InOffset Offset from a source pixel to its position in the tile space, in pixels
     * @param InTileSize Width and height of the tile to create in pixels, tiles are always squares
     * @param InTileFormat The tile pixel format
     * @param InGetExistingTileId Returns the id of the tile already at a tile coordinate, if any: the pixels of a tile that
     *                            the rects cover partially are kept outside the rects.
     * @return The new tile of each tile coordinate the rects touch, once each. Game thread.
     */
    TArray<FCreatedTile> CreateOrUpdateTiles(
        const FOdysseyTileWriteSource& InSource,
        TConstArrayView<FIntRect> InRects,
        FIntPoint InOffset,
        uint32 InTileSize,
        EPixelFormat InTileFormat,
        const FGetExistingTileId& InGetExistingTileId = FGetExistingTileId()
    );

    /**
     * Creates a tile from saved data (UOdysseyTiledImage::Serialize), deduplicated with the existing data of the same hash.
     * The data is decompressed on first use. Game thread.
     */
    FOdysseyTileId CreateTile(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer);

    /**
     * Creates the tiles of an area given as CPU pixels, deduplicated with the existing data, without going through the GPU.
     * Game thread only. Pixels of the touched tiles outside the area are transparent. A tile whose alpha is 0 everywhere is empty: no tile is
     * created for it, -0 counting as 0 and NaN as content, as for the tiles created from a texture.
     * @param InPosition The position of the top-left pixel of the area, in pixels; a multiple of InTileSize.
     * @param InSize The size of the area, in pixels.
     * @param InPixels The pixels of the area in the tile pixel format, in rows of InSize.X pixels.
     * @param InTileSize Width and height of the tiles in pixels.
     * @param InTileFormat The tile pixel format: PF_R8G8B8A8, PF_FloatRGBA or PF_A32B32G32R32F.
     * @return For each tile coordinate the area touches, its new tile; an invalid id for an empty tile.
     *         Empty when InTileSize is invalid, InSize is not positive, InPixels is too short or InTileFormat is unsupported.
     */
    TArray<FCreatedTile> CreateTilesFromPixels(FIntPoint InPosition, FIntPoint InSize, FMemoryView InPixels, uint32 InTileSize, EPixelFormat InTileFormat);

    /**
     * Returns a future of the texture of each id of InTileIds at InTileSize and InTileFormat, in order. A future holds a
     * null handle for an empty tile or an id that designates none. A future also holds a null handle, and an error is
     * logged, for a tile whose pixels are not InTileSize x InTileSize pixels of InTileFormat in bytes, or whose readback
     * is still pending in a texture of another tile size or pixel format. Game thread only.
     * Does not wait for queued render commands: consume the futures in a render command queued after this call, or once
     * IsReady(). The pixels of an evicted tile may be decompressed or read from the disk cache synchronously.
     */
    TArray<TSharedFuture<TSharedPtr<FTileTextureHandle>>> GetTileTextures(const TArray<FOdysseyTileId>& InTileIds, uint32 InTileSize, EPixelFormat InTileFormat) const;

    /** Blocking game-thread access for serialization; may wait for GPU readback, compression and disk I/O.
     * Returns true with a null buffer for an empty tile, and false on a data retrieval error. */
    bool GetTileCompressedBuffer(FOdysseyTileId InTileId, FCompressedBuffer& OutBuffer);
    bool GetTileCompressedBuffer(FOdysseyTileId InTileId, FCompressedBuffer& OutBuffer) const;

    /** Blocking game-thread access; may wait for GPU readback. */
    bool GetTileHash(FOdysseyTileId InTileId, FIoHash& OutHash);

    FOdysseyTileManagerStats& GetStats();
    /** Returns the counters of the caches and of the activity of the tile manager, to read them. */
    const FOdysseyTileManagerStats& GetStats() const;

    /**
     * Blocks until every tile's GPU readback is done and its data is written to the disk cache, and every queued render
     * command has run. Call EvictTiles() afterwards to apply the memory budgets now rather than at the next Tick. Intended
     * for explicit synchronization and shutdown. Game thread only.
     */
    void WaitUntilAllTilesAreCached();

    /** Writes the memory use, the tile counts and the budgets of the tile manager to the log. Game thread only. */
    void LogStats();

private:
    /** Snapshot of the tile manager's slot, tile data and readback counts. */
    struct FTileCounts
    {
        /** Tile slots allocated, live and free. */
        int64 NumSlots = 0;
        /** Tile slots holding a tile, that is, not on the free list. */
        int64 NumLiveSlots = 0;
        /** Distinct tile data entries after deduplication by content hash. */
        int64 NumUniqueTileData = 0;
        /** Tiles whose GPU readback has not completed yet. */
        int64 NumPendingReadbacks = 0;
    };

    /** Returns a snapshot of the tile counts. Game thread only. */
    [[nodiscard]] FTileCounts CreateTileCounts();

    /** Publishes the stats as trace counters, shown by Unreal Insights when the counters channel is traced. */
    void TraceStats();

private:
    // FTickableGameObject implementation
    virtual void Tick(float DeltaTime) override;
    /** Ticks until Finalize(). */
    virtual bool IsTickable() const override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FOdysseyTileManager, STATGROUP_Tickables); }

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FOdysseyTileManagerTestAccess;
#endif

    // The members are declared in the order of their dependencies, so that each one is destroyed before those it uses.
    // The disk cache comes last on purpose: TileDataStore reaches it only through GetDiskCacheFile(), and Finalize()
    // closes it before the members are destroyed.

    /** The counters of the caches and of the activity of the tile manager. */
    FOdysseyTileManagerStats Stats;
    /** The residency of every tile data of the manager; TileDataStore and Eviction point to it. */
    FOdysseyTileResidency Residency;
    /** Every tile data of the manager, deduplicated by content. */
    FOdysseyTileDataStore TileDataStore{ FOdysseyTileServices{ &Stats, &Residency, &FOdysseyTileManager::GetDiskCacheFile } };
    /** The slots of the tiles of the manager. */
    FOdysseyTileTable Table;
    /** The tile textures kept on the GPU. */
    FOdysseyTileGPUCache GPUCache{ Stats };
    /** Serves GetTileTextures() over Table. */
    FOdysseyTileReader Reader{ Table, GPUCache, Stats };
    /** Serves CreateOrUpdateTiles() and the readbacks of the tiles it creates. */
    FOdysseyTileWriter Writer{ Table, TileDataStore, GPUCache, Reader };
    /** Evicts tile buffers from RAM under the budgets of UOdysseyTileManagerSettings. */
    FOdysseyTileDataEviction Eviction{ Residency, Stats };
    /** The stages of the manager's lifetime. */
    enum class ELifecycle : uint8
    {
        /** Initialize() has not run. */
        NotStarted,
        /** Between Initialize() and Finalize(). */
        Started,
        /** Finalize() has run. */
        Finalized,
    };

    /** The current stage of the manager; Initialize() and Finalize() change it on the game thread. */
    ELifecycle Lifecycle = ELifecycle::NotStarted;
    TUniquePtr<FOdysseyTileDiskCacheDirectory> DiskCacheDirectory;
    /**
     * File the tile buffers are cached to and reloaded from. Created with DiskCacheDirectory, closed by Finalize(); destroyed
     * before DiskCacheDirectory.
     */
    TUniquePtr<FOdysseyTileDiskCacheFile> CacheFile;
};
