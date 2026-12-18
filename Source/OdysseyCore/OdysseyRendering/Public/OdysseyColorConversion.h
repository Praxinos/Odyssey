// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "ColorManagement/TransferFunctions.h"

/** A conversion of colors between linear values and sRGB encoded values. */
enum class EOdysseyColorConversion : uint8
{
    None,
    /** Linear to sRGB encoded values. */
    Encode,
    /** sRGB encoded to linear values. */
    Decode,
};

/** Returns the conversion undoing the given one, e.g. to write back into a content the render it was converted for. */
inline EOdysseyColorConversion InverseColorConversion(EOdysseyColorConversion Conversion)
{
    switch (Conversion)
    {
        case EOdysseyColorConversion::Encode: return EOdysseyColorConversion::Decode;
        case EOdysseyColorConversion::Decode: return EOdysseyColorConversion::Encode;
        default: return EOdysseyColorConversion::None;
    }
}

/**
 * Converts one color channel value on the CPU; returns the same value as UE::Color::EncodeSRGB() or
 * UE::Color::DecodeSRGB(), and the same bytes as the GPU conversions.
 * Used to compare colors read back from a render, e.g. the colors the paint bucket compares.
 */
inline float ApplyColorConversion(float Value, EOdysseyColorConversion Conversion)
{
    switch (Conversion)
    {
        case EOdysseyColorConversion::Encode:
            return UE::Color::EncodeSRGB(Value);
        case EOdysseyColorConversion::Decode:
            return UE::Color::DecodeSRGB(Value);
        default:
            return Value;
    }
}
