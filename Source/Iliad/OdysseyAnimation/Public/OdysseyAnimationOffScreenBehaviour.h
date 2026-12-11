// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyAnimationOffScreenBehaviour.generated.h"

/** Names what an animation component does with its player while it is not on screen, in a game. */
UENUM(BlueprintType)
enum class EOdysseyAnimationOffScreenBehaviour : uint8
{
    /** The player keeps its time but renders no image, until the component is back on screen. */
    Suspend,

    /** The player keeps rendering its images, e.g. when its render target is also shown by a widget or by another material. */
    Update
};
