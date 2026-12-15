// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileDiskCacheFile.h"

#include "HAL/FileManager.h"
#include "Logging/LogMacros.h"
#include "Misc/ScopeLock.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Serialization/Archive.h"
#include "Templates/UniquePtr.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyTileDiskCacheFile, Log, All);

namespace
{
/** Bounds how many buffers wait for one batch to be written. */
constexpr int32 MaxBatchBuffers = 256;
/** Bounds the bytes of one batch; a larger buffer forms a batch alone. */
constexpr uint64 MaxBatchBytes = 16 * 1024 * 1024;
}

FOdysseyTileDiskCacheFile::FOdysseyTileDiskCacheFile(FString InFilePath)
    : FilePath(MoveTemp(InFilePath))
{
}

FOdysseyTileDiskCacheFile::~FOdysseyTileDiskCacheFile()
{
    Close();
}

TFuture<FOdysseyTileDiskCacheLocation> FOdysseyTileDiskCacheFile::Append(FCompressedBuffer InBuffer)
{
    TPromise<FOdysseyTileDiskCacheLocation> Promise;
    TFuture<FOdysseyTileDiskCacheLocation> Future = Promise.GetFuture();
    if (InBuffer.IsNull())
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Failed to cache tile buffers on disk for one tile in %ls: its buffer is null.", *FilePath);
        Promise.SetValue(FOdysseyTileDiskCacheLocation());
        return Future;
    }

    {
        FScopeLock Lock(&QueueMutex);
        if (!bClosed)
        {
            Queue.Add({MoveTemp(InBuffer), MoveTemp(Promise)});
            if (!bWriterRunning)
            {
                bWriterRunning = true;
                // A single writer appends the queue in batches, so that the threads which append never wait for the
                // disk. Chained to the previous writer so that waiting for the last one waits for all.
                const auto Prerequisites = UE::Tasks::Prerequisites(WriterTask);
                WriterTask = UE::Tasks::Launch(UE_SOURCE_LOCATION, [this]() -> void
                    {
                        WriteQueue();
                    },
                    Prerequisites, UE::Tasks::ETaskPriority::BackgroundNormal);
            }
            return Future;
        }
    }

    UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Failed to cache tile buffers on disk for one tile: %ls is closed.", *FilePath);
    Promise.SetValue(FOdysseyTileDiskCacheLocation());
    return Future;
}

FCompressedBuffer FOdysseyTileDiskCacheFile::Read(const FOdysseyTileDiskCacheLocation InLocation) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileDiskCacheFile::Read);

    if (!InLocation.IsValid())
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Cannot read a tile buffer at an invalid location of %ls.", *FilePath);
        return FCompressedBuffer();
    }

    // No lock: a location is only published once its batch is closed, and the writer shares the file for reading.
    IFileManager& FileManager = IFileManager::Get();
    const TUniquePtr<FArchive> Ar(FileManager.CreateFileReader(*FilePath, FILEREAD_AllowWrite | FILEREAD_Silent));
    if (!Ar)
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Cannot open %ls to read a tile buffer.", *FilePath);
        return FCompressedBuffer();
    }

    const int64 FileSize = Ar->TotalSize();
    if (InLocation.Offset + InLocation.Size > FileSize)
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Cannot read a tile buffer past the end of %ls.", *FilePath);
        return FCompressedBuffer();
    }

    Ar->Seek(InLocation.Offset);
    FCompressedBuffer Buffer;
    *Ar << Buffer;
    const int64 NumBytesRead = Ar->Tell() - InLocation.Offset;
    if (Ar->IsError() || NumBytesRead != InLocation.Size || Buffer.IsNull())
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Cannot read the tile buffer at %lld in %ls.", InLocation.Offset, *FilePath);
        return FCompressedBuffer();
    }

    const bool bFileClosed = Ar->Close();
    if (!bFileClosed)
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Cannot close %ls after reading a tile buffer.", *FilePath);
        return FCompressedBuffer();
    }
    return Buffer;
}

void FOdysseyTileDiskCacheFile::Close()
{
    {
        FScopeLock Lock(&QueueMutex);
        bClosed = true;
    }
    WaitUntilWritten();
}

