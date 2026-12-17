// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Misc/NotNull.h"
#include "RenderGraphFwd.h"
#include "RHI.h"

#include "OdysseyColorConversion.h"
#include "OdysseyRenderingAbility.h"

#include "OdysseyTextureRenderingAbility.generated.h"

struct FOdysseyRenderContext;
class FRDGBuilder;
class UFactory;
class UTexture2D;
class UTextureRenderTarget2D;

UINTERFACE(BlueprintType)
class ODYSSEYRENDERING_API UOdysseyTextureRenderingAbility : public UOdysseyRenderingAbility
{
    GENERATED_BODY()
};

class ODYSSEYRENDERING_API IOdysseyTextureRenderingAbility : public IOdysseyRenderingAbility
{
    GENERATED_BODY()

public:
    typedef TFunction< void(
        FRDGBuilder& /*iGraphBuilder*/,
        EShaderPlatform /*iShaderPlatform*/,
        FRDGTextureRef /*iDestinationTexture*/,
        const FIntRect& /*iSrcRect*/,
        const FIntRect& /*iDstRect*/,
        const FMatrix& /*iSrcTransform*/) > FRenderFunction;

public:
    /** Create a render target suitable to render this object. */
    UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="Odyssey|Rendering", meta=(DisplayName="CreateRenderTarget"))
    UTextureRenderTarget2D* CreateRenderTarget_Blueprint();
    UTextureRenderTarget2D* CreateRenderTarget_Blueprint_Implementation();

    /**
     * Render this object at the given frame into the render target.
     *
     * Use the default render rect as source and destination.
     */
    UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="Odyssey|Rendering")
    void Render(UTextureRenderTarget2D* iRenderTarget) const;
    void Render_Implementation(UTextureRenderTarget2D* iRenderTarget) const;

    /**
     * Render a rect of this object at the given frame.
     *
     * The source rect is rendered at the same place in the render target.
     */
    UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="Odyssey|Rendering")
    void RenderRect(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iSrcRect) const;
    void RenderRect_Implementation(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iRect) const;

    /**
     * Render a rect of this object at a position.
     *
     * The source rect is rendered at the given frame, with its top-left
     * corner placed at the given position in the render target.
     */
    UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="Odyssey|Rendering")
    void RenderRectAtPosition(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iRect, const FIntPoint& iPos) const;
    void RenderRectAtPosition_Implementation(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iSrcRect, const FIntPoint& iPos) const;

    /**
     * Render a rect of this object into a destination rect.
     *
     * The source rect is rendered at the given frame into the given
     * destination rect of the render target.
     */
    UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="Odyssey|Rendering")
    void RenderRectAtRect(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iRect, const FIntRect& iDstRect) const;
    void RenderRectAtRect_Implementation(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iSrcRect, const FIntRect& iDstRect) const;

public:
    /**
     * Renders this node as a request asks into a render target, whose rendered area is cleared first. Call on the game thread:
     * the render is built now and drawn later on the render thread.
     * The default render rect is rendered at the same place.
     */
    void Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext) const;
    /** Renders a rect of this node at the same place in the render target. */
    void Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect) const;
    /** Renders a rect of this node with its top-left corner at a position in the render target. */
    void Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect, const FIntPoint& Position) const;
    /** Renders a rect of this node into a rect of the render target. */
    void Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect, const FIntRect& DestinationRect) const;

    /**
     * Renders this node as Render_GameThread() does, then scales it down with mipmaps into the destination area: for a
     * destination smaller than the source, e.g. a thumbnail. The default render rect is scaled into the whole render target.
     */
    void RenderAndResize_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext) const;
    /** Renders a rect of this node, scaled with mipmaps into a rect of the render target. */
    void RenderAndResize_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect, const FIntRect& DestinationRect) const;

    /**
     * Builds the render of this node for a request: its underlay, its content and its overlay, with the overrides the
     * request holds for it (see FOdysseyRenderOverride). Call on the game thread.
     * @return false, leaving the function empty, when there is nothing to render.
     */
    bool BuildRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& OutRenderFunction) const;

    /**
     * Returns the conversion applied to the content this node builds, a content replacement included: for a layer or a
     * cell, FOdysseyCompositingColors::ContentToCompositing; for a layer stack, whose content is the blend of its layers,
     * FOdysseyCompositingColors::CompositingToSource.
     * Not applied to composite content, whose children convert their own.
     * A render of the node is written back into its content with the inverse conversion.
     */
    virtual EOdysseyColorConversion GetContentColorConversion(const FOdysseyRenderContext& RenderContext) const { return EOdysseyColorConversion::None; }

public:
    virtual UTextureRenderTarget2D* CreateRenderingRenderTarget() const = 0;
#if WITH_EDITOR
    virtual UTexture2D* CreateExportTexture( const FString& iAssetName, const FString& iPackagePath, UClass* iAssetClass, UFactory* iFactory ) = 0;
#endif

protected:
    virtual bool BuildsCompositeContent() const { return false; }

    /**
     * Returns the transform applied to the content of this node before the transform given to its render function,
     * e.g. the out of pegs transform of an animation cell. A content replacement is rendered with it too,
     * so that a replacement is given in content space.
     */
    virtual FMatrix GetContentTransform(const FOdysseyRenderContext& RenderContext) const { return FMatrix::Identity; }

    /**
     * Builds what is drawn under the content of this node, e.g. a lighttable. It is drawn even when the node has no content,
     * and the content overrides of the request leave it as it is.
     * @return false, leaving the function empty, when there is nothing to draw.
     */
    virtual bool BuildUnderlayRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& OutUnderlay) const { return false; }

    /**
     * Builds the render of the content of this node. BuildRenderFunction() replaces and decorates it as the request asks,
     * and skips it when the request replaces the content or the whole render: implementations must not rely on it for
     * other effects, such as caches.
     * @return false, leaving the function empty, when there is nothing to render.
     */
    virtual bool BuildContentRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& oRenderFunction) const = 0;

    /**
     * Builds what is drawn over the content of this node, e.g. a lighttable. It is drawn even when the node has no content,
     * and the content overrides of the request leave it as it is.
     * @return false, leaving the function empty, when there is nothing to draw.
     */
    virtual bool BuildOverlayRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& OutOverlay) const { return false; }

private:
    /** How a render reaches its destination area. */
    enum class ERenderScaling : uint8
    {
        /** The render function draws the source rect into the destination rect itself. */
        None,
        /** The source rect is rendered at its own size, then scaled into the destination rect with mipmaps. */
        Scale,
    };

    /** Clears the destination rect of a render target, then draws this node into it as a request asks. */
    void RenderToTarget(TNotNull<UTextureRenderTarget2D*> RenderTarget, const FOdysseyRenderContext& RenderContext,
        FIntRect SourceRect, FIntRect DestinationRect, ERenderScaling Scaling) const;
};
