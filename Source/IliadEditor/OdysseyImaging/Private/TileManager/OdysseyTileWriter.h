// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Async/Future.h"
#include "CoreMinimal.h"
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"
#include "RenderGraphFwd.h"

#include "TileManager/OdysseyTileWriteSource.h"
#include "TileManager/OdysseyTileWriteTypes.h"

class FOdysseyTile;
class FOdysseyTileAtlasTexture;
class FOdysseyTileData;
class FOdysseyTileDataStore;
class FOdysseyTileTextureHandle;
class FRHICommandListImmediate;
class FOdysseyTileGPUCache;
class FOdysseyTileReader;
class FOdysseyTileTable;

/**
 * Creates new tile versions from a write source, and publishes the data of each once its readback completes. Called on the game
 * thread; its render commands run on the render thread. Owns no lock: PendingTilesToReadBack is game thread only.
 */
class FOdysseyTileWriter
{
public:
    /** Creates a writer into InTable and InTileDataStore; the four collaborators must outlive it. */
    FOdysseyTileWriter(FOdysseyTileTable& InTable, FOdysseyTileDataStore& InTileDataStore, FOdysseyTileGPUCache& InGPUCache, const FOdysseyTileReader& InReader);

    /** Creates the tiles of areas of a source, as FOdysseyTileManager::CreateOrUpdateTiles() states. Game thread. */
    TArray<FOdysseyCreatedTile> CreateOrUpdateTiles(
        const FOdysseyTileWriteSource& InSource,
        TConstArrayView<FIntRect> InRects,
        FIntPoint InOffset,
        uint32 InTileSize,
        EPixelFormat InTileFormat,
        const FOdysseyGetExistingTileId& InGetExistingTileId
    );

    /** Starts the readback of every pending tile whose GPU copies are ready. Game thread. */
    void PollReadBacks();

    /** Starts the readback of every pending tile, ready or not, so that each completes without a further PollReadBacks(). Game thread. */
    void StartAllReadBacks();

    /** Returns the number of tiles whose readback has not started. Game thread. */
    int64 GetNumPendingReadBacks() const;

    /**
     * Starts the readback of InTile unless it has started; once it completes, the tile data is published, or its slot
     * freed when the tile is empty. The caller must not hold the mutex of InTile. Game thread.
     */
    void StartReadBack(TSharedPtr<FOdysseyTile> InTile);

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FOdysseyTileManagerTestAccess;
#endif

    /** One area of the source drawn into a tile. */
    struct FTileDraw
    {
        /** The area of the source, in source pixels. */
        FIntRect SourceRect;
        /** Where it goes, relative to the origin of the tile. */
        FIntPoint PositionInTile;
    };

    /** A tile the rects touch, and how its new version is drawn. */
    struct FTileToCreate
    {
        /** The position of the tile in the tile grid, in tiles; reported in the created tile. */
        FIntPoint TileCoord;
        /** The new version of the tile, allocated on the game thread. */
        TSharedPtr<FOdysseyTile> Tile;
        /** The areas of the source drawn into the tile, in the order of the rects. */
        TArray<FTileDraw> Draws;
        /** True when one draw covers the whole tile: neither the old pixels nor a clear are needed. */
        bool bCovered = false;
        /** The slot of the new version in its atlas, reserved on the render thread. */
        TSharedPtr<FOdysseyTileTextureHandle> TextureHandle;
        /** The texture of the old version, for a tile the draws do not cover; unset otherwise. */
        TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> OldTextureHandle;
    };

    /** An atlas drawn on the render thread, with what its readbacks need. */
    struct FDrawnAtlas
    {
        /** The atlas holding the new versions of the tiles. */
        TSharedRef<FOdysseyTileAtlasTexture> Atlas;
        /** The atlas, registered in the render graph. */
        FRDGTextureRef AtlasTexture;
        /** The position of each tile in the atlas, in the order of the tiles. */
        TArray<FIntPoint> TilePositionsInAtlas;
    };

