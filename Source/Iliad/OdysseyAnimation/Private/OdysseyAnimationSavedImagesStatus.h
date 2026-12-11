// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** Whether the saved images of an animation show its frames, as its last save or load left them. */
enum class EOdysseyAnimationSavedImagesStatus : uint8
{
    /** Every frame shows a saved image whose pixels are those its content renders. */
    UpToDate,

    /** A frame has no saved image. */
    MissingImage,

    /** The pixels of a saved image may differ from those its content renders. */
    StaleImage
};
