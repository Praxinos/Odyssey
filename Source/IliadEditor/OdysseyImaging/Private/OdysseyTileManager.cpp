// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTileManager.h"

#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "DynamicRHI.h"
#include "Engine/Texture.h"
#include "GlobalShader.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Logging/StructuredLog.h"
#include "ProfilingDebugging/CountersTrace.h"
#include "RenderingThread.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHI.h"
#include "ScreenPass.h"
#include "Stats/Stats.h"
#include "TextureResource.h"

#include "OdysseyAreTextureTilesEmptyShader.h"
#include "OdysseyTileManagerSettings.h"
#include "OdysseyTileUtils.h"

/**
 * A 64x64 Tiles Atlas of 64x64 RGBA8 pixels tiles
 * Is ~64MB on GPU
 */

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyTileManager, Log, All);

TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_RAMUncompressed, TEXT("Odyssey/TileManager/RAM uncompressed"));
TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_RAMCompressed, TEXT("Odyssey/TileManager/RAM compressed"));
TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_Disk, TEXT("Odyssey/TileManager/Disk"));
TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_GPUCache, TEXT("Odyssey/TileManager/GPU cache"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_LiveSlots, TEXT("Odyssey/TileManager/Live tile slots"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_UniqueTileData, TEXT("Odyssey/TileManager/Unique tile data"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_PendingReadBacks, TEXT("Odyssey/TileManager/Pending readbacks"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_GPUUploads, TEXT("Odyssey/TileManager/GPU uploads"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_TileTextureRequests, TEXT("Odyssey/TileManager/Tile texture requests"));

static FAutoConsoleCommand GOdysseyTileManagerDumpStatsCommand(
    TEXT("Odyssey.TileManager.DumpStats"),
    TEXT("Writes the memory use, the tile counts and the budgets of the Odyssey tile manager to the log."),
    FConsoleCommandDelegate::CreateLambda([]() -> void
    {
        FOdysseyTileManager::Get().LogStats();
    }));

/*static*/ FCriticalSection FOdysseyTileManager::FTileData::LRUMutex;

/*static*/ TDoubleLinkedList<TSharedPtr<FOdysseyTileManager::FTileData>> FOdysseyTileManager::FTileData::UncompressedLRU;
/*static*/ TDoubleLinkedList<TSharedPtr<FOdysseyTileManager::FTileData>> FOdysseyTileManager::FTileData::CompressedLRU;

FOdysseyTileManagerStats::FOdysseyTileManagerStats()
    : NumTilesUncompressed(0)
    , SizeUncompressed(0)
    , NumTilesCompressed(0)
    , SizeCompressed(0)
    , NumTilesOnDisk(0)
    , SizeOnDisk(0)
{

}

void
FOdysseyTileManagerStats::AddUncompressed(const FSharedBuffer& InBuffer)
{
    NumTilesUncompressed++;
    SizeUncompressed += InBuffer.GetSize();
}

void
FOdysseyTileManagerStats::AddCompressed(const FCompressedBuffer& InBuffer)
{
    NumTilesCompressed++;
    SizeCompressed += InBuffer.GetCompressedSize();
}

void
FOdysseyTileManagerStats::AddCachedOnDisk(int64 InSizeOnDisk)
{
    NumTilesOnDisk++;
    SizeOnDisk += InSizeOnDisk;
}

void
FOdysseyTileManagerStats::RemoveUncompressed(const FSharedBuffer& InBuffer)
{
    NumTilesUncompressed--;
    SizeUncompressed -= InBuffer.GetSize();
}

void
FOdysseyTileManagerStats::RemoveCompressed(const FCompressedBuffer& InBuffer)
{
    NumTilesCompressed--;
    SizeCompressed -= InBuffer.GetCompressedSize();
}

int64
FOdysseyTileManagerStats::GetNumTilesUncompressed() const
{
    return NumTilesUncompressed;
}

int64
FOdysseyTileManagerStats::GetSizeUncompressed() const
{
    return SizeUncompressed;
}

int64
FOdysseyTileManagerStats::GetNumTilesCompressed() const
{
    return NumTilesCompressed;
}

int64
FOdysseyTileManagerStats::GetSizeCompressed() const
{
    return SizeCompressed;
}

int64
FOdysseyTileManagerStats::GetNumTilesOnDisk() const
{
    return NumTilesOnDisk;
}

int64
FOdysseyTileManagerStats::GetSizeOnDisk() const
{
    return SizeOnDisk;
}

void
FOdysseyTileManagerStats::AddGPUUploads(uint64 InNumTiles)
{
    GPUUploadCount += InNumTiles;
}

void
FOdysseyTileManagerStats::AddTileTextureRequests(uint64 InNumTiles)
{
    TileTextureRequestCount += InNumTiles;
}

uint64
FOdysseyTileManagerStats::GetGPUUploadCount() const
{
    return GPUUploadCount.Load();
}

uint64
FOdysseyTileManagerStats::GetTileTextureRequestCount() const
{
    return TileTextureRequestCount.Load();
}

//static
FOdysseyTileManager&
FOdysseyTileManager::Get()
{
    static FOdysseyTileManager self;
    return self;
}

//static
FString
FOdysseyTileManager::GetCacheOnDiskPath()
{
    FOdysseyTileManager& Manager = Get();
    if (!Manager.CacheSession)
    {
        Manager.Initialize();
    }
    return Manager.CacheSession->GetCacheFilePath();
}

//static
FOdysseyTileDiskCacheFile&
FOdysseyTileManager::GetCacheOnDiskFile()
{
    FOdysseyTileManager& Manager = Get();
    if (!Manager.CacheSession)
    {
        Manager.Initialize();
    }
    return *Manager.CacheFile;
}

void
FOdysseyTileManager::Initialize()
{
    if (CacheSession)
        return;

    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::Initialize);

    CacheSession = MakeUnique<FOdysseyTileDiskCacheDirectory>(
        FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), TEXT("OdysseyTileManager")));
    CacheSession->Initialize();
    const FString& CacheFilePath = CacheSession->GetCacheFilePath();
    CacheFile = MakeUnique<FOdysseyTileDiskCacheFile>(CacheFilePath);
    SetGPUCacheBudget(FMath::Min<uint64>(UOdysseyTileManagerSettings::Get()->MaxGPUSize, MAX_int64 / 1000000) * 1000000);
}

void
FOdysseyTileManager::Finalize()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::Finalize);
    if (!CacheSession)
    {
        return;
    }
    WaitUntilAllTilesAreCached(false);
    // Buffers of tiles no slot references any more may still be queued; write them before the directory is deleted.
    CacheFile->Close();
    FlushRenderingCommands();
    SetGPUCacheBudget(0);
    CacheSession->Finalize();
}

TSharedPtr<FOdysseyTileManager::FTileTextureHandle> FOdysseyTileManager::FindGPUTexture(const FGPUCacheKey& Key)
{
    FScopeLock Lock(&GPUCacheMutex);
    if (FGPUCachedTile* Tile = GPUTextures.Find(Key))
    {
        Tile->LastUsed = ++GPUUseCounter;
        return Tile->Handle;
    }
    return nullptr;
}

void FOdysseyTileManager::UpdateGPUCacheStats()
{
    GPUAtlases.Reset();
    GPUCacheBytes = 0;
    for (const auto& Pair : GPUTextures)
    {
        const TSharedPtr<FTileAtlas>& Atlas = Pair.Value.Handle->Atlas;
        if (!GPUAtlases.Contains(Atlas.Get()))
        {
            GPUCacheBytes += Atlas->GetSizeInBytes();
            GPUAtlases.Add(Atlas.Get(), Atlas);
        }
    }
    Stats.SetGPUCacheStats(GPUTextures.Num(), GPUCacheBytes);
}

void FOdysseyTileManager::CacheGPUTexture(const FGPUCacheKey& Key, TSharedPtr<FTileTextureHandle> Handle)
{
    FScopeLock Lock(&GPUCacheMutex);
    PendingGPUTextures.Remove(Key);
    if (!Handle || GPUCacheBudget == 0)
    {
        return;
    }
    if (FGPUCachedTile* Existing = GPUTextures.Find(Key))
    {
        Existing->LastUsed = ++GPUUseCounter;
        return;
    }
    const TSharedPtr<FTileAtlas> Atlas = Handle->Atlas;
    GPUTextures.Add(Key, {MoveTemp(Handle), ++GPUUseCounter});
    if (!GPUAtlases.Contains(Atlas.Get()))
    {
        GPUAtlases.Add(Atlas.Get(), Atlas);
        GPUCacheBytes += Atlas->GetSizeInBytes();
    }
    bGPUCacheDirty = true;
    Stats.SetGPUCacheStats(GPUTextures.Num(), GPUCacheBytes);
}

void FOdysseyTileManager::ClearGPUCache()
{
    FScopeLock Lock(&GPUCacheMutex);
    GPUTextures.Reset();
    GPUAtlases.Reset();
    GPUCacheBytes = 0;
    bGPUCacheDirty = false;
    ++GPUCacheRevision;
    Stats.SetGPUCacheStats(0, 0);
}

void FOdysseyTileManager::SetGPUCacheBudget(uint64 Bytes)
{
    {
        FScopeLock Lock(&GPUCacheMutex);
        if (GPUCacheBudget != Bytes)
        {
            GPUCacheBudget = Bytes;
            bGPUCacheDirty = true;
            ++GPUCacheRevision;
        }
    }
    if (Bytes == 0)
    {
        ClearGPUCache();
    }
    else
    {
        RequestGPUCacheMaintenance();
    }
}

void FOdysseyTileManager::RequestGPUCacheMaintenance()
{
    if (bGPUCacheMaintenanceQueued.Exchange(true))
    {
        return;
    }
    ENQUEUE_RENDER_COMMAND(OdysseyMaintainGPUCache)([this](FRHICommandListImmediate& RHICmdList)
    {
        bGPUCacheMaintenanceQueued = false;
        MaintainGPUCache(RHICmdList);
    });
}

