// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "TileManager/OdysseyTileManager.h"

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
#include "TileManager/OdysseyTileManagerSettings.h"
#include "TileManager/OdysseyTileUtils.h"
#include "TileManager/OdysseyTileManagerLog.h"
#include "TileManager/OdysseyTilePixels.h"

DEFINE_LOG_CATEGORY(LogOdysseyTileManager);

TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_RAMUncompressed, TEXT("Odyssey/TileManager/RAM uncompressed"));
TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_RAMCompressed, TEXT("Odyssey/TileManager/RAM compressed"));
TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_Disk, TEXT("Odyssey/TileManager/Disk"));
TRACE_DECLARE_MEMORY_COUNTER(OdysseyTileManager_GPUCache, TEXT("Odyssey/TileManager/GPU cache"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_LiveSlots, TEXT("Odyssey/TileManager/Live tile slots"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_UniqueTileData, TEXT("Odyssey/TileManager/Unique tile data"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_PendingReadbacks, TEXT("Odyssey/TileManager/Pending readbacks"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_GPUUploads, TEXT("Odyssey/TileManager/GPU uploads"));
TRACE_DECLARE_INT_COUNTER(OdysseyTileManager_TileTextureRequests, TEXT("Odyssey/TileManager/Tile texture requests"));

static FAutoConsoleCommand GOdysseyTileManagerDumpStatsCommand(
    TEXT("Odyssey.TileManager.DumpStats"),
    TEXT("Writes the memory use, the tile counts and the budgets of the Odyssey tile manager to the log."),
    FConsoleCommandDelegate::CreateLambda([]() -> void
    {
        FOdysseyTileManager::Get().LogStats();
    }));

//static
FOdysseyTileManager&
FOdysseyTileManager::Get()
{
    static FOdysseyTileManager self;
    return self;
}

//static
FString
FOdysseyTileManager::GetDiskCachePath()
{
    const FOdysseyTileManager& Manager = Get();
    if (!Manager.DiskCacheDirectory)
    {
        UE_LOGF(LogOdysseyTileManager, Warning, "GetDiskCachePath: the tile manager is not started; returning an empty path.");
        return FString();
    }
    return Manager.DiskCacheDirectory->GetCacheFilePath();
}

//static
FOdysseyTileDiskCacheFile&
FOdysseyTileManager::GetDiskCacheFile()
{
    // No lock: CacheFile is set once on the game thread before any task reaching here is launched, and is never reset.
    const FOdysseyTileManager& Manager = Get();
    checkf(Manager.CacheFile, TEXT("The tile manager is not started: FOdysseyImagingModule::StartupModule must call Initialize() before any tile is created."));
    return *Manager.CacheFile;
}

void
FOdysseyTileManager::Initialize()
{
    check(IsInGameThread());
    if (Lifecycle == ELifecycle::Started)
    {
        return;
    }

    if (Lifecycle == ELifecycle::Finalized)
    {
        UE_LOGF(LogOdysseyTileManager, Warning, "Initialize: the tile manager is finalized and cannot start again.");
        return;
    }

    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::Initialize);

    DiskCacheDirectory = MakeUnique<FOdysseyTileDiskCacheDirectory>(
        FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Temp"), TEXT("OdysseyTileManager")));
    DiskCacheDirectory->Initialize();
    const FString& CacheFilePath = DiskCacheDirectory->GetCacheFilePath();
    CacheFile = MakeUnique<FOdysseyTileDiskCacheFile>(CacheFilePath);
    const UOdysseyTileManagerSettings* Settings = UOdysseyTileManagerSettings::Get();
    const uint64 MaxGPUBytes = Settings->GetMaxGPUBytes();
    GPUCache.SetBudget(MaxGPUBytes);
    Lifecycle = ELifecycle::Started;
}

void
FOdysseyTileManager::Finalize()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::Finalize);
    if (Lifecycle != ELifecycle::Started)
    {
        return;
    }
    WaitUntilAllTilesAreCached();
    // Buffers of tiles no slot references any more may still be queued; write them before the directory is deleted.
    CacheFile->Close();
    FlushRenderingCommands();
    GPUCache.SetBudget(0);
    DiskCacheDirectory->Finalize();
    // Stops the Tick, which would set the GPU budget again and evict into the closed disk cache; direct calls to
    // EvictTiles() are not blocked.
    Lifecycle = ELifecycle::Finalized;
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
    if (!InTexture)
    {
        UE_LOGF(LogOdysseyTileManager, Warning, "Cannot create tiles from a null texture.");
        return {};
    }

    const FOdysseyTileWriteSource Source = FOdysseyTileWriteSource::FromTexture(InTexture);
    return CreateOrUpdateTiles(Source, InRects, InOffset, InTileSize, InTileFormat, InGetExistingTileId);
}

TArray<FOdysseyTileManager::FCreatedTile>
FOdysseyTileManager::CreateOrUpdateTiles(
    const FOdysseyTileWriteSource& InSource,
    TConstArrayView<FIntRect> InRects,
    FIntPoint InOffset,
    uint32 InTileSize,
    EPixelFormat InTileFormat,
    const FGetExistingTileId& InGetExistingTileId
)
{
    return Writer.CreateOrUpdateTiles(InSource, InRects, InOffset, InTileSize, InTileFormat, InGetExistingTileId);
}

FOdysseyTileId
FOdysseyTileManager::CreateTile(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::CreateTile);

    check(IsInGameThread());
    TSharedPtr<FTileData> TileData;
    {
        FOdysseyTileDataStore::FScope StoreScope(TileDataStore);
        TileData = StoreScope.FindOrAddCompressed(InHash, InCompressedBuffer);
    }

    TSharedPtr<FTile> Tile = Table.AllocateTile(TileData);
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

    const TArray<Odyssey::TilePixels::FTileBuffer> TileBuffers = Odyssey::TilePixels::CreateTileBuffers(InPosition, InSize, InPixels, InTileSize, InTileFormat);

    TArray<FCreatedTile> CreatedTiles;
    CreatedTiles.Reserve(TileBuffers.Num());
    // Store scope per tile, released before AllocateTile (lock order); lets render-thread publications interleave with a large import.
    for (const Odyssey::TilePixels::FTileBuffer& TileBuffer : TileBuffers)
    {
        FCreatedTile& CreatedTile = CreatedTiles.AddDefaulted_GetRef();
        CreatedTile.TileCoord = TileBuffer.TileCoord;
        if (TileBuffer.Buffer.IsNull())
        {
            continue;
        }
        TSharedPtr<FTileData> TileData;
        {
            FOdysseyTileDataStore::FScope StoreScope(TileDataStore);
            TileData = StoreScope.FindOrAddUncompressed(TileBuffer.Hash, TileBuffer.Buffer);
        }
        CreatedTile.Id = Table.AllocateTile(TileData)->Id;
    }
    return CreatedTiles;
}

TArray<TSharedFuture<TSharedPtr<FOdysseyTileManager::FTileTextureHandle>>>
FOdysseyTileManager::GetTileTextures(const TArray<FOdysseyTileId>& InTileIds, uint32 InTileSize, EPixelFormat InTileFormat) const
{
    return Reader.GetTileTextures(InTileIds, InTileSize, InTileFormat);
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
    TSharedPtr<FTile> Tile;
    const EOdysseyTileLookup Lookup = Table.FindTile(InTileId, Tile);
    if (Lookup == EOdysseyTileLookup::OutOfRange)
    {
        return false;
    }

    if (Lookup == EOdysseyTileLookup::Expired)
    {
        // Slots are only reused after the previous generation was found to be empty.
        return true;
    }

    Writer.StartReadback(Tile);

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

    TSharedPtr<FTile> Tile;
    if (Table.FindTile(InTileId, Tile) != EOdysseyTileLookup::Found)
    {
        return false;
    }

    Writer.StartReadback(Tile);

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
FOdysseyTileManager::WaitUntilAllTilesAreCached()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::WaitUntilAllTilesAreCached);

    check(IsInGameThread());
    // Tick cannot advance the pipeline while this thread waits. Queue every remaining readback first.
    Writer.StartAllReadbacks();

    Table.ForEachTile([](const TSharedPtr<FTile>& Tile) -> void
    {
        //Calling Tile.TileData.Get() waits until GPU Readback is finished
        TSharedPtr<FTileData> TileData = Tile->TileData.Get();
        if (!TileData)
        {
            return;
        }

        //Then wait until the caching process is finished
        TileData->WaitUntilCachedOnDisk();
    });

    // Compact the GPU cache now that the readbacks are done; the flush below runs it.
    GPUCache.RequestMaintenance();
    FlushRenderingCommands();
}

