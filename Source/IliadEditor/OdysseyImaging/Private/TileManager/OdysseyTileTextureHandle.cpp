// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileTextureHandle.h"

#include "TileManager/OdysseyTileAtlasTexture.h"

FOdysseyTileTextureHandle::FOdysseyTileTextureHandle(TSharedPtr<FOdysseyTileAtlasTexture> InAtlas, uint32 InTileIndexInAtlas)
    : Atlas(InAtlas)
    , TileIndexInAtlas(InTileIndexInAtlas)
{
}

FTextureRHIRef
FOdysseyTileTextureHandle::GetTextureRHI() const
{
    if (!Atlas)
    {
        return FTextureRHIRef();
    }

    return Atlas->GetTexture();
}

FIntRect
FOdysseyTileTextureHandle::GetRectInTexture() const
{
    if (!Atlas)
    {
        return FIntRect();
    }

    return Atlas->GetTileRect(TileIndexInAtlas);
}

FIntPoint
FOdysseyTileTextureHandle::GetPositionInTexture() const
{
    if (!Atlas)
    {
        return FIntPoint();
    }

    return Atlas->GetTilePosition(TileIndexInAtlas);
}

const TSharedPtr<FOdysseyTileAtlasTexture>&
FOdysseyTileTextureHandle::GetAtlas() const
{
    return Atlas;
}
