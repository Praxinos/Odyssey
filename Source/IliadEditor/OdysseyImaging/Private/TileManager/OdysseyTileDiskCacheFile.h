// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Async/Future.h"
#include "Compression/CompressedBuffer.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "HAL/CriticalSection.h"
#include "Tasks/Task.h"

/** Where a buffer lies in a FOdysseyTileDiskCacheFile. */
struct FOdysseyTileDiskCacheLocation
{
    /** Position of the first byte of the buffer in the file, INDEX_NONE when the buffer was not written. */
    int64 Offset = INDEX_NONE;
    /** Number of bytes the buffer takes in the file. */
    int64 Size = 0;

    /** True when the location refers to bytes written to the file. */
    bool IsValid() const
    {
        return Offset >= 0 && Size > 0;
    }
};

/** Stores compressed tile buffers in one append-only file. Every function may be called from any thread. */
class FOdysseyTileDiskCacheFile
{
public:
    /** Caches into the file at InFilePath, which is created on the first write. */
    explicit FOdysseyTileDiskCacheFile(FString InFilePath);
    /** Closes the file, see Close(). */
    ~FOdysseyTileDiskCacheFile();

    FOdysseyTileDiskCacheFile(const FOdysseyTileDiskCacheFile&) = delete;
    FOdysseyTileDiskCacheFile& operator=(const FOdysseyTileDiskCacheFile&) = delete;

    /**
     * Queues a buffer to append to the file and returns immediately.
     * @return The location of the buffer once it is written, or an invalid location if the buffer is null, the write fails
     *         or the file is closed; failures are logged. The future is always fulfilled. Its continuations may run on
     *         another thread, under the lock of this file when the task system has no worker threads; they must not call
     *         into this file or wait for it.
     */
    TFuture<FOdysseyTileDiskCacheLocation> Append(FCompressedBuffer InBuffer);

    /**
     * Reads the buffer at a location returned by Append().
     * @return The buffer, or a null buffer if it cannot be read; the failure is logged.
     */
    FCompressedBuffer Read(FOdysseyTileDiskCacheLocation InLocation) const;

    /** Fails every later Append(), then blocks until every buffer queued before the call is written or has failed. */
    void Close();

private:
    /** A buffer waiting for the writer task, with the promise of its location. */
    struct FPendingBuffer
    {
        /** The bytes to append. */
        FCompressedBuffer Buffer;
        /** Fulfilled with the location of Buffer once its batch is written or has failed. */
        TPromise<FOdysseyTileDiskCacheLocation> Promise;
    };

    /** Waits until the queue is empty and no writer task runs: without end while buffers keep coming, hence after Close() only. */
    void WaitUntilWritten();
    /** Runs on the writer task: writes the queue batch after batch until it is empty. */
    void WriteQueue();
    /** Removes the next batch from the queue, or returns an empty one and ends the writer task when the queue is empty. */
    TArray<FPendingBuffer> TakeNextBatch();
    /** Appends a batch to the file and returns the location of each buffer, all invalid if anything fails. */
    TArray<FOdysseyTileDiskCacheLocation> WriteBatch(TConstArrayView<FPendingBuffer> InBatch) const;

    /** The file the buffers are appended to. */
    const FString FilePath;

    /** Guards Queue, WriterTask, bWriterRunning and bClosed. */
    mutable FCriticalSection QueueMutex;
    /** Buffers appended but not yet taken by the writer task, oldest first. */
    TArray<FPendingBuffer> Queue;
    /** The last writer task launched; each one waits for the previous one. */
    UE::Tasks::FTask WriterTask;
    /** Set while a writer task drains Queue; Append() launches one when it is clear. */
    bool bWriterRunning = false;
    /** Set by Close(): later appends fail. */
    bool bClosed = false;
};
