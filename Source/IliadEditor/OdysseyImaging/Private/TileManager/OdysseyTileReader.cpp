// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileReader.h"

#include "Logging/StructuredLog.h"
#include "Misc/ScopeLock.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderingThread.h"

#include "TileManager/OdysseyTile.h"
#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileGPUCache.h"
#include "TileManager/OdysseyTileManagerLog.h"
#include "TileManager/OdysseyTileManagerStats.h"
#include "TileManager/OdysseyTileTable.h"
#include "TileManager/OdysseyTileTextureHandle.h"

FOdysseyTileReader::FOdysseyTileReader(const FOdysseyTileTable& InTable, FOdysseyTileGPUCache& InGPUCache, FOdysseyTileManagerStats& InStats)
    : Table(InTable)
    , GPUCache(InGPUCache)
    , Stats(InStats)
{
}

// Resolves each tile from its pending creation texture, then from GPUCache, else adds it to one upload batch; data already
// pending upload shares its future. A buffer whose size differs from the requested geometry is never uploaded, as
// FOdysseyTileGPUCache::UploadBatch() requires; the mismatches are logged once per call.
TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>>
FOdysseyTileReader::GetTileTextures(TConstArrayView<FOdysseyTileId> InTileIds, uint32 InTileSize, EPixelFormat InTileFormat) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileReader::GetTileTextures);

    check(IsInGameThread());
    const int32 NumRequestedTiles = InTileIds.Num();
    Stats.AddTileTextureRequests(NumRequestedTiles);
    TArray<FOdysseyTileGPUCache::FUpload> Uploads;
    Uploads.Reserve(NumRequestedTiles);

    TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>> Futures;
    Futures.Reserve(NumRequestedTiles);

    const uint64 ExpectedTileBytes = uint64(InTileSize) * InTileSize * GPixelFormats[InTileFormat].BlockBytes;
    int32 NumMismatchedTiles = 0;

    for (const FOdysseyTileId& TileId : InTileIds)
    {
        TPromise<TSharedPtr<FOdysseyTileTextureHandle>> Promise;
        TFuture<TSharedPtr<FOdysseyTileTextureHandle>> UniqueFuture = Promise.GetFuture();
        TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> Future = UniqueFuture.Share();
        Futures.Add(MoveTemp(Future));
        TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>& RequestFuture = Futures.Last();

        TSharedPtr<FOdysseyTile> Tile;
        const EOdysseyTileLookup Lookup = Table.FindTile(TileId, Tile);
        if (Lookup != EOdysseyTileLookup::Found)
        {
            Promise.SetValue(TSharedPtr<FOdysseyTileTextureHandle>());
            continue;
        }

        // Tile->Mutex keeps the tile from being modified by another thread while it is read.
        FScopeLock TileLock(&Tile->Mutex);

        const ETextureRequest CreationTextureRequest = ResolveFromCreationTexture(*Tile, TileLock, Promise);
        if (CreationTextureRequest == ETextureRequest::Resolved)
        {
            continue;
        }

        // The readback has finished, so only TileData is read from here on and Tile->Mutex can be released.
        TSharedPtr<FOdysseyTileData> TileData = Tile->TileData.Get();
        TileLock.Unlock();

        if (!TileData)
        {
            Promise.SetValue(TSharedPtr<FOdysseyTileTextureHandle>());
            continue;
        }

        const FOdysseyTileGPUCache::FKey Key{TileData.Get(), InTileSize, InTileFormat};
        const ETextureRequest GPUCacheRequest = ResolveFromGPUCache(Key, Promise, RequestFuture);
        if (GPUCacheRequest == ETextureRequest::Resolved)
        {
            continue;
        }

        FSharedBuffer Buffer;
        if (!TileData->GetUncompressedBuffer(Buffer))
        {
            // No uncompressed buffer means an empty tile.
            Promise.SetValue(TSharedPtr<FOdysseyTileTextureHandle>());
            continue;
        }

        // Not registered as pending, so no other request shares the refused upload.
        if (Buffer.GetSize() != ExpectedTileBytes)
        {
            ++NumMismatchedTiles;
            Promise.SetValue(TSharedPtr<FOdysseyTileTextureHandle>());
            continue;
        }

        QueueUpload(Key, Buffer, MoveTemp(Promise), RequestFuture, Uploads);
    }

    if (NumMismatchedTiles > 0)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "GetTileTextures: %d tiles do not hold the %llu bytes of %ux%u pixels of %ls.", NumMismatchedTiles, ExpectedTileBytes, InTileSize, InTileSize, GPixelFormats[InTileFormat].Name);
    }

    if (!Uploads.IsEmpty())
    {
        GPUCache.UploadBatch(InTileSize, InTileFormat, MoveTemp(Uploads));
    }

    return Futures;
}

