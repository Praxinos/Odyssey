// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"

#include "OdysseyBlendMode.h"
#include "OdysseyTileAtlasLayout.h"

/** How the composed colors are stored, which sets the precision of the blend. */
enum class EOdysseyRasterComposeEncoding : uint8
{
    /** The base and the stroke are blended as stored, as floating values. */
    None,
    /** The base holds 8-bit values: the result is rounded to the 8-bit grid. */
    Quantize8,
    /**
     * The base holds decoded 8-bit sRGB colors and the stroke encoded 8-bit colors: the base is encoded to bytes, blended with
     * the stroke in the encoded space, rounded to the 8-bit grid, then decoded. Alpha is linear.
     */
    SRGB8,
};

/** Where the alpha of a composed pixel comes from. */
enum class EOdysseyRasterComposeAlpha : uint8
{
    /** The blend sets it. */
    Blend,
    /** The base keeps it: the alpha is locked. */
    KeepBase,
};

/** The textures and settings of one compose; all the atlases follow Layout. */
struct FOdysseyRasterComposeInputs
{
    /** The pixels before the stroke, in linear colors. */
    FRDGTextureRef Base = nullptr;
    /** The stroke alone, in straight alpha. */
    FRDGTextureRef Stroke = nullptr;
    /** Scales the alpha of the stroke by its red channel, in [0, 1]; null to keep the whole stroke. */
    FRDGTextureRef Mask = nullptr;
    /** Receives the composed pixels; needs unordered access. */
    FRDGTextureRef Output = nullptr;
    /** The layout of the four atlases. */
    const FOdysseyTileAtlasLayout* Layout = nullptr;
    /** The position of each slot in the content, in pixels; positional blend modes depend on it. One per slot of Layout. */
    TConstArrayView<FIntPoint> TileOrigins;
    /** How the stroke is blended over the base. */
    FOdysseyBlendSettings Blend;
    /** How the composed colors are stored. */
    EOdysseyRasterComposeEncoding Encoding = EOdysseyRasterComposeEncoding::None;
    /** Where the composed alpha comes from. */
    EOdysseyRasterComposeAlpha Alpha = EOdysseyRasterComposeAlpha::Blend;
};

/** Composes a base, a stroke and a mask, tile by tile, into an output atlas. */
class ODYSSEYRENDERING_API FOdysseyRasterComposePass
{
public:
    /**
     * Adds the compose pass to a graph, on the render thread. Every pixel of every slot is written, including the pixels the
     * stroke does not touch; pixels of a slot that lie outside the content are left to the caller to ignore.
     * Does nothing when an input other than the mask is missing or the tile origins do not match the layout.
     */
    static void Add(FRDGBuilder& GraphBuilder, const FOdysseyRasterComposeInputs& Inputs);
};