bool
FOdysseyTileManager::IsTickable() const
{
    return Lifecycle != ELifecycle::Finalized;
}

void
FOdysseyTileManager::Tick(float DeltaTime)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::Tick);

    Writer.PollReadbacks();

    EvictTiles();
    TraceStats();
}

FOdysseyTileManager::FTileCounts
FOdysseyTileManager::CreateTileCounts()
{
    // Slots and tile data are read under the mutex guarding each; the pending readbacks belong to the game thread.
    FTileCounts Counts;
    const FOdysseyTileTable::FSlotCounts SlotCounts = Table.CountSlots();
    Counts.NumSlots = SlotCounts.NumSlots;
    Counts.NumLiveSlots = SlotCounts.NumLiveSlots;

    {
        const FOdysseyTileDataStore::FScope StoreScope(TileDataStore);
        Counts.NumUniqueTileData = StoreScope.Num();
    }
    Counts.NumPendingReadbacks = Writer.GetNumPendingReadbacks();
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
    TRACE_COUNTER_SET(OdysseyTileManager_PendingReadbacks, Counts.NumPendingReadbacks);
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
        Counts.NumLiveSlots, Counts.NumSlots, Counts.NumUniqueTileData, Counts.NumPendingReadbacks, Stats.GetGPUUploadCount());
    UE_LOGF(LogOdysseyTileManager, Display, "  Tile texture requests: %llu", Stats.GetTileTextureRequestCount());
}

void
FOdysseyTileManager::EvictTiles()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileManager::EvictTiles);

    const UOdysseyTileManagerSettings* Settings = UOdysseyTileManagerSettings::Get();
    const uint64 MaxUncompressedBytes = Settings->GetMaxUncompressedBytes();
    const uint64 MaxCompressedBytes = Settings->GetMaxCompressedBytes();
    Eviction.EvictTiles(MaxUncompressedBytes, MaxCompressedBytes);
    const uint64 MaxGPUBytes = Settings->GetMaxGPUBytes();
    GPUCache.SetBudget(MaxGPUBytes);
}

void
FOdysseyTileManager::EvictAllTiles()
{
    Eviction.EvictTiles(0, 0);
    GPUCache.Clear();
}
