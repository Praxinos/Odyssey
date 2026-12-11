// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
/**
 * Says whether the cooked images of an animation keep their alpha channel.
 *
 * The choice holds for every image of an animation: its images share one block format.
 */
enum class EOdysseyAnimationCookAlpha : uint8
{
    /** Every image is opaque: the blocks store no alpha. */
    Dropped,

    /** At least one image has transparency: the blocks of every image store alpha. */
    Kept
};
#endif
