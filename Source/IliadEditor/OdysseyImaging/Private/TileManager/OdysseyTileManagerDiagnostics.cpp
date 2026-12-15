// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTileManagerDiagnostics.h"

#include "TileManager/OdysseyTileManager.h"

namespace Odyssey::TileManager
{
uint64 GetTileTextureRequestCount()
{
    // Rendering an image requests every tile of the rendered area: a growth on every frame of an edit means that a view
    // renders content it does not show.
    const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
    const FOdysseyTileManagerStats& Stats = Manager.GetStats();
    return Stats.GetTileTextureRequestCount();
}
}
