// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "PixelFormat.h"
#include "RHIResources.h"

#include "OdysseyTileAtlasLayout.h"

class FRHICommandList;

/** How the texture of an atlas is used. */
enum class EOdysseyTileAtlasUsage : uint8
{
    /** New tiles are drawn into it: a render target. */
    Creation,
    /** Cached tiles are copied into it: only read by shaders. */
    Cache,
};

/** Allocates a GPU texture divided into tile slots, placed by FOdysseyTileAtlasLayout; the texture and its slots never change after construction. */
class FOdysseyTileAtlasTexture
{
public:
    /** Creates the texture of an atlas of at least InNumTiles slots, on the render thread; InNumTiles is 1 or more. */
    FOdysseyTileAtlasTexture(FRHICommandList& InRHICmdList, uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles,
        EOdysseyTileAtlasUsage InUsage = EOdysseyTileAtlasUsage::Creation);

    /** Returns the description of the texture the constructor creates for the same arguments, e.g. to size it first; InNumTiles is 1 or more. */
    static FRHITextureCreateDesc GetTextureDesc(uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles, EOdysseyTileAtlasUsage InUsage);

    /** Returns the GPU memory a texture of this description takes; at least its texels. */
    static uint64 GetSizeInBytes(const FRHITextureCreateDesc& InDesc);

public:
    /** Returns the texture of the atlas. */
    FTextureRHIRef GetTexture() const;

    /** Returns the pixels of a slot in the texture. */
    FIntRect GetTileRect(uint32 InTileIndexInAtlas) const;

    /** Returns the top-left pixel of a slot in the texture. */
    FIntPoint GetTilePosition(uint32 InTileIndexInAtlas) const;

    /** Returns the GPU memory the texture takes, at least its texels. */
    uint64 GetSizeInBytes() const;

    /** Returns the number of slots of the atlas. */
    uint32 GetCapacity() const;

    /** Returns how the texture is used. */
    EOdysseyTileAtlasUsage GetUsage() const;

private:
    /** The texture holding the slots. */
    FTextureRHIRef Texture;
    /** Where the slots are in the texture. */
    FOdysseyTileAtlasLayout Layout;
    /** The GPU memory the texture takes. */
    uint64 SizeInBytes = 0;
    /** What the atlas was created for; selects the flags of the texture. */
    EOdysseyTileAtlasUsage Usage;
};