void FOdysseyTileDiskCacheFile::WaitUntilWritten()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileDiskCacheFile::WaitUntilWritten);

    bool bWriterWasRunning = true;
    while (bWriterWasRunning)
    {
        UE::Tasks::FTask Task;
        {
            FScopeLock Lock(&QueueMutex);
            Task = WriterTask;
            bWriterWasRunning = bWriterRunning;
        }

        // Waiting for the last task, which waits for the previous ones, ensures none still runs code of this file.
        if (Task.IsValid())
        {
            Task.Wait();
        }
    }
}

void FOdysseyTileDiskCacheFile::WriteQueue()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileDiskCacheFile::WriteQueue);

    for (TArray<FPendingBuffer> Batch = TakeNextBatch(); !Batch.IsEmpty(); Batch = TakeNextBatch())
    {
        const TArray<FOdysseyTileDiskCacheLocation> Locations = WriteBatch(Batch);

        // No lock is held here: the continuations of these futures may take any lock but the one of this file.
        for (int32 Index = 0; Index < Batch.Num(); ++Index)
        {
            Batch[Index].Promise.SetValue(Locations[Index]);
        }
    }
}

TArray<FOdysseyTileDiskCacheFile::FPendingBuffer> FOdysseyTileDiskCacheFile::TakeNextBatch()
{
    FScopeLock Lock(&QueueMutex);
    int32 NumBuffers = 0;
    uint64 NumBytes = 0;
    while (NumBuffers < Queue.Num() && NumBuffers < MaxBatchBuffers && (NumBuffers == 0 || NumBytes < MaxBatchBytes))
    {
        NumBytes += Queue[NumBuffers].Buffer.GetCompressedSize();
        ++NumBuffers;
    }

    if (NumBuffers == 0)
    {
        // Cleared under the lock that Append() checks, so no buffer is queued without a writer.
        bWriterRunning = false;
        return {};
    }

    TArray<FPendingBuffer> Batch;
    Batch.Reserve(NumBuffers);
    for (int32 Index = 0; Index < NumBuffers; ++Index)
    {
        Batch.Add(MoveTemp(Queue[Index]));
    }
    Queue.RemoveAt(0, NumBuffers, EAllowShrinking::No);
    return Batch;
}

TArray<FOdysseyTileDiskCacheLocation> FOdysseyTileDiskCacheFile::WriteBatch(TConstArrayView<FPendingBuffer> InBatch) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileDiskCacheFile::WriteBatch);

    TArray<FOdysseyTileDiskCacheLocation> FailedLocations;
    FailedLocations.SetNum(InBatch.Num());
    IFileManager& FileManager = IFileManager::Get();
    const TUniquePtr<FArchive> Ar(FileManager.CreateFileWriter(*FilePath, FILEWRITE_Append | FILEWRITE_AllowRead));
    if (!Ar)
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Failed to cache tile buffers on disk for %d tiles: cannot open %ls.", InBatch.Num(), *FilePath);
        return FailedLocations;
    }

    TArray<FOdysseyTileDiskCacheLocation> WrittenLocations;
    WrittenLocations.Reserve(InBatch.Num());
    for (const FPendingBuffer& Pending : InBatch)
    {
        const int64 Offset = Ar->Tell();
        FCompressedBuffer Buffer = Pending.Buffer;
        *Ar << Buffer;
        const int64 Size = Ar->Tell() - Offset;
        WrittenLocations.Add({Offset, Size});
    }

    // An error fails the whole batch: the bytes already appended stay in the file, unreferenced.
    if (Ar->IsError())
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Failed to cache tile buffers on disk for %d tiles: cannot write %ls.", InBatch.Num(), *FilePath);
        return FailedLocations;
    }

    const bool bFileClosed = Ar->Close();
    if (!bFileClosed)
    {
        UE_LOGF(LogOdysseyTileDiskCacheFile, Warning, "Failed to cache tile buffers on disk for %d tiles: cannot close %ls.", InBatch.Num(), *FilePath);
        return FailedLocations;
    }
    return WrittenLocations;
}
