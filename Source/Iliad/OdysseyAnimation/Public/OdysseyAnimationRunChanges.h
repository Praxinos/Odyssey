// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "OdysseyRenderingCompositionEntry.h"

/** Tells whether a saved image shows a run of frames of an animation, or why none is known to. */
enum class EOdysseyAnimationRunImageStatus : uint8
{
    /** An up to date image is known to be rendered from the content of the run: the run reuses it. */
    Matched,

    /** The image the frames showed is up to date, and known to be rendered from another content or at another size. */
    ReferenceDiffers,

    /** The image the frames showed is up to date, and nothing tells which content it was rendered from. */
    NoReference,

    /** The image the frames showed is dirty. */
    Dirty,

    /** The frames showed no image. */
    NoImage
};

/** Describes, for each run of consecutive frames of an animation showing one image, the saved image it reuses or why its image is to be rendered. */
struct FOdysseyAnimationRunChanges
{
    /** Consecutive frames sharing one rendering composition, and where their image comes from. */
    struct FRun
    {
        /** The rendering composition of the final render of the frames. */
        TArray<FOdysseyRenderingCompositionEntry> Composition;

        /** The first frame of the run, the one to render when no saved image is reused. */
        int32 FirstFrame = 0;

        /** The number of frames. */
        int32 Exposure = 0;

        /** Whether a saved image shows the frames; every status but Matched asks for the image to be rendered. */
        EOdysseyAnimationRunImageStatus Status = EOdysseyAnimationRunImageStatus::NoImage;

        /** The index of the saved image showing the frames; INDEX_NONE unless Status is Matched. */
        int32 ReusedImageIndex = INDEX_NONE;

        /** The index of the saved image the first frame showed before; INDEX_NONE when it showed none. */
        int32 PreviousImageIndex = INDEX_NONE;
    };

    /** The first frame of the animation. */
    int32 FirstFrame = 0;

    /** The size of the image of every run, in pixels. */
    FIntPoint ImageSize = FIntPoint::ZeroValue;

    /** The runs, in frame order. */
    TArray<FRun> Runs;
};
#endif
