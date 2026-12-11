// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileDataEviction.h"

#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "TileManager/OdysseyTileData.h"
#include "TileManager/OdysseyTileManagerStats.h"
#include "TileManager/OdysseyTileResidency.h"

FOdysseyTileDataEviction::FOdysseyTileDataEviction(FOdysseyTileResidency& InResidency, FOdysseyTileManagerStats& InStats)
    : Residency(InResidency)
    , Stats(InStats)
{
}

void
FOdysseyTileDataEviction::EvictTiles(uint64 InMaxUncompressedSize, uint64 InMaxCompressedSize)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyTileDataEviction::EvictTiles);

    const FOdysseyTileResidency::FScope Scope(Residency);

    FOdysseyTileResidency::FNode* NodeUncompressed = Residency.GetLeastRecentUncompressed(Scope);
    while (NodeUncompressed && (uint64)Stats.GetSizeUncompressed() > InMaxUncompressedSize)
    {
        FOdysseyTileResidency::FNode* Node = NodeUncompressed;
        // Read the previous node first: evicting this one unlinks it.
        NodeUncompressed = Node->GetPrevNode();

        const TSharedPtr<FOdysseyTileData> TileData = Node->GetValue();
        TileData->TryEvictUncompressed(Scope);
    }

    FOdysseyTileResidency::FNode* NodeCompressed = Residency.GetLeastRecentCompressed(Scope);
    while (NodeCompressed && (uint64)Stats.GetSizeCompressed() > InMaxCompressedSize)
    {
        FOdysseyTileResidency::FNode* Node = NodeCompressed;
        NodeCompressed = Node->GetPrevNode();

        const TSharedPtr<FOdysseyTileData> TileData = Node->GetValue();
        TileData->TryEvictCompressed(Scope);
    }
}
