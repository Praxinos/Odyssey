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
    Render_GameThread(iRenderTarget, FOdysseyRenderContext(), iSrcRect, iDstRect);
}

//---

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext) const
{
    const FIntRect DefaultRect = GetDefaultRenderRect();
    RenderToTarget(RenderTarget, RenderContext, DefaultRect, DefaultRect, ERenderScaling::None);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect) const
{
    RenderToTarget(RenderTarget, RenderContext, SourceRect, SourceRect, ERenderScaling::None);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect, const FIntPoint& Position) const
{
    const FIntRect DestinationRect(Position, Position + SourceRect.Size());
    RenderToTarget(RenderTarget, RenderContext, SourceRect, DestinationRect, ERenderScaling::None);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect, const FIntRect& DestinationRect) const
{
    RenderToTarget(RenderTarget, RenderContext, SourceRect, DestinationRect, ERenderScaling::None);
}

//---

void
IOdysseyTextureRenderingAbility::RenderAndResize_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext) const
{
    checkf(RenderTarget, TEXT("RenderAndResize_GameThread: the render target is null"));
    const FIntRect SourceRect = GetDefaultRenderRect();
    const FIntRect DestinationRect(0, 0, RenderTarget->SizeX, RenderTarget->SizeY);
    RenderToTarget(RenderTarget, RenderContext, SourceRect, DestinationRect, ERenderScaling::Scale);
}

void
IOdysseyTextureRenderingAbility::RenderAndResize_GameThread(UTextureRenderTarget2D* RenderTarget, const FOdysseyRenderContext& RenderContext, const FIntRect& SourceRect, const FIntRect& DestinationRect) const
{
    RenderToTarget(RenderTarget, RenderContext, SourceRect, DestinationRect, ERenderScaling::Scale);
}

//---

void
IOdysseyTextureRenderingAbility::RenderToTarget(TNotNull<UTextureRenderTarget2D*> RenderTarget, const FOdysseyRenderContext& RenderContext,
    FIntRect SourceRect, FIntRect DestinationRect, ERenderScaling Scaling) const
{
    checkf(RenderTarget->GameThread_GetRenderTargetResource(), TEXT("RenderToTarget: the render target has no resource"));

    ERHIFeatureLevel::Type FeatureLevel = GMaxRHIFeatureLevel;
    EShaderPlatform ShaderPlatform = GMaxRHIShaderPlatform;
    const UWorld* World = RenderTarget->GetWorld();
    if (World != nullptr)
    {
        FeatureLevel = World->GetFeatureLevel();
        ShaderPlatform = GetFeatureLevelShaderPlatform(FeatureLevel);
    }

    // An empty render function leaves the destination rect cleared: the result is a fully transparent area.
    FRenderFunction RenderFunction;
    BuildRenderFunction(RenderContext, RenderFunction);

    ENQUEUE_RENDER_COMMAND(OdysseyRenderToTarget)(
        [RenderFunction = MoveTemp(RenderFunction), RenderTarget, ShaderPlatform, FeatureLevel, SourceRect, DestinationRect, Scaling](
            FRHICommandListImmediate& RHICmdList
        ) -> void
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            FTextureRenderTargetResource* RenderTargetResource = RenderTarget->GetRenderTargetResource();
            FRDGTextureRef Destination = RenderTargetResource->GetRenderTargetTexture(GraphBuilder);
            AddClearRenderTargetPass(GraphBuilder, Destination, FLinearColor::Transparent, DestinationRect);

            if (!RenderFunction)
            {
                GraphBuilder.Execute();
                return;
            }

            if (Scaling == ERenderScaling::None)
            {
                RenderFunction(GraphBuilder, ShaderPlatform, Destination, SourceRect, DestinationRect, FMatrix::Identity);
            }
            else
            {
                // Mipmaps filter the reduction.
                const int32 LargestSide = FMath::Max(SourceRect.Width(), SourceRect.Height());
                const uint32 ReductionCount = FMath::CeilLogTwo(LargestSide);
                // A source of one pixel needs no reduction, and a texture has at least one mip.
                const uint8 MipCount = FMath::Max<uint32>(1, ReductionCount);
                const FRDGTextureDesc SourceDesc = FRDGTextureDesc::Create2D(
                    SourceRect.Size(),
                    Destination->Desc.Format,
                    FClearValueBinding::Transparent,
                    ETextureCreateFlags::ShaderResource | ETextureCreateFlags::RenderTargetable,
                    MipCount
                );
                FRDGTextureRef Source = GraphBuilder.CreateTexture(SourceDesc, TEXT("Odyssey.RenderToTarget.Source"));
                RenderFunction(GraphBuilder, ShaderPlatform, Source, SourceRect, SourceRect, FMatrix::Identity);
                FGenerateMips::Execute(GraphBuilder, FeatureLevel, Source);
                FOdysseyBlendShader::BlendRect(
                    GraphBuilder,
                    ShaderPlatform,
                    Destination,
                    Source,
                    Destination,
                    SourceRect,
                    DestinationRect,
                    FMatrix::Identity,
                    EOdysseyColorBlendMode::Normal,
                    EOdysseyAlphaBlendMode::Normal,
                    1.0f,
                    EOdysseyAntiAliasing::Anisotropic
                );
            }

            GraphBuilder.Execute();
        }
    );
}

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
            const FMatrix ContentTransform = GetContentTransform(RenderContext);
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
            Content = Odyssey::Rendering::BuildColorConvertRenderFunction(MoveTemp(Content), GetContentColorConversion(RenderContext));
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

#undef LOCTEXT_NAMESPACE
