// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** Tile manager counters for profiling and tests. */
namespace Odyssey::TileManager
{
/** Returns the number of tile textures requested to render tiled images since the editor session began, missing tiles included. */
ODYSSEYIMAGING_API uint64 GetTileTextureRequestCount();
}
