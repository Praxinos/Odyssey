// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITORONLY_DATA
#include "Memory/SharedBuffer.h"
#include "Misc/NotNull.h"
#include "Serialization/EditorBulkData.h"

#include "OdysseyRenderingCompositionEntry.h"

struct FOdysseyAnimationFrame;

/**
 * Keeps the pixels of one distinct rendered frame of an animation, with its exposure and rendering composition.
 *
 * Cooked packages never contain the pixels.
 */
class ODYSSEYANIMATION_API FOdysseyAnimationBakedFrame
{
public:
    /** Creates an empty frame for Serialize() to load into. */
    FOdysseyAnimationBakedFrame() = default;

    /**
     * @brief Creates a baked frame holding the given pixels
     *
     * @param Owner The object that serializes the frame
     * @param Exposure The number of consecutive animation frames showing this image
     * @param RenderingComposition The rendering composition the image was rendered from
     * @param Size The size of the image, in pixels
     * @param Pixels Size.X * Size.Y BGRA8 sRGB encoded pixels, row by row
     */
    [[nodiscard]] static FOdysseyAnimationBakedFrame Create(TNotNull<UObject*> Owner, int32 Exposure, TConstArrayView<FOdysseyRenderingCompositionEntry> RenderingComposition, FIntPoint Size, FSharedBuffer Pixels);

    /**
     * @brief Creates a baked frame showing the image of another one
     *
     * @param Owner The object that serializes the frame
     * @param Source The frame whose pixels and size are shared
     * @param Exposure The number of consecutive animation frames showing this image
     * @param RenderingComposition The rendering composition the image was rendered from
     * @return The baked frame, or an unset optional, with an error logged, when the pixels of Source cannot be loaded
     */
    [[nodiscard]] static TOptional<FOdysseyAnimationBakedFrame> CreateWithPixelsOf(TNotNull<UObject*> Owner, const FOdysseyAnimationBakedFrame& Source, int32 Exposure, TConstArrayView<FOdysseyRenderingCompositionEntry> RenderingComposition);

    /**
     * @brief Creates a baked frame from a frame baked as a texture before frames were baked as pixels
     *
     * @param Owner The object that serializes the frame
     * @param LegacyFrame A frame whose texture source holds a BGRA8 image
     * @return The baked frame, or an unset optional, with the reason logged, when the texture has no readable BGRA8 source
     */
    [[nodiscard]] static TOptional<FOdysseyAnimationBakedFrame> CreateFromLegacyFrame(TNotNull<UObject*> Owner, const FOdysseyAnimationFrame& LegacyFrame);

    /** Returns the number of consecutive animation frames showing this image. */
    int32 GetExposure() const;

    /** Returns the rendering composition the image was rendered from; after a load every revision is 0 (see FOdysseyRenderingCompositionEntry). */
    TConstArrayView<FOdysseyRenderingCompositionEntry> GetRenderingComposition() const;

    /** Returns the size of the image, in pixels. */
    FIntPoint GetSize() const;

    /** Returns the BGRA8 sRGB encoded pixels, row by row; blocks until they are loaded, and is null, with an error logged, when they cannot be. */
    FSharedBuffer GetPixels() const;

    /** Serializes the frame; with an Owner, the pixels load on demand instead of with the package. */
    void Serialize(FArchive& Ar, UObject* Owner);

private:
    /** Value of GetExposure(). */
    int32 Exposure = 0;

    /** Value of GetRenderingComposition(). */
    TArray<FOdysseyRenderingCompositionEntry> RenderingComposition;

    /** Value of GetSize(). */
    FIntPoint Size = FIntPoint::ZeroValue;

    /** Payload of GetPixels(). */
    UE::Serialization::FEditorBulkData Pixels;
};
#endif
