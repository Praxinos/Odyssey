// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "PixelFormat.h"

/** Describes the block of one cooked image of an animation: what a texture needs to receive it. */
struct FOdysseyAnimationCookedImageDesc
{
    /** The pixel format the texture that receives the block is created with. */
    EPixelFormat PixelFormat = PF_Unknown;

    /** The number of mips the texture receives from the block, the first one included. */
    uint8 NumMips = 1;

    /** The size of the first mip, in pixels: the size of the image rounded up to whole blocks of the pixel format. */
    FIntPoint Extent = FIntPoint::ZeroValue;

    /** The size of the block, in bytes. */
    int64 ByteSize = 0;
};
