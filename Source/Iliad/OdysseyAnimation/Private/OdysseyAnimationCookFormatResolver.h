// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Misc/NotNull.h"

#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookAlpha.h"
#include "OdysseyAnimationCookFormat.h"

class ITargetPlatform;

/**
 * Determines the block format of an animation for a target platform.
 *
 * The compression settings of a platform are the first found among:
 * -# the entry of the animation for the platform;
 * -# the entry of the animation for the group of the platform;
 * -# the entry of the project for the platform;
 * -# the entry of the project for the group of the platform;
 * -# the default settings of the animation.
 *
 * Entries are keyed by the name a platform has in the ini files ("Windows", not "WindowsClient"), or by the name of a
 * platform group ("Desktop").
 */
class FOdysseyAnimationCookFormatResolver
{
public:
    /**
     * @brief Creates a resolver for one animation
     *
     * @param InDefaultCompression The default settings of the animation
     * @param InPlatformCompression The entries of the animation, by platform or platform group
     * @param InProjectPlatformCompression The entries of the project, by platform or platform group
     */
    explicit FOdysseyAnimationCookFormatResolver(FOdysseyAnimationCompression InDefaultCompression, const TMap<FName, FOdysseyAnimationCompression>& InPlatformCompression, const TMap<FName, FOdysseyAnimationCompression>& InProjectPlatformCompression);

    /**
     * @brief Determines the block format of the animation for a platform
     *
     * Must be called on the game thread.
     *
     * @param OwnerName The name of the animation in the errors
     * @param Platform The platform the animation is cooked for
     * @param Alpha Whether the blocks keep the alpha channel of the images
     * @return The format, whose HasImages() is false when the platform takes no image; or an unset optional, with the
     *         reason logged as an error, when the platform gives no single format
     */
    [[nodiscard]] TOptional<FOdysseyAnimationCookFormat> Resolve(FStringView OwnerName, TNotNull<const ITargetPlatform*> Platform, EOdysseyAnimationCookAlpha Alpha) const;

private:
    /** Returns the compression settings of a platform, in the order the class describes. */
    FOdysseyAnimationCompression FindCompression(TNotNull<const ITargetPlatform*> Platform) const;

    /** The default settings of the animation. */
    FOdysseyAnimationCompression DefaultCompression;

    /** The entries of the animation, by platform or platform group. */
    TMap<FName, FOdysseyAnimationCompression> PlatformCompression;

    /** The entries of the project, by platform or platform group. */
    TMap<FName, FOdysseyAnimationCompression> ProjectPlatformCompression;
};
#endif
