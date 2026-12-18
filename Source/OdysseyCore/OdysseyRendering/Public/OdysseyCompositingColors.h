// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/TextureDefines.h"
#include "Engine/TextureRenderTarget2D.h"

#include "OdysseyColorConversion.h"

/** How color values are stored: linear, or sRGB encoded. */
enum class EOdysseyColorEncoding : uint8
{
    Linear,
    SRGB,
};

/** The colors the layers of an asset are blended with. */
enum class EOdysseyCompositingMode : uint8
{
    /** The layers are blended with the colors as the asset displays them, as painting applications do. */
    Encoded,
    /** The layers are blended with linear colors. */
    Linear,
};

/**
 * The color conversions and the blending format of the compositing of the layers of an asset.
 *
 * The colors of an asset go through four states, each with its own encoding:
 * - Content: the colors a layer or a cell holds in its tiles; always linear;
 * - Compositing: the colors the layers are blended with;
 * - Source: the colors the source of the asset renders, once its layers are blended. The source is what the asset
 *   takes its pixels from: the layer stack of a texture, which renders what the texture stores, or the
 *   IOdysseyAnimationSource of an animation (its layer stack), which renders linear colors;
 * - Displayed: the colors shown to the user.
 *
 * A layer or a cell rendered alone is in compositing colors; a render of the source is in source colors.
 *
 * Built by Odyssey::Rendering::MakeCompositingColors(); see ColorManagement.md.
 */
struct FOdysseyCompositingColors
{
    /** Returns true when both policies have the same conversions and the same blending format. */
    bool operator==(const FOdysseyCompositingColors& Other) const = default;

    /** Applied to each layer or cell when it is rendered. */
    EOdysseyColorConversion ContentToCompositing = EOdysseyColorConversion::None;

    /** Applied by the source to its blended layers. */
    EOdysseyColorConversion CompositingToSource = EOdysseyColorConversion::None;

    /** Turns the render of one layer or cell into what the user sees of it. */
    EOdysseyColorConversion CompositingToDisplayed = EOdysseyColorConversion::None;

    /** Turns the render of the source into what the user sees of it. */
    EOdysseyColorConversion SourceToDisplayed = EOdysseyColorConversion::None;

    /** The format of a render target the layers of a texture are blended in, keeping every compositing color. */
    ETextureRenderTargetFormat Format = RTF_RGBA8;
};

namespace Odyssey::Rendering
{
/**
 * @brief Builds the color policy of the compositing of an asset
 *
 * The compositing colors are sRGB encoded only when the asset displays sRGB encoded colors and blends encoded colors;
 * they are linear otherwise.
 *
 * @param DisplayedColors The encoding of the displayed colors: sRGB for an animation or an sRGB texture
 * @param Mode The colors the layers are blended with
 * @param SourceColors The encoding of the source colors: linear for an animation, the colors a texture stores
 * @param SourceFormat The format of the pixels of the asset
 * @return The conversions and the blending format of the asset
 */
ODYSSEYRENDERING_API FOdysseyCompositingColors MakeCompositingColors(
    EOdysseyColorEncoding DisplayedColors, EOdysseyCompositingMode Mode, EOdysseyColorEncoding SourceColors, ETextureSourceFormat SourceFormat);
}
