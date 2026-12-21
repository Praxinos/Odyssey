// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyTextureRenderingAbility.h"

#include "CanvasTypes.h"
#include "ScreenPass.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "TextureResource.h"
#include "GenerateMips.h"

#include "OdysseyBlendShader.h"

#define LOCTEXT_NAMESPACE "Imaging"

UTextureRenderTarget2D*
IOdysseyTextureRenderingAbility::CreateRenderTarget_Blueprint_Implementation()
{
    return CreateRenderingRenderTarget();
}

void
IOdysseyTextureRenderingAbility::Render_Implementation(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame) const
{
    FIntRect defaultRect = GetDefaultRenderRect();
    RenderRectAtRect_Implementation(iRenderTarget, iFrame, defaultRect, defaultRect);
}

void
IOdysseyTextureRenderingAbility::RenderRect_Implementation(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, const FIntRect& iSrcRect) const
{
    RenderRectAtRect_Implementation(iRenderTarget, iFrame, iSrcRect, iSrcRect);
}

void
IOdysseyTextureRenderingAbility::RenderRectAtPosition_Implementation(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, const FIntRect& iSrcRect, const FIntPoint& iPos) const
{
    RenderRectAtRect_Implementation(iRenderTarget, iFrame, iSrcRect, FIntRect(iPos.X, iPos.Y, iPos.X + iSrcRect.Width(), iPos.Y + iSrcRect.Height()));
}

void
IOdysseyTextureRenderingAbility::RenderRectAtRect_Implementation(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, const FIntRect& iSrcRect, const FIntRect& iDstRect) const
{
    Render_GameThread(iRenderTarget, iFrame, EOdysseyRenderingType::Render, iSrcRect, iDstRect);
}

//---

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, uint64 iType, FCanRenderFunction iCanRenderFunction) const
{
    FIntRect defaultRect = GetDefaultRenderRect();
    Render_GameThread(iRenderTarget, iFrame, iType, defaultRect, defaultRect, iCanRenderFunction);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, uint64 iType, const FIntRect& iSrcRect, const FIntPoint& iPos, FCanRenderFunction iCanRenderFunction) const
{
    Render_GameThread(iRenderTarget, iFrame, iType, iSrcRect, FIntRect(iPos.X, iPos.Y, iPos.X + iSrcRect.Width(), iPos.Y + iSrcRect.Height()), iCanRenderFunction);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, uint64 iType, const FIntRect& iSrcRect, FCanRenderFunction iCanRenderFunction) const
{
    Render_GameThread(iRenderTarget, iFrame, iType, iSrcRect, iSrcRect, iCanRenderFunction);
}

void
IOdysseyTextureRenderingAbility::Render_GameThread(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, uint64 iType, const FIntRect& iSrcRect, const FIntRect& iDstRect, FCanRenderFunction iCanRenderFunction) const
{
    if( !FApp::CanEverRender() )
        return;

    const EShaderPlatform shaderPlatform = iRenderTarget->GetWorld() ? GetFeatureLevelShaderPlatform( iRenderTarget->GetWorld()->GetFeatureLevel() ) : GMaxRHIShaderPlatform;

    IOdysseyTextureRenderingAbility::FRenderFunction renderFunction;
    if (!BuildRenderPipeline(iFrame, iType, renderFunction, iCanRenderFunction, {}))
    {
        ENQUEUE_RENDER_COMMAND(IOdysseyTextureRenderingAbility_RenderRectAtRect)(
            [this, iRenderTarget, iDstRect](FRHICommandListImmediate& RHICmdList)
            {
                FTextureRenderTargetResource* resource = iRenderTarget->GetRenderTargetResource();
                if( !resource )
                    return;

                FRDGBuilder graphBuilder(RHICmdList);

                FRDGTextureRef destinationTexture = resource->GetRenderTargetTexture( graphBuilder );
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
            FTextureRenderTargetResource* resource = iRenderTarget->GetRenderTargetResource();
            if( !resource )
                return;

            FRDGBuilder graphBuilder(RHICmdList);

            FRDGTextureRef destinationTexture = resource->GetRenderTargetTexture( graphBuilder );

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
IOdysseyTextureRenderingAbility::RenderAndResize_GameThread(UTextureRenderTarget2D* iRenderTarget, FFrameNumber iFrame, uint64 iType, FCanRenderFunction iCanRenderFunction) const
{
    FIntRect srcDefaultRect = GetDefaultRenderRect();
    FIntRect dstDefaultRect( 0, 0, iRenderTarget->SizeX, iRenderTarget->SizeY );
    RenderAndResize_GameThread(iRenderTarget, iFrame, iType, srcDefaultRect, dstDefaultRect, iCanRenderFunction);
}

void
IOdysseyTextureRenderingAbility::RenderAndResize_GameThread(UTextureRenderTarget2D* iDstRenderTarget, FFrameNumber iFrame, uint64 iType, const FIntRect& iSrcRect, const FIntRect& iDstRect, FCanRenderFunction iCanRenderFunction) const
{
    if( !FApp::CanEverRender() )
        return;

    const EShaderPlatform shaderPlatform = iDstRenderTarget->GetWorld() ? GetFeatureLevelShaderPlatform( iDstRenderTarget->GetWorld()->GetFeatureLevel() ) : GMaxRHIShaderPlatform;
    const ERHIFeatureLevel::Type featureLevel = iDstRenderTarget->GetWorld() ? iDstRenderTarget->GetWorld()->GetFeatureLevel() : GMaxRHIFeatureLevel;

    IOdysseyTextureRenderingAbility::FRenderFunction renderFunction;
    if (!BuildRenderPipeline(iFrame, iType, renderFunction, iCanRenderFunction, {}))
    {
        ENQUEUE_RENDER_COMMAND(IOdysseyTextureRenderingAbility_RenderRectAtRect)(
            [this, iDstRenderTarget, iDstRect](FRHICommandListImmediate& RHICmdList)
            {
                FTextureRenderTargetResource* resource = iDstRenderTarget->GetRenderTargetResource();
                if( !resource )
                    return;

                FRDGBuilder graphBuilder(RHICmdList);

                FRDGTextureRef destinationTexture = resource->GetRenderTargetTexture( graphBuilder );
                AddClearRenderTargetPass(graphBuilder, destinationTexture, FLinearColor::Transparent, iDstRect);

                graphBuilder.Execute();
            }
        );
        return;
    }

    ENQUEUE_RENDER_COMMAND(IOdysseyTextureRenderingAbility_RenderRectAtRect)(
        [this, renderFunction, iDstRenderTarget, shaderPlatform, featureLevel, iSrcRect, iDstRect](FRHICommandListImmediate& RHICmdList)
        {
            FTextureRenderTargetResource* resource = iDstRenderTarget->GetRenderTargetResource();
            if( !resource )
                return;

            FRDGBuilder graphBuilder( RHICmdList );

            FRDGTextureRef destinationTexture = graphBuilder.RegisterExternalTexture(
                CreateRenderTarget(
                    resource->GetRenderTargetTexture(),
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
