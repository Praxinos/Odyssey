// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Templates/UniquePtr.h"

#include "OdysseyAnimationCookedImages.h"

class ITargetPlatform;

/** Holds the cooked images of an animation for each target platform being cooked. */
class ODYSSEYANIMATION_API FOdysseyAnimationCookCache
{
public:
    /** Creates a cache that holds no cooked image. */
    FOdysseyAnimationCookCache() = default;

    /** A cache is the only owner of its cooked images. */
    FOdysseyAnimationCookCache(const FOdysseyAnimationCookCache&) = delete;

    /** Deleted for the reason given on the copy constructor. */
    FOdysseyAnimationCookCache& operator=(const FOdysseyAnimationCookCache&) = delete;

    /**
     * @brief Keeps the cooked images of a platform, in place of those it had
     *
     * @param Platform The platform the images were cooked for
     * @param CookedImages The cooked images; not null
     */
    void Cache(const ITargetPlatform* Platform, TUniquePtr<FOdysseyAnimationCookedImages> CookedImages);

    /** Returns the cooked images of a platform, or null when it has none. */
    FOdysseyAnimationCookedImages* Find(const ITargetPlatform* Platform) const;

    /** Discards the cooked images of a platform; no effect when it has none. */
    void Release(const ITargetPlatform* Platform);

    /** Discards the cooked images of every platform. */
    void ReleaseAll();

private:
    /** The cooked images of each platform. */
    TMap<const ITargetPlatform*, TUniquePtr<FOdysseyAnimationCookedImages>> CookedImagesPerPlatform;
};
#endif
