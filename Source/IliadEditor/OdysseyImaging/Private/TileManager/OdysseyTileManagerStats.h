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
    void AddUncompressed(const FSharedBuffer& InBuffer);
    void AddCompressed(const FCompressedBuffer& InBuffer);
    void AddCachedOnDisk(int64 InSizeOnDisk);

    void RemoveUncompressed(const FSharedBuffer& InBuffer);
    void RemoveCompressed(const FCompressedBuffer& InBuffer);

    int64 GetNumTilesUncompressed() const;
    int64 GetSizeUncompressed() const;
    int64 GetNumTilesCompressed() const;
    int64 GetSizeCompressed() const;
    int64 GetNumTilesOnDisk() const;
    int64 GetSizeOnDisk() const;
    int64 GetNumTilesOnGPU() const { return NumTilesOnGPU; }
    int64 GetSizeOnGPU() const { return SizeOnGPU; }
    void SetGPUCacheStats(int64 NumTiles, int64 Size) { NumTilesOnGPU = NumTiles; SizeOnGPU = Size; }

    /** Adds InNumTiles to GetGPUUploadCount(). */
    void AddGPUUploads(uint64 InNumTiles);
    /** Adds InNumTiles to GetTileTextureRequestCount(). */
    void AddTileTextureRequests(uint64 InNumTiles);
    /** Returns the number of tiles uploaded from RAM to the GPU since the session began; a fast growth means the GPU budget is too small. */
    uint64 GetGPUUploadCount() const;
    /** Returns the number of tile textures requested to render tiled images since the session began, missing tiles included. */
    uint64 GetTileTextureRequestCount() const;

private:
    //Stats
    TAtomic<int64> NumTilesUncompressed;
    TAtomic<int64> SizeUncompressed;
    TAtomic<int64> NumTilesCompressed;
    TAtomic<int64> SizeCompressed;
    TAtomic<int64> NumTilesOnDisk;
    TAtomic<int64> SizeOnDisk;
    TAtomic<int64> NumTilesOnGPU{0};
    TAtomic<int64> SizeOnGPU{0};
    /** Tiles uploaded to the GPU cache; AddGPUUploads() adds to it, GetGPUUploadCount() reads it. */
    TAtomic<uint64> GPUUploadCount{0};
    /** Tile textures requested; AddTileTextureRequests() adds to it, GetTileTextureRequestCount() reads it. */
    TAtomic<uint64> TileTextureRequestCount{0};
};