void FOdysseyTileManager::MaintainGPUCache(FRHICommandListImmediate& RHICmdList)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::MaintainGPUCache);
    struct FItem
    {
        FGPUCacheKey Key;
        FGPUCachedTile Tile;
    };
    struct FGroup
    {
        uint32 TileSize;
        EPixelFormat Format;
        uint32 MaxTiles;
        TMap<uint32, uint64> PageSizes;
        TArray<FItem> Items;
    };
    TArray<FItem> Items;
    uint64 Budget;
    uint64 Revision;
    {
        FScopeLock Lock(&GPUCacheMutex);
        if (!bGPUCacheDirty)
        {
            return;
        }
        bGPUCacheDirty = false;
        Budget = GPUCacheBudget;
        Revision = GPUCacheRevision;
        Items.Reserve(GPUTextures.Num());
        for (const auto& Pair : GPUTextures)
        {
            Items.Add({Pair.Key, Pair.Value});
        }
    }
    // All relocation and RHI work is outside GPUCacheMutex. Game-thread cache hits stay short.
    Items.Sort([](const FItem& A, const FItem& B) { return A.Tile.LastUsed > B.Tile.LastUsed; });
    auto GroupId = [](const FGPUCacheKey& Key) { return (uint64(Key.TileSize) << 32) | uint32(Key.Format); };
    TMap<uint64, FGroup> Groups;
    for (const FItem& Item : Items)
    {
        const uint64 Id = GroupId(Item.Key);
        if (!Groups.Contains(Id))
        {
            const uint64 TileBytes = uint64(Item.Key.TileSize) * Item.Key.TileSize * GPixelFormats[Item.Key.Format].BlockBytes;
            const uint32 MaxTiles = uint32(FMath::RoundDownToPowerOfTwo64(
                FMath::Clamp<uint64>(Odyssey::TileUtils::GPUCachePageBytes / TileBytes, 1, Odyssey::TileUtils::MaxAtlasTiles)));
            Groups.Add(Id, {Item.Key.TileSize, Item.Key.Format, MaxTiles, {}, {}});
        }
    }
    auto PageBytes = [](FGroup& Group, uint32 Count)
    {
        if (const uint64* Found = Group.PageSizes.Find(Count))
        {
            return *Found;
        }
        const FRHITextureCreateDesc Desc = FTileAtlas::GetTextureDesc(Group.TileSize, Group.Format, Count, true);
        const uint64 TexelBytes = uint64(Desc.Extent.X) * Desc.Extent.Y * GPixelFormats[Group.Format].BlockBytes;
        const uint64 Bytes = FMath::Max<uint64>(TexelBytes, RHICalcTexturePlatformSize(Desc).Size);
        Group.PageSizes.Add(Count, Bytes);
        return Bytes;
    };
    auto PackedBytes = [&](int32 Count)
    {
        TMap<uint64, uint32> Counts;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            ++Counts.FindOrAdd(GroupId(Items[Index].Key));
        }
        uint64 Bytes = 0;
        for (const auto& Pair : Counts)
        {
            FGroup& Group = Groups.FindChecked(Pair.Key);
            const uint32 FullPages = Pair.Value / Group.MaxTiles;
            const uint32 Tail = Pair.Value % Group.MaxTiles;
            if (FullPages)
            {
                Bytes += uint64(FullPages) * PageBytes(Group, Group.MaxTiles);
            }
            if (Tail)
            {
                Bytes += PageBytes(Group, Tail);
            }
        }
        return Bytes;
    };
    // Keep the most recently used prefix that fits, including the RHI's actual allocation alignment.
    int32 Low = 0;
    int32 High = Items.Num();
    while (Low < High)
    {
        const int32 Mid = Low + (High - Low + 1) / 2;
        if (PackedBytes(Mid) <= Budget)
        {
            Low = Mid;
        }
        else
        {
            High = Mid - 1;
        }
    }
    for (int32 Index = 0; Index < Low; ++Index)
    {
        Groups.FindChecked(GroupId(Items[Index].Key)).Items.Add(Items[Index]);
    }

    TMap<FGPUCacheKey, FGPUCachedTile> Packed;
    Packed.Reserve(Low);
    FRDGBuilder GraphBuilder(RHICmdList);
    for (auto& Pair : Groups)
    {
        FGroup& Group = Pair.Value;
        TMap<FTileAtlas*, uint32> Counts;
        for (const FItem& Item : Group.Items)
        {
            ++Counts.FindOrAdd(Item.Tile.Handle->Atlas.Get());
        }
        TArray<FItem> ToPack;
        for (const FItem& Item : Group.Items)
        {
            const TSharedPtr<FTileAtlas>& Atlas = Item.Tile.Handle->Atlas;
            if (Atlas->IsCacheAtlas() && Atlas->GetCapacity() == Group.MaxTiles
                && Counts.FindChecked(Atlas.Get()) == Group.MaxTiles)
            {
                // A full page already has no holes. Leave its handles and texture untouched.
                Packed.Add(Item.Key, Item.Tile);
            }
            else
            {
                ToPack.Add(Item);
            }
        }
        for (int32 Start = 0; Start < ToPack.Num(); Start += Group.MaxTiles)
        {
            const uint32 Count = FMath::Min<uint32>(Group.MaxTiles, ToPack.Num() - Start);
            const FRHITextureCreateDesc Desc = FTileAtlas::GetTextureDesc(Group.TileSize, Group.Format, Count, true);
            TSharedPtr<FTileAtlas> SourceAtlas = ToPack[Start].Tile.Handle->Atlas;
            bool bAlreadyPacked = SourceAtlas->IsCacheAtlas()
                && SourceAtlas->GetTexture()->GetDesc().Extent == Desc.Extent;
            for (uint32 Index = 0; Index < Count && bAlreadyPacked; ++Index)
            {
                bAlreadyPacked = ToPack[Start + Index].Tile.Handle->Atlas == SourceAtlas;
            }
            if (bAlreadyPacked)
            {
                for (uint32 Index = 0; Index < Count; ++Index)
                {
                    const FItem& Item = ToPack[Start + Index];
                    Packed.Add(Item.Key, Item.Tile);
                }
                continue;
            }
            // The last page is sized to its remaining contents, never to a large fixed capacity.
            TSharedPtr<FTileAtlas> Atlas = MakeShared<FTileAtlas>(RHICmdList, Group.TileSize, Group.Format, Count, true);
            FRDGTextureRef Destination = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Atlas->GetTexture(), TEXT("OdysseyPackedTileCache")));
            for (uint32 Index = 0; Index < Count; ++Index)
            {
                const FItem& Item = ToPack[Start + Index];
                const TSharedPtr<FTileTextureHandle>& OldHandle = Item.Tile.Handle;
                TSharedPtr<FTileTextureHandle> NewHandle = MakeShared<FTileTextureHandle>(Atlas, Index);
                FRDGTextureRef Source = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(OldHandle->GetTextureRHI(), TEXT("OdysseyTileCacheCopySource")));
                AddCopyTexturePass(GraphBuilder, Source, Destination, OldHandle->GetPositionInTexture(),
                    NewHandle->GetPositionInTexture(), FIntPoint(Group.TileSize, Group.TileSize));
                Packed.Add(Item.Key, {MoveTemp(NewHandle), Item.Tile.LastUsed});
            }
        }
    }
    GraphBuilder.Execute();
    bool bRetry = false;
    {
        FScopeLock Lock(&GPUCacheMutex);
        if (Revision != GPUCacheRevision)
        {
            // A clear or budget change made while copying must never resurrect old cache entries.
            bGPUCacheDirty = true;
            bRetry = true;
        }
        else
        {
            for (auto& Pair : Packed)
            {
                if (const FGPUCachedTile* Current = GPUTextures.Find(Pair.Key))
                {
                    Pair.Value.LastUsed = Current->LastUsed;
                }
            }
            GPUTextures = MoveTemp(Packed);
            UpdateGPUCacheStats();
        }
    }
    if (bRetry)
    {
        RequestGPUCacheMaintenance();
    }
}

uint32 FOdysseyTileManager::GetMaxTilesPerGPUAtlas(uint32 TileSize, EPixelFormat Format)
{
    FScopeLock Lock(&GPUCacheMutex);
    const uint64 BytesPerTile = uint64(TileSize) * TileSize * GPixelFormats[Format].BlockBytes;
    const uint32 MaxTiles = GPUCacheBudget == 0 ? uint32(Odyssey::TileUtils::MaxAtlasTiles)
        : uint32(FMath::Clamp<uint64>(GPUCacheBudget / BytesPerTile, 1, Odyssey::TileUtils::MaxAtlasTiles));
    // Power-of-two batches avoid padding beyond the configured budget.
    return static_cast<uint32>(FMath::RoundDownToPowerOfTwo64(MaxTiles));
}

BEGIN_SHADER_PARAMETER_STRUCT(FWriteTileParameters, )
    RDG_TEXTURE_ACCESS(Texture, ERHIAccess::CopyDest)
END_SHADER_PARAMETER_STRUCT()

//static
void
FOdysseyTileManager::AddWriteTilePass(FRDGBuilder& GraphBuilder, FRDGTextureRef OutAtlasTexture, FIntPoint TilePositionInAtlas, uint32 InTileSize, FSharedBuffer InBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::AddWriteTilePass);

    FWriteTileParameters* Params = GraphBuilder.AllocParameters<FWriteTileParameters>();
    Params->Texture = OutAtlasTexture;

    GraphBuilder.AddPass(
        RDG_EVENT_NAME("UOdysseyTiledImage::AddWriteTilePass"),
        Params,
        ERDGPassFlags::Copy | ERDGPassFlags::NeverCull,
        [OutAtlasTexture, InBuffer, TilePositionInAtlas, InTileSize](FRHICommandList& RHICmdList)
        {
            const FRDGTextureDesc& Desc = OutAtlasTexture->Desc;
            const FPixelFormatInfo& PixelFormatInfo = GPixelFormats[Desc.Format];
            uint32 BytesPerPixel = PixelFormatInfo.BlockBytes;
            uint32 BufferStride = BytesPerPixel * InTileSize;

            FUpdateTextureRegion2D Region(TilePositionInAtlas.X, TilePositionInAtlas.Y, 0, 0, InTileSize, InTileSize);
            RHICmdList.UpdateTexture2D(OutAtlasTexture->GetRHI(), 0, Region, BufferStride, (const uint8*)InBuffer.GetData());
        }
    );
}

TArray<FOdysseyTileManager::FCreatedTile>
FOdysseyTileManager::CreateOrUpdateTiles(
    UTexture* InTexture,
    FIntRect InRect,
    FIntPoint InPosition,
    uint32 InTileSize,
    EPixelFormat InTileFormat,
    const FGetExistingTileId& InGetExistingTileId
)
{
    const FIntPoint Offset = InPosition - InRect.Min;
    const TConstArrayView<FIntRect> Rects = MakeConstArrayView(&InRect, 1);
    return CreateOrUpdateTiles(InTexture, Rects, Offset, InTileSize, InTileFormat, InGetExistingTileId);
}

