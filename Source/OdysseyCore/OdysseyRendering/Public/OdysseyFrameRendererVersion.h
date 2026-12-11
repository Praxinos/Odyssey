// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITORONLY_DATA
/** Names the revision of the frame renderer whose output saved images store. */
struct ODYSSEYRENDERING_API FOdysseyFrameRendererVersion
{
    /**
     * Returns the id of the current revision.
     *
     * It changes with every change of the renderer that gives other pixels for the same content: an image saved with
     * another id no longer shows what its content renders.
     */
    [[nodiscard]] static FGuid GetCurrent();
};
#endif
