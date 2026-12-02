// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileResidency.h"

#include "TileManager/OdysseyTileData.h"

namespace UE::Odyssey::TileResidency::Private
{
/**
 * The residency of the editor session. A namespace-scope object, as the lists it replaces: it is destroyed after the tile
 * manager, which is a function-local static.
 */
FOdysseyTileResidency SessionResidency;
}

FOdysseyTileResidency::FScope::FScope(FOdysseyTileResidency& InResidency)
    : Residency(InResidency)
    , Lock(&InResidency.Mutex)
{
}

FOdysseyTileResidency&
FOdysseyTileResidency::FScope::GetResidency() const
{
    return Residency;
}

FOdysseyTileResidency&
FOdysseyTileResidency::Get()
{
    return UE::Odyssey::TileResidency::Private::SessionResidency;
}

FOdysseyTileResidency::FNode*
FOdysseyTileResidency::LinkUncompressed(const FScope& InScope, TSharedRef<FOdysseyTileData> InTileData)
{
    check(&InScope.GetResidency() == this);
    Uncompressed.AddHead(InTileData);
    return Uncompressed.GetHead();
}

FOdysseyTileResidency::FNode*
FOdysseyTileResidency::LinkCompressed(const FScope& InScope, TSharedRef<FOdysseyTileData> InTileData)
{
    check(&InScope.GetResidency() == this);
    Compressed.AddHead(InTileData);
    return Compressed.GetHead();
}

void
FOdysseyTileResidency::UnlinkUncompressed(const FScope& InScope, FNode* InNode)
{
    check(&InScope.GetResidency() == this);
    Uncompressed.RemoveNode(InNode);
}

void
FOdysseyTileResidency::UnlinkCompressed(const FScope& InScope, FNode* InNode)
{
    check(&InScope.GetResidency() == this);
    Compressed.RemoveNode(InNode);
}

FOdysseyTileResidency::FNode*
FOdysseyTileResidency::GetLeastRecentUncompressed(const FScope& InScope) const
{
    check(&InScope.GetResidency() == this);
    return Uncompressed.GetTail();
}

FOdysseyTileResidency::FNode*
FOdysseyTileResidency::GetLeastRecentCompressed(const FScope& InScope) const
{
    check(&InScope.GetResidency() == this);
    return Compressed.GetTail();
}
