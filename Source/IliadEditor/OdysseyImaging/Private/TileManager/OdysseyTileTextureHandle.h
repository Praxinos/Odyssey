// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"

class FOdysseyTileAtlasTexture;

/**
 * Designates a slot of an atlas texture. Immutable: it keeps its atlas alive, so that renders already submitted stay valid
 * while the GPU cache repacks its atlases.
 */
class FOdysseyTileTextureHandle
{
public:
    FOdysseyTileTextureHandle(TSharedPtr<FOdysseyTileAtlasTexture> InAtlas, uint32 InTileIndexInAtlas);

public:
    /** Returns the texture of the atlas; null without atlas. */
    FTextureRHIRef GetTextureRHI() const;

    /** Returns the pixels of the slot in the texture. */
    FIntRect GetRectInTexture() const;

    /** Returns the top-left pixel of the slot in the texture. */
    FIntPoint GetPositionInTexture() const;

    /** Returns the atlas holding the slot. */
    const TSharedPtr<FOdysseyTileAtlasTexture>& GetAtlas() const;

private:
    /** The atlas holding the slot. */
    TSharedPtr<FOdysseyTileAtlasTexture> Atlas;
    /** The index of the slot in the atlas. */
    uint32 TileIndexInAtlas;
};
