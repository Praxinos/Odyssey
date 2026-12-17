// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationCellThumbnailRenderer.h"

#include "Async/Async.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "HAL/RunnableThread.h"
#include "ImageUtils.h"
#include "OdysseyAnimationCell.h"
#include "OdysseyAnimation.h"
#include "RHITypes.h"
#include "TextureCompiler.h"
#include "TextureResource.h"
#include "ThumbnailRendering/ThumbnailManager.h"
#include "ULISLoaderModule.h"
#include "ULISUtils.h"
#include "OdysseyTextureRenderingAbility.h"
#include "RenderGraphBuilder.h"
#include "OdysseyBlendShader.h"
#include "OdysseyColorConversionPass.h"
#include "OdysseyRenderContext.h"
#include "ScreenPass.h"
#include "GenerateMips.h"

#define THUMBNAIL_RENDER_SIZE 64


void
UOdysseyAnimationCellThumbnailRenderer::GetThumbnailSize(UObject* Object, float Zoom, uint32& OutWidth, uint32& OutHeight) const
{
    UOdysseyAnimationCell* cell = Cast<UOdysseyAnimationCell>(Object);
    if (!cell)
        return;

    UOdysseyAnimation*     animation = cell->GetAnimation();
    if (!animation)
        return;

    float ratio = (float)animation->GetWidth() / (float)animation->GetHeight();

    static const uint32 baseSize = THUMBNAIL_RENDER_SIZE;

    OutWidth = (uint32)(THUMBNAIL_RENDER_SIZE * Zoom * ratio);
    OutHeight =(uint32)(THUMBNAIL_RENDER_SIZE * Zoom);
}

void
UOdysseyAnimationCellThumbnailRenderer::Draw(UObject* Object, int32 X, int32 Y, uint32 Width, uint32 Height, FRenderTarget* Viewport, FCanvas* Canvas, bool bAdditionalViewFamily)
{
    UOdysseyAnimationCell* cell = Cast<UOdysseyAnimationCell>(Object);
    if (!cell)
        return;

    const EShaderPlatform shaderPlatform = Canvas->GetShaderPlatform();
    const ERHIFeatureLevel::Type featureLevel = Canvas->GetFeatureLevel();

    // An empty cell builds no render function; its thumbnail is still cleared below.
    IOdysseyTextureRenderingAbility::FRenderFunction childRenderFunction;
    cell->BuildRenderFunction(FOdysseyRenderContext(), childRenderFunction);

    // Thumbnails show the cell as the user sees it. A cell without animation renders linear colors, shown encoded.
    const UOdysseyAnimation* Animation = cell->GetAnimation();
    EOdysseyColorConversion displayConversion = EOdysseyColorConversion::Encode;
    if (Animation)
    {
        displayConversion = Animation->GetCompositingColors().CompositingToDisplayed;
    }

    childRenderFunction = Odyssey::Rendering::BuildColorConvertRenderFunction(MoveTemp(childRenderFunction), displayConversion);

    FIntRect srcRect = cell->GetDefaultRenderRect();
    ENQUEUE_RENDER_COMMAND(UOdysseyAnimationCellThumbnailRenderer_Draw)(
        [this, Viewport, srcRect, X, Y, Width, Height, shaderPlatform, featureLevel, childRenderFunction](FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder graphBuilder(RHICmdList);
            FRDGTextureRef destinationTexture = graphBuilder.RegisterExternalTexture(CreateRenderTarget(Viewport->GetRenderTargetTexture(), TEXT("UOdysseyAnimationCellThumbnailRenderer::destinationTexture")));
            FRDGTextureDesc renderTextureDesc = FRDGTextureDesc::Create2D(
                srcRect.Size(),
                destinationTexture->Desc.Format,
                FClearValueBinding::Transparent,
                ETextureCreateFlags::ShaderResource | ETextureCreateFlags::RenderTargetable,
                FMath::CeilLogTwo(FMath::Max(srcRect.Width(), srcRect.Height())) //NumMips
            );

            AddClearRenderTargetPass( graphBuilder, destinationTexture, FLinearColor::Transparent );
            // An empty cell shows only the cleared target over the thumbnail canvas.
            if (!childRenderFunction)
            {
                graphBuilder.Execute();
                return;
            }

            FRDGTextureRef renderTexture = graphBuilder.CreateTexture(renderTextureDesc, TEXT("UOdysseyLayer::renderTexture"));

            childRenderFunction(
                graphBuilder,
                shaderPlatform,
                renderTexture,
                srcRect,
                srcRect,
                FMatrix::Identity
            );

            FGenerateMips::Execute(graphBuilder, featureLevel, renderTexture);

            FOdysseyBlendShader::BlendRect(
                graphBuilder,
                shaderPlatform,
                destinationTexture, // Background
                renderTexture,      // Foreground
                destinationTexture, // Destination
                srcRect,
                FIntRect(X, Y, Width, Height), // destRect
                FMatrix::Identity,
                EOdysseyColorBlendMode::Normal,
                EOdysseyAlphaBlendMode::Normal,
                1.0f,
                EOdysseyAntiAliasing::Trilinear
            );

            graphBuilder.Execute();
        }
    );
}
