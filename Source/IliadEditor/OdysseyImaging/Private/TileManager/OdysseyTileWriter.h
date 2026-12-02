// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "PixelFormat.h"

#include "TileManager/OdysseyTileWriteTypes.h"

class FOdysseyTile;
class FOdysseyTileDataStore;
class FOdysseyTileGPUCache;
class FOdysseyTileReader;
class FOdysseyTileTable;
class UTexture;

/** Creates new tile versions from textures, and publishes the data of each once its readback completes. */
class FOdysseyTileWriter
{
public:
    /** Creates a writer into InTable and InTileDataStore; the four collaborators must outlive it. */
    FOdysseyTileWriter(FOdysseyTileTable& InTable, FOdysseyTileDataStore& InTileDataStore, FOdysseyTileGPUCache& InGPUCache, const FOdysseyTileReader& InReader);

    /** Creates the tiles of areas of a texture, as FOdysseyTileManager::CreateOrUpdateTiles() states. Game thread. */
    TArray<FOdysseyCreatedTile> CreateOrUpdateTiles(
        UTexture* InTexture,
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
     * freed when the tile is empty. The caller may hold the mutex of InTile. Game thread.
     */
    void StartReadBack(TSharedPtr<FOdysseyTile> InTile);

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FOdysseyTileManagerTestAccess;
#endif

    /** Starts the readback of InTile if it has not started and its GPU copies are ready. Game thread. */
    void TryStartReadBack(TSharedPtr<FOdysseyTile> InTile);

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
