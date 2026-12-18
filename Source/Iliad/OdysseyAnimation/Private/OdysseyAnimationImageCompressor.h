// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "DerivedDataCacheKey.h"
#include "DerivedDataCachePolicy.h"
#include "IO/IoHash.h"
#include "Memory/MemoryView.h"
#include "Memory/SharedBuffer.h"
#include "PixelFormat.h"

class FOdysseyAnimationImage;
struct FOdysseyAnimationCookFormat;

/**
 * Compresses a BGRA8 sRGB image into a block a GPU texture receives as is.
 *
 * The block covers GetBlockAlignedExtent() of the image: the added pixels repeat its last column and its last row.
 */
class FOdysseyAnimationImageCompressor
{
public:
    /** Returns the size a block covers: Size rounded up to whole blocks of PixelFormat. */
    [[nodiscard]] static FIntPoint GetBlockAlignedExtent(FIntPoint Size, EPixelFormat PixelFormat);

    /**
     * @brief Returns the key the block of an image has in the derived data cache
     *
     * Two keys are equal only when their blocks are.
     *
     * @param PixelsHash The hash of the pixels of the image
     * @param Size The size of the image, in pixels
     * @param Format The format of the block; its HasImages() is true
     * @return The key, or an unset optional, with the reason logged as an error, when no encoder knows the format
     */
    [[nodiscard]] static TOptional<UE::DerivedData::FCacheKey> CreateCacheKey(FIoHash PixelsHash, FIntPoint Size, const FOdysseyAnimationCookFormat& Format);

    /**
     * @brief Compresses an image of an animation, or fetches its block from the derived data cache
     *
     * @param Image The image to compress
     * @param Format The format of the block; its HasImages() is true
     * @param DebugName The name of the image in the logs and in the cache statistics
     * @param CachePolicy What the cache is used for: the block is fetched only with the Query flag and stored only with the
     *                    Store flag, so that ECachePolicy::None compresses without the cache
     * @return The block, or a null buffer, with the reason logged as an error, when the image cannot be compressed
     */
    [[nodiscard]] static FSharedBuffer Compress(
        const FOdysseyAnimationImage& Image,
        const FOdysseyAnimationCookFormat& Format,
        FStringView DebugName,
        UE::DerivedData::ECachePolicy CachePolicy = UE::DerivedData::ECachePolicy::Default);

    /**
     * @brief Compresses pixels, without the derived data cache
     *
     * @param Pixels Size.X * Size.Y BGRA8 sRGB encoded pixels, row by row
     * @param Size The size of the image, in pixels
     * @param Format The format of the block; its HasImages() is true
     * @param DebugName The name of the image in the logs
     * @return The block, or a null buffer, with the reason logged as an error, when the pixels cannot be compressed
     */
    [[nodiscard]] static FSharedBuffer CompressPixels(FMemoryView Pixels, FIntPoint Size, const FOdysseyAnimationCookFormat& Format, FStringView DebugName);
};
#endif
