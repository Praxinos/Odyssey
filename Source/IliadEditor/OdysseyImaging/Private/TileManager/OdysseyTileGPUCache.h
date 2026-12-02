// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Memory/SharedBuffer.h"
#include "Misc/ScopeLock.h"
#include "PixelFormat.h"
#include "RenderGraphBuilder.h"

class FOdysseyTileAtlasTexture;
class FOdysseyTileData;
class FOdysseyTileManagerStats;
class FOdysseyTileTextureHandle;
class FRHICommandListImmediate;

/**
 * Keeps the most recently used tile textures on the GPU within a budget, packed into cache atlases of GPUCachePageBytes.
 * Any thread unless stated; used from the game and render threads, under the GPU cache lock. It takes no other lock while
 * holding it.
 */
class FOdysseyTileGPUCache
{
public:
    /** Designates the texture of one tile data at one size and format. */
    struct FKey
    {
        /** Creates the key of the texture of InTileData at InTileSize and InFormat. */
        FKey(const FOdysseyTileData* InTileData, uint32 InTileSize, EPixelFormat InFormat)
            : TileData(InTileData), TileSize(InTileSize), Format(InFormat)
        {
        }

        /** The tile data whose pixels the texture holds; the tile data store keeps it alive for the session. */
        const FOdysseyTileData* TileData;
        /** The width and height of the tile, in pixels. */
        uint32 TileSize;
        /** The pixel format of the texture. */
        EPixelFormat Format;

        /** True when both keys designate the same texture. */
        bool operator==(const FKey&) const = default;
        /** Hashes the key for the maps of the cache. */
        friend uint32 GetTypeHash(const FKey& Key)
        {
            return HashCombine(PointerHash(Key.TileData),
                HashCombine(::GetTypeHash(Key.TileSize), ::GetTypeHash(uint32(Key.Format))));
        }
    };

    /** One tile for UploadBatch() to upload. */
    struct FUpload
    {
        /** The texture to create. */
        FKey Key;
        /** The pixels of the tile, in the format of Key. */
        FSharedBuffer Buffer;
        /** Fulfilled on the render thread as UploadBatch() states. */
        TPromise<TSharedPtr<FOdysseyTileTextureHandle>> Promise;
    };

public:
    /** Creates an empty cache with no budget, counting into InStats, which must outlive it. */
    explicit FOdysseyTileGPUCache(FOdysseyTileManagerStats& InStats);

    /** Returns the cached texture of InKey and marks it as just used, or null. */
    TSharedPtr<FOdysseyTileTextureHandle> Find(const FKey& InKey);

    /** Returns the texture of InKey whose upload is queued, or an invalid future. */
    TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> FindPending(const FKey& InKey) const;

    /** Records that the upload of InKey is queued and resolves InFuture, until Add() of InKey. */
    void AddPending(const FKey& InKey, TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> InFuture);

    /**
     * Uploads InUploads on the render thread and caches them; fulfills each promise with the cached texture, or the uploaded
     * one when the budget left no room. Every upload has InTileSize and InFormat, and its buffer holds exactly
     * InTileSize x InTileSize pixels of InFormat in bytes. Game thread.
     */
    void UploadBatch(uint32 InTileSize, EPixelFormat InFormat, TArray<FUpload> InUploads);

    /** Caches InHandle as the texture of InKey, unless the budget is 0 or InKey is cached; the upload of InKey is no longer pending. Render thread. */
    void Add(const FKey& InKey, TSharedPtr<FOdysseyTileTextureHandle> InHandle);

    /** Drops every cached texture; the queued uploads stay pending. */
    void Clear();

    /** Sets the budget, in bytes; 0 clears the cache, any other value queues a maintenance. */
    void SetBudget(uint64 InBytes);

    /** Queues a maintenance on the render thread, unless one is queued already. */
    void RequestMaintenance();

    /**
     * Keeps the most recently used textures that fit in the budget and repacks them into full cache atlases. Does nothing
     * unless the cache changed since the last maintenance. Render thread.
     */
    void Maintain(FRHICommandListImmediate& RHICmdList);

