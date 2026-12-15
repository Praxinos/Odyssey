// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Memory/MemoryView.h"
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"
#include "RenderGraphFwd.h"
#include "Serialization/EditorBulkData.h"

#include "OdysseyTileAtlasLayout.h"
#include "OdysseyTileId.h"

#include "OdysseyTiledImage.generated.h"

class UTexture;
class UTextureRenderTarget2D;

/** The pixel format of the tiles of a UOdysseyTiledImage. Tiles always hold linear colors. */
UENUM()
enum class EOdysseyTiledImageFormat : uint8
{
    /** 8-bit linear content, e.g. a texture without sRGB. */
    RGBA8,
    /** 8-bit sRGB content, decoded: the round trip to the encoded bytes is exact. */
    RGBA16F,
    /** 16-bit and float content. */
    RGBA32F,
};

/**
 * Raster data split in square tiles, positioned in space to provide a technically unbounded image.
 *
 * Stores the pixels of raster texture layers and raster animation cells, through FOdysseyRasterContent,
 * and the render of vector ones, through FOdysseyVectorContent. It is neither exposed to Blueprints nor created as an asset.
 *
 * Colors and coordinates:
 * - tiles hold linear colors (see EOdysseyTiledImageFormat);
 * - a tile whose alpha is 0 everywhere is empty and is not kept, whatever its RGB values;
 * - pixel positions are not bounded: pixels outside the canvas of the owner are kept;
 * - a tile coordinate (TileCoord) is a pixel position divided by the tile size;
 * - a Position parameter is where the top-left pixel of an area lands, and an Offset parameter is added to every
 *   pixel position of the source.
 *
 * Undo: Modify() records the tile ids; the tile data is immutable in FOdysseyTileManager. Each editing function states
 * whether it calls Modify().
 * See Documentation/Doxygen/manual/Architecture/TiledImage.md.
 * Game thread only.
 */
