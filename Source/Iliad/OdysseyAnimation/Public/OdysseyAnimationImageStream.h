// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Containers/Set.h"
#include "Containers/StaticArray.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"

#include "OdysseyAnimationCookedImageRead.h"
#include "OdysseyAnimationLateImageBehaviour.h"

class FOdysseyAnimationCookedImages;
class FOdysseyAnimationImageTexture;

/**
 * Gives one reader of an animation the GPU textures of the cooked images it shows, read ahead of time.
 *
 * A stream holds at most GetCapacity() images: it reads the block of an image when the image is requested, and
 * sends the block to a texture when the image is acquired. It belongs to one reader: two readers showing different
 * frames of an animation each have their stream. Every function must be called on the game thread. An index that is
 * not in the cooked images names no image: it takes no place, is never loaded and has no texture. So does, from then
 * on, an image whose read failed: it is not read again. Dropping an image whose read is running waits for the read to
 * stop.
 */
class ODYSSEYANIMATION_API FOdysseyAnimationImageStream
{
public:
    /** Stops the reads still running; the textures already acquired keep showing their image. */
    ~FOdysseyAnimationImageStream();

    /** Creates a stream over the cooked images of an animation, which must outlive it. */
    explicit FOdysseyAnimationImageStream(const FOdysseyAnimationCookedImages& InCookedImages);

    /** A stream is the only owner of its reads. */
    FOdysseyAnimationImageStream(const FOdysseyAnimationImageStream&) = delete;

    /** Deleted for the reason given on the copy constructor. */
    FOdysseyAnimationImageStream& operator=(const FOdysseyAnimationImageStream&) = delete;

    /** Returns the number of images a stream holds at most. */
    int32 GetCapacity() const;

    /**
     * @brief Tells the stream which images its reader is about to show
     *
     * The stream drops the other images and starts reading, in the background, those it does not hold.
     *
     * @param ImageIndices The indices of the images, the soonest shown first; an index given twice counts once, and
     *                     the distinct images past GetCapacity() are ignored
     */
    void Request(TConstArrayView<int32> ImageIndices);

    /** Returns whether the stream holds the image at ImageIndex and has read its block. */
    bool IsLoaded(int32 ImageIndex) const;

    /**
     * @brief Gives the texture showing an image
     *
     * An image the stream does not hold takes a free place, else the place of the image shown the latest: among the
     * requested images the last of the request, and before them the images acquired without being requested, the
     * oldest first.
     *
     * @param ImageIndex The index of the image among the cooked images
     * @param Behaviour What to do while the block of the image is being read
     * @return The texture, which keeps showing the image until a later call returns the same texture for another
     *         image; or null when ImageIndex names no image, when the read is running and Behaviour is Nearest, or
     *         when the read failed, which is logged as an error
     */
    [[nodiscard]] TSharedPtr<const FOdysseyAnimationImageTexture> Acquire(int32 ImageIndex, EOdysseyAnimationLateImageBehaviour Behaviour);

private:
    /** One place of the stream: an image, being read or sent to its texture. */
    struct FSlot
    {
        /** The index of the image, or INDEX_NONE when the slot is free. */
        int32 ImageIndex = INDEX_NONE;

        /** How late the image is shown, compared with the images of the other slots. */
        int32 Rank = 0;

        /** The read of the block; null once the block was sent to the texture, and in a free slot. */
        TUniquePtr<FOdysseyAnimationCookedImageRead> Read;

        /** The texture of the slot, which shows the image once bIsUploaded is true. */
        TSharedPtr<FOdysseyAnimationImageTexture> Texture;

        /** Whether the block was sent to the texture. */
        bool bIsUploaded = false;
    };

    /** Returns whether an index names one of the cooked images. */
    bool IsImageIndex(int32 ImageIndex) const;

    /** Returns the slot holding an image, or null. */
    FSlot* FindSlot(int32 ImageIndex);

    /** Returns the slot holding an image, or null. */
    const FSlot* FindSlot(int32 ImageIndex) const;

    /** Returns the slot an image that has none takes: a free one, else the one of greatest rank. */
    FSlot& FindSlotToReplace();

    /** Stops the read of a slot and frees it; its texture is kept for the next image. */
    void ReleaseSlot(FSlot& Slot);

    /** Gives a free slot an image and starts reading its block in the background. */
    void StartRead(FSlot& Slot, int32 ImageIndex, int32 Rank);

    /** Gives a slot to an image that was not requested, shown before every image the stream holds. */
    FSlot& StartUnrequestedRead(int32 ImageIndex);

    /** Records that the block of an image cannot be read, with an error in the log. */
    void RecordReadFailure(int32 ImageIndex);

    /** The number of images a stream holds: the image shown and two ahead. */
    static constexpr int32 Capacity = 3;

    /** The cooked images the stream reads from. */
    const FOdysseyAnimationCookedImages& CookedImages;

    /** The places of the stream. */
    TStaticArray<FSlot, Capacity> Slots;

    /** The indices of the images whose read failed. */
    TSet<int32> FailedImages;
};
