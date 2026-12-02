// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileManagerStats.h"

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

int64
FOdysseyTileManagerStats::GetNumTilesOnGPU() const
{
    return NumTilesOnGPU;
}

int64
FOdysseyTileManagerStats::GetSizeOnGPU() const
{
    return SizeOnGPU;
}

void
FOdysseyTileManagerStats::SetGPUCacheStats(int64 NumTiles, int64 Size)
{
    NumTilesOnGPU = NumTiles;
    SizeOnGPU = Size;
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