    /** Returns the number of tiles of InTileSize and InFormat an upload atlas holds at most: a power of two within the budget. */
    uint32 GetMaxTilesPerAtlas(uint32 InTileSize, EPixelFormat InFormat) const;

    /** Returns the number of atlases the cached textures use. For tests. */
    int32 GetNumAtlasesForTests() const;

    /** Returns true when every cached texture is in a cache atlas. */
    bool IsCompactedForTests() const;

    /** Returns true when InKey is cached. */
    bool ContainsForTests(const FKey& InKey) const;

private:
    /** One entry of Textures. */
    struct FCachedTile
    {
        /** The texture. */
        TSharedPtr<FOdysseyTileTextureHandle> Handle;
        /** The value of UseCounter when the texture was last used. */
        uint64 LastUsed = 0;
    };

    /** One entry of Textures copied out by a maintenance. */
    struct FItem
    {
        /** The key of the entry in Textures, which it keeps through packing. */
        FKey Key;
        /** The entry, as it was when copied. */
        FCachedTile Tile;
    };

    /** The kept items of one tile size and format, packed into cache pages of MaxTiles tiles. */
    struct FGroup
    {
        /** The width and height of the tiles, in pixels. */
        uint32 TileSize;
        /** The pixel format of the tiles. */
        EPixelFormat Format;
        /** The number of tiles of a full cache page. */
        uint32 MaxTiles;
        /** The results of PageBytes() for this group, by number of tiles. */
        TMap<uint32, uint64> PageSizes;
        /** The kept items of the group, from the most to the least recently used. */
        TArray<FItem> Items;
    };

    /** What a maintenance copies out of the cache under Mutex. */
    struct FSnapshot
    {
        /** The value of BudgetBytes. */
        uint64 Budget = 0;
        /** The value of Revision, to detect a clear or budget change made while packing. */
        uint64 StartRevision = 0;
        /** The entries of Textures. */
        TArray<FItem> Items;
    };

    /** Which items a maintenance keeps, and in which group it packs them. */
    struct FPlan
    {
        /** The groups, keyed by GroupId(), each holding its kept items. */
        TMap<uint64, FGroup> Groups;
        /** The number of kept items, the most recently used ones. */
        int32 NumKept = 0;
    };

private:
    /** Recomputes Atlases and AtlasBytes from Textures and publishes them to the stats. Mutex must be held. */
    void UpdateStats();

    /**
     * Returns false when the cache did not change since the last maintenance; otherwise clears bDirty, sets the budget and
     * revision of OutSnapshot, and appends the entries of Textures to OutSnapshot.Items. Takes Mutex.
     */
    bool TryTakeSnapshot(FSnapshot& OutSnapshot);

    /**
     * Sorts InOutItems from the most to the least recently used and keeps the longest prefix whose packed cache pages fit in
     * InBudget, as the RHI allocates them. Render thread.
     */
    static FPlan PlanPacking(TArray<FItem>& InOutItems, uint64 InBudget);

    /** Returns the id of the group of the textures of InKey: one per tile size and format. */
    static uint64 GroupId(const FKey& InKey);

    /** Returns one empty group per tile size and format of InItems, in the order they first appear. */
    static TMap<uint64, FGroup> BuildGroups(TConstArrayView<FItem> InItems);

    /** Returns the bytes the RHI allocates for a cache page of InCount tiles of InOutGroup, which caches it. */
    static uint64 PageBytes(FGroup& InOutGroup, uint32 InCount);

    /** Returns the bytes of the cache pages packing the first InCount items of InItems, whose groups are InOutGroups. */
    static uint64 PackedBytes(TConstArrayView<FItem> InItems, TMap<uint64, FGroup>& InOutGroups, int32 InCount);

    /** Returns the length of the longest prefix of InItems whose packed cache pages fit in InBudget. */
    static int32 FindNumKept(TConstArrayView<FItem> InItems, TMap<uint64, FGroup>& InOutGroups, uint64 InBudget);

