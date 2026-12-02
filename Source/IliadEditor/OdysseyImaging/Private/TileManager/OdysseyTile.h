// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"

#include "OdysseyTileId.h"

class FOdysseyTileData;
class FOdysseyTileTextureHandle;
class FRHIGPUBufferReadback;
class FRHIGPUTextureReadback;

/**
 * Records a version of a tile, from its creation to the publication of its data. Its owner reads and writes its fields
 * directly; several versions may end up sharing one tile data. Used from the game and render threads; Id is read without
 * lock.
 */
class FOdysseyTile
{
public:
    /** Creates the record of the version InId; Initialize() prepares it. */
    explicit FOdysseyTile(const FOdysseyTileId& InId);

public:
    /** Prepares a version drawn on the GPU: its creation texture, its readbacks and its data are promised. */
    void Initialize();

    /** Prepares a version whose data is known: the data is published at once, without readback. */
    void Initialize(TSharedPtr<FOdysseyTileData> InTileData);

    /**
     * Publishes the data the readback found, null for an empty tile, and releases the creation texture and the readbacks.
     * Call once, after Initialize(), holding Mutex.
     */
    void CompleteReadBack(const TSharedPtr<FOdysseyTileData>& InTileData);

public:
    /** The stages of the readback of a version. */
    enum class EGPUReadBackState
    {
        /** The readback has not started. */
        Idle,
        /** The readback runs on the render thread. */
        InProgress,
        /** The data is published, or was known without readback. */
        Done
    };

    /** Where the empty test of the version lies in a readback shared by an atlas. */
    struct FPartialBufferReadBack
    {
        /** The readback of the empty tests of the atlas. */
        TSharedPtr<FRHIGPUBufferReadback> ReadBack;
        /** The size of the results of the atlas, in bytes. */
        uint32 ResultSize;
        /** The index of the result of the version. */
        uint32 ResultIndex;
    };

    /** Where the pixels of the version lie in a readback shared by an atlas. */
    struct FPartialTextureReadBack
    {
        /** The readback of the atlas. */
        TSharedPtr<FRHIGPUTextureReadback> ReadBack;
        /** The top-left pixel of the version in the atlas. */
        FIntPoint PositionInPixels;
        /** The size of a pixel, in bytes. */
        uint32 BytesPerPixel;
        /** The width and height of the version, in pixels. */
        uint32 TileSize;
    };

    /** Guards the futures, the promises and the readback state of the version; held while reading or writing them. */
    FCriticalSection Mutex;

    /** The id of the version; a reused slot gets a new record. */
    const FOdysseyTileId Id;
    /** Fulfilled with the texture the version is drawn into, once drawn. */
    TUniquePtr<TPromise<TSharedPtr<FOdysseyTileTextureHandle>>> CreationTexturePromise;
    /** The texture the version is drawn into, until the readback completes. */
    TSharedFuture<TSharedPtr<FOdysseyTileTextureHandle>> CreationTexture;

    /**
     * How far the readback of the version went. Guarded by Mutex after Initialize(). Leaves Idle on the game thread only,
     * and reaches Done on the render thread, in CompleteReadBack().
     */
    EGPUReadBackState GPUReadBackState = EGPUReadBackState::Idle;

    /** Fulfilled with where the empty test of the version lies, once recorded. */
    TUniquePtr<TPromise<FPartialBufferReadBack>> GPUIsEmptyReadBackPromise;
    /** Where the empty test of the version lies. */
    TFuture<FPartialBufferReadBack> GPUIsEmptyReadBack;

    /** Fulfilled with where the pixels of the version lie, once recorded. */
    TUniquePtr<TPromise<FPartialTextureReadBack>> GPUReadBackPromise;
    /** Where the pixels of the version lie. */
    TFuture<FPartialTextureReadBack> GPUReadBack;
    /** Fulfills TileData. */
    TPromise<TSharedPtr<FOdysseyTileData>> TileDataPromise;
    /** The data of the version, null for an empty tile. */
    TFuture<TSharedPtr<FOdysseyTileData>> TileData;
};
