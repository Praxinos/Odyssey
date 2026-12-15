// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITORONLY_DATA
#include "IO/IoHash.h"
#include "Memory/SharedBuffer.h"
#include "Misc/NotNull.h"
#include "Serialization/EditorBulkData.h"

#include "OdysseyRenderingCompositionEntry.h"

struct FOdysseyAnimationFrame;

/** Tells whether a saved image of an animation shows what the editable content of the animation renders. */
enum class EOdysseyAnimationImageState : uint8
{
    /** The image was rendered from the content it is saved with. */
    UpToDate,

    /** The image may differ from what the content renders: it is rendered again at the next save. */
    Dirty
};

/**
 * Keeps the pixels of one distinct rendered image of an animation, with its state.
 *
 * The state includes the rendering compositions known, in this editor session, to render the image.
 * Cooked packages never contain the pixels.
 */
class ODYSSEYANIMATION_API FOdysseyAnimationImage
{
public:
    /** Creates an empty image for Serialize() to load into. */
    FOdysseyAnimationImage() = default;

    /**
     * @brief Creates an image holding the given pixels
     *
     * @param Owner The object that serializes the image
     * @param Size The size of the image, in pixels
     * @param Pixels Size.X * Size.Y BGRA8 sRGB encoded pixels, row by row
     * @param State Whether the pixels show what the content of the animation renders
     */
    [[nodiscard]] static FOdysseyAnimationImage Create(TNotNull<UObject*> Owner, FIntPoint Size, FSharedBuffer Pixels, EOdysseyAnimationImageState State);

    /**
     * @brief Creates a dirty image from a frame saved as a texture before images were saved as pixels
     *
     * @param Owner The object that serializes the image
     * @param LegacyFrame A frame whose texture source holds a BGRA8 image
     * @return The image, or an unset optional, with the reason logged, when the texture has no readable BGRA8 source
     */
    [[nodiscard]] static TOptional<FOdysseyAnimationImage> CreateFromLegacyFrame(TNotNull<UObject*> Owner, const FOdysseyAnimationFrame& LegacyFrame);

    /** Returns the size of the image, in pixels. */
    FIntPoint GetSize() const;

    /** Returns the BGRA8 sRGB encoded pixels, row by row; blocks until they are loaded, and is null, with an error logged, when they cannot be. */
    FSharedBuffer GetPixels() const;

    /** Returns whether the pixels show what the content of the animation renders. */
    EOdysseyAnimationImageState GetState() const;

    /** Returns the hash of the pixels, without loading them. */
    FIoHash GetPixelsHash() const;

    /** Returns whether a pixel of the image is not opaque, without loading the pixels. */
    bool HasAlpha() const;

    /** Returns whether both images have the same size and the same pixels, without loading them. */
    bool HasSamePixelsAs(const FOdysseyAnimationImage& Other) const;

    /** Returns whether this image is up to date and was rendered, in this editor session, from the given rendering composition. */
    bool IsRenderedFrom(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition) const;

    /** Returns whether a rendering composition is recorded as rendering this image. */
    bool HasReference() const;

    /** Records that the given rendering composition renders this image, and that the image is up to date. */
    void AddReference(TConstArrayView<FOdysseyRenderingCompositionEntry> Composition);

    /** Forgets every rendering composition recorded by AddReference(). */
    void DropReferences();

    /** Makes the image dirty, with no recorded rendering composition. */
    void MarkDirty();

    /** Serializes the image; with an Owner, the pixels load on demand instead of with the package. A loaded image has no recorded rendering composition. */
    void Serialize(FArchive& Ar, UObject* Owner);

private:
    /** Returns whether one of the given BGRA8 pixels is not opaque. */
    static bool HasTransparentPixel(FMemoryView Pixels);

    /** Makes the saves of the image compress its pixels, whatever compression the file they were loaded from had. */
    void CompressPixelsAtSave();

    /** Value of GetSize(). */
    FIntPoint Size = FIntPoint::ZeroValue;

    /** Value of GetState(). */
    EOdysseyAnimationImageState State = EOdysseyAnimationImageState::Dirty;

    /** Value of HasAlpha(); found when the image is created, for the pixels never change afterwards. */
    bool bHasAlpha = false;

    /** The rendering compositions known, in this editor session, to render this image; never saved. */
    TArray<TArray<FOdysseyRenderingCompositionEntry>> References;

    /** Payload of GetPixels(). */
    UE::Serialization::FEditorBulkData Pixels;
};
#endif
