// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileData.h"

#include "Async/Async.h"
#include "Logging/StructuredLog.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "OdysseyTileManager.h"
#include "TileManager/OdysseyTileManagerLog.h"

TSharedRef<FOdysseyTileData>
FOdysseyTileData::FromUncompressedBuffer(const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::FromUncompressedBuffer);

    TSharedRef<FOdysseyTileData> TileData = MakeShared<FOdysseyTileData>();
    TileData->Hash = InHash;
    TileData->UncompressedBuffer = InUncompressedBuffer;

    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();

    FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
    TileStats.AddUncompressed(TileData->UncompressedBuffer);
    TPromise<FCompressedBuffer> Promise;
    TileData->CompressedBuffer = Promise.GetFuture();

    TileData->CacheCompressedCompletionEvent = Async(
        EAsyncExecution::ThreadPool,
        [TileData, Promise = MoveTemp(Promise)]() mutable -> void
        {
            FCompressedBuffer Buffer = TileData->Compress();

            FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();

            FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
            TileStats.AddCompressed(Buffer);

            Promise.SetValue(Buffer);
            TileData->CacheOnDisk(MoveTemp(Buffer));
        }
    );

    {
        FOdysseyTileResidency& Residency = FOdysseyTileResidency::Get();
        const FOdysseyTileResidency::FScope Scope(Residency);
        TileData->Touch(Scope);
    }

    return TileData;
}

TSharedRef<FOdysseyTileData>
FOdysseyTileData::FromCompressedBuffer(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::FromCompressedBuffer);

    TSharedRef<FOdysseyTileData> TileData = MakeShared<FOdysseyTileData>();
    TileData->Hash = InHash;

    TPromise<FCompressedBuffer> Promise;
    TileData->CompressedBuffer = Promise.GetFuture();
    Promise.SetValue(InCompressedBuffer);

    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();

    FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
    TileStats.AddCompressed(TileData->CompressedBuffer.Get());

    TPromise<void> CacheCompressedPromise;
    TileData->CacheCompressedCompletionEvent = CacheCompressedPromise.GetFuture();
    CacheCompressedPromise.SetValue();

    TileData->CacheOnDisk(InCompressedBuffer);

    {
        FOdysseyTileResidency& Residency = FOdysseyTileResidency::Get();
        const FOdysseyTileResidency::FScope Scope(Residency);
        TileData->Touch(Scope);
    }

    return TileData;
}

TSharedRef<FOdysseyTileData>
FOdysseyTileData::FromBuffers(const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer, const FCompressedBuffer& InCompressedBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::FromBuffers);

    TSharedRef<FOdysseyTileData> TileData = MakeShared<FOdysseyTileData>();
    TileData->Hash = InHash;
    TileData->UncompressedBuffer = InUncompressedBuffer;

    TPromise<FCompressedBuffer> Promise;
    TileData->CompressedBuffer = Promise.GetFuture();
    Promise.SetValue(InCompressedBuffer);

    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();

    FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
    TileStats.AddUncompressed(TileData->UncompressedBuffer);
    TileStats.AddCompressed(TileData->CompressedBuffer.Get());

    TPromise<void> CacheCompressedPromise;
    TileData->CacheCompressedCompletionEvent = CacheCompressedPromise.GetFuture();
    CacheCompressedPromise.SetValue();

    TileData->CacheOnDisk(InCompressedBuffer);

    {
        FOdysseyTileResidency& Residency = FOdysseyTileResidency::Get();
        const FOdysseyTileResidency::FScope Scope(Residency);
        TileData->Touch(Scope);
    }

    return TileData;
}

bool
FOdysseyTileData::GetUncompressedBuffer(FSharedBuffer& OutBuffer) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::GetUncompressedBuffer);

    FOdysseyTileResidency& Residency = FOdysseyTileResidency::Get();
    const FOdysseyTileResidency::FScope Scope(Residency);
    if (!LoadUncompressedBuffer())
    {
        return false;
    }
    OutBuffer = UncompressedBuffer;

    Touch(Scope);

    return true;
}

bool
FOdysseyTileData::GetCompressedBuffer(FCompressedBuffer& OutBuffer) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::GetCompressedBuffer);

    FOdysseyTileResidency& Residency = FOdysseyTileResidency::Get();
    const FOdysseyTileResidency::FScope Scope(Residency);
    if (!LoadCompressedBuffer())
    {
        return false;
    }
    OutBuffer = CompressedBuffer.Get();

    Touch(Scope);
    return true;
}

const FIoHash&
FOdysseyTileData::GetHash() const
{
    return Hash;
}

bool
FOdysseyTileData::LoadUncompressedBuffer() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::LoadUncompressedBuffer);

    //If UncompressedBuffer Is Null, it means UncompressedBuffer has been evicted and needs to be loaded from CompressedBuffer
    if (UncompressedBuffer.IsNull())
    {
        if (!LoadCompressedBuffer())
        {
            return false;
        }

        UncompressedBuffer = CompressedBuffer.Get().Decompress();

        if (!UncompressedBuffer.IsNull())
        {
            FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();
            FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
            TileStats.AddUncompressed(UncompressedBuffer);
        }
    }

    return !UncompressedBuffer.IsNull();
}

