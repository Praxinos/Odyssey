// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyCompositingColors.h"

namespace Odyssey::Rendering
{
namespace Private
{
/** Returns the conversion of colors stored with an encoding into another encoding. */
EOdysseyColorConversion ConversionBetween(EOdysseyColorEncoding From, EOdysseyColorEncoding To)
{
    if (From == To)
    {
        return EOdysseyColorConversion::None;
    }

    if (To == EOdysseyColorEncoding::SRGB)
    {
        return EOdysseyColorConversion::Encode;
    }

    return EOdysseyColorConversion::Decode;
}

/** Returns the render target format blending the layers of an asset without losing a color. */
ETextureRenderTargetFormat BlendingFormat(ETextureSourceFormat SourceFormat, EOdysseyColorEncoding DisplayedColors, EOdysseyColorEncoding CompositingColors)
{
    switch (SourceFormat)
    {
        // 16-bit and float pixels are blended in 32-bit floats, which keep every 16-bit value.
        case TSF_R16F:
        case TSF_G16:
        case TSF_RGBA16:
        case TSF_RGBA16F:
        case TSF_R32F:
        case TSF_RGBA32F:
            return RTF_RGBA32f;

        default:
            break;
    }

    // Linear colors need more than 8 bits to keep every sRGB encoded color.
    if (DisplayedColors == EOdysseyColorEncoding::SRGB && CompositingColors == EOdysseyColorEncoding::Linear)
    {
        return RTF_RGBA16f;
    }

    return RTF_RGBA8;
}
}

FOdysseyCompositingColors
MakeCompositingColors(EOdysseyColorEncoding DisplayedColors, EOdysseyCompositingMode Mode, EOdysseyColorEncoding SourceColors, ETextureSourceFormat SourceFormat)
{
    EOdysseyColorEncoding CompositingColors = EOdysseyColorEncoding::Linear;
    if (DisplayedColors == EOdysseyColorEncoding::SRGB && Mode == EOdysseyCompositingMode::Encoded)
    {
        CompositingColors = EOdysseyColorEncoding::SRGB;
    }

    FOdysseyCompositingColors Colors;
    Colors.ContentToCompositing = Private::ConversionBetween(EOdysseyColorEncoding::Linear, CompositingColors);
    Colors.CompositingToSource = Private::ConversionBetween(CompositingColors, SourceColors);
    Colors.CompositingToDisplayed = Private::ConversionBetween(CompositingColors, DisplayedColors);
    Colors.SourceToDisplayed = Private::ConversionBetween(SourceColors, DisplayedColors);
    Colors.Format = Private::BlendingFormat(SourceFormat, DisplayedColors, CompositingColors);
    return Colors;
}
}