TArray<FOdysseyTileManager::FCreatedTile>
FOdysseyTileManager::CreateOrUpdateTiles(
    UTexture* InTexture,
    TConstArrayView<FIntRect> InRects,
    FIntPoint InOffset,
    uint32 InTileSize,
    EPixelFormat InTileFormat,
    const FGetExistingTileId& InGetExistingTileId
)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::CreateOrUpdateTiles);

    if (!InTexture || !Odyssey::TileUtils::IsValidTileSize(InTileSize))
    {
        return {};
    }

    /** One area of the source drawn into a tile. */
    struct FTileDraw
    {
        /** The area of the source, in source pixels. */
        FIntRect SourceRect;
        /** Where it goes, relative to the origin of the tile. */
        FIntPoint PositionInTile;
    };

    /** A tile the rects touch, and how its new version is drawn. */
    struct FTileToCreate
    {
        FIntPoint TileCoord;
        TSharedPtr<FTile> Tile;
        /** The areas of the source drawn into the tile, in the order of the rects. */
        TArray<FTileDraw> Draws;
        /** True when one draw covers the whole tile: neither the old pixels nor a clear are needed. */
        bool bCovered = false;
        FRDGTextureRef RDGTexture;
        TSharedPtr<FTileTextureHandle> TextureHandle;
        TSharedFuture<TSharedPtr<FTileTextureHandle>> OldTextureHandle;
    };

    // Split the rects into tile draws, on the game thread, so that each tile is created once, in one render graph for every rect.
    const int32 TextureWidth = static_cast<int32>(InTexture->GetSurfaceWidth());
    const int32 TextureHeight = static_cast<int32>(InTexture->GetSurfaceHeight());
    const FIntRect TextureRect(0, 0, TextureWidth, TextureHeight);
    const int32 TileSizeInPixels = static_cast<int32>(InTileSize);
    const FIntPoint TileExtent(TileSizeInPixels, TileSizeInPixels);
    TArray<FTileToCreate> TilesToCreate;
    TMap<FIntPoint, int32> TileIndices;
    for (FIntRect SourceRect : InRects)
    {
        SourceRect.Clip(TextureRect);
        if (SourceRect.IsEmpty())
        {
            continue;
        }

        const FIntRect DestinationRect = SourceRect + InOffset;
        const TArray<FIntPoint> RectTileCoords = Odyssey::TileUtils::GetTileCoordsInRect(InTileSize, DestinationRect);
        for (const FIntPoint& TileCoord : RectTileCoords)
        {
            const FIntPoint TileOrigin = TileCoord * TileSizeInPixels;
            FIntRect TileDestinationRect(TileOrigin, TileOrigin + TileExtent);
            TileDestinationRect.Clip(DestinationRect);
            int32& TileIndex = TileIndices.FindOrAdd(TileCoord, INDEX_NONE);
            if (TileIndex == INDEX_NONE)
            {
                TileIndex = TilesToCreate.AddDefaulted();
                TilesToCreate[TileIndex].TileCoord = TileCoord;
            }

            FTileToCreate& TileToCreate = TilesToCreate[TileIndex];
            const FIntPoint DrawSize = TileDestinationRect.Size();
            TileToCreate.bCovered |= DrawSize == TileExtent;
            const FIntPoint SourceMin = TileDestinationRect.Min - InOffset;
            const FTileDraw Draw{ FIntRect(SourceMin, SourceMin + DrawSize), TileDestinationRect.Min - TileOrigin };
            TileToCreate.Draws.Add(Draw);
        }
    }

    // The old pixels are read only for the tiles the draws cover partially.
    TArray<FOdysseyTileId> OldTileIds;
    TArray<int32> OldTileIndices;
    OldTileIds.Reserve(TilesToCreate.Num());
    OldTileIndices.Reserve(TilesToCreate.Num());
    for (int32 Index = 0; Index < TilesToCreate.Num(); ++Index)
    {
        const FTileToCreate& TileToCreate = TilesToCreate[Index];
        if (TileToCreate.bCovered)
        {
            continue;
        }

        FOdysseyTileId OldTileId;
        if (InGetExistingTileId.IsBound())
        {
            OldTileId = InGetExistingTileId.Execute(TileToCreate.TileCoord);
        }
        OldTileIds.Add(OldTileId);
        OldTileIndices.Add(Index);
    }

    TArray<TSharedFuture<TSharedPtr<FTileTextureHandle>>> OldTileTextureHandles;
    if (!OldTileIds.IsEmpty())
    {
        OldTileTextureHandles = GetTileTextures(OldTileIds, InTileSize, InTileFormat);
    }

    for (int32 OldIndex = 0; OldIndex < OldTileIndices.Num(); ++OldIndex)
    {
        const int32 Index = OldTileIndices[OldIndex];
        TilesToCreate[Index].OldTextureHandle = MoveTemp(OldTileTextureHandles[OldIndex]);
    }

    TArray<FOdysseyTileManager::FCreatedTile> CreatedTiles;
    CreatedTiles.Reserve(TilesToCreate.Num());
    for (int32 Index = 0; Index < TilesToCreate.Num(); ++Index)
    {
        FTileToCreate& TileToCreate = TilesToCreate[Index];

        //Create a new tile representing the new version of the updated tile
        TSharedPtr<FTile> Tile = CreateNewTile();
        TileToCreate.Tile = Tile;

        PendingTilesToReadBack.Add(Tile);

        FCreatedTile CreatedTile;
        CreatedTile.Id = Tile->Id;
        CreatedTile.TileCoord = TileToCreate.TileCoord;
        CreatedTiles.Add(CreatedTile);
    }

    if (TilesToCreate.IsEmpty())
    {
        return CreatedTiles;
    }

    ENQUEUE_RENDER_COMMAND(FOdysseyTileManager_CreateTiles)(
        [
            this,
            Source = InTexture,
            TileSize = InTileSize,
            PixelFormat = InTileFormat,
            TilesToCreate = MoveTemp(TilesToCreate)
        ](FRHICommandListImmediate& RHICmdList) mutable
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::CreateOrUpdateTiles_RenderThread);
            //Step1 :
            // - Create the Tile Textures
            // - Draw in the Tile Textures
            FRDGBuilder GraphBuilder(RHICmdList);

            FRDGTextureRef SourceTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Source->GetResource()->TextureRHI, TEXT("FOdysseyTileManager::CreateTiles")));

            const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
            TMap<FRDGTextureRef, TArray<int>> ReadBackParams;

            const uint32 MaxTilesPerAtlas = GetMaxTilesPerGPUAtlas(TileSize, PixelFormat);
            uint32 NumAtlases = (TilesToCreate.Num() + MaxTilesPerAtlas - 1) / MaxTilesPerAtlas;
            for (uint32 AtlasIndex = 0; AtlasIndex < NumAtlases; AtlasIndex++)
            {
                //Create an Atlas Texture containing the new tiles
                uint32 NumTilesInAtlas = FMath::Min(MaxTilesPerAtlas, TilesToCreate.Num() - AtlasIndex * MaxTilesPerAtlas);
                TSharedRef<FTileAtlas> Atlas = MakeShared<FTileAtlas>(RHICmdList, TileSize, PixelFormat, NumTilesInAtlas);
                FRDGTextureRef AtlasTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Atlas->GetTexture(), TEXT("FOdysseyTileManager::TileAtlasTexture")));

                TArray<FIntPoint> TilePositionsInAtlas;
                TilePositionsInAtlas.Reserve(NumTilesInAtlas);
                for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; TileIndex++)
                {
                    int TileToCreateIndex = AtlasIndex * MaxTilesPerAtlas + TileIndex;
                    FTileToCreate& TileToCreate = TilesToCreate[TileToCreateIndex];

                    //Reserve the tile in the tile atlas
                    TileToCreate.TextureHandle = MakeShared<FTileTextureHandle>(Atlas, TileIndex);
                    TilePositionsInAtlas.Add(TileToCreate.TextureHandle->GetPositionInTexture());

                    TSharedPtr<FTileTextureHandle> OldTileTextureHandle;
                    if (TileToCreate.OldTextureHandle.IsValid())
                        OldTileTextureHandle = TileToCreate.OldTextureHandle.Get();

                    //Draw in the Tile Texture; a covered tile has no old pixels to keep and needs no clear
                    if (OldTileTextureHandle.IsValid())
                    {
                        //First we draw the Old pixels in the tile
                        //This is needed, as the new pixels can occupy a partial amount of the tile
                        FRDGTextureRef TileOldTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(OldTileTextureHandle->GetTextureRHI(), TEXT("FOdysseyTileManager::TileOldTexture")));

                        AddDrawTexturePass(
                            GraphBuilder,
                            FScreenPassViewInfo(),
                            TileOldTexture,
                            AtlasTexture,
                            OldTileTextureHandle->GetPositionInTexture(),
                            FIntPoint(TileSize, TileSize),
                            TileToCreate.TextureHandle->GetPositionInTexture(),
                            FIntPoint(TileSize, TileSize)
                        );
                    }
                    else if (!TileToCreate.bCovered)
                    {
                        //First we clear the Tile
                        FRDGTextureClearInfo ClearInfo;

                        ClearInfo.Viewport = TileToCreate.TextureHandle->GetRectInTexture();
                        ClearInfo.ClearColor = FLinearColor::Transparent;

                        AddClearRenderTargetPass(GraphBuilder, AtlasTexture, ClearInfo);
                    }

                    //The rects are exactly the areas of the tile, to prevent bleeding on the neighbour tiles in the atlas
                    const FIntPoint TilePositionInAtlas = TileToCreate.TextureHandle->GetPositionInTexture();
                    for (const FTileDraw& Draw : TileToCreate.Draws)
                    {
                        const FIntPoint DrawSize = Draw.SourceRect.Size();
                        const FIntPoint DrawPosition = Draw.PositionInTile + TilePositionInAtlas;
                        AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), SourceTexture, AtlasTexture, Draw.SourceRect.Min, DrawSize,
                            DrawPosition, DrawSize);
                    }
                }

                //Initiate Is Altas Texture Empty Readback
                TSharedRef<FRHIGPUBufferReadback> GPUIsEmptyReadBack = MakeShared<FRHIGPUBufferReadback>(TEXT("FOdysseyTileManager::FTile::GPUIsEmptyReadBack"));
                Odyssey::Shaders::AddAreTextureTilesEmptyPass(
                    GraphBuilder,
                    GMaxRHIFeatureLevel,
                    AtlasTexture,
                    TilePositionsInAtlas,
                    TileSize,
                    GPUIsEmptyReadBack
                );

                //Initiate Altas Texture Readback
                TSharedPtr<FRHIGPUTextureReadback> GPUReadBack = MakeShared<FRHIGPUTextureReadback>(TEXT("FOdysseyTileManager::FTile::GPUReadBack"));
                AddEnqueueCopyPass(
                    GraphBuilder,
                    GPUReadBack.Get(),
                    AtlasTexture
                );

                const FPixelFormatInfo& PixelFormatInfo = GPixelFormats[PixelFormat];
                uint32 BytesPerPixel = PixelFormatInfo.BlockBytes;

                for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; TileIndex++)
                {
                    int TileToCreateIndex = AtlasIndex * MaxTilesPerAtlas + TileIndex;
                    FTileToCreate& TileToCreate = TilesToCreate[TileToCreateIndex];

                    //IsEmpty ReadBack
                    FTile::FPartialBufferReadBack IsEmptyReadBack;
                    IsEmptyReadBack.ReadBack = GPUIsEmptyReadBack;
                    IsEmptyReadBack.ResultSize = NumTilesInAtlas * sizeof(uint32);
                    IsEmptyReadBack.ResultIndex = TileIndex;

                    TileToCreate.Tile->GPUIsEmptyReadBackPromise->SetValue(IsEmptyReadBack);

                    //Pixels ReadBack
                    FTile::FPartialTextureReadBack PixelsReadBack;
                    PixelsReadBack.ReadBack = GPUReadBack;
                    PixelsReadBack.PositionInPixels = Atlas->GetTilePosition(TileIndex);
                    PixelsReadBack.BytesPerPixel = BytesPerPixel;
                    PixelsReadBack.TileSize = TileSize;

                    TileToCreate.Tile->GPUReadBackPromise->SetValue(PixelsReadBack);
                }
            }

            GraphBuilder.Execute();

            //Step 3 : Fullfil the TileTexture Promises
            for (FTileToCreate& TileToCreate : TilesToCreate)
            {
                //We only validate the TileTexture once the GraphBuilder has been executed
                //It ensures the TileTexture will be filled with the right pixels data
                //even if the texture is immediately used
                TileToCreate.Tile->CreationTexturePromise->SetValue(TileToCreate.TextureHandle);
            }

            //Needed for the readback buffers to be read properly
            //Otherwise, ReadBack->Wait() can hang indefinitely
            RHICmdList.ImmediateFlush(EImmediateFlushType::FlushRHIThread);
        }
    );

    return CreatedTiles;
}

