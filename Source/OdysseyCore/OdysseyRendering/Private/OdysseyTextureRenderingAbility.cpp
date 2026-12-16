// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTextureRenderingAbility.h"

#include "CanvasTypes.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GenerateMips.h"
#include "ScreenPass.h"
#include "TextureResource.h"

#include "OdysseyBlendShader.h"
#include "OdysseyColorConversionPass.h"
#include "OdysseyRenderContext.h"

#define LOCTEXT_NAMESPACE "Imaging"

UTextureRenderTarget2D*
IOdysseyTextureRenderingAbility::CreateRenderTarget_Blueprint_Implementation()
{
    return CreateRenderingRenderTarget();
}

void
IOdysseyTextureRenderingAbility::Render_Implementation(UTextureRenderTarget2D* iRenderTarget) const
{
    FIntRect defaultRect = GetDefaultRenderRect();
    RenderRectAtRect_Implementation(iRenderTarget, defaultRect, defaultRect);
}

void
IOdysseyTextureRenderingAbility::RenderRect_Implementation(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iSrcRect) const
{
    RenderRectAtRect_Implementation(iRenderTarget, iSrcRect, iSrcRect);
}

void
IOdysseyTextureRenderingAbility::RenderRectAtPosition_Implementation(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iSrcRect, const FIntPoint& iPos) const
{
    RenderRectAtRect_Implementation(iRenderTarget, iSrcRect, FIntRect(iPos.X, iPos.Y, iPos.X + iSrcRect.Width(), iPos.Y + iSrcRect.Height()));
}

void
IOdysseyTextureRenderingAbility::RenderRectAtRect_Implementation(UTextureRenderTarget2D* iRenderTarget, const FIntRect& iSrcRect, const FIntRect& iDstRect) const
{
    Render_GameThread(iRenderTarget, EOdysseyRenderingType::Render, iSrcRect, iDstRect);
}

//---

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FOdysseyRenderContext* RenderContext) const
{
    FIntRect defaultRect = GetDefaultRenderRect();
    Render_GameThread(iRenderTarget, iType, defaultRect, defaultRect, RenderContext);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FIntPoint& iPos, const FOdysseyRenderContext* RenderContext) const
{
    Render_GameThread(iRenderTarget, iType, iSrcRect, FIntRect(iPos.X, iPos.Y, iPos.X + iSrcRect.Width(), iPos.Y + iSrcRect.Height()), RenderContext);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FOdysseyRenderContext* RenderContext) const
{
    Render_GameThread(iRenderTarget, iType, iSrcRect, iSrcRect, RenderContext);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FIntRect& iDstRect, const FOdysseyRenderContext* RenderContext) const
{
    const EShaderPlatform shaderPlatform = iRenderTarget->GetWorld() ? GetFeatureLevelShaderPlatform( iRenderTarget->GetWorld()->GetFeatureLevel() ) : GMaxRHIShaderPlatform;

    IOdysseyTextureRenderingAbility::FRenderFunction renderFunction;
    FOdysseyRenderContext Request = RenderContext ? *RenderContext : FOdysseyRenderContext();
    Request.Type = iType;
    if (!BuildRenderFunction(Request, renderFunction))
    {
        ENQUEUE_RENDER_COMMAND(IOdysseyTextureRenderingAbility_RenderRectAtRect)(
            [this, iRenderTarget, iDstRect](FRHICommandListImmediate& RHICmdList)
            {
                FRDGBuilder graphBuilder(RHICmdList);

                FRDGTextureRef destinationTexture = iRenderTarget->GetRenderTargetResource()->GetRenderTargetTexture( graphBuilder );
                AddClearRenderTargetPass(graphBuilder, destinationTexture, FLinearColor::Transparent, iDstRect);

                graphBuilder.Execute();
            }
        );
        return;
    }

    checkf(iRenderTarget, TEXT( "Render_GameThread::iRenderTarget is Null" ))
    checkf(iRenderTarget->GameThread_GetRenderTargetResource(), TEXT( "Render_GameThread::GetRenderTargetResource is Null" ))

    ENQUEUE_RENDER_COMMAND(IOdysseyTextureRenderingAbility_RenderRectAtRect)(
        [this, renderFunction, iRenderTarget, shaderPlatform, iSrcRect, iDstRect](FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder graphBuilder(RHICmdList);

            FRDGTextureRef destinationTexture = iRenderTarget->GetRenderTargetResource()->GetRenderTargetTexture( graphBuilder );

            //ensure the render target is cleared
            //this ensures that, if there is nothing to render the result will be a fully transparent texture
            AddClearRenderTargetPass(graphBuilder, destinationTexture, FLinearColor::Transparent, iDstRect);

            renderFunction(
                graphBuilder,
                shaderPlatform,
                destinationTexture,
                iSrcRect,
                iDstRect,
                FMatrix::Identity
            );

            graphBuilder.Execute();
        }
    );
}