UCLASS()
class ODYSSEYIMAGING_API UOdysseyTiledImage
    : public UObject
{
    GENERATED_BODY()

public:
    /** The tile size of the images of raster and vector contents, and of the raster selection mask, in pixels. */
    static constexpr int32 DefaultTileSize = 64;

public:
    virtual ~UOdysseyTiledImage();
    UOdysseyTiledImage();

    virtual void PostEditUndo() override;

public:
    /**
     * Sets the tile size and format, and removes every tile. The flags are left as they are: the creator of the image sets them,
     * e.g. RF_Transactional when its tiles are undoable through Modify().
     */
    void Initialize(int32 TileSize, EOdysseyTiledImageFormat Format);

    EOdysseyTiledImageFormat GetFormat() const;

    EPixelFormat GetPixelFormat() const;

    /** Single-area form of CopyFromTexture(UTexture*, TConstArrayView<FIntRect>, FIntPoint): Rect lands at Position, in image pixels. */
    void CopyFromTexture(UTexture* Texture, FIntRect Rect, FIntPoint Position);

    /**
     * Copies areas of a texture into the image, replacing the touched tiles; prefer it to one call per area.
     * Calls Modify(), so the copy is undoable within a transaction.
     * @param Texture The source texture.
     * @param Rects The areas of the texture to copy.
     * @param Offset The offset, in image pixels, from a texture pixel to its position in the image.
     */
    void CopyFromTexture(UTexture* Texture, TConstArrayView<FIntRect> Rects, FIntPoint Offset);

    /**
     * Copies areas of CPU pixels into the image, as CopyFromTexture() does: the touched tiles are replaced and their pixels
     * outside the areas are kept. Calls Modify(), so the copy is undoable within a transaction.
     * To create or migrate whole content without the GPU, see ReplaceTilesFromPixels().
     * @param Size The size of the pixels, in pixels.
     * @param Pixels The pixels in the tile pixel format, in rows of Size.X pixels without padding; held until the write has run.
     * @param Rects The areas of the pixels to copy, clipped to Size.
     * @param Offset The offset, in image pixels, from a pixel to its position in the image.
     * @return False, with an error logged, when the pixels cannot be written: e.g. too few, or Size beyond the maximum texture size.
     */
    bool CopyFromPixels(FIntPoint Size, FSharedBuffer Pixels, TConstArrayView<FIntRect> Rects, FIntPoint Offset);

    /**
     * Replaces the tiles touched by an area with CPU pixels, without going through the GPU. Does not call Modify(), as Initialize():
     * meant to create or migrate content, not to edit it.
     * @param Position The position of the top-left pixel of the area, in image pixels; a multiple of the tile size.
     * @param Size The size of the area, in pixels. Pixels of the touched tiles outside the area become transparent.
     * @param Pixels The pixels of the area in the tile pixel format, in rows of Size.X pixels.
     */
    void ReplaceTilesFromPixels(FIntPoint Position, FIntPoint Size, FMemoryView Pixels);

    /** Returns the size of the square tiles, in pixels. */
    int32 GetTileSize() const;

    /** Removes every tile, keeping the tile size and format. Calls Modify(), so the removal is undoable within a transaction. */
    void RemoveAllTiles();

    /**
     * Renders an area of the image into a render target. Pixels without a tile are transparent.
     * @param Destination The render target.
     * @param Rect The area of the image to render, in image pixels.
     * @param Position The position of the top-left corner of Rect in the destination.
     */
    void Render(UTextureRenderTarget2D* Destination, FIntRect Rect, FIntPoint Position) const;

    /** Returns the bounds of the tiles of the image, in image pixels; empty when the image has no tile. */
    FIntRect GetTileBounds() const;

    /** Prepare on the game thread, invoke on the render thread in an existing graph.
     * Captures tile handles rather than the UObject, so subsequent edits cannot change this render.
     * The destination position is in pixels; this operation does not scale or blend the image.
     */
    using FRenderFunction = TFunction<void(FRDGBuilder&, FRDGTextureRef, FIntPoint)>;
    FRenderFunction BuildRenderFunction(FIntRect SourceRect) const;

    /**
     * Prepare on the game thread, invoke on the render thread in an existing graph: renders tiles of the image into the slots
     * of an atlas, tile I into slot I, without scaling or blending; a tile without pixels is cleared to transparent.
     * Later edits of the image do not change the render, as with BuildRenderFunction().
     * @param InTileCoords The tile coordinates, in tiles of this image.
     * @param Layout The layout of the atlas, whose tile size is the one of this image, with at least as many slots as InTileCoords.
     * @return An empty function when the tile size of the layout differs or the layout has too few slots.
     */
    using FAtlasRenderFunction = TFunction<void(FRDGBuilder&, FRDGTextureRef)>;
    FAtlasRenderFunction BuildAtlasRenderFunction(TConstArrayView<FIntPoint> InTileCoords, FOdysseyTileAtlasLayout Layout) const;

    /**
     * Creates a linear render target whose pixel format is the tile pixel format,
     * so that Render() into it and CopyFromTexture() from it involve no conversion.
     *
     * @param Size The size of the render target, in pixels.
     * @param Outer The outer of the render target; the transient package when null.
     * @return The render target, or null when Size is empty.
     */
    UTextureRenderTarget2D* CreateRenderTarget(FIntPoint Size, UObject* Outer = nullptr) const;

    /** Native notification broadcast after an undo or a redo restored the tiles. */
    DECLARE_MULTICAST_DELEGATE(FOnTilesRestored);
    FOnTilesRestored& OnTilesRestored();

public:
    virtual void Serialize(FArchive& Ar) override;

private:
    /** The size of the square tiles, in pixels. */
    UPROPERTY()
    uint32 TileSize = DefaultTileSize;

    /** The pixel format of the tiles; their colors are linear (see EOdysseyTiledImageFormat). */
    UPROPERTY()
    EOdysseyTiledImageFormat Format = EOdysseyTiledImageFormat::RGBA8;

    /**
     * The tiles holding pixels, by tile coordinate (pixel position / TileSize). A missing tile is transparent.
     * Transient: Serialize() saves the tile data; the transaction buffer records the ids, the tile data being immutable.
     */
    UPROPERTY(Transient)
    TMap<FIntPoint, FOdysseyTileId> Tiles;

    FOnTilesRestored OnTilesRestoredDelegate;
};