FOdysseyTileId
FOdysseyTileManager::CreateTile(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::CreateTile);

    check(IsInGameThread());
    //Compare Buffer to other buffers
    TArray<TSharedPtr<FTileData>> TilesData;
    TSharedPtr<FTileData> TileData;

    {
        FScopeLock Lock(&HashToTileDataMutex);
        HashToTileData.MultiFind(InHash, TilesData, false);
        if (TilesData.IsEmpty())
        {
            TileData = FTileData::FromCompressedBuffer(InHash, InCompressedBuffer);
            HashToTileData.Add(InHash, TileData);
        }
        else
        {
            FSharedBuffer Buffer = InCompressedBuffer.Decompress();
            TileData = FindTileData(InHash, Buffer.GetView());
            if (!TileData)
            {
                TileData = FTileData::FromBuffers(InHash, Buffer, InCompressedBuffer);
                HashToTileData.Add(InHash, TileData);
            }
        }
    }

    TSharedPtr<FTile> Tile = CreateNewTile(TileData);
    return Tile->Id;
}

TArray<FOdysseyTileManager::FCreatedTile>
FOdysseyTileManager::CreateTilesFromPixels(FIntPoint InPosition, FIntPoint InSize, FMemoryView InPixels, uint32 InTileSize, EPixelFormat InTileFormat)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::CreateTilesFromPixels);
    check(IsInGameThread());

    const uint64 BytesPerPixel = GPixelFormats[InTileFormat].BlockBytes;
    const uint64 SourcePitch = uint64(FMath::Max(InSize.X, 0)) * BytesPerPixel;
    if (!Odyssey::TileUtils::IsValidTileSize(InTileSize))
    {
        UE_LOGF(LogOdysseyTileManager, Error, "CreateTilesFromPixels: invalid tile size %u.", InTileSize);
        return {};
    }

    if (InTileFormat != PF_R8G8B8A8 && InTileFormat != PF_FloatRGBA && InTileFormat != PF_A32B32G32R32F)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "CreateTilesFromPixels: unsupported tile format %d.", int32(InTileFormat));
        return {};
    }

    if (InSize.X <= 0 || InSize.Y <= 0)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "CreateTilesFromPixels: invalid area size %dx%d.", InSize.X, InSize.Y);
        return {};
    }

    const uint64 NeededBytes = SourcePitch * InSize.Y;
    if (InPixels.GetSize() < NeededBytes)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "CreateTilesFromPixels: %llu bytes of pixels for %llu needed.", InPixels.GetSize(), NeededBytes);
        return {};
    }
    check(InPosition.X % int32(InTileSize) == 0 && InPosition.Y % int32(InTileSize) == 0);

    const FIntRect Area(InPosition, InPosition + InSize);
    const TArray<FIntPoint> TileCoords = Odyssey::TileUtils::GetTileCoordsInRect(InTileSize, Area);
    const uint64 TileRowBytes = uint64(InTileSize) * BytesPerPixel;

    // Each tile gets its own buffer.
    struct FTileBuffer
    {
        /** The tile pixels; null for an empty tile. */
        FSharedBuffer Buffer;
        /** The hash of Buffer, used for deduplication. */
        FIoHash Hash;
    };
    TArray<FTileBuffer> TileBuffers;
    TileBuffers.SetNum(TileCoords.Num());
    ParallelFor(TileCoords.Num(), [&](int32 Index) -> void
    {
        const FIntPoint TileOrigin = TileCoords[Index] * int32(InTileSize);
        const int32 FirstX = FMath::Max(TileOrigin.X, Area.Min.X);
        const int32 EndX = FMath::Min(TileOrigin.X + int32(InTileSize), Area.Max.X);
        FUniqueBuffer Tile = FUniqueBuffer::Alloc(TileRowBytes * InTileSize);
        FMemory::Memzero(Tile.GetData(), Tile.GetSize());
        uint8* TileBytes = static_cast<uint8*>(Tile.GetData());
        const uint8* SourceBytes = static_cast<const uint8*>(InPixels.GetData());
        for (uint32 Row = 0; Row < InTileSize; ++Row)
        {
            const int32 PixelY = TileOrigin.Y + int32(Row);
            if (PixelY < Area.Min.Y || PixelY >= Area.Max.Y || EndX <= FirstX)
            {
                continue;
            }
            const uint8* Source = SourceBytes + uint64(PixelY - Area.Min.Y) * SourcePitch + uint64(FirstX - Area.Min.X) * BytesPerPixel;
            uint8* Destination = TileBytes + Row * TileRowBytes + uint64(FirstX - TileOrigin.X) * BytesPerPixel;
            FMemory::Memcpy(Destination, Source, uint64(EndX - FirstX) * BytesPerPixel);
        }

        if (IsTileEmpty(Tile.GetView(), InTileFormat))
        {
            return;
        }
        TileBuffers[Index].Hash = FIoHashBuilder::HashBuffer(Tile.GetView());
        TileBuffers[Index].Buffer = Tile.MoveToShared();
    });

    TArray<FCreatedTile> CreatedTiles;
    CreatedTiles.Reserve(TileCoords.Num());
    FScopeLock Lock(&HashToTileDataMutex);
    for (int32 Index = 0; Index < TileCoords.Num(); ++Index)
    {
        FCreatedTile& CreatedTile = CreatedTiles.AddDefaulted_GetRef();
        CreatedTile.TileCoord = TileCoords[Index];
        const FTileBuffer& TileBuffer = TileBuffers[Index];
        if (TileBuffer.Buffer.IsNull())
        {
            continue;
        }
        TSharedPtr<FTileData> TileData = FindTileData(TileBuffer.Hash, TileBuffer.Buffer.GetView());
        if (!TileData)
        {
            TileData = FTileData::FromUncompressedBuffer(TileBuffer.Hash, TileBuffer.Buffer);
            HashToTileData.Add(TileBuffer.Hash, TileData);
        }
        CreatedTile.Id = CreateNewTile(TileData)->Id;
    }
    return CreatedTiles;
}

TSharedPtr<FOdysseyTileManager::FTileData>
FOdysseyTileManager::FindTileData(const FIoHash& InHash, FMemoryView InBuffer) const
{
    TArray<TSharedPtr<FTileData>> Candidates;
    HashToTileData.MultiFind(InHash, Candidates, false);
    for (const TSharedPtr<FTileData>& Candidate : Candidates)
    {
        FSharedBuffer CandidateBuffer;
        if (!Candidate->GetUncompressedBuffer(CandidateBuffer))
        {
            UE_LOGF(LogOdysseyTileManager, Warning, "FindTileData: cannot read the buffer of tile data %ls.", *LexToString(InHash));
            continue;
        }

        if (CandidateBuffer.GetView().EqualBytes(InBuffer))
        {
            return Candidate;
        }
    }
    return nullptr;
}

//static
bool
FOdysseyTileManager::IsTileEmpty(FMemoryView InTile, EPixelFormat InTileFormat)
{
    const uint8* Bytes = static_cast<const uint8*>(InTile.GetData());
    const uint64 BytesPerPixel = GPixelFormats[InTileFormat].BlockBytes;
    const uint64 NumPixels = InTile.GetSize() / BytesPerPixel;
    switch (InTileFormat)
    {
        case PF_R8G8B8A8:
        {
            for (uint64 Pixel = 0; Pixel < NumPixels; ++Pixel)
            {
                if (Bytes[Pixel * BytesPerPixel + 3] != 0)
                {
                    return false;
                }
            }
            return true;
        }
        case PF_FloatRGBA:
        {
            for (uint64 Pixel = 0; Pixel < NumPixels; ++Pixel)
            {
                uint16 Alpha;
                FMemory::Memcpy(&Alpha, Bytes + Pixel * BytesPerPixel + 6, sizeof(Alpha));
                // The sign bit excepted, any bit set is a non-zero value or a NaN.
                if ((Alpha & 0x7FFF) != 0)
                {
                    return false;
                }
            }
            return true;
        }
        case PF_A32B32G32R32F:
        {
            for (uint64 Pixel = 0; Pixel < NumPixels; ++Pixel)
            {
                float Alpha;
                FMemory::Memcpy(&Alpha, Bytes + Pixel * BytesPerPixel + 12, sizeof(Alpha));
                // A NaN is not equal to 0, as in the empty-tile shader.
                if (Alpha != 0.0f)
                {
                    return false;
                }
            }
            return true;
        }
        default:
        {
            // Unsupported formats are rejected, with a log, by CreateTilesFromPixels().
            return false;
        }
    }
}