//---

void
IOdysseyTextureRenderingAbility::RenderAndResize_GameThread(UTextureRenderTarget2D* iRenderTarget, uint64 iType, const FOdysseyRenderContext* RenderContext) const
{
    FIntRect srcDefaultRect = GetDefaultRenderRect();
    FIntRect dstDefaultRect( 0, 0, iRenderTarget->SizeX, iRenderTarget->SizeY );
    RenderAndResize_GameThread(iRenderTarget, iType, srcDefaultRect, dstDefaultRect, RenderContext);
}

void
IOdysseyTextureRenderingAbility::RenderAndResize_GameThread(UTextureRenderTarget2D* iDstRenderTarget, uint64 iType, const FIntRect& iSrcRect, const FIntRect& iDstRect, const FOdysseyRenderContext* RenderContext) const
{
    const EShaderPlatform shaderPlatform = iDstRenderTarget->GetWorld() ? GetFeatureLevelShaderPlatform( iDstRenderTarget->GetWorld()->GetFeatureLevel() ) : GMaxRHIShaderPlatform;
    const ERHIFeatureLevel::Type featureLevel = iDstRenderTarget->GetWorld() ? iDstRenderTarget->GetWorld()->GetFeatureLevel() : GMaxRHIFeatureLevel;

    IOdysseyTextureRenderingAbility::FRenderFunction renderFunction;
    FOdysseyRenderContext Request = RenderContext ? *RenderContext : FOdysseyRenderContext();
    Request.Type = iType;
    if (!BuildRenderFunction(Request, renderFunction))
    {
        ENQUEUE_RENDER_COMMAND(IOdysseyTextureRenderingAbility_RenderRectAtRect)(
            [this, iDstRenderTarget, iDstRect](FRHICommandListImmediate& RHICmdList)
            {
                FRDGBuilder graphBuilder(RHICmdList);

                FRDGTextureRef destinationTexture = iDstRenderTarget->GetRenderTargetResource()->GetRenderTargetTexture( graphBuilder );
                AddClearRenderTargetPass(graphBuilder, destinationTexture, FLinearColor::Transparent, iDstRect);

                graphBuilder.Execute();
            }
        );
        return;
    }

    ENQUEUE_RENDER_COMMAND(IOdysseyTextureRenderingAbility_RenderRectAtRect)(
        [this, renderFunction, iDstRenderTarget, shaderPlatform, featureLevel, iSrcRect, iDstRect](FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder graphBuilder( RHICmdList );

            FRDGTextureRef destinationTexture = graphBuilder.RegisterExternalTexture(
                CreateRenderTarget(
                    iDstRenderTarget->GetRenderTargetResource()->GetRenderTargetTexture(),
                    TEXT( "UOdysseyAnimationCellThumbnailRenderer::destinationTexture" )
                )
            );

            AddClearRenderTargetPass( graphBuilder, destinationTexture, FLinearColor::Transparent, iDstRect );

            FRDGTextureDesc renderTextureDesc = FRDGTextureDesc::Create2D(
                iSrcRect.Size(),
                destinationTexture->Desc.Format,
                FClearValueBinding::Transparent,
                ETextureCreateFlags::ShaderResource | ETextureCreateFlags::RenderTargetable,
                FMath::CeilLogTwo(FMath::Max(iSrcRect.Width(), iSrcRect.Height())) //NumMips
            );
            FRDGTextureRef renderTexture = graphBuilder.CreateTexture( renderTextureDesc, TEXT( "UOdysseyLayer::renderTexture" ) );

            renderFunction(
                graphBuilder,
                shaderPlatform,
                renderTexture,
                iSrcRect,
                iSrcRect,
                FMatrix::Identity
            );

            FGenerateMips::Execute(graphBuilder, featureLevel, renderTexture);

            FOdysseyBlendShader::BlendRect(
                graphBuilder,
                shaderPlatform,
                destinationTexture,
                renderTexture,
                destinationTexture,
                iSrcRect,
                iDstRect,
                FMatrix::Identity,
                EOdysseyColorBlendMode::Normal,
                EOdysseyAlphaBlendMode::Normal,
                1.0f,
                EOdysseyAntiAliasing::Anisotropic
            );

            graphBuilder.Execute();
        }
    );
}

