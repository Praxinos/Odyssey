// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "PixelFormat.h"
#include "TextureCompressorModule.h"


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

/** Names the block format the images of an animation are compressed to for one target platform. */
struct FOdysseyAnimationCookFormat
{
    /** Returns whether the platform takes images at all; a server platform takes none. */
    bool HasImages() const
    {
        return PixelFormat != PF_Unknown;
    }

    /** The settings the texture encoder of the platform compresses each image with; meaningless when HasImages() is false. */
    FTextureBuildSettings BuildSettings;

    /** The pixel format of the compressed blocks; PF_Unknown when HasImages() is false. */
    EPixelFormat PixelFormat = PF_Unknown;

    /** Whether the blocks keep the alpha channel of the images. */
    EOdysseyAnimationCookAlpha Alpha = EOdysseyAnimationCookAlpha::Dropped;
};
#endif