template<typename... ArgsType>
TSharedPtr<FOdysseyTileManager::FTile>
FOdysseyTileManager::CreateNewTile(ArgsType&&... Args)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::CreateNewTile);

    TSharedPtr<FTile> Tile;
    {
        FScopeLock Lock(&FreeTilesMutex);
        FOdysseyTileId TileId;
        if (FreeTiles.Num() > 0)
        {
            //Retrieve the first FreeTile
            TileId = FreeTiles[0];
            FreeTiles.RemoveAtSwap(0);
        }
        else
        {
            //Create a brand new Tile
            TileId.Index = Tiles.Num();
            TileId.Generation = 0;
            Tiles.AddDefaulted();
        }
        Tile = MakeShared<FTile>(TileId);
        Tiles[TileId.Index] = Tile;
        Tile->Initialize(Forward<ArgsType>(Args)...);
    }

    return Tile;
}

void
FOdysseyTileManager::TryLoadTileFromReadBack(TSharedPtr<FTile> InTile)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::TryLoadTileFromReadBack);

    FScopeLock TileLock(&InTile->Mutex);
    if (InTile->GPUReadBackState != FTile::EGPUReadBackState::Idle)
        return;

    if (!InTile->GPUIsEmptyReadBack.IsReady() || !InTile->GPUReadBack.IsReady())
        return;

    const FTile::FPartialBufferReadBack& IsEmptyReadBack = InTile->GPUIsEmptyReadBack.Get();
    if (!IsEmptyReadBack.ReadBack.IsValid() || !IsEmptyReadBack.ReadBack->IsReady())
        return;

    const FTile::FPartialTextureReadBack& PixelsReadBack = InTile->GPUReadBack.Get();
    if (!PixelsReadBack.ReadBack.IsValid() || !PixelsReadBack.ReadBack->IsReady())
        return;

    TileLock.Unlock();
    LoadTileFromReadBack(InTile);
}

void
FOdysseyTileManager::LoadTileFromReadBack(TSharedPtr<FTile> InTile)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::LoadTileFromReadBack);

    // Started tiles leave PendingTilesToReadBack in bulk, at the next RemoveStartedReadBacks().
    if (InTile->GPUReadBackState != FTile::EGPUReadBackState::Idle)
        return;

    InTile->GPUReadBackState = FTile::EGPUReadBackState::InProgress;

    ENQUEUE_RENDER_COMMAND(FOdysseyTileManager_LoadTileFromReadBack)(
        [
            this, //To access HashToTileData and Mutexes
            InTile
        ](FRHICommandListImmediate& RHICmdList) mutable
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::LoadTileFromReadBack_RenderThread);

            const FRHIGPUMask GPUMask = RHICmdList.GetGPUMask();

            //Is Empty ReadBack
            {
                // This blocks the render thread until the GPU has completed
                // the readback copy.
                const FTile::FPartialBufferReadBack& IsEmptyReadBack = InTile->GPUIsEmptyReadBack.Get();
                IsEmptyReadBack.ReadBack->Wait(RHICmdList, GPUMask);
                uint32* Data = static_cast<uint32*>(IsEmptyReadBack.ReadBack->Lock(IsEmptyReadBack.ResultSize));
                bool IsEmpty = Data[IsEmptyReadBack.ResultIndex] != 0;

                IsEmptyReadBack.ReadBack->Unlock();

                if (IsEmpty) //Is Empty
                {
                    //We have 2 locks here
                    //1 to Modify FreeTiles
                    //1 to the Tile itself
                    FScopeLock Lock(&FreeTilesMutex);
                    FScopeLock TileLock(&InTile->Mutex);

                    CompleteReadBack(*InTile, nullptr);

                    FOdysseyTileId TileId = InTile->Id;
                    TileId.Generation++;
                    FreeTiles.Add(TileId);
                    return;
                }
            }

            //Tile Data ReadBack
            {
                const FTile::FPartialTextureReadBack& PixelsReadBack = InTile->GPUReadBack.Get();
                // This blocks the render thread until the GPU has completed
                // the readback copy.
                PixelsReadBack.ReadBack->Wait(RHICmdList, GPUMask);

                // At this point Lock() is safe.
                int32 Width = 0;
                int32 Height = 0;

                void* Data = PixelsReadBack.ReadBack->Lock(Width, &Height);
                const uint64 BytesPerTextureRow = uint64(Width) * PixelsReadBack.BytesPerPixel;

                uint64 BufferSize = PixelsReadBack.TileSize * PixelsReadBack.TileSize * PixelsReadBack.BytesPerPixel;
                FSharedBuffer TileBuffer = FUniqueBuffer::Alloc(BufferSize).MoveToShared();

                for (uint32 Y = 0; Y < PixelsReadBack.TileSize; ++Y)
                {
                    const uint8* Src =
                        (const uint8*)Data
                        + (PixelsReadBack.PositionInPixels.Y + Y) * BytesPerTextureRow
                        + PixelsReadBack.PositionInPixels.X * PixelsReadBack.BytesPerPixel;

                    uint8* Dst = (uint8*)TileBuffer.GetData() + Y * PixelsReadBack.TileSize * PixelsReadBack.BytesPerPixel;

                    FMemory::Memcpy(Dst, Src, PixelsReadBack.TileSize * PixelsReadBack.BytesPerPixel);
                }

                PixelsReadBack.ReadBack->Unlock();

                //Compare Buffer to other buffers
                FIoHash Hash = FIoHashBuilder::HashBuffer(TileBuffer.GetView());

                {
                    FScopeLock HashToTileDataLock(&HashToTileDataMutex);
                    TSharedPtr<FTileData> TileData = FindTileData(Hash, TileBuffer.GetView());
                    if (!TileData)
                    {
                        TileData = FTileData::FromUncompressedBuffer(Hash, TileBuffer);
                        HashToTileData.Add(Hash, TileData);
                    }

                    {
                        FScopeLock TileLock(&InTile->Mutex);
                        CacheGPUTexture({TileData.Get(), PixelsReadBack.TileSize,
                            InTile->CreationTexture.Get()->GetTextureRHI()->GetFormat()}, InTile->CreationTexture.Get());
                        CompleteReadBack(*InTile, TileData);
                    }
                }
            }
        }
    );
}

//static
void
FOdysseyTileManager::CompleteReadBack(FTile& InTile, const TSharedPtr<FTileData>& InTileData)
{
    InTile.CreationTexture = {};
    InTile.CreationTexturePromise.Reset();
    InTile.TileDataPromise.SetValue(InTileData);
    InTile.GPUIsEmptyReadBack.Reset();
    InTile.GPUIsEmptyReadBackPromise.Reset();
    InTile.GPUReadBack.Reset();
    InTile.GPUReadBackPromise.Reset();
    InTile.GPUReadBackState = FTile::EGPUReadBackState::Done;
}