#undef LOCTEXT_NAMESPACE

namespace
{
/**
 * Returns a render function drawing one phase of a node (its underlay, its content or its overlay) over what the
 * destination area holds: the phase is rendered into a texture of its own, then blended normally at full opacity.
 * An empty phase gives an empty function.
 */
IOdysseyTextureRenderingAbility::FRenderFunction BuildPhaseRenderFunction(IOdysseyTextureRenderingAbility::FRenderFunction Phase, const TCHAR* DebugName)
{
    if (!Phase)
    {
        return Phase;
    }
    return [Phase = MoveTemp(Phase), DebugName](
        FRDGBuilder& GraphBuilder,
        EShaderPlatform ShaderPlatform,
        FRDGTextureRef Destination,
        const FIntRect& SourceRect,
        const FIntRect& DestinationRect,
        const FMatrix& Transform
    )
    {
        const FRDGTextureDesc PhaseDesc = FRDGTextureDesc::Create2D(
            Destination->Desc.Extent,
            Destination->Desc.Format,
            FClearValueBinding::Transparent,
            ETextureCreateFlags::ShaderResource | ETextureCreateFlags::RenderTargetable
        );
        FRDGTextureRef PhaseTexture = GraphBuilder.CreateTexture(PhaseDesc, DebugName);
        Phase(GraphBuilder, ShaderPlatform, PhaseTexture, SourceRect, DestinationRect, Transform);
        FOdysseyBlendShader::BlendRect(
            GraphBuilder,
            ShaderPlatform,
            Destination,
            PhaseTexture,
            Destination,
            DestinationRect,
            DestinationRect,
            FMatrix::Identity,
            EOdysseyColorBlendMode::Normal,
            EOdysseyAlphaBlendMode::Normal,
            1.0f,
            EOdysseyAntiAliasing::AnisotropicLinear
        );
    };
}
}

