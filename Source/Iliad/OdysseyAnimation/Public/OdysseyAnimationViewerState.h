// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** Names whether something that shows the images of a reader of an animation is on screen. */
enum class EOdysseyAnimationViewerState : uint8
{
    /** The viewer was drawn on screen lately: the images it shows are seen. */
    OnScreen,

    /** The viewer is hidden, out of every view or occluded: the images it shows are not seen. */
    OffScreen
};