TArray<TSharedFuture<TSharedPtr<FOdysseyTileManager::FTileTextureHandle>>>
FOdysseyTileManager::GetTileTextures(const TArray<FOdysseyTileId>& InTileIds, uint32 InTileSize, EPixelFormat InTileFormat) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::GetTileTextures);

    check(IsInGameThread());
    FOdysseyTileManager* Self = const_cast<FOdysseyTileManager*>(this);
    const int32 NumRequestedTiles = InTileIds.Num();
    Self->Stats.AddTileTextureRequests(NumRequestedTiles);
    TArray<TPromise<TSharedPtr<FTileTextureHandle>>> RenderThreadPromises;
    RenderThreadPromises.Reserve(InTileIds.Num());

    TArray<TSharedFuture<TSharedPtr<FTileTextureHandle>>> Futures;
    Futures.Reserve(InTileIds.Num());

    TArray<FSharedBuffer> Buffers;
    Buffers.Reserve(InTileIds.Num());
    TArray<FGPUCacheKey> UploadKeys;
    for (int i = 0; i < InTileIds.Num(); i++)
    {
        const FOdysseyTileId& TileId = InTileIds[i];

        TPromise<TSharedPtr<FTileTextureHandle>> Promise;
        TSharedFuture<TSharedPtr<FTileTextureHandle>> Future = Promise.GetFuture().Share();
        Futures.Add(MoveTemp(Future));

        //Check if TileIndex is out of bounds
        if (!TileId.IsValid() || TileId.Index >= (uint64)Tiles.Num())
        {
            Promise.SetValue(TSharedPtr<FTileTextureHandle>());
            continue;
        }

        //Retrieve Tile
        TSharedPtr<FTile> Tile = Tiles[TileId.Index];

        //We read the tile here
        //We lock its mutex to ensure it is not modified by another thread
        FScopeLock TileLock(&Tile->Mutex);

        //If Tile.Id does not correspond to TileId
        //it indicates the tile corresponding to the TileId was empty
        //and freed.
        if (Tile->Id != TileId)
        {
            Promise.SetValue(TSharedPtr<FTileTextureHandle>());
            continue;
        }

        //Check if the Tile has a CreationTexture
        //Indicating the Tile's ReadBack has not yet finished
        //Rely on CreationTexture if it exists
        if (Tile->CreationTexture.IsValid())
        {
            if (!Tile->CreationTexture.IsReady())
            {
                // The producer is already queued. Keep its shared state alive independently of FTile,
                // and resolve this request on the render thread without blocking or holding Tile->Mutex.
                TSharedFuture<TSharedPtr<FTileTextureHandle>> PendingTexture = Tile->CreationTexture;
                TileLock.Unlock();
                ENQUEUE_RENDER_COMMAND(FOdysseyTileManager_ResolvePendingTexture)(
                    [PendingTexture, Promise = MoveTemp(Promise)](FRHICommandListImmediate&) mutable
                    {
                        Promise.SetValue(PendingTexture.Get());
                    });
                continue;
            }
            TSharedPtr<FTileTextureHandle> TileTextureHandle = Tile->CreationTexture.Get();
            if (TileTextureHandle.IsValid())
            {
                Promise.SetValue(TileTextureHandle);
                continue;
            }
        }

        //We rely directly on FTileData which is guaranteed to be valid here
        //Because CreationTexture is Null or Invalid, indicating ReadBack has finished
        //
        //We don't rely on FTile anymore
        //So we can release the lock here
        TSharedPtr<FTileData> TileData = Tile->TileData.Get();
        TileLock.Unlock();

        //CreationTexture is Null indicating ReadBack has finished
        //The Tile's Buffer should be available
        //Rely on the Tile's Buffer to create a TextureRHIRef
        if (!TileData)
        {
            Promise.SetValue(TSharedPtr<FTileTextureHandle>());
            continue;
        }

        const FGPUCacheKey Key{TileData.Get(), InTileSize, InTileFormat};
        if (TSharedPtr<FTileTextureHandle> Cached = Self->FindGPUTexture(Key))
        {
            Promise.SetValue(MoveTemp(Cached));
            continue;
        }
        {
            FScopeLock CacheLock(&Self->GPUCacheMutex);
            if (const TSharedFuture<TSharedPtr<FTileTextureHandle>>* Pending = Self->PendingGPUTextures.Find(Key))
            {
                Futures.Last() = *Pending;
                Promise.SetValue(nullptr);
                continue;
            }
        }

        FSharedBuffer Buffer;
        if (!TileData->GetUncompressedBuffer(Buffer))
        {
            //Tile's Buffer could not be retrieved
            //indicating an empty Tile
            Promise.SetValue(TSharedPtr<FTileTextureHandle>());
            continue;
        }

        RenderThreadPromises.Add(MoveTemp(Promise));
        Buffers.Add(Buffer);
        UploadKeys.Add(Key);
        {
            FScopeLock CacheLock(&Self->GPUCacheMutex);
            Self->PendingGPUTextures.Add(Key, Futures.Last());
        }
    }

    if (Buffers.Num() > 0)
    {
        ENQUEUE_RENDER_COMMAND(FOdysseyTileManager_GetTileTextures)(
            [
                self = const_cast<FOdysseyTileManager*>(this),
                Buffers,
                UploadKeys,
                PixelFormat = InTileFormat,
                TileSize = InTileSize,
                Promises = MoveTemp(RenderThreadPromises)
            ](FRHICommandListImmediate& RHICmdList) mutable
            {
                TRACE_CPUPROFILER_EVENT_SCOPE(Odyssey::GetTileTextures_UploadRenderThread);

                const uint32 MaxTilesPerAtlas = self->GetMaxTilesPerGPUAtlas(TileSize, PixelFormat);
                uint32 NumAtlases = (Buffers.Num() + MaxTilesPerAtlas - 1) / MaxTilesPerAtlas;
                TArray<TSharedPtr<FTileTextureHandle>> Handles;
                Handles.Reserve(Buffers.Num());
                FRDGBuilder GraphBuilder(RHICmdList);
                for (uint32 AtlasIndex = 0; AtlasIndex < NumAtlases; AtlasIndex++)
                {
                    //Create an Atlas Texture containing the new tiles
                    uint32 NumTilesInAtlas = FMath::Min(MaxTilesPerAtlas, Buffers.Num() - AtlasIndex * MaxTilesPerAtlas);
                    TSharedRef<FTileAtlas> Atlas = MakeShared<FTileAtlas>(RHICmdList, TileSize, PixelFormat, NumTilesInAtlas);
                    FRDGTextureRef AtlasTexture = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(Atlas->GetTexture(), TEXT("FOdysseyTileManager::TileAtlasTexture")));

                    for (uint32 TileIndex = 0; TileIndex < NumTilesInAtlas; TileIndex++)
                    {
                        int BufferIndex = AtlasIndex * MaxTilesPerAtlas + TileIndex;
                        FSharedBuffer Buffer = Buffers[BufferIndex];

                        TSharedPtr<FTileTextureHandle> TileTextureHandle = MakeShared<FTileTextureHandle>(Atlas, TileIndex);
                        Handles.Add(TileTextureHandle);
                        self->Stats.AddGPUUploads(1);

                        AddWriteTilePass(
                            GraphBuilder,
                            AtlasTexture,
                            TileTextureHandle->GetPositionInTexture(),
                            TileSize,
                            Buffer
                        );
                    }
                }

                GraphBuilder.Execute();
                for (int32 Index = 0; Index < Handles.Num(); ++Index)
                {
                    self->CacheGPUTexture(UploadKeys[Index], Handles[Index]);
                }
                self->MaintainGPUCache(RHICmdList);
                for (int32 Index = 0; Index < Handles.Num(); ++Index)
                {
                    TSharedPtr<FTileTextureHandle> Cached = self->FindGPUTexture(UploadKeys[Index]);
                    Promises[Index].SetValue(Cached ? MoveTemp(Cached) : Handles[Index]);
                }
            }
        );
    }

    return Futures;
}

bool
FOdysseyTileManager::GetTileCompressedBuffer(FOdysseyTileId InTileId, FCompressedBuffer& OutBuffer) const
{
    return const_cast<FOdysseyTileManager*>(this)->GetTileCompressedBuffer(InTileId, OutBuffer);
}

bool
FOdysseyTileManager::GetTileCompressedBuffer(FOdysseyTileId InTileId, FCompressedBuffer& OutBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::GetTileCompressedBuffer);

    OutBuffer = FCompressedBuffer();
    if (InTileId.Index >= (uint64)Tiles.Num())
        return false;

    TSharedPtr<FTile> Tile = Tiles[InTileId.Index];

    //We read the tile here
    //We lock its mutex to ensure it is not modified by another thread
    FScopeLock TileLock(&Tile->Mutex);

    //If Tile.Id does not correspond to TileId
    //it indicates the tile corresponding to the TileId was empty
    //and freed.
    if (Tile->Id != InTileId)
    {
        // Slots are only reused after the previous generation was found to be empty.
        return true;
    }

    //If readback is still valid, we need to start reading back
    if (Tile->GPUReadBackState == FTile::EGPUReadBackState::Idle)
        LoadTileFromReadBack(Tile);

    //We don't rely on FTile anymore
    //So we can release the lock here
    TileLock.Unlock();

    //Tile->TileData is a future, so it will block current thread until GPU Readback is done
    TSharedPtr<FTileData> TileData = Tile->TileData.Get();
    if (!TileData)
    {
        return true;
    }

    return TileData->GetCompressedBuffer(OutBuffer);
}

bool
FOdysseyTileManager::GetTileHash(FOdysseyTileId InTileId, FIoHash& OutHash)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::GetTileHash);

    if (InTileId.Index >= (uint64)Tiles.Num())
        return false;

    TSharedPtr<FTile> Tile = Tiles[InTileId.Index];

    //We read the tile here
    //We lock its mutex to ensure it is not modified by another thread
    FScopeLock TileLock(&Tile->Mutex);

    //If Tile.Id does not correspond to TileId
    //it indicates the tile corresponding to the TileId was empty
    //and freed.
    if (Tile->Id != InTileId)
        return false;

    //If readback is still valid, we need to start reading back
    if (Tile->GPUReadBackState == FTile::EGPUReadBackState::Idle)
        LoadTileFromReadBack(Tile);

    //We don't rely on FTile anymore
    //So we can release the lock here
    TileLock.Unlock();

    //Tile->TileData is a future, so it will block current thread until GPU Readback is done
    TSharedPtr<FTileData> TileData = Tile->TileData.Get();
    if (!TileData)
        return false;

    OutHash = TileData->GetHash();
    return true;
}

FOdysseyTileManagerStats&
FOdysseyTileManager::GetStats()
{
    return Stats;
}

const FOdysseyTileManagerStats&
FOdysseyTileManager::GetStats() const
{
    return Stats;
}

void
FOdysseyTileManager::WaitUntilAllTilesAreCached(bool InEvictTiles)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::WaitUntilAllTilesAreCached);

    check(IsInGameThread());
    // Tick cannot advance the pipeline while this thread waits. Queue every remaining readback first.
    for (const TSharedPtr<FTile>& Tile : PendingTilesToReadBack)
    {
        LoadTileFromReadBack(Tile);
    }
    RemoveStartedReadBacks();

    for (TSharedPtr<FTile>& Tile : Tiles)
    {
        //Calling Tile.TileData.Get() waits until GPU Readback is finished
        TSharedPtr<FTileData> TileData = Tile->TileData.Get();
        if (!TileData)
            continue;

        //Then wait until the caching process is finished
        TileData->WaitUntilCachedOnDisk();
    }

    if (InEvictTiles)
        EvictTiles();
    RequestGPUCacheMaintenance();
    FlushRenderingCommands();
}

void
FOdysseyTileManager::Tick(float DeltaTime)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::Tick);

    for (const TSharedPtr<FTile>& Tile : PendingTilesToReadBack)
    {
        TryLoadTileFromReadBack(Tile);
    }
    RemoveStartedReadBacks();

    EvictTiles();
    TraceStats();
}

void
FOdysseyTileManager::RemoveStartedReadBacks()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::RemoveStartedReadBacks);
    // Only the game thread moves a tile out of Idle, in LoadTileFromReadBack(), so the state read here is stable.
    PendingTilesToReadBack.RemoveAll([](const TSharedPtr<FTile>& Tile) -> bool
    {
        return Tile->GPUReadBackState != FTile::EGPUReadBackState::Idle;
    });
}

FOdysseyTileManager::FTileCounts
FOdysseyTileManager::CreateTileCounts()
{
    // Slots and tile data are read under the mutex guarding each; PendingTilesToReadBack is owned by the game thread.
    FTileCounts Counts;
    {
        FScopeLock Lock(&FreeTilesMutex);
        Counts.NumSlots = Tiles.Num();
        Counts.NumLiveSlots = Tiles.Num() - FreeTiles.Num();
    }

    {
        FScopeLock Lock(&HashToTileDataMutex);
        Counts.NumUniqueTileData = HashToTileData.Num();
    }
    Counts.NumPendingReadBacks = PendingTilesToReadBack.Num();
    return Counts;
}