// A pending creation texture belongs to a producer already queued on the render thread: a render command queued after it
// fulfils the promise without blocking, and a copy of the future keeps its shared state alive independently of InTile.
FOdysseyTileReader::ETextureRequest
FOdysseyTileReader::ResolveFromCreationTexture(const FOdysseyTile& InTile, FScopeLock& InOutTileLock, TPromise<TSharedPtr<FOdysseyTileTextureHandle>>& InOutPromise)
{
    if (!InTile.CreationTexture.IsValid())
    {
        return ETextureRequest::Unresolved;
    }

    if (!InTile.CreationTexture.IsReady())
    {
        const TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> PendingTexture = InTile.CreationTexture;
        InOutTileLock.Unlock();
        ENQUEUE_RENDER_COMMAND(FOdysseyTileReader_ResolvePendingTexture)(
            [PendingTexture, Promise = MoveTemp(InOutPromise)](FRHICommandListImmediate&) mutable -> void
            {
                Promise.SetValue(PendingTexture.Get());
            });
        return ETextureRequest::Resolved;
    }

    const TSharedPtr<FOdysseyTileTextureHandle> TileTextureHandle = InTile.CreationTexture.Get();
    if (TileTextureHandle.IsValid())
    {
        InOutPromise.SetValue(TileTextureHandle);
        return ETextureRequest::Resolved;
    }

    return ETextureRequest::Unresolved;
}

// A pending upload already owns the promise that will fulfil its future, so the request takes that future and its own
// promise is fulfilled with a null handle nobody reads.
FOdysseyTileReader::ETextureRequest
FOdysseyTileReader::ResolveFromGPUCache(const FOdysseyTileGPUCache::FKey& InKey, TPromise<TSharedPtr<FOdysseyTileTextureHandle>>& InOutPromise, TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>& OutRequestFuture) const
{
    if (TSharedPtr<FOdysseyTileTextureHandle> Cached = GPUCache.Find(InKey))
    {
        InOutPromise.SetValue(MoveTemp(Cached));
        return ETextureRequest::Resolved;
    }

    TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> Pending = GPUCache.FindPending(InKey);
    if (Pending.IsValid())
    {
        OutRequestFuture = MoveTemp(Pending);
        InOutPromise.SetValue(nullptr);
        return ETextureRequest::Resolved;
    }

    return ETextureRequest::Unresolved;
}

// Registered before UploadBatch() runs, so that it covers the later ids of the same GetTileTextures() call.
void
FOdysseyTileReader::QueueUpload(const FOdysseyTileGPUCache::FKey& InKey, const FSharedBuffer& InBuffer, TPromise<TSharedPtr<FOdysseyTileTextureHandle>>&& InPromise, const TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>& InRequestFuture, TArray<FOdysseyTileGPUCache::FUpload>& OutUploads) const
{
    OutUploads.Add({InKey, InBuffer, MoveTemp(InPromise)});
    GPUCache.AddPending(InKey, InRequestFuture);
}
