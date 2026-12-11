// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyTileId.h"

/** A tile that a write created, and where it goes. */
struct FOdysseyCreatedTile
{
    /** The id of the new tile. */
    FOdysseyTileId Id;
    /** The tile coordinate: the pixel position of the tile divided by the tile size. */
    FIntPoint TileCoord;
};

/** Returns the id of the tile already at a tile coordinate, if any, so that a write keeps its pixels outside the written areas. */
DECLARE_DELEGATE_RetVal_OneParam(FOdysseyTileId, FOdysseyGetExistingTileId, const FIntPoint&);
