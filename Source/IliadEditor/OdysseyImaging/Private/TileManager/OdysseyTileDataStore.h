// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Compression/CompressedBuffer.h"
#include "IO/IoHash.h"
#include "Memory/SharedBuffer.h"
#include "Misc/ScopeLock.h"

#include "TileManager/OdysseyTileServices.h"

class FOdysseyTileData;

/**
 * Holds every tile data of the session, one per distinct content: a new pixel buffer reuses the data of the same bytes.
 * Used from the game thread and the render thread, under the store lock.
 */
class FOdysseyTileDataStore
{
public:
    /** Holds the store lock for its lifetime; every operation of the store goes through a scope. Any thread. */
    class FScope
    {
    public:
        /** Takes the lock of InStore, waiting for it. */
        explicit FScope(FOdysseyTileDataStore& InStore);

        /** Not copyable: the lock is held by exactly one scope. */
        FScope(const FScope&) = delete;
        FScope& operator=(const FScope&) = delete;

        /**
         * Returns the data holding the bytes of InBuffer, whose hash is InHash, created if none does.
         * May block on decompression or a disk read while the store lock is held; takes locks per the lock order of
         * FOdysseyTileManager.
         */
        TSharedRef<FOdysseyTileData> FindOrAddUncompressed(const FIoHash& InHash, const FSharedBuffer& InBuffer);

        /**
         * Returns the data holding the content of InCompressedBuffer, whose hash is InHash, created if none does.
         * Blocks and locks as FindOrAddUncompressed; a new data is also queued to the disk cache.
         */
        TSharedRef<FOdysseyTileData> FindOrAddCompressed(const FIoHash& InHash, const FCompressedBuffer& InCompressedBuffer);

        /** Returns the number of distinct tile data. */
        int64 Num() const;

    private:
        /** The store whose lock is held. */
        FOdysseyTileDataStore& Store;
        /** Keeps the Mutex of Store locked until this scope is destroyed. */
        FScopeLock Lock;
    };

public:
    /** Creates an empty store whose tile data get InServices. */
    explicit FOdysseyTileDataStore(const FOdysseyTileServices& InServices);

private:
    /** Returns the data holding the same bytes as InBuffer under InHash, or null. Mutex must be held, through an FScope. */
    TSharedPtr<FOdysseyTileData> FindTileData(const FIoHash& InHash, FMemoryView InBuffer) const;

private:
    /** The services handed to every tile data the store creates. */
    const FOdysseyTileServices Services;
    /** The store lock: guards HashToTileData. */
    FCriticalSection Mutex;
    /** The tile data by content hash; data of the same hash and different bytes share a key. */
    TMultiMap<FIoHash, TSharedPtr<FOdysseyTileData>> HashToTileData;
};
