// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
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
        ERHIFeatureLevel::Type /*iFeatureLevel*/,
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
    void Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FOdysseyRenderContext* RenderContext = nullptr) const;
    void Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FOdysseyRenderContext* RenderContext = nullptr) const;
    void Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FIntPoint& iPos, const FOdysseyRenderContext* RenderContext = nullptr) const;
    void Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FIntRect& iDstRect, const FOdysseyRenderContext* RenderContext = nullptr) const;

    void RenderAndResize_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FOdysseyRenderContext* RenderContext = nullptr) const;
    void RenderAndResize_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FIntRect& iDstRect, const FOdysseyRenderContext* RenderContext = nullptr) const;

    bool BuildRenderPipeline(FRenderFunction& OutRenderFunction,
        TArray<const IOdysseyTextureRenderingAbility*> Parents = {},
        const FOdysseyRenderContext* RenderContext = nullptr) const;

    /**
     * Wraps a render function so that its output is converted: the function renders into an intermediate float texture
     * of the size of the destination area, at (0, 0), which is then converted into the destination area. Call on the game thread.
     * The function is returned unchanged with None, or when the conversion is unavailable.
     */
    static FRenderFunction BuildColorConvertRenderFunction(FRenderFunction RenderFunction, EOdysseyColorConversion Conversion);

    /**
     * Returns the conversion applied to the content of this node, a content replacement included, e.g. the sRGB encoding
     * of the linear colors of a layer whose stack blends encoded colors, or the conversion of a stack to its output.
     * Not applied to composite content, whose children convert their own.
     * A render of the node is written back into its content with the inverse conversion.
     */
    virtual EOdysseyColorConversion GetContentColorConversion(const FOdysseyRenderContext* RenderContext) const { return EOdysseyColorConversion::None; }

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
    virtual FMatrix GetContentTransform(const FOdysseyRenderContext* RenderContext) const { return FMatrix::Identity; }

    /**
     * Builds the render of the content of this node. Returns false, leaving the function empty, when there is nothing to render.
     * BuildRenderPipeline() skips it when the context replaces the whole render or the content of a non-composite node
     * (FOdysseyRenderOverride::ContentReplacement): overrides must not rely on it for other effects, such as caches.
     */
    virtual bool BuildRenderPipelineInternal(
        FRenderFunction& oRenderFunction,
        const TArray<const IOdysseyTextureRenderingAbility*>& iParents, const FOdysseyRenderContext* RenderContext
    ) const = 0;
};
