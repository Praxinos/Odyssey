// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyTileId.h"

class FOdysseyTile;
class FOdysseyTileData;

/** What a lookup of a tile id found. */
enum class EOdysseyTileLookup : uint8
{
    /** The id designates a record of the table. */
    Found,
    /** The id designates a version whose tile was found empty and whose slot was reused or freed. */
    Stale,
    /** No slot of the table has the index of the id, e.g. an invalid id. */
    OutOfRange,
};

/**
 * Holds the table of the tile slots, where a stale id finds nothing.
 * The game thread allocates and looks up; the render thread releases the slots of empty tiles.
 */
class FOdysseyTileTable
{
public:
    /** The number of slots of the table. */
    struct FSlotCounts
    {
        /** Every slot, free or not. */
        int64 NumSlots = 0;
        /** The slots holding a tile. */
        int64 NumLiveSlots = 0;
    };

public:
    /** Allocates a slot for a version drawn on the GPU, whose data the readback will publish. Game thread. */
    TSharedPtr<FOdysseyTile> AllocatePendingTile();

    /** Allocates a slot for a version whose data is known. Game thread. */
    TSharedPtr<FOdysseyTile> AllocateTile(TSharedPtr<FOdysseyTileData> InTileData);

    /**
     * Completes the readback of a version found empty and frees its slot for the next generation, so that its id becomes stale.
     * Takes the table lock, then the mutex of the version. Any thread.
     */
    void ReleaseEmptyTile(FOdysseyTile& InTile);

    /** Looks up InId; OutTile is the record only when Found. Game thread. */
    EOdysseyTileLookup FindTile(FOdysseyTileId InId, TSharedPtr<FOdysseyTile>& OutTile) const;

    /** Calls InVisit on the record of every slot, free ones included; game thread, no lock held, so InVisit may block. */
    void ForEachTile(TFunctionRef<void(const TSharedPtr<FOdysseyTile>&)> InVisit) const;

    /** Returns the number of slots, under the table lock. */
    FSlotCounts CountSlots() const;

private:
    /** Allocates a slot, a free one first, and initializes its new record with InArgs, under the table lock. */
    template<typename... ArgsType>
    TSharedPtr<FOdysseyTile> AllocateSlot(ArgsType&&... InArgs);

private:
    /** Guards FreeTiles, and the writes of Tiles against CountSlots(). */
    mutable FCriticalSection FreeTilesMutex;
    /** The record of every slot; grows on the game thread only, which reads it without lock. */
    TArray64<TSharedPtr<FOdysseyTile>> Tiles;
    /** The ids the next versions of the free slots get. */
    TArray64<FOdysseyTileId> FreeTiles;
};