void
FOdysseyTileManager::TraceStats()
{
#if COUNTERSTRACE_ENABLED
    if (!UE_TRACE_CHANNELEXPR_IS_ENABLED(CountersChannel))
    {
        return;
    }

    const FTileCounts Counts = CreateTileCounts();
    TRACE_COUNTER_SET(OdysseyTileManager_RAMUncompressed, Stats.GetSizeUncompressed());
    TRACE_COUNTER_SET(OdysseyTileManager_RAMCompressed, Stats.GetSizeCompressed());
    TRACE_COUNTER_SET(OdysseyTileManager_Disk, Stats.GetSizeOnDisk());
    TRACE_COUNTER_SET(OdysseyTileManager_GPUCache, Stats.GetSizeOnGPU());
    TRACE_COUNTER_SET(OdysseyTileManager_LiveSlots, Counts.NumLiveSlots);
    TRACE_COUNTER_SET(OdysseyTileManager_UniqueTileData, Counts.NumUniqueTileData);
    TRACE_COUNTER_SET(OdysseyTileManager_PendingReadBacks, Counts.NumPendingReadBacks);
    TRACE_COUNTER_SET(OdysseyTileManager_GPUUploads, int64(Stats.GetGPUUploadCount()));
    TRACE_COUNTER_SET(OdysseyTileManager_TileTextureRequests, int64(Stats.GetTileTextureRequestCount()));
#endif
}

// Backs the console command Odyssey.TileManager.DumpStats.
void
FOdysseyTileManager::LogStats()
{
    check(IsInGameThread());
    const FTileCounts Counts = CreateTileCounts();
    const UOdysseyTileManagerSettings* Settings = UOdysseyTileManagerSettings::Get();
    constexpr double BytesPerMB = 1000.0 * 1000.0;

    UE_LOGFMT(LogOdysseyTileManager, Display, "Odyssey tile manager stats (sizes in MB, budgets of UOdysseyTileManagerSettings):");
    UE_LOGF(LogOdysseyTileManager, Display, "  RAM uncompressed: %lld tiles, %.1f MB (budget %llu MB)",
        Stats.GetNumTilesUncompressed(), Stats.GetSizeUncompressed() / BytesPerMB, Settings->MaxUncompressedSize);
    UE_LOGF(LogOdysseyTileManager, Display, "  RAM compressed: %lld tiles, %.1f MB (budget %llu MB)",
        Stats.GetNumTilesCompressed(), Stats.GetSizeCompressed() / BytesPerMB, Settings->MaxCompressedSize);
    UE_LOGF(LogOdysseyTileManager, Display, "  GPU cache: %lld tiles, %.1f MB (budget %llu MB)",
        Stats.GetNumTilesOnGPU(), Stats.GetSizeOnGPU() / BytesPerMB, Settings->MaxGPUSize);
    UE_LOGF(LogOdysseyTileManager, Display, "  Disk: %lld tiles, %.1f MB",
        Stats.GetNumTilesOnDisk(), Stats.GetSizeOnDisk() / BytesPerMB);
    UE_LOGF(LogOdysseyTileManager, Display, "  Tile slots: %lld live of %lld; unique tile data: %lld; pending readbacks: %lld; GPU uploads: %llu",
        Counts.NumLiveSlots, Counts.NumSlots, Counts.NumUniqueTileData, Counts.NumPendingReadBacks, Stats.GetGPUUploadCount());
    UE_LOGF(LogOdysseyTileManager, Display, "  Tile texture requests: %llu", Stats.GetTileTextureRequestCount());
}

void
FOdysseyTileManager::EvictTiles()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::EvictTiles);

    uint64 MaxUncompressedSize = UOdysseyTileManagerSettings::Get()->MaxUncompressedSize * 1000 * 1000;
    uint64 MaxCompressedSize = UOdysseyTileManagerSettings::Get()->MaxCompressedSize * 1000 * 1000;
    FTileData::EvictTiles(MaxUncompressedSize, MaxCompressedSize);
    SetGPUCacheBudget(FMath::Min<uint64>(UOdysseyTileManagerSettings::Get()->MaxGPUSize, MAX_int64 / 1000000) * 1000000);
}

void
FOdysseyTileManager::EvictAllTiles()
{
    FTileData::EvictTiles(0, 0);
    ClearGPUCache();
}

/*************************************
 * FTile
 *************************************/

FOdysseyTileManager::FTile::FTile(const FOdysseyTileId& InId)
    : Id(InId)
{
}

void
FOdysseyTileManager::FTile::Initialize()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTile::Initialize);
    CreationTexturePromise = MakeUnique<TPromise<TSharedPtr<FTileTextureHandle>>>();
    CreationTexture = CreationTexturePromise->GetFuture().Share();
    TileData = TileDataPromise.GetFuture();

    GPUReadBackPromise = MakeUnique<TPromise<FPartialTextureReadBack>>();
    GPUReadBack = GPUReadBackPromise->GetFuture();
    GPUIsEmptyReadBackPromise = MakeUnique<TPromise<FPartialBufferReadBack>>();
    GPUIsEmptyReadBack = GPUIsEmptyReadBackPromise->GetFuture();
    GPUReadBackState = EGPUReadBackState::Idle;
}

void
FOdysseyTileManager::FTile::Initialize(TSharedPtr<FTileData> InTileData)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTile::InitializeWithTileData);
    TileData = TileDataPromise.GetFuture();
    TileDataPromise.SetValue(InTileData);

    GPUReadBackState = EGPUReadBackState::Done;
}

TSharedRef<FOdysseyTileManager::FTileData>
FOdysseyTileManager::FTileData::FromUncompressedBuffer(const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::FromUncompressedBuffer);

    TSharedRef<FTileData> TileData = MakeShared<FTileData>();
    TileData->Hash = InHash;
    TileData->UncompressedBuffer = InUncompressedBuffer;

    FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
    TileStats.AddUncompressed(TileData->UncompressedBuffer);
    TPromise<FCompressedBuffer> Promise;
    TileData->CompressedBuffer = Promise.GetFuture();

    //Go to next pipeline step
    TileData->CacheCompressedCompletionEvent = Async(
        EAsyncExecution::ThreadPool,
        [TileData, Promise = MoveTemp(Promise)]() mutable
        {
            FCompressedBuffer Buffer = TileData->Compress();

            FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
            TileStats.AddCompressed(Buffer);

            Promise.SetValue(Buffer);
            TileData->CacheOnDisk(MoveTemp(Buffer));
        }
    );

    {
        FScopeLock Lock(&LRUMutex);
        Touch(TileData);
    }

    return TileData;
}

TSharedRef<FOdysseyTileManager::FTileData>
FOdysseyTileManager::FTileData::FromCompressedBuffer(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::FromCompressedBuffer);

    TSharedRef<FTileData> TileData = MakeShared<FTileData>();
    TileData->Hash = InHash;

    TPromise<FCompressedBuffer> Promise;
    TileData->CompressedBuffer = Promise.GetFuture();
    Promise.SetValue(InCompressedBuffer);

    FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
    TileStats.AddCompressed(TileData->CompressedBuffer.Get());

    TPromise<void> CacheCompressedPromise;
    TileData->CacheCompressedCompletionEvent = CacheCompressedPromise.GetFuture();
    CacheCompressedPromise.SetValue();

    TileData->CacheOnDisk(InCompressedBuffer);

    {
        FScopeLock Lock(&LRUMutex);
        Touch(TileData);
    }

    return TileData;
}

TSharedRef<FOdysseyTileManager::FTileData>
FOdysseyTileManager::FTileData::FromBuffers(const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer, const FCompressedBuffer& InCompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::FromBuffers);

    TSharedRef<FTileData> TileData = MakeShared<FTileData>();
    TileData->Hash = InHash;
    TileData->UncompressedBuffer = InUncompressedBuffer;

    TPromise<FCompressedBuffer> Promise;
    TileData->CompressedBuffer = Promise.GetFuture();
    Promise.SetValue(InCompressedBuffer);

    FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
    TileStats.AddUncompressed(TileData->UncompressedBuffer);
    TileStats.AddCompressed(TileData->CompressedBuffer.Get());

    TPromise<void> CacheCompressedPromise;
    TileData->CacheCompressedCompletionEvent = CacheCompressedPromise.GetFuture();
    CacheCompressedPromise.SetValue();

    TileData->CacheOnDisk(InCompressedBuffer);

    {
        FScopeLock Lock(&LRUMutex);
        Touch(TileData);
    }

    return TileData;
}

bool
FOdysseyTileManager::FTileData::GetUncompressedBuffer(FSharedBuffer& OutBuffer) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::GetUncompressedBuffer);

    FScopeLock Lock(&LRUMutex);
    if (!LoadUncompressedBuffer())
        return false;
    OutBuffer = UncompressedBuffer;

    Touch(ConstCastSharedRef<FOdysseyTileManager::FTileData>(AsShared()));

    return true;
}

bool
FOdysseyTileManager::FTileData::GetCompressedBuffer(FCompressedBuffer& OutBuffer) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::GetCompressedBuffer);

    FScopeLock Lock(&LRUMutex);
    if (!LoadCompressedBuffer())
        return false;
    OutBuffer = CompressedBuffer.Get();

    Touch(ConstCastSharedRef<FOdysseyTileManager::FTileData>(AsShared()));
    return true;
}

const FIoHash&
FOdysseyTileManager::FTileData::GetHash() const
{
    return Hash;
}

bool
FOdysseyTileManager::FTileData::LoadUncompressedBuffer() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::LoadUncompressedBuffer);

    //If UncompressedBuffer Is Null, it means UncompressedBuffer has been evicted and needs to be loaded from CompressedBuffer
    if (UncompressedBuffer.IsNull())
    {
        if (!LoadCompressedBuffer())
            return false;

        UncompressedBuffer = CompressedBuffer.Get().Decompress();

        if (!UncompressedBuffer.IsNull())
        {
            FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
            TileStats.AddUncompressed(UncompressedBuffer);
        }
    }

    return !UncompressedBuffer.IsNull();
}

bool
FOdysseyTileManager::FTileData::LoadCompressedBuffer() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::LoadCompressedBuffer);

    FCompressedBuffer Buffer = CompressedBuffer.Get();

    //If Buffer Is Null, it means CompressedBuffer has been evicted and needs to be loaded from disk cache
    if (Buffer.IsNull())
    {
        FOdysseyTileDiskCacheLocation Location;
        {
            FScopeLock Lock(&CacheStateMutex);
            Location = DiskCacheLocation;
        }

        if (!Location.IsValid())
        {
            UE_LOGF(LogOdysseyTileManager, Warning, "Tile %ls has no compressed buffer and no disk cache location.", *LexToString(Hash));
            return false;
        }

        const FOdysseyTileDiskCacheFile& DiskCacheFile = GetCacheOnDiskFile();
        Buffer = DiskCacheFile.Read(Location);
        if (Buffer.IsNull())
        {
            UE_LOGF(LogOdysseyTileManager, Warning, "Cannot reload tile %ls from the disk cache.", *LexToString(Hash));
            return false;
        }

        FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
        TileStats.AddCompressed(Buffer);

        TPromise<FCompressedBuffer> Promise;
        CompressedBuffer = Promise.GetFuture();
        Promise.SetValue(Buffer);
    }
    return !Buffer.IsNull();
}

