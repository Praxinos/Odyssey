// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "Misc/EnumClassFlags.h"

/** The options of a render request, whatever its type (FOdysseyRenderContext::Flags). */
enum class EOdysseyRenderingFlags : uint8
{
    /** No option. */
    None = 0,

    /** Cells are rendered with their out of pegs transform. */
    OutOfPegs = 1 << 0,
};
ENUM_CLASS_FLAGS(EOdysseyRenderingFlags);
