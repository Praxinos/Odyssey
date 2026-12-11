// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"
#include "RenderGraphFwd.h"

namespace Odyssey::TextureUpload
{
/**
 * Creates a texture of a render graph and fills it with CPU pixels; the graph releases it once executed, so no RHI texture
 * outlives the graph. Not sRGB: the bytes are sampled as they are stored. Render thread.
 * @param GraphBuilder The graph creating the texture.
 * @param Extent The size of the texture, in pixels; positive.
 * @param PixelFormat The format of the pixels and of the texture; not block compressed.
 * @param Pixels Rows of Extent.X pixels of PixelFormat, without padding; at least Extent.X * Extent.Y pixels. Held until
 *               the graph executes.
 * @param Name The debug name of the texture.
 */
FRDGTextureRef AddUploadedTexture(FRDGBuilder& GraphBuilder, FIntPoint Extent, EPixelFormat PixelFormat, FSharedBuffer Pixels, const TCHAR* Name);
}
