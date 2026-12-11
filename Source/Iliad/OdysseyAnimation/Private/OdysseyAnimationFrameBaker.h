// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Misc/NotNull.h"

#include "OdysseyAnimationBakedFrame.h"

class IOdysseyTextureRenderingAbility;

/** Samples the frame range of a rendering source into baked frames, one per distinct image. */
class FOdysseyAnimationFrameBaker
{
public:
    /**
     * @brief Bakes every distinct image of the frame range of a source, rendering only the images that changed
     *
     * Consecutive frames with the same rendering composition share one baked frame, whose exposure counts them. An
     * image whose composition and size equal those of a previous frame is taken from it; every other image is rendered.
     * A frame loaded from disk is never reused. Rendering needs a GPU: the caller checks
     * FApp::CanEverRender(). An image whose pixels cannot be read back is left out, with an error logged.
     *
     * @param Source The source to render, over its frame range and default render rect
     * @param Owner The object that serializes the baked frames
     * @param PreviousFrames The frames of an earlier bake whose images can be reused; empty to render every image
     * @return The baked frames, in frame order
     */
    [[nodiscard]] static TArray<FOdysseyAnimationBakedFrame> Bake(const IOdysseyTextureRenderingAbility& Source, TNotNull<UObject*> Owner, TConstArrayView<FOdysseyAnimationBakedFrame> PreviousFrames);
};
#endif
