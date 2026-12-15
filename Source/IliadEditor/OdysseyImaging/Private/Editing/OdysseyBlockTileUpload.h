// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"
#include "RenderGraphFwd.h"

#include "OdysseyTileAtlasLayout.h"

#include <ULIS>

/** Sends tiles of a ULIS block to the GPU, in the format of the block, as an atlas. */
class FOdysseyBlockTileUpload
{
public:
    /**
     * Copies the bytes of tiles of a block, as they are stored, on the game thread. Pixels of a tile outside the block are
     * transparent. Supports the BGRA8, RGBA8, RGBA16, RGBAF and GF formats.
     * The ULIS context of the format of the block must have finished its work on the block.
     * @param Block The block holding the pixels.
     * @param TileCoords The tile coordinates, in tiles of Layout.GetTileSize() pixels; tile I fills slot I of Layout.
     * @param Layout The layout of the atlas; it has at least as many slots as TileCoords.
     * @return An invalid upload when the format is not supported.
     */
    static FOdysseyBlockTileUpload Create(const ::ULIS::FBlock& Block, TConstArrayView<FIntPoint> TileCoords, FOdysseyTileAtlasLayout Layout);

    /** Returns true when the upload holds pixels. */
    bool IsValid() const;

    /** Returns the pixel format of the atlas, PF_Unknown when the upload is invalid. */
    EPixelFormat GetPixelFormat() const;

    /** Creates the atlas in a graph, on the render thread, and fills it with the copied tiles; null when the upload is invalid. */
    FRDGTextureRef AddAtlas(FRDGBuilder& GraphBuilder) const;

private:
    /** The atlas, row after row, with no padding. */
    FSharedBuffer Memory;
    /** The pixel format matching the format of the block. */
    EPixelFormat PixelFormat = PF_Unknown;
    /** The size of the atlas, in pixels. */
    FIntPoint Extent = FIntPoint::ZeroValue;
};