    /** Adds the first InNumKept items of InItems to their group of InOutGroups, in order. */
    static void AssignKeptItems(TConstArrayView<FItem> InItems, int32 InNumKept, TMap<uint64, FGroup>& InOutGroups);

    /**
     * Packs the kept items of InPlan into cache pages: full cache pages and already packed pages stay untouched, the other
     * items are copied into new cache atlases. Returns the entries of the packed cache. Render thread.
     */
    static TMap<FKey, FCachedTile> CopyIntoPages(FRHICommandListImmediate& RHICmdList, const FPlan& InPlan);

    /** Adds to OutPacked the items of InGroup, copying into new cache atlases through GraphBuilder those not already packed. */
    static void CopyGroupIntoPages(FRHICommandListImmediate& RHICmdList, FRDGBuilder& GraphBuilder, const FGroup& InGroup, TMap<FKey, FCachedTile>& OutPacked);

    /** Adds to OutPacked, unchanged, the items of InGroup that fill a full cache page, and returns the others. */
    static TArray<FItem> KeepFullPages(const FGroup& InGroup, TMap<FKey, FCachedTile>& OutPacked);

    /** Returns true when the InCount items of InToPack from InStart already fill one cache atlas of InGroup sized to them. */
    static bool IsPageAlreadyPacked(const FGroup& InGroup, TConstArrayView<FItem> InToPack, int32 InStart, uint32 InCount);

    /** Adds to OutPacked, unchanged, the InCount items of InToPack from InStart. */
    static void KeepPage(TConstArrayView<FItem> InToPack, int32 InStart, uint32 InCount, TMap<FKey, FCachedTile>& OutPacked);

    /** Copies through GraphBuilder the InCount items of InToPack from InStart into a new cache atlas of InGroup, and adds them to OutPacked. */
    static void CopyPage(FRHICommandListImmediate& RHICmdList, FRDGBuilder& GraphBuilder, const FGroup& InGroup, TConstArrayView<FItem> InToPack, int32 InStart, uint32 InCount, TMap<FKey, FCachedTile>& OutPacked);

    /**
     * Replaces Textures with InOutPacked, keeping the current LastUsed of each entry, and returns true. Returns false, and
     * marks the cache dirty, when a clear or budget change happened since InStartRevision. Takes Mutex.
     */
    bool TryPublish(uint64 InStartRevision, TMap<FKey, FCachedTile>& InOutPacked);

    /** Adds to GraphBuilder a pass writing the InTileSize x InTileSize pixels of InBuffer into OutAtlasTexture at InTilePositionInAtlas. */
    static void AddWriteTilePass(FRDGBuilder& GraphBuilder, FRDGTextureRef OutAtlasTexture, FIntPoint InTilePositionInAtlas, uint32 InTileSize, FSharedBuffer InBuffer);

private:
    /** Counts the cached tiles, their bytes and the uploads. */
    FOdysseyTileManagerStats& Stats;
    /** The GPU cache lock: guards every member below except bMaintenanceQueued. */
    mutable FCriticalSection Mutex;
    /** The cached textures. */
    TMap<FKey, FCachedTile> Textures;
    /** The textures whose upload is queued, so that a second request waits for the same upload. */
    TMap<FKey, TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>> PendingTextures;
    /** Each atlas the handles of Textures use, once, keyed by address, so that its memory counts once in AtlasBytes. */
    TMap<FOdysseyTileAtlasTexture*, TSharedPtr<FOdysseyTileAtlasTexture>> Atlases;
    /** The bytes of Atlases. */
    uint64 AtlasBytes = 0;
    /** The budget of AtlasBytes; 0 disables the cache. */
    uint64 BudgetBytes = 0;
    /** Increases at every use, to order the textures from the least to the most recently used. */
    uint64 UseCounter = 0;
    /** Increases at every clear or budget change, so that a maintenance started before is not published. */
    uint64 Revision = 0;
    /** True when Textures or BudgetBytes changed since the last maintenance. */
    bool bDirty = false;
    /** True while a maintenance is queued on the render thread. */
    TAtomic<bool> bMaintenanceQueued{false};
};
