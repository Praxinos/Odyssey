// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
/** Tells whether a saved image shows a run of frames of an animation, or why none is known to. */
enum class EOdysseyAnimationRunImageStatus : uint8
{
    /** An up to date image is known to be rendered from the content of the run: the run reuses it. */
    Matched,

    /** The image the frames showed is up to date, and known to be rendered from another content or at another size. */
    ReferenceDiffers,

    /** The image the frames showed is up to date, and nothing tells which content it was rendered from. */
    NoReference,

    /** The image the frames showed is stale. */
    Stale,

    /** The frames showed no image. */
    NoImage
};
#endif
