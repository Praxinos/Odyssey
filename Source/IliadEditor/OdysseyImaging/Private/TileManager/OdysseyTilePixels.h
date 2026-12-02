// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "IO/IoHash.h"
#include "Memory/MemoryView.h"
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"

/** CPU processing of tile pixels. */
namespace Odyssey::TilePixels
{
/** The pixels of one tile cut from an area. */
struct FTileBuffer
{
    /** The tile coordinate: the pixel position of the tile divided by the tile size. */
    FIntPoint TileCoord;
    /** The tile pixels; null for an empty tile. */
    FSharedBuffer Buffer;
    /** The hash of Buffer, used for deduplication. */
    FIoHash Hash;
};

/**
 * Cuts the area of InSize pixels at InPosition, given as InPixels in rows of InSize.X pixels of InTileFormat, into one
 * buffer per tile the area touches, in the order of Odyssey::TileUtils::GetTileCoordsInRect(); the pixels outside the
 * area are transparent. InPosition is a multiple of InTileSize, which is valid, InSize is positive, InPixels holds the
 * whole area and InTileFormat is PF_R8G8B8A8, PF_FloatRGBA or PF_A32B32G32R32F.
 */
[[nodiscard]] TArray<FTileBuffer> CreateTileBuffers(FIntPoint InPosition, FIntPoint InSize, FMemoryView InPixels, uint32 InTileSize, EPixelFormat InTileFormat);
}
