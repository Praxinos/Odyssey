// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITORONLY_DATA
/** Tells whether a saved image of an animation shows what the editable content of the animation renders. */
enum class EOdysseyAnimationImageState : uint8
{
    /** The image was rendered from the content it is saved with. */
    UpToDate,

    /** The image may differ from what the content renders: it is rendered again at the next save. */
    Stale
};
#endif