    /**
     * Clips InRects to the source, of InSourceExtent pixels, and splits them into one entry per tile they touch, in the order the rects first touch
     * each tile, each with its draws in the order of the rects. Game thread.
     */
    static TArray<FTileToCreate> SplitIntoTileDraws(FIntPoint InSourceExtent, TConstArrayView<FIntRect> InRects, FIntPoint InOffset, uint32 InTileSize);

    /** Sets the old texture of each tile of InOutTilesToCreate its draws do not cover. Game thread. */
    void ReadPartialTiles(TArrayView<FTileToCreate> InOutTilesToCreate, uint32 InTileSize, EPixelFormat InTileFormat, const FOdysseyGetExistingTileId& InGetExistingTileId) const;

    /** Allocates the new version of each tile of InOutTilesToCreate, in order, queues its readback, and returns the created tiles. Game thread. */
    TArray<FOdysseyCreatedTile> AllocateTiles(TArrayView<FTileToCreate> InOutTilesToCreate);

    /** Draws the new versions of InOutTilesToCreate into atlases, reads them back, and publishes their textures. Render thread. */
    void CreateTilesRenderThread(FRHICommandListImmediate& InRHICmdList, const FOdysseyTileWriteSource& InSource, uint32 InTileSize, EPixelFormat InPixelFormat, TArrayView<FTileToCreate> InOutTilesToCreate) const;

    /** Creates an atlas for InOutAtlasTiles, reserves a slot for each, and draws each tile into it. Render thread. */
    static FDrawnAtlas DrawAtlas(FRDGBuilder& InGraphBuilder, FRHICommandListImmediate& InRHICmdList, FRDGTextureRef InSourceTexture, TArrayView<FTileToCreate> InOutAtlasTiles, uint32 InTileSize, EPixelFormat InPixelFormat);

    /** Draws the old pixels of InTileToCreate, or clears it when uncovered, then draws its draws, into InAtlasTexture. Render thread. */
    static void DrawTile(FRDGBuilder& InGraphBuilder, FRDGTextureRef InSourceTexture, FRDGTextureRef InAtlasTexture, const FTileToCreate& InTileToCreate, uint32 InTileSize);

    /** Adds the empty test and the readback of InAtlas, and sets both readback promises of each of InAtlasTiles. Render thread. */
    static void AddReadBacks(FRDGBuilder& InGraphBuilder, const FDrawnAtlas& InAtlas, TConstArrayView<FTileToCreate> InAtlasTiles, uint32 InTileSize, EPixelFormat InPixelFormat);

    /** Sets the creation texture promise of each of InTilesToCreate; call once the render graph has executed. Render thread. */
    static void PublishCreationTextures(TConstArrayView<FTileToCreate> InTilesToCreate);

    /**
     * Adds the pixels InTileBuffer of InTile to the store and the GPU cache, and completes its readback. Render thread.
     * Once the data can be found in the store, its creation texture is already in the GPU cache.
     */
    void PublishTileData(FOdysseyTile& InTile, const FSharedBuffer& InTileBuffer, uint32 InTileSize);

    /** Starts the readback of InTile if it has not started and its GPU copies are ready. Game thread. */
    void TryStartReadBack(TSharedPtr<FOdysseyTile> InTile);

    /** Queues the readback command of InTile, whose readback the caller has claimed. Do not hold the mutex of InTile. Game thread. */
    void EnqueueReadBack(TSharedPtr<FOdysseyTile> InTile);

    /** Removes from PendingTilesToReadBack the tiles whose readback has started. Game thread. */
    void RemoveStartedReadBacks();

private:
    /** Allocates the new versions, and frees the slot of an empty one. */
    FOdysseyTileTable& Table;
    /** Deduplicates the pixels read back. */
    FOdysseyTileDataStore& TileDataStore;
    /** Keeps the creation texture of each published version, and sizes the atlases. */
    FOdysseyTileGPUCache& GPUCache;
    /** Provides the old pixels of the tiles the areas cover partially. */
    const FOdysseyTileReader& Reader;
    /** The tiles whose readback has not started, in creation order. */
    TArray<TSharedPtr<FOdysseyTile>> PendingTilesToReadBack;
};
