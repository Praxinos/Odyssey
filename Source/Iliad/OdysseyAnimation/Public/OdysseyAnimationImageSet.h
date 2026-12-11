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
     * @brief Initializes the references of the loaded images: records, for each run, that the content of its frames renders its image
     *
     * Called once the source is loaded and before it is edited: the content is then the one the images were saved
     * with. A run records nothing when its image is stale, when its frames do not share one rendering composition,
     * or when the runs do not cover the frame range of the source.
     *
     * @param Source The source the animation renders
     * @param Runs The runs loaded with the images
     */
    void InitializeReferencesFromRuns(const IOdysseyRenderingAbility& Source, const FOdysseyAnimationRunTable& Runs);

    /**
     * @brief Splits the frame range of a source into runs and finds the image each run reuses
     *
     * Consecutive frames with the same rendering composition form one run. A run reuses an up to date image of the size
     * of the source that is known, in this editor session, to be rendered from its composition; the image of every
     * other run is to be rendered.
     *
     * @param Source The source the animation renders, over its frame range and default render rect
     * @param PreviousRuns The runs that index the images of this set
     * @return The runs, in frame order
     */
    [[nodiscard]] FOdysseyAnimationRunChanges FindChangedRuns(const IOdysseyRenderingAbility& Source, const FOdysseyAnimationRunTable& PreviousRuns) const;

    /**
     * @brief Gives each run its image and removes the images no run shows
     *
     * A run that reuses no image and has no rendered pixels keeps the image its first frame showed before, which
     * becomes stale for every run showing it.
     *
     * @param Owner The object that serializes the images
     * @param Changes The value FindChangedRuns() returned for this set, unchanged since
     * @param RenderedPixels For each run of Changes, the BGRA8 sRGB encoded pixels rendered for it; ignored for a run
     *        that reuses an image, and null for a run whose image was not rendered
     * @return The runs of the animation, indexing the kept images
     */
    FOdysseyAnimationRunTable UpdateRuns(TNotNull<UObject*> Owner, const FOdysseyAnimationRunChanges& Changes, TConstArrayView<FSharedBuffer> RenderedPixels);

    /** Makes every image stale: FindChangedRuns() then reuses none, and each is rendered when rendering is possible. */
    void MarkImagesStale();
#endif

    /**
     * Serializes the images, each as FOdysseyAnimationImage::Serialize() does, with the revision of the renderer they were rendered with.
     *
     * Images loaded with the revision of another renderer are stale.
     */
    void Serialize(FArchive& Ar, UObject* Owner);

private:
#if WITH_EDITOR
    /** Forgets which content renders each image. */
    void DropReferences();

    /** Returns the rendering composition the frames of a run share, or an unset optional when they do not share one. */
    static TOptional<TArray<FOdysseyRenderingCompositionEntry>> FindSharedComposition(const IOdysseyRenderingAbility& Source, int32 FirstFrame, int32 Exposure);

    /** Returns the index of the image of the given size rendered from a composition, or INDEX_NONE. */
    int32 FindImageRenderedFrom(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition, FIntPoint Size) const;

    /** Returns the status of a run, from the image it reuses and the image its first frame showed before. */
    EOdysseyAnimationRunImageStatus FindRunStatus(int32 ReusedImageIndex, int32 PreviousImageIndex, FIntPoint Size) const;

    /** Returns the index of the image a run shows, adding the rendered image unless an image already has its pixels; INDEX_NONE without pixels. */
    int32 SetRunImage(TNotNull<UObject*> Owner, const FOdysseyAnimationRunChanges::FRun& Run, FIntPoint Size, const FSharedBuffer& RenderedPixels);

    /** Keeps the images the runs show, ordered by the first run showing them, and makes the runs index them. */
    void KeepImagesOf(TArrayView<FOdysseyAnimationRun> InOutRuns);
#endif

    /** Value of GetImages(). */
    TArray<FOdysseyAnimationImage> Images;

    /** The revision of the renderer every up to date image was rendered with; invalid when it is unknown. */
    FGuid RendererVersion;
};
#endif
