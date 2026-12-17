// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyTexture2DUpdateMode.generated.h"

/** When a texture is updated with the render of the node it shows. */
UENUM()
enum class EOdysseyTexture2DUpdateMode
{
    /** The texture is only updated when asked. */
    Manually,
    /** The texture is updated at each editor tick, when its render changed. */
    OnTick,
    /** The texture is updated as soon as its render changes. */
    Instantaneous
};
