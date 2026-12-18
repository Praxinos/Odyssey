// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "OdysseyBlendingMode.h"
#include "OdysseyAntiAliasing.h"
#include "BatchedElements.h"
#include "RHI.h"
#include "RenderGraphFwd.h"
#include "ShaderParameterMacros.h"

class FRDGBuilder;
class FTexture;

BEGIN_SHADER_PARAMETER_STRUCT(FOdysseyBlendColorShaderParameters, )
    SHADER_PARAMETER(FVector4f, Color)

    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, DestinationTexture)
    SHADER_PARAMETER_SAMPLER(SamplerState, DestinationTextureSampler)

    SHADER_PARAMETER(float, Opacity)
    SHADER_PARAMETER(uint32, BlendMode)
    SHADER_PARAMETER(uint32, AlphaMode)

    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class ODYSSEYRENDERING_API FOdysseyBlendColorShader : public FBatchedElementParameters
{
public:
    FOdysseyBlendColorShader(FOdysseyBlendColorShaderParameters* iPixelShaderParams);

public:
    /** Binds vertex and pixel shaders for this element */
    virtual void BindShaders(FRHICommandList& RHICmdList, FGraphicsPipelineStateInitializer& GraphicsPSOInit, EShaderPlatform InShaderPlatform, const FMatrix& InTransform, const float InGamma, const FMatrix& ColorWeights, const FTexture* Texture) override;

public:
    /** Shader parameters */
    FOdysseyBlendColorShaderParameters* mPixelShaderParams;
};

namespace Odyssey::Rendering
{
/**
 * Adds to a graph the pass blending a color over a background texture, into a rect of a destination texture.
 * The background may be the destination.
 */
ODYSSEYRENDERING_API void AddBlendColorPass(
    FRDGBuilder& iGraphBuilder,
    EShaderPlatform iShaderPlatform,
    FRDGTextureRef iBackgroundTexture,
    FLinearColor iForegroundColor,
    FRDGTextureRef iDestinationTexture,
    const FIntRect& iDstRect,
    EOdysseyColorBlendMode iBlendMode,
    EOdysseyAlphaBlendMode iAlphaMode,
    float iOpacity
);
}