FCompressedBuffer
FOdysseyTileManager::FTileData::Compress() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::Compress);

    return FCompressedBuffer::Compress(UncompressedBuffer);
}

void
FOdysseyTileManager::FTileData::CacheOnDisk(FCompressedBuffer InBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::CacheOnDisk);

    FOdysseyTileDiskCacheFile& DiskCacheFile = GetCacheOnDiskFile();
    TFuture<FOdysseyTileDiskCacheLocation> Location = DiskCacheFile.Append(MoveTemp(InBuffer));
    CacheOnDiskCompletionEvent = Location.Then(
        [Self = AsShared()](TFuture<FOdysseyTileDiskCacheLocation> InLocation) -> void
        {
            Self->OnCachedOnDisk(InLocation.Get());
        });
}

void
FOdysseyTileManager::FTileData::OnCachedOnDisk(const FOdysseyTileDiskCacheLocation InLocation)
{
    const bool bCached = InLocation.IsValid();
    {
        FScopeLock Lock(&CacheStateMutex);
        DiskCacheLocation = InLocation;
        if (bCached)
        {
            CacheState = ECacheState::Cached;
        }
        else
        {
            CacheState = ECacheState::Failed;
        }
    }

    if (bCached)
    {
        FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
        TileStats.AddCachedOnDisk(InLocation.Size);
    }
}

void
FOdysseyTileManager::FTileData::EvictUncompressed()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::EvictUncompressed);
    //Eviction is not permitted if Caching is not yet finished
    {
        FScopeLock Lock(&CacheStateMutex);
        if (CacheState != ECacheState::Cached)
            return;
    }

    TDoubleLinkedList<TSharedPtr<FTileData>>::TDoubleLinkedListNode* Node = UncompressedLRUNode;
    if (!Node)
        return;

    FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
    TileStats.RemoveUncompressed(UncompressedBuffer);

    UncompressedBuffer = FSharedBuffer();
    UncompressedLRUNode = nullptr;
    UncompressedLRU.RemoveNode(Node);
}

void
FOdysseyTileManager::FTileData::EvictCompressed()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::EvictCompressed);
    //Eviction is not permitted if Caching is not yet finished
    {
        FScopeLock Lock(&CacheStateMutex);
        if (CacheState != ECacheState::Cached)
            return;
    }

    TDoubleLinkedList<TSharedPtr<FTileData>>::TDoubleLinkedListNode* Node = CompressedLRUNode;
    if (!Node)
        return;

    FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();
    TileStats.RemoveCompressed(CompressedBuffer.Get());

    TPromise<FCompressedBuffer> Promise;
    CompressedBuffer = Promise.GetFuture();
    Promise.SetValue(FCompressedBuffer());

    CompressedLRUNode = nullptr;
    CompressedLRU.RemoveNode(Node);
}

void
FOdysseyTileManager::FTileData::Touch(TSharedRef<FOdysseyTileManager::FTileData> InTileData)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::Touch);
    if (InTileData->UncompressedLRUNode)
    {
        UncompressedLRU.RemoveNode(InTileData->UncompressedLRUNode);
    }

    if (InTileData->CompressedLRUNode)
    {
        CompressedLRU.RemoveNode(InTileData->CompressedLRUNode);
    }

    InTileData->UncompressedLRUNode = nullptr;
    InTileData->CompressedLRUNode = nullptr;
    if (!InTileData->UncompressedBuffer.IsNull())
    {
        UncompressedLRU.AddHead(InTileData);
        InTileData->UncompressedLRUNode = UncompressedLRU.GetHead();
    }
    // A pending compression will produce a resident buffer. Do not wait for it while touching the LRU.
    if (InTileData->CompressedBuffer.IsValid()
        && (!InTileData->CompressedBuffer.IsReady() || !InTileData->CompressedBuffer.Get().IsNull()))
    {
        CompressedLRU.AddHead(InTileData);
        InTileData->CompressedLRUNode = CompressedLRU.GetHead();
    }
}

void
FOdysseyTileManager::FTileData::EvictTiles(uint64 InMaxUncompressedSize, uint64 InMaxCompressedSize)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::EvictTiles);

    FScopeLock Lock(&LRUMutex);

    FOdysseyTileManagerStats& TileStats = FOdysseyTileManager::Get().GetStats();

    TDoubleLinkedList<TSharedPtr<FTileData>>::TDoubleLinkedListNode* NodeUncompressed = UncompressedLRU.GetTail();
    while (NodeUncompressed && (uint64)TileStats.GetSizeUncompressed() > InMaxUncompressedSize)
    {
        TDoubleLinkedList<TSharedPtr<FTileData>>::TDoubleLinkedListNode* Node = NodeUncompressed;
        if (!Node)
            return;

        NodeUncompressed = Node->GetPrevNode();

        TSharedPtr<FTileData> TileData = Node->GetValue();
        TileData->EvictUncompressed();
    }

    TDoubleLinkedList<TSharedPtr<FTileData>>::TDoubleLinkedListNode* NodeCompressed = CompressedLRU.GetTail();
    while (NodeCompressed && (uint64)TileStats.GetSizeCompressed() > InMaxCompressedSize)
    {
        TDoubleLinkedList<TSharedPtr<FTileData>>::TDoubleLinkedListNode* Node = NodeCompressed;
        if (!Node)
            return;

        NodeCompressed = Node->GetPrevNode();

        TSharedPtr<FTileData> TileData = Node->GetValue();
        TileData->EvictCompressed();
    }
}

void
FOdysseyTileManager::FTileData::WaitUntilCachedOnDisk()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::FTileData::WaitUntilCachedOnDisk);
    //We wait on CacheCompressedCompletionEvent first because
    //CacheOnDiskCompletionEvent's Future is only valid once
    //CacheCompressedCompletionEvent's Value has been set
    CacheCompressedCompletionEvent.Wait();
    CacheOnDiskCompletionEvent.Wait();
}

FRHITextureCreateDesc FOdysseyTileManager::FTileAtlas::GetTextureDesc(uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles, bool bInCacheAtlas)
{
    const uint32 Height = FMath::RoundUpToPowerOfTwo((InNumTiles - 1) / Odyssey::TileUtils::MaxAtlasDimensionInTiles + 1);
    const uint32 Width = (InNumTiles - 1) / Height + 1;
    return FRHITextureCreateDesc::Create2D(TEXT("FOdysseyTileManager::FTileAtlas::Texture"))
        .SetExtent(Width * InTileSize, Height * InTileSize)
        .SetFormat(InTileFormat)
        .SetClearValue(FClearValueBinding::Transparent)
        .SetFlags(ETextureCreateFlags::ShaderResource | (bInCacheAtlas ? ETextureCreateFlags::None : ETextureCreateFlags::RenderTargetable));
}

FOdysseyTileManager::FTileAtlas::FTileAtlas(FRHICommandList& InRHICmdList, uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles, bool bInCacheAtlas)
    : TileSize(InTileSize)
    , bCacheAtlas(bInCacheAtlas)
{
    HeightInTiles = FMath::RoundUpToPowerOfTwo((InNumTiles - 1) / Odyssey::TileUtils::MaxAtlasDimensionInTiles + 1);
    WidthInTiles = (InNumTiles - 1) / HeightInTiles + 1;
    FIntPoint AtlasSize(WidthInTiles * InTileSize, HeightInTiles * InTileSize);

    const FRHITextureCreateDesc CreateDesc = GetTextureDesc(InTileSize, InTileFormat, InNumTiles, bInCacheAtlas);

    Texture = InRHICmdList.CreateTexture(CreateDesc);
    SizeInBytes = FMath::Max<uint64>(uint64(AtlasSize.X) * AtlasSize.Y * GPixelFormats[InTileFormat].BlockBytes,
        RHICalcTexturePlatformSize(CreateDesc).Size);
#if RHI_ENABLE_RESOURCE_INFO
    FRHIResourceInfo Info;
    if (Texture->GetResourceInfo(Info))
    {
        SizeInBytes = FMath::Max<uint64>(SizeInBytes, Info.VRamAllocation.AllocationSize);
    }
#endif
}

FIntRect
FOdysseyTileManager::FTileAtlas::GetTileRect(uint32 InTileIndexInAtlas) const
{
    FIntPoint Position = GetTilePosition(InTileIndexInAtlas);
    return FIntRect(
        Position,
        Position + FIntPoint(TileSize, TileSize)
    );
}

FIntPoint
FOdysseyTileManager::FTileAtlas::GetTilePosition(uint32 InTileIndexInAtlas) const
{
    return FIntPoint(
        TileSize * (InTileIndexInAtlas % WidthInTiles),
        TileSize * (InTileIndexInAtlas / WidthInTiles)
    );
}

FOdysseyTileManager::FTileTextureHandle::~FTileTextureHandle()
{
}

FOdysseyTileManager::FTileTextureHandle::FTileTextureHandle()
    : Atlas()
    , TileIndexInAtlas(INDEX_NONE)
{
}

FOdysseyTileManager::FTileTextureHandle::FTileTextureHandle(TSharedPtr<FTileAtlas> InAtlas, uint32 InTileIndexInAtlas)
    : Atlas(InAtlas)
    , TileIndexInAtlas(InTileIndexInAtlas)
{
}

FTextureRHIRef
FOdysseyTileManager::FTileTextureHandle::GetTextureRHI() const
{
    if (!Atlas)
        return FTextureRHIRef();

    return Atlas->GetTexture();
}

FIntRect
FOdysseyTileManager::FTileTextureHandle::GetRectInTexture() const
{
    if (!Atlas)
        return FIntRect();

    return Atlas->GetTileRect(TileIndexInAtlas);
}

FIntPoint
FOdysseyTileManager::FTileTextureHandle::GetPositionInTexture() const
{
    if (!Atlas)
        return FIntPoint();

    return Atlas->GetTilePosition(TileIndexInAtlas);
}
