// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Compression/CompressedBuffer.h"
#include "Memory/SharedBuffer.h"

/** Counts the tiles and bytes of each cache of the tile manager, and its activity. Safe to call from any thread. */
class FOdysseyTileManagerStats
{
public:
    FOdysseyTileManagerStats();

public:
    /** Counts InBuffer as one more tile held uncompressed in RAM. */
    void AddUncompressed(const FSharedBuffer& InBuffer);
    /** Counts InBuffer as one more tile held compressed in RAM. */
    void AddCompressed(const FCompressedBuffer& InBuffer);
    /** Counts one more tile written to the disk cache, taking InSizeOnDisk bytes. */
    void AddCachedOnDisk(int64 InSizeOnDisk);

    /** Stops counting InBuffer, released from the uncompressed RAM cache. */
    void RemoveUncompressed(const FSharedBuffer& InBuffer);
    /** Stops counting InBuffer, released from the compressed RAM cache. */
    void RemoveCompressed(const FCompressedBuffer& InBuffer);

    /** Returns the number of tiles held uncompressed in RAM. */
    int64 GetNumTilesUncompressed() const;
    /** Returns the bytes of the tiles held uncompressed in RAM; the eviction keeps it within its budget. */
    int64 GetSizeUncompressed() const;
    /** Returns the number of tiles held compressed in RAM. */
    int64 GetNumTilesCompressed() const;
    /** Returns the bytes of the tiles held compressed in RAM; the eviction keeps it within its budget. */
    int64 GetSizeCompressed() const;
    /** Returns the number of tiles written to the disk cache. */
    int64 GetNumTilesOnDisk() const;
    /** Returns the bytes of the tiles written to the disk cache. */
    int64 GetSizeOnDisk() const;
    /** Returns the number of tiles held in the GPU cache. */
    int64 GetNumTilesOnGPU() const;
    /** Returns the bytes of the atlases of the GPU cache. */
    int64 GetSizeOnGPU() const;
    /** Replaces the tile count and the byte size of the GPU cache. */
    void SetGPUCacheStats(int64 NumTiles, int64 Size);

    /** Adds InNumTiles to GetGPUUploadCount(). */
    void AddGPUUploads(uint64 InNumTiles);
    /** Adds InNumTiles to GetTileTextureRequestCount(). */
    void AddTileTextureRequests(uint64 InNumTiles);
    /** Returns the number of tiles uploaded from RAM to the GPU since the session began; a fast growth means the GPU budget is too small. */
    uint64 GetGPUUploadCount() const;
    /** Returns the number of tile textures requested to render tiled images since the session began, missing tiles included. */
    uint64 GetTileTextureRequestCount() const;

private:
    /** Tiles held uncompressed in RAM. */
    TAtomic<int64> NumTilesUncompressed;
    /** Bytes of the tiles held uncompressed in RAM. */
    TAtomic<int64> SizeUncompressed;
    /** Tiles held compressed in RAM. */
    TAtomic<int64> NumTilesCompressed;
    /** Bytes of the tiles held compressed in RAM. */
    TAtomic<int64> SizeCompressed;
    /** Tiles written to the disk cache. */
    TAtomic<int64> NumTilesOnDisk;
    /** Bytes of the tiles written to the disk cache. */
    TAtomic<int64> SizeOnDisk;
    /** Tiles held in the GPU cache, as SetGPUCacheStats() last set it. */
    TAtomic<int64> NumTilesOnGPU{0};
    /** Bytes of the atlases of the GPU cache, as SetGPUCacheStats() last set it. */
    TAtomic<int64> SizeOnGPU{0};
    /** Tiles uploaded to the GPU cache; AddGPUUploads() adds to it, GetGPUUploadCount() reads it. */
    TAtomic<uint64> GPUUploadCount{0};
    /** Tile textures requested; AddTileTextureRequests() adds to it, GetTileTextureRequestCount() reads it. */
    TAtomic<uint64> TileTextureRequestCount{0};
};