bool IOdysseyTextureRenderingAbility::BuildRenderFunction(const FOdysseyRenderContext& RenderContext, FRenderFunction& OutRenderFunction) const
{
    OutRenderFunction = FRenderFunction();
    if (!RenderContext.ShouldRender(*this))
    {
        return false;
    }
    const FOdysseyRenderOverride* Override = RenderContext.Find(*this);
    if (Override && Override->RenderReplacement)
    {
        OutRenderFunction = Override->RenderReplacement;
    }
    else
    {
        FRenderFunction Content;
        if (Override && Override->ContentReplacement)
        {
            // A replacement takes the place of the content: building the content would only load tiles it never shows.
            // It is given in content space, so it is drawn with the content transform.
            const FMatrix ContentTransform = GetContentTransform(&RenderContext);
            if (ContentTransform.Equals(FMatrix::Identity))
            {
                Content = Override->ContentReplacement;
            }
            else
            {
                Content = [Replacement = Override->ContentReplacement, ContentTransform](FRDGBuilder& GraphBuilder,
                    EShaderPlatform ShaderPlatform, FRDGTextureRef Destination, const FIntRect& SourceRect,
                    const FIntRect& DestinationRect, const FMatrix& Transform)
                {
                    Replacement(GraphBuilder, ShaderPlatform, Destination, SourceRect, DestinationRect, ContentTransform * Transform);
                };
            }
        }
        else
        {
            BuildContentRenderFunction(RenderContext, Content);
        }
        if (Override && Override->ContentDecorator)
        {
            Content = Override->ContentDecorator(MoveTemp(Content));
        }
        if (!BuildsCompositeContent())
        {
            Content = BuildColorConvertRenderFunction(MoveTemp(Content), GetContentColorConversion(&RenderContext));
        }

        FRenderFunction Underlay;
        BuildUnderlayRenderFunction(RenderContext, Underlay);
        FRenderFunction Overlay;
        BuildOverlayRenderFunction(RenderContext, Overlay);
        if (!Underlay && !Overlay)
        {
            // The content alone is drawn directly, without a texture of its own.
            OutRenderFunction = MoveTemp(Content);
        }
        else
        {
            const FRenderFunction UnderlayPhase = BuildPhaseRenderFunction(MoveTemp(Underlay), TEXT("Odyssey.Node.Underlay"));
            const FRenderFunction ContentPhase = BuildPhaseRenderFunction(MoveTemp(Content), TEXT("Odyssey.Node.Content"));
            const FRenderFunction OverlayPhase = BuildPhaseRenderFunction(MoveTemp(Overlay), TEXT("Odyssey.Node.Overlay"));
            OutRenderFunction = [UnderlayPhase, ContentPhase, OverlayPhase](
                FRDGBuilder& GraphBuilder,
                EShaderPlatform ShaderPlatform,
                FRDGTextureRef Destination,
                const FIntRect& SourceRect,
                const FIntRect& DestinationRect,
                const FMatrix& Transform
            )
            {
                AddClearRenderTargetPass(GraphBuilder, Destination, FLinearColor::Transparent, DestinationRect);
                if (UnderlayPhase)
                {
                    UnderlayPhase(GraphBuilder, ShaderPlatform, Destination, SourceRect, DestinationRect, Transform);
                }
                if (ContentPhase)
                {
                    ContentPhase(GraphBuilder, ShaderPlatform, Destination, SourceRect, DestinationRect, Transform);
                }
                if (OverlayPhase)
                {
                    OverlayPhase(GraphBuilder, ShaderPlatform, Destination, SourceRect, DestinationRect, Transform);
                }
            };
        }
    }
    if (Override && Override->RenderDecorator)
    {
        OutRenderFunction = Override->RenderDecorator(MoveTemp(OutRenderFunction));
    }
    return bool(OutRenderFunction);
}

IOdysseyTextureRenderingAbility::FRenderFunction
IOdysseyTextureRenderingAbility::BuildColorConvertRenderFunction(FRenderFunction RenderFunction, EOdysseyColorConversion Conversion)
{
    if (!RenderFunction)
    {
        return RenderFunction;
    }
    FOdysseyColorConversionPass Pass = FOdysseyColorConversions::Prepare(Conversion);
    if (!Pass.IsValid())
    {
        return RenderFunction;
    }

    return [RenderFunction = MoveTemp(RenderFunction), Pass = MoveTemp(Pass)](FRDGBuilder& GraphBuilder, EShaderPlatform ShaderPlatform,
        FRDGTextureRef Destination, const FIntRect& SourceRect, const FIntRect& DestinationRect, const FMatrix& Transform)
    {
        // Only the visible part of the destination area is converted.
        FIntRect Visible = DestinationRect;
        Visible.Clip(FIntRect(FIntPoint::ZeroValue, Destination->Desc.Extent));
        if (Visible.Width() <= 0 || Visible.Height() <= 0)
        {
            return;
        }

        // The intermediate covers the destination area only, not the whole destination: a node rendered into a small
        // area of a large canvas does not allocate a canvas-sized texture. The function renders into it at (0, 0).
        // Full float precision, so that the conversion is not altered by an intermediate quantization.
        const FIntRect IntermediateRect(FIntPoint::ZeroValue, DestinationRect.Size());
        FRDGTextureRef Intermediate = GraphBuilder.CreateTexture(FRDGTextureDesc::Create2D(DestinationRect.Size(),
            PF_A32B32G32R32F, FClearValueBinding::Transparent, TexCreate_ShaderResource | TexCreate_RenderTargetable),
            TEXT("Odyssey.ColorSpace.Intermediate"));
        AddClearRenderTargetPass(GraphBuilder, Intermediate, FLinearColor::Transparent);
        RenderFunction(GraphBuilder, ShaderPlatform, Intermediate, SourceRect, IntermediateRect, Transform);
        Pass.Add(GraphBuilder, ShaderPlatform, Intermediate, Visible - DestinationRect.Min, Destination, Visible);
    };
}
