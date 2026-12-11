// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Memory/MemoryView.h"
#include "PixelFormat.h"
#include "Serialization/BulkData.h"

#include "OdysseyAnimationCookedImageDesc.h"
#include "OdysseyAnimationCookedImageRead.h"

/**
 * Holds the compressed blocks of the distinct images of an animation for one platform.
 *
 * Every block has the same pixel format. The blocks are stored outside the package of the animation, so that a
 * runtime reads only the images it shows.
 */
class ODYSSEYANIMATION_API FOdysseyAnimationCookedImages
{
public:
    /** Creates the cooked images of an animation that has no image. */
    FOdysseyAnimationCookedImages();

#if WITH_EDITOR
    /**
     * @brief Creates cooked images whose blocks, zeroed, are still to be written with WriteBlock()
     *
     * @param InPixelFormat The pixel format of every block; not PF_Unknown
     * @param Extents The size of each image, in pixels: multiples of the block size of InPixelFormat
     */
    explicit FOdysseyAnimationCookedImages(EPixelFormat InPixelFormat, TConstArrayView<FIntPoint> Extents);

    /**
     * @brief Writes the block of one image
     *
     * @param Index The index of the image, in [0, Num())
     * @param Block The compressed bytes; their size is GetImageDesc(Index).ByteSize
     */
    void WriteBlock(int32 Index, FMemoryView Block);
#endif

    /** Returns the number of images. */
    int32 Num() const;

    /** Returns what a texture needs to receive the block of the image at Index, in [0, Num()). */
    FOdysseyAnimationCookedImageDesc GetImageDesc(int32 Index) const;

    /**
     * @brief Starts reading the block of one image
     *
     * Must be called on the game thread.
     *
     * @param Index The index of the image, in [0, Num())
     * @param Priority The priority of the read when it goes to the disk
     * @return The read; these cooked images must outlive it
     */
    [[nodiscard]] FOdysseyAnimationCookedImageRead CreateReadRequest(int32 Index, EAsyncIOPriorityAndFlags Priority) const;

    /** Serializes the images; Owner is the object whose package holds the blocks. */
    void Serialize(FArchive& Ar, UObject* Owner);

private:
    /** Locates the block of one image among the blocks. */
    struct FImage
    {
        /** The first byte of the block, from the start of the blocks. */
        int64 Offset = 0;

        /** The size of the block, in bytes. */
        int64 ByteSize = 0;

        /** The size of the image, in pixels, rounded up to whole blocks of the pixel format. */
        FIntPoint Extent = FIntPoint::ZeroValue;

        /** Serializes the location of a block. */
        friend FArchive& operator<<(FArchive& Ar, FImage& Image)
        {
            Ar << Image.Offset;
            Ar << Image.ByteSize;
            Ar << Image.Extent;
            return Ar;
        }
    };

    /** The pixel format of every block. */
    EPixelFormat PixelFormat = PF_Unknown;

    /** The number of mips in each block. */
    uint8 NumMips = 1;

    /** The location of the block of each image. */
    TArray<FImage> Images;

    /** The blocks of every image, one after the other. */
    FByteBulkData Blocks;
};
