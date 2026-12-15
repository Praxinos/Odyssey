// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileTable.h"

#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "TileManager/OdysseyTile.h"
#include "TileManager/OdysseyTileData.h"

template<typename... ArgsType>
TSharedPtr<FOdysseyTile>
FOdysseyTileTable::AllocateSlot(ArgsType&&... InArgs)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileTable::AllocateSlot);

    // A free slot is reused before the table grows; the whole allocation holds the table lock.

    TSharedPtr<FOdysseyTile> Tile;
    {
        FScopeLock Lock(&FreeTilesMutex);
        FOdysseyTileId TileId;
        if (!FreeTiles.IsEmpty())
        {
            TileId = FreeTiles[0];
            FreeTiles.RemoveAtSwap(0);
        }
        else
        {
            TileId.Index = Tiles.Num();
            TileId.Generation = 0;
            Tiles.AddDefaulted();
        }
        Tile = MakeShared<FOdysseyTile>(TileId);
        Tiles[TileId.Index] = Tile;
        Tile->Initialize(Forward<ArgsType>(InArgs)...);
    }

    return Tile;
}

TSharedPtr<FOdysseyTile>
FOdysseyTileTable::AllocatePendingTile()
{
    return AllocateSlot();
}

TSharedPtr<FOdysseyTile>
FOdysseyTileTable::AllocateTile(TSharedPtr<FOdysseyTileData> InTileData)
{
    return AllocateSlot(MoveTemp(InTileData));
}

void
FOdysseyTileTable::ReleaseEmptyTile(FOdysseyTile& InTile)
{
    // The table lock, then the mutex of the tile, as everywhere else.
    FScopeLock Lock(&FreeTilesMutex);
    FScopeLock TileLock(&InTile.Mutex);

    InTile.CompleteReadback(nullptr);

    FOdysseyTileId TileId = InTile.Id;
    TileId.Generation++;
    FreeTiles.Add(TileId);
}

EOdysseyTileLookup
FOdysseyTileTable::FindTile(const FOdysseyTileId InId, TSharedPtr<FOdysseyTile>& OutTile) const
{
    OutTile.Reset();
    if (InId.Index >= uint64(Tiles.Num()))
    {
        return EOdysseyTileLookup::OutOfRange;
    }

    // The id of a record never changes: a reused slot gets a new record. No lock is needed to compare it.
    const TSharedPtr<FOdysseyTile>& Tile = Tiles[InId.Index];
    if (Tile->Id != InId)
    {
        return EOdysseyTileLookup::Expired;
    }

    OutTile = Tile;
    return EOdysseyTileLookup::Found;
}

void
FOdysseyTileTable::ForEachTile(TFunctionRef<void(const TSharedPtr<FOdysseyTile>&)> InVisit) const
{
    for (const TSharedPtr<FOdysseyTile>& Tile : Tiles)
    {
        InVisit(Tile);
    }
}

FOdysseyTileTable::FSlotCounts
FOdysseyTileTable::CountSlots() const
{
    FScopeLock Lock(&FreeTilesMutex);
    FSlotCounts Counts;
    Counts.NumSlots = Tiles.Num();
    Counts.NumLiveSlots = Counts.NumSlots - FreeTiles.Num();
    return Counts;
}
