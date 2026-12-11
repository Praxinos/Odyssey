// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Memory/SharedBuffer.h"
#include "Misc/NotNull.h"

#include "OdysseyAnimationRunChanges.h"

class IOdysseyTextureRenderingAbility;

/** Renders the images of the runs of an animation that reuse no saved image. */
class FOdysseyAnimationImageRenderer
{
public:
    /**
     * @brief Renders the image of every run that reuses no saved image
     *
     * Rendering needs a GPU: the caller checks FApp::CanEverRender().
     *
     * @param Owner The object the images are rendered for, named in the errors
     * @param Source The source to render, at the first frame of each run
     * @param Changes The runs of the frame range of Source
     * @return For each run, its BGRA8 sRGB encoded pixels, row by row; null for a run that reuses an image, and for
     *         one whose pixels could not be read back, with an error logged
     */
    [[nodiscard]] static TArray<FSharedBuffer> Update(TNotNull<const UObject*> Owner, const IOdysseyTextureRenderingAbility& Source, const FOdysseyAnimationRunChanges& Changes);
};
#endif
