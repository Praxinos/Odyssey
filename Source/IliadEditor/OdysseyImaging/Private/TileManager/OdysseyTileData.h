// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Compression/CompressedBuffer.h"
#include "IO/IoHash.h"
#include "Memory/SharedBuffer.h"

#include "OdysseyTileDiskCacheFile.h"
#include "TileManager/OdysseyTileResidency.h"

/**
 * Holds the pixels of a deduplicated tile, in RAM and in the disk cache: an uncompressed buffer, a compressed buffer
 * compressed in the background, and where the disk cache keeps them. A buffer evicted from RAM is read again when needed,
 * from the other one or from the disk. Several tiles may share one tile data. Safe to call from any thread.
 */
class FOdysseyTileData
    : public TSharedFromThis<FOdysseyTileData>
{
public:
    /** Creates the data of new pixels: compresses them in the background, then writes them to the disk cache. */
    static TSharedRef<FOdysseyTileData> FromUncompressedBuffer(const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer);

    /** Creates the data of saved pixels, decompressed on first use, and writes them to the disk cache. */
    static TSharedRef<FOdysseyTileData> FromCompressedBuffer(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer);

    /** Creates the data of pixels held in both forms, and writes them to the disk cache. */
    static TSharedRef<FOdysseyTileData> FromBuffers(const FIoHash& InHash, const FSharedBuffer& InUncompressedBuffer, const FCompressedBuffer& InCompressedBuffer);

public:
    /**
     * Returns the uncompressed pixels in OutBuffer, decompressing them or reading them from the disk cache when they were
     * evicted; may block. Marks the data as the most recently used.
     * @return False when the pixels cannot be read again.
     */
    bool GetUncompressedBuffer(FSharedBuffer& OutBuffer) const;

    /**
     * Returns the compressed pixels in OutBuffer, reading them from the disk cache when they were evicted; may block. Marks the
     * data as the most recently used.
     * @return False when the pixels cannot be read again.
     */
    bool GetCompressedBuffer(FCompressedBuffer& OutBuffer) const;

    /** Returns the hash of the uncompressed pixels. */
    const FIoHash& GetHash() const;

    /** Waits until the pixels are compressed and written to the disk cache, or the write failed. */
    void WaitUntilCachedOnDisk();

    /**
     * Releases the uncompressed buffer once the disk cache holds the pixels; does nothing before.
     * The eviction calls it with the residency lock held.
     */
    void TryEvictUncompressed(const FOdysseyTileResidency::FScope& InScope);

    /**
     * Releases the compressed buffer once the disk cache holds the pixels; does nothing before.
     * The eviction calls it with the residency lock held.
     */
    void TryEvictCompressed(const FOdysseyTileResidency::FScope& InScope);

private:
    /** Moves the data to the head of the lists of the buffers it holds. */
    void Touch(const FOdysseyTileResidency::FScope& InScope) const;

    FCompressedBuffer Compress() const;
    /** Queues the buffer of this tile to the disk cache; CacheOnDiskCompletionEvent completes once it is written or has failed. */
    void CacheOnDisk(FCompressedBuffer InBuffer);
    /** Publishes where the buffer of this tile was cached, or that caching failed. */
    void OnCachedOnDisk(FOdysseyTileDiskCacheLocation InLocation);

    /** Makes the uncompressed buffer resident again; the residency lock is held. */
    bool LoadUncompressedBuffer() const;
    /** Makes the compressed buffer resident again; the residency lock is held. */
    bool LoadCompressedBuffer() const;

private:
    /** How far the write to the disk cache went. */
    enum class ECacheState
    {
        InProgress,
        Cached,
        Failed
    };

    /** Guards CacheState and DiskCacheLocation. Taken after the residency lock, never before. */
    mutable FCriticalSection CacheStateMutex;
    /** The hash of the uncompressed pixels. */
    FIoHash Hash;
    /** How far the write to the disk cache went. */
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

    /** The place of the data in the uncompressed list of the residency; null when out of it. */
    mutable FOdysseyTileResidency::FNode* UncompressedLRUNode = nullptr;
    /** The place of the data in the compressed list of the residency; null when out of it. */
    mutable FOdysseyTileResidency::FNode* CompressedLRUNode = nullptr;
};
