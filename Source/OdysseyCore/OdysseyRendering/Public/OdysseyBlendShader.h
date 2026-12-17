// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "BatchedElements.h"
#include "RenderGraphFwd.h"
#include "OdysseyBlendingMode.h"
#include "OdysseyAntiAliasing.h"
#include "ShaderParameterMacros.h"

class FRDGBuilder;

BEGIN_SHADER_PARAMETER_STRUCT(FOdysseyBlendShaderParameters, )
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SourceTexture)
    SHADER_PARAMETER_SAMPLER(SamplerState, SourceTextureSampler)

    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DestinationTexture)
    SHADER_PARAMETER_SAMPLER(SamplerState, DestinationTextureSampler)

    SHADER_PARAMETER(float, Opacity)
    SHADER_PARAMETER(uint32, BlendMode)
    SHADER_PARAMETER(uint32, AlphaMode)

    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class ODYSSEYRENDERING_API FOdysseyBlendShader : public FBatchedElementParameters
{
public:
    FOdysseyBlendShader(FOdysseyBlendShaderParameters* iPixelShaderParams);

public:
    /** Binds vertex and pixel shaders for this element */
    virtual void BindShaders(FRHICommandList& RHICmdList, FGraphicsPipelineStateInitializer& GraphicsPSOInit, EShaderPlatform InShaderPlatform, const FMatrix& InTransform, const float InGamma, const FMatrix& ColorWeights, const FTexture* Texture) override;

public:
    /** Shader parameters */
    FOdysseyBlendShaderParameters* mPixelShaderParams;
};

namespace Odyssey::Rendering
{
/**
 * Adds to a graph the pass blending a rect of a foreground texture over a background texture, into a rect of a destination
 * texture. The background may be the destination.
 */
ODYSSEYRENDERING_API void AddBlendPass(
    FRDGBuilder& iGraphBuilder,
    EShaderPlatform iShaderPlatform,
    FRDGTextureRef iBackgroundTexture,
    FRDGTextureRef iForegroundTexture,
    FRDGTextureRef iDestinationTexture,

    const FIntRect& iSrcRect,
    const FIntRect& iDstRect,

    const FMatrix& iTransform,

    EOdysseyColorBlendMode iBlendMode,
    EOdysseyAlphaBlendMode iAlphaMode,
    float iOpacity,
    EOdysseyAntiAliasing iAntiAliasing
);
}