bool
FOdysseyTileData::LoadCompressedBuffer() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::LoadCompressedBuffer);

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

        const FOdysseyTileDiskCacheFile& DiskCacheFile = FOdysseyTileManager::GetCacheOnDiskFile();
        Buffer = DiskCacheFile.Read(Location);
        if (Buffer.IsNull())
        {
            UE_LOGF(LogOdysseyTileManager, Warning, "Cannot reload tile %ls from the disk cache.", *LexToString(Hash));
            return false;
        }

        FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();

        FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
        TileStats.AddCompressed(Buffer);

        TPromise<FCompressedBuffer> Promise;
        CompressedBuffer = Promise.GetFuture();
        Promise.SetValue(Buffer);
    }
    return !Buffer.IsNull();
}

FCompressedBuffer
FOdysseyTileData::Compress() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::Compress);

    return FCompressedBuffer::Compress(UncompressedBuffer);
}

void
FOdysseyTileData::CacheOnDisk(FCompressedBuffer InBuffer)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::CacheOnDisk);

    FOdysseyTileDiskCacheFile& DiskCacheFile = FOdysseyTileManager::GetCacheOnDiskFile();
    TFuture<FOdysseyTileDiskCacheLocation> Location = DiskCacheFile.Append(MoveTemp(InBuffer));
    CacheOnDiskCompletionEvent = Location.Then(
        [Self = AsShared()](TFuture<FOdysseyTileDiskCacheLocation> InLocation) -> void
        {
            Self->OnCachedOnDisk(InLocation.Get());
        });
}

void
FOdysseyTileData::OnCachedOnDisk(const FOdysseyTileDiskCacheLocation InLocation)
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
        FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();
        FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
        TileStats.AddCachedOnDisk(InLocation.Size);
    }
}

void
FOdysseyTileData::TryEvictUncompressed(const FOdysseyTileResidency::FScope& InScope)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::TryEvictUncompressed);
    {
        FScopeLock Lock(&CacheStateMutex);
        if (CacheState != ECacheState::Cached)
        {
            return;
        }
    }

    FOdysseyTileResidency::FNode* Node = UncompressedLRUNode;
    if (!Node)
    {
        return;
    }

    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();

    FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
    TileStats.RemoveUncompressed(UncompressedBuffer);

    UncompressedBuffer = FSharedBuffer();
    UncompressedLRUNode = nullptr;
    FOdysseyTileResidency& Residency = InScope.GetResidency();
    Residency.UnlinkUncompressed(InScope, Node);
}

void
FOdysseyTileData::TryEvictCompressed(const FOdysseyTileResidency::FScope& InScope)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::TryEvictCompressed);
    {
        FScopeLock Lock(&CacheStateMutex);
        if (CacheState != ECacheState::Cached)
        {
            return;
        }
    }

    FOdysseyTileResidency::FNode* Node = CompressedLRUNode;
    if (!Node)
    {
        return;
    }

    FOdysseyTileManager& TileManager = FOdysseyTileManager::Get();

    FOdysseyTileManagerStats& TileStats = TileManager.GetStats();
    TileStats.RemoveCompressed(CompressedBuffer.Get());

    TPromise<FCompressedBuffer> Promise;
    CompressedBuffer = Promise.GetFuture();
    Promise.SetValue(FCompressedBuffer());

    CompressedLRUNode = nullptr;
    FOdysseyTileResidency& Residency = InScope.GetResidency();
    Residency.UnlinkCompressed(InScope, Node);
}

void
FOdysseyTileData::Touch(const FOdysseyTileResidency::FScope& InScope) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::Touch);
    FOdysseyTileResidency& Residency = InScope.GetResidency();
    const TSharedRef<const FOdysseyTileData> ConstSelf = AsShared();
    const TSharedRef<FOdysseyTileData> Self = ConstCastSharedRef<FOdysseyTileData>(ConstSelf);
    if (UncompressedLRUNode)
    {
        Residency.UnlinkUncompressed(InScope, UncompressedLRUNode);
    }

    if (CompressedLRUNode)
    {
        Residency.UnlinkCompressed(InScope, CompressedLRUNode);
    }

    UncompressedLRUNode = nullptr;
    CompressedLRUNode = nullptr;
    if (!UncompressedBuffer.IsNull())
    {
        UncompressedLRUNode = Residency.LinkUncompressed(InScope, Self);
    }
    // A pending compression will produce a resident buffer. Do not wait for it while touching the LRU.
    bool bCompressedResident = false;
    const bool bHasCompressedBuffer = CompressedBuffer.IsValid();
    if (bHasCompressedBuffer)
    {
        const bool bCompressionPending = !CompressedBuffer.IsReady();
        if (bCompressionPending)
        {
            bCompressedResident = true;
        }
        else
        {
            const FCompressedBuffer& Buffer = CompressedBuffer.Get();
            bCompressedResident = !Buffer.IsNull();
        }
    }
    if (bCompressedResident)
    {
        CompressedLRUNode = Residency.LinkCompressed(InScope, Self);
    }
}

void
FOdysseyTileData::WaitUntilCachedOnDisk()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileData::WaitUntilCachedOnDisk);
    //We wait on CacheCompressedCompletionEvent first because
    //CacheOnDiskCompletionEvent's Future is only valid once
    //CacheCompressedCompletionEvent's Value has been set
    CacheCompressedCompletionEvent.Wait();
    CacheOnDiskCompletionEvent.Wait();
}
