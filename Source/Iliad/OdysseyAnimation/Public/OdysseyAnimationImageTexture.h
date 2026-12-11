// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "IO/IoBuffer.h"
#include "RenderGraphFwd.h"
#include "RHIResources.h"
#include "Templates/SharedPointer.h"

#include "OdysseyAnimationCookedImageDesc.h"

class FRHICommandListImmediate;

/**
 * Holds the GPU texture that shows one cooked image of an animation.
 *
 * Only the image stream of a reader creates and fills a holder. The texture changes on the render thread only, in
 * the order of the uploads: a render enqueued after an upload draws the uploaded image.
 */
class ODYSSEYANIMATION_API FOdysseyAnimationImageTexture : public TSharedFromThis<FOdysseyAnimationImageTexture>
{
public:
    /** Releases the texture. */
    ~FOdysseyAnimationImageTexture();

    /**
     * Returns the texture, or null before the first upload; must be called on the render thread.
     *
     * An upload can replace the texture: the pointer is to be asked again by each render command.
     */
    FRHITexture* GetTexture_RenderThread() const;

    /**
     * @brief Adds to a render graph the pass that draws a part of the image
     *
     * Must be called on the render thread. Draws nothing before the first upload.
     *
     * @param GraphBuilder The render graph the pass is added to
     * @param Destination The texture drawn to
     * @param SourceRect The part of the image to draw, in pixels of the image
     * @param DestinationRect The part of Destination the image is drawn to
     */
    void AddDrawPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Destination, const FIntRect& SourceRect, const FIntRect& DestinationRect) const;

private:
    /** The stream is the one that creates and fills the holders. */
    friend class FOdysseyAnimationImageStream;

    /** Creates a holder that has no texture; it must be owned by a shared pointer. */
    FOdysseyAnimationImageTexture();

    /**
     * @brief Sends the block of an image to the texture
     *
     * Must be called on the game thread.
     *
     * @param Desc What the texture needs to receive the block
     * @param Block The bytes of the block
     */
    void Upload(const FOdysseyAnimationCookedImageDesc& Desc, FIoBuffer Block);

    /** Creates the texture when it cannot receive the block, then copies the block into it. */
    void Upload_RenderThread(FRHICommandListImmediate& RHICmdList, const FOdysseyAnimationCookedImageDesc& Desc, const FIoBuffer& Block);

    /** The texture; null before the first upload. */
    FTextureRHIRef Texture;
};
