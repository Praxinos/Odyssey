// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Misc/NotNull.h"
#include "Templates/UniquePtr.h"

#include "OdysseyAnimationCookFormat.h"

class FOdysseyAnimationCookFormatResolver;
class FOdysseyAnimationCookedImages;
class FOdysseyAnimationImage;
class ITargetPlatform;
struct FOdysseyAnimationRunTable;

/** Whether the saved images of an animation show its frames, as its last save or load left them. */
enum class EOdysseyAnimationSavedImagesStatus : uint8
{
    /** Every frame shows a saved image whose pixels are those its content renders. */
    UpToDate,

    /** A frame has no saved image. */
    MissingImage,

    /** The pixels of a saved image may differ from those its content renders. */
    DirtyImage
};

/**
 * Builds the cooked images of an animation for a target platform.
 *
 * Every image of an animation is compressed to the same format, with the alpha FindAlpha() tells. A cook renders
 * nothing: an animation whose saved images do not show its content is an error.
 */
class FOdysseyAnimationCooker
{
public:
    /**
     * @brief Builds the cooked images of an animation for a platform
     *
     * Must be called on the game thread.
     *
     * @param OwnerName The name of the animation in the logs
     * @param Images The images of the animation, as its last editor save left them
     * @param RunTable The runs of frames showing the images
     * @param FormatResolver Gives the block format of the animation for the platform
     * @param Platform The platform the animation is cooked for
     * @return The cooked images, one per image and in the same order; none when the platform takes no image, and
     *         none, with the reason logged as an error, when the animation cannot be cooked
     */
    [[nodiscard]] static TUniquePtr<FOdysseyAnimationCookedImages> Cook(
        FStringView OwnerName,
        TConstArrayView<FOdysseyAnimationImage> Images,
        const FOdysseyAnimationRunTable& RunTable,
        const FOdysseyAnimationCookFormatResolver& FormatResolver,
        TNotNull<const ITargetPlatform*> Platform);

    /**
     * @brief Tells whether the blocks of an animation keep alpha
     *
     * Loads no pixels: each image tells whether it has alpha.
     *
     * @param Images The images of the animation
     * @return Kept when a pixel of an image is not opaque
     */
    [[nodiscard]] static EOdysseyAnimationCookAlpha FindAlpha(TConstArrayView<FOdysseyAnimationImage> Images);

    /**
     * @brief Compresses every image to a format
     *
     * @param OwnerName The name of the animation in the logs
     * @param Images The images to compress
     * @param Format The format of the blocks; its HasImages() is true
     * @return The cooked images, one per image and in the same order; or null, with the reason logged as an error,
     *         when an image cannot be compressed
     */
    [[nodiscard]] static TUniquePtr<FOdysseyAnimationCookedImages> Build(FStringView OwnerName, TConstArrayView<FOdysseyAnimationImage> Images, const FOdysseyAnimationCookFormat& Format);

    /**
     * @brief Tells whether the saved images of an animation show its frames
     *
     * Loads no pixels and logs nothing.
     *
     * @param Images The images of the animation
     * @param RunTable The runs of frames showing the images
     * @return The first reason a frame does not show an up to date image, or UpToDate
     */
    [[nodiscard]] static EOdysseyAnimationSavedImagesStatus FindSavedImagesStatus(TConstArrayView<FOdysseyAnimationImage> Images, const FOdysseyAnimationRunTable& RunTable);

private:
    /** Returns whether FindSavedImagesStatus() is UpToDate; logs the reason it is not as an error. */
    static bool CanCook(FStringView OwnerName, TConstArrayView<FOdysseyAnimationImage> Images, const FOdysseyAnimationRunTable& RunTable);
};
#endif
