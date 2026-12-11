// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Misc/NotNull.h"

class FOdysseyAnimationImage;
class ITargetPlatform;
struct FOdysseyAnimationFrame;

/** Owns the lifetime of the textures a cook builds from the images of an animation. */
class ODYSSEYANIMATION_API FOdysseyAnimationCookedFrames
{
public:
    /**
     * @brief Makes the cooked frames available to a target platform, creating their textures for the first one
     *
     * @param Platform The platform whose cooked data is cached
     * @param Outer The object the textures are created in, which serializes them in the cooked package
     * @param Images The images the textures are created from
     * @param InOutFrames The cooked frames, filled for the first platform with one frame per image, in the same order
     */
    void Acquire(const ITargetPlatform* Platform, TNotNull<UObject*> Outer, TConstArrayView<FOdysseyAnimationImage> Images, TArray<FOdysseyAnimationFrame>& InOutFrames);

    /**
     * @brief Ends the use of the cooked frames by a target platform, discarding their textures after the last one
     *
     * @param Platform The platform whose cooked data is released; one that never acquired them has no effect
     * @param InOutFrames The cooked frames, emptied after the last platform
     */
    void Release(const ITargetPlatform* Platform, TArray<FOdysseyAnimationFrame>& InOutFrames);

    /** Ends the use of the cooked frames by every target platform and discards their textures; no effect when unused. */
    void ReleaseAll(TArray<FOdysseyAnimationFrame>& InOutFrames);

private:
    /** Takes a frame texture out of any save: it is no longer public, standalone nor saved. */
    static void Neutralize(TNotNull<UObject*> Texture);

    /** Discards the textures of the cooked frames and empties them. */
    static void Discard(TArray<FOdysseyAnimationFrame>& InOutFrames);

    /** The target platforms that cache the cooked frames. */
    TSet<const ITargetPlatform*> Platforms;
};
#endif
