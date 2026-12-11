// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITORONLY_DATA
#include "Memory/SharedBuffer.h"
#include "Misc/NotNull.h"

#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationRunChanges.h"
#include "OdysseyAnimationRunTable.h"

class IOdysseyRenderingAbility;

/** Keeps, each once and in the order the frames first show them, the distinct images the runs of frames of an animation show. */
class ODYSSEYANIMATION_API FOdysseyAnimationImageSet
{
public:
    /** Returns the images; FOdysseyAnimationRun::ImageIndex indexes them. */
    TConstArrayView<FOdysseyAnimationImage> GetImages() const;

    /** Adds an image after the others unless one already has its pixels, and returns the index of the image with these pixels. */
    int32 AddImage(FOdysseyAnimationImage&& Image);

    /** Removes every image. */
    void Empty();

#if WITH_EDITOR
    /**
     * @brief Splits the frame range of a source into runs and finds the image each run reuses
     *
     * Consecutive frames with the same rendering composition form one run. A run reuses a current image of the size
     * of the source that was rendered, in this editor session, from its composition; the image of every other run is
     * to be rendered.
     *
     * @param Source The source the animation renders, over its frame range and default render rect
     * @return The runs, in frame order
     */
    [[nodiscard]] FOdysseyAnimationRunChanges FindChangedRuns(const IOdysseyRenderingAbility& Source) const;

    /**
     * @brief Gives each run its image and removes the images no run shows
     *
     * @param Owner The object that serializes the images
     * @param Changes The value FindChangedRuns() returned for this set, unchanged since
     * @param RenderedPixels For each run of Changes, the BGRA8 sRGB encoded pixels rendered for it; ignored for a run
     *        that reuses an image, and null for a run whose image could not be rendered, which then has no image
     * @return The runs of the animation, indexing the kept images
     */
    FOdysseyAnimationRunTable UpdateRuns(TNotNull<UObject*> Owner, const FOdysseyAnimationRunChanges& Changes, TConstArrayView<FSharedBuffer> RenderedPixels);
#endif

    /** Serializes the images, each as FOdysseyAnimationImage::Serialize() does, with the revision of the renderer they were rendered with. */
    void Serialize(FArchive& Ar, UObject* Owner);

private:
#if WITH_EDITOR
    /** Returns the index of the image of the given size rendered from a composition, or INDEX_NONE. */
    int32 FindImageRenderedFrom(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition, FIntPoint Size) const;

    /** Returns the index of the image a run shows, adding the rendered image unless an image already has its pixels; INDEX_NONE without pixels. */
    int32 SetRunImage(TNotNull<UObject*> Owner, const FOdysseyAnimationRunChanges::FRun& Run, FIntPoint Size, const FSharedBuffer& RenderedPixels);

    /** Keeps the images the runs show, ordered by the first run showing them, and makes the runs index them. */
    void KeepImagesOf(TArrayView<FOdysseyAnimationRun> InOutRuns);
#endif

    /** Value of GetImages(). */
    TArray<FOdysseyAnimationImage> Images;

    /** The revision of the renderer every image was rendered with; invalid when it is unknown. */
    FGuid RendererVersion;
};
#endif
