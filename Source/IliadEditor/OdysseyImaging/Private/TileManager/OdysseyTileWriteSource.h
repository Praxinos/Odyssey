// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Memory/SharedBuffer.h"
#include "Misc/NotNull.h"
#include "PixelFormat.h"
#include "RenderGraphFwd.h"

class FTextureResource;
class UTexture;

/**
 * Provides the pixels a tile write draws from, as a texture of the render graph of the write.
 * Created on the game thread and copied into the render command of the write.
 */
class FOdysseyTileWriteSource
{
public:
    /**
     * Draws from the resource of a texture, captured now: the caller keeps the texture and its resource alive until the
     * render commands queued by the write have run. Invalid, with an error logged, when the texture has no resource or is empty.
     */
    static FOdysseyTileWriteSource FromTexture(TNotNull<const UTexture*> InTexture);

    /**
     * Draws from CPU pixels. The buffer is held, not copied, until the write has run; a view is copied to own its bytes.
     * Invalid, with an error logged, when the extent is not positive or exceeds the maximum texture size, the format is
     * block compressed, or the buffer holds fewer than InExtent.X * InExtent.Y pixels.
     * @param InExtent The size of the pixels, in pixels.
     * @param InPixelFormat The format of the pixels.
     * @param InPixels Rows of InExtent.X pixels, without padding.
     */
    static FOdysseyTileWriteSource FromPixels(FIntPoint InExtent, EPixelFormat InPixelFormat, FSharedBuffer InPixels);

    /** Returns true when the source can be written from; an invalid source must not be registered. */
    bool IsValid() const;

    /** Returns the size of the source, in pixels. */
    FIntPoint GetExtent() const;

    /**
     * Returns the source as a texture of GraphBuilder; call it once per graph, as each call uploads CPU pixels again. A texture
     * whose RHI resource was released meanwhile is replaced by a transparent one, with an error logged. Render thread.
     */
    FRDGTextureRef RegisterTexture(FRDGBuilder& GraphBuilder) const;

private:
    FOdysseyTileWriteSource() = default;

    /** Returns a texture of the extent cleared to transparent, standing for a source whose resource is gone. */
    FRDGTextureRef AddTransparentTexture(FRDGBuilder& GraphBuilder) const;

private:
    /** The resource of the source texture; null for CPU pixels. */
    const FTextureResource* TextureResource = nullptr;
    /** The CPU pixels; null for a texture. */
    FSharedBuffer Pixels;
    /** The format of Pixels. */
    EPixelFormat PixelFormat = PF_Unknown;
    /** The size of the source, in pixels; zero when the source is invalid. */
    FIntPoint Extent = FIntPoint::ZeroValue;
};
