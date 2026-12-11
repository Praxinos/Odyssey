// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyAnimationRun.generated.h"

/** Consecutive frames of an animation showing one image. */
USTRUCT()
struct FOdysseyAnimationRun
{
    GENERATED_BODY()

    /** Creates a run of no frame. */
    FOdysseyAnimationRun() = default;

    /** Creates a run of InExposure frames showing the image at InImageIndex. */
    explicit FOdysseyAnimationRun(int32 InImageIndex, int32 InExposure)
        : ImageIndex(InImageIndex)
        , Exposure(InExposure)
    {
    }

    /** The index of the image among the distinct images of the animation; INDEX_NONE when the frames have no image. */
    UPROPERTY()
    int32 ImageIndex = INDEX_NONE;

    /** The number of frames. */
    UPROPERTY()
    int32 Exposure = 0;
};
