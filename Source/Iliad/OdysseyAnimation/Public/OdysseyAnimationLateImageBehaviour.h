// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyAnimationLateImageBehaviour.generated.h"

/** Names what a reader of an animation does when the image of its frame is not loaded yet. */
UENUM(BlueprintType)
enum class EOdysseyAnimationLateImageBehaviour : uint8
{
    /** Blocks until the image is loaded: every frame shows its own image. */
    Wait,

    /** Keeps showing the last image it showed, and asks again later: playback does not wait for the image. */
    Nearest
};
