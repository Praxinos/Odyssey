// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileReader.h"

#include "Misc/ScopeLock.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderingThread.h"

#include "TileManager/OdysseyTile.h"
#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileGPUCache.h"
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
// pending upload shares its future.
TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>>
FOdysseyTileReader::GetTileTextures(TConstArrayView<FOdysseyTileId> InTileIds, uint32 InTileSize, EPixelFormat InTileFormat) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileReader::GetTileTextures);

    check(IsInGameThread());
    const int32 NumRequestedTiles = InTileIds.Num();
    Stats.AddTileTextureRequests(NumRequestedTiles);
    TArray<FOdysseyTileGPUCache::FUpload> Uploads;
    Uploads.Reserve(InTileIds.Num());

    TArray<TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>> Futures;
    Futures.Reserve(InTileIds.Num());

    for (int i = 0; i < InTileIds.Num(); i++)
    {
        const FOdysseyTileId& TileId = InTileIds[i];

        TPromise<TSharedPtr<FOdysseyTileTextureHandle>> Promise;
        TFuture<TSharedPtr<FOdysseyTileTextureHandle>> UniqueFuture = Promise.GetFuture();
        TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> Future = UniqueFuture.Share();
        Futures.Add(MoveTemp(Future));

        TSharedPtr<FOdysseyTile> Tile;
        if (Table.FindTile(TileId, Tile) != EOdysseyTileLookup::Found)
        {
            Promise.SetValue(TSharedPtr<FOdysseyTileTextureHandle>());
            continue;
        }

        //We read the tile here
        //We lock its mutex to ensure it is not modified by another thread
        FScopeLock TileLock(&Tile->Mutex);

        //Check if the Tile has a CreationTexture
        //Indicating the Tile's ReadBack has not yet finished
        //Rely on CreationTexture if it exists
        if (Tile->CreationTexture.IsValid())
        {
            if (!Tile->CreationTexture.IsReady())
            {
                // The producer is already queued. Keep its shared state alive independently of FOdysseyTile,
                // and resolve this request on the render thread without blocking or holding Tile->Mutex.
                TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> PendingTexture = Tile->CreationTexture;
                TileLock.Unlock();
                ENQUEUE_RENDER_COMMAND(FOdysseyTileReader_ResolvePendingTexture)(
                    [PendingTexture, Promise = MoveTemp(Promise)](FRHICommandListImmediate&) mutable
                    {
                        Promise.SetValue(PendingTexture.Get());
                    });
                continue;
            }
            TSharedPtr<FOdysseyTileTextureHandle> TileTextureHandle = Tile->CreationTexture.Get();
            if (TileTextureHandle.IsValid())
            {
                Promise.SetValue(TileTextureHandle);
                continue;
            }
        }

        // The readback has finished, so only TileData is read from here on and Tile->Mutex can be released.
        TSharedPtr<FOdysseyTileData> TileData = Tile->TileData.Get();
        TileLock.Unlock();

        //CreationTexture is Null indicating ReadBack has finished
        //The Tile's Buffer should be available
        //Rely on the Tile's Buffer to create a TextureRHIRef
        if (!TileData)
        {
            Promise.SetValue(TSharedPtr<FOdysseyTileTextureHandle>());
            continue;
        }

        const FOdysseyTileGPUCache::FKey Key{TileData.Get(), InTileSize, InTileFormat};
        if (TSharedPtr<FOdysseyTileTextureHandle> Cached = GPUCache.Find(Key))
        {
            Promise.SetValue(MoveTemp(Cached));
            continue;
        }

        TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> Pending = GPUCache.FindPending(Key);
        if (Pending.IsValid())
        {
            Futures.Last() = MoveTemp(Pending);
            Promise.SetValue(nullptr);
            continue;
        }

        FSharedBuffer Buffer;
        if (!TileData->GetUncompressedBuffer(Buffer))
        {
            //Tile's Buffer could not be retrieved
            //indicating an empty Tile
            Promise.SetValue(TSharedPtr<FOdysseyTileTextureHandle>());
            continue;
        }

        Uploads.Add({Key, Buffer, MoveTemp(Promise)});
        const TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>>& RequestFuture = Futures.Last();
        GPUCache.AddPending(Key, RequestFuture);
    }

    if (!Uploads.IsEmpty())
    {
        GPUCache.UploadBatch(InTileSize, InTileFormat, MoveTemp(Uploads));
    }

    return Futures;
}
