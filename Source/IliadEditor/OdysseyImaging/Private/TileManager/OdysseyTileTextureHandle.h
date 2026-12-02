// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

class FOdysseyTileAtlasTexture;

/**
 * Designates one slot of an atlas texture and keeps that atlas alive, so that renders already submitted through the handle
 * stay valid when the atlas is replaced. Its atlas and slot never change after construction.
 */
class FOdysseyTileTextureHandle
{
public:
    /** Designates slot InTileIndexInAtlas of InAtlas; InTileIndexInAtlas is below InAtlas->GetCapacity(). */
    FOdysseyTileTextureHandle(TSharedPtr<FOdysseyTileAtlasTexture> InAtlas, uint32 InTileIndexInAtlas);

public:
    /** Returns the texture of the atlas; null without atlas. */
    FTextureRHIRef GetTextureRHI() const;

    /** Returns the pixels of the slot in the texture; an empty rectangle without atlas. */
    FIntRect GetRectInTexture() const;

    /** Returns the top-left pixel of the slot in the texture; (0, 0) without atlas. */
    FIntPoint GetPositionInTexture() const;

    /** Returns the atlas holding the slot. */
    const TSharedPtr<FOdysseyTileAtlasTexture>& GetAtlas() const;

private:
    /** The atlas holding the slot. */
    TSharedPtr<FOdysseyTileAtlasTexture> Atlas;
    /** The slot of Atlas the handle designates; below Atlas->GetCapacity(). */
    uint32 TileIndexInAtlas;
};
