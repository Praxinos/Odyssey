// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

/** What a render request shows (FOdysseyRenderContext::Type). */
enum class EOdysseyRenderingType : uint8
{
    /** The final render only. */
    Render,

    /** What an editor shows as well, e.g. the lighttable of an animation layer. */
    Editor,
};
