// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Compression/CompressedBuffer.h"
#include "IO/IoHash.h"
#include "Memory/SharedBuffer.h"

#include "TileManager/OdysseyTileDiskCacheFile.h"
#include "TileManager/OdysseyTileResidency.h"

struct FOdysseyTileServices;

/**
 * Holds the pixels of a deduplicated tile, in RAM and in the disk cache. Several tiles may share one tile data. Safe to
 * call from any thread; used from the game and render threads, compressed on the thread pool, and told its disk cache
 * location by the writer of the disk cache.
 */
class FOdysseyTileData
    : public TSharedFromThis<FOdysseyTileData>
{
public:
    /** Creates the data of new pixels: compresses them in the background, then writes them to the disk cache. */
    static TSharedRef<FOdysseyTileData> FromUncompressedBuffer(const FOdysseyTileServices& InServices, const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer);

    /** Creates the data of saved pixels, decompressed on first use, and writes them to the disk cache. */
    static TSharedRef<FOdysseyTileData> FromCompressedBuffer(const FOdysseyTileServices& InServices, const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer);

    /** Creates the data of pixels held in both forms, and writes them to the disk cache. */
    static TSharedRef<FOdysseyTileData> FromBuffers(const FOdysseyTileServices& InServices, const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer, const FCompressedBuffer& InCompressedBuffer);

public:
    /**
     * Returns the uncompressed pixels in OutBuffer, reloading them if they were evicted; may block, holding the residency lock
     * while it decompresses them or reads the disk cache. Marks the data as the most recently used.
     * @return False when the pixels cannot be read again.
     */
    bool GetUncompressedBuffer(FSharedBuffer& OutBuffer) const;

    /**
     * Returns the compressed pixels in OutBuffer, reloading them if they were evicted; may block, holding the residency lock
     * while it reads the disk cache. Marks the data as the most recently used.
     * @return False when the pixels cannot be read again.
     */
    bool GetCompressedBuffer(FCompressedBuffer& OutBuffer) const;

    /** Returns the hash of the uncompressed pixels. */
    const FIoHash& GetHash() const;

    /** Waits until the pixels are compressed and written to the disk cache, or the write failed. */
    void WaitUntilCachedOnDisk();

    /**
     * Releases the uncompressed buffer once another copy of the pixels exists: the disk cache holds them, or the write to
     * the disk cache failed and the compressed buffer is resident. Does nothing while the write is in progress.
     */
    void TryEvictUncompressed(const FOdysseyTileResidency::FScope& InScope);

    /**
     * Releases the compressed buffer once the disk cache holds the pixels; does nothing while the write is in progress.
     * When the write failed, the compressed buffer stays in RAM for the session and the data leaves the compressed list.
     */
    void TryEvictCompressed(const FOdysseyTileResidency::FScope& InScope);

private:
    /** Moves the data to the head of the lists of the buffers it holds; a data whose write failed stays out of the compressed list. */
    void Touch(const FOdysseyTileResidency::FScope& InScope) const;

    FCompressedBuffer Compress() const;
    /** Queues the buffer of this tile to the disk cache; see CacheOnDiskCompletionEvent. */
    void CacheOnDisk(FCompressedBuffer InBuffer);
    /** Publishes where the buffer of this tile was cached, or that caching failed. */
    void OnCachedOnDisk(FOdysseyTileDiskCacheLocation InLocation);

    /** Makes the uncompressed buffer resident again; returns false when it cannot be read again. Requires the residency lock. */
    bool LoadUncompressedBuffer() const;
    /** Makes the compressed buffer resident again; returns false when it cannot be read again. Requires the residency lock. */
    bool LoadCompressedBuffer() const;
    /** Returns whether the compression finished and its buffer is in RAM. Requires the residency lock. */
    bool HasResidentCompressedBuffer() const;

private:
    /** How far the write to the disk cache went; Failed is final. */
    enum class ECacheState
    {
        InProgress,
        Cached,
        Failed
    };

    /** Returns CacheState, read under CacheStateMutex. */
    ECacheState GetCacheState() const;

    /** Guards CacheState and DiskCacheLocation. */
    mutable FCriticalSection CacheStateMutex;
    /** The hash of the uncompressed pixels. */
    FIoHash Hash;
    /** The progress of the write of this data to the disk cache; gates TryEvictUncompressed() and TryEvictCompressed(). */
    ECacheState CacheState = ECacheState::InProgress;
    /** The uncompressed pixels; null once evicted. Guarded by the residency lock. */
    mutable FSharedBuffer UncompressedBuffer;
    /** The compressed pixels, once compressed; a null buffer once evicted. Guarded by the residency lock. */
    mutable TFuture<FCompressedBuffer> CompressedBuffer;
    /** Where the compressed buffer of this tile lies in the disk cache; invalid until OnCachedOnDisk() publishes a successful write. */
    FOdysseyTileDiskCacheLocation DiskCacheLocation;
    /** Completes once the pixels are compressed. */
    TFuture<void> CacheCompressedCompletionEvent;
    /** Completes once the pixels are written to the disk cache, or the write failed. */
    TFuture<void> CacheOnDiskCompletionEvent;

    /** The InServices given to the factory that created this data. */
    const FOdysseyTileServices* Services = nullptr;
    /** The place of the data in the uncompressed list of the residency; null when out of it. Guarded by the residency lock. */
    mutable FOdysseyTileResidency::FNode* UncompressedLRUNode = nullptr;
    /** The place of the data in the compressed list of the residency; null when out of it. Guarded by the residency lock. */
    mutable FOdysseyTileResidency::FNode* CompressedLRUNode = nullptr;
};
