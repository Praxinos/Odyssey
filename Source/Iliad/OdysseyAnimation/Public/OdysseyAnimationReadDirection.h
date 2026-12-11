// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** Names the way a reader goes through the frames of an animation. */
enum class EOdysseyAnimationReadDirection : uint8
{
    /** Towards the last frame. */
    Forward,

    /** Towards the first frame. */
    Backward
};
