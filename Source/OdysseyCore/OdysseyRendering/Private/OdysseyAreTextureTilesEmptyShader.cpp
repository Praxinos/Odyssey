// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAreTextureTilesEmptyShader.h"
#include "GlobalShader.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphEvent.h"
#include "RenderGraphUtils.h"
#include "RHIGPUReadback.h"
#include "ScreenPass.h"

DECLARE_STATS_GROUP(TEXT("OdysseyAreTextureTilesEmptyShader"), STATGROUP_OdysseyAreTextureTilesEmptyShader, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("OdysseyAreTextureTilesEmptyShader Execute"), STAT_OdysseyAreTextureTilesEmptyShader_Execute, STATGROUP_OdysseyAreTextureTilesEmptyShader);

// This class carries our parameter declarations and acts as the bridge between cpp and HLSL.
class FOdysseyAreTextureTilesEmptyShader : public FGlobalShader
{
public:

    DECLARE_GLOBAL_SHADER(FOdysseyAreTextureTilesEmptyShader);
    SHADER_USE_PARAMETER_STRUCT(FOdysseyAreTextureTilesEmptyShader, FGlobalShader);

    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        SHADER_PARAMETER_RDG_TEXTURE_SRV(Texture2D, InputTexture)
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<int2>, TileOriginsInPixels) //Top-left corners of the tiles, in pixels
        SHADER_PARAMETER(uint32, TileSize) //In pixels
        SHADER_PARAMETER(uint32, NumTiles)
        SHADER_PARAMETER_RDG_BUFFER_UAV(RWBuffer<uint>, IsTileEmpty)
    END_SHADER_PARAMETER_STRUCT()

public:
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5) && !IsConsolePlatform(Parameters.Platform);
    }
};

// This will tell the engine to create the shader and where the shader entry point is.
//                            ShaderType                            ShaderPath                     Shader function name    Type
IMPLEMENT_GLOBAL_SHADER(FOdysseyAreTextureTilesEmptyShader, "/OdysseyShaders/Private/OdysseyAreTextureTilesEmpty.usf", "MainCS", SF_Compute);

namespace Odyssey::Rendering
{

void
AddAreTextureTilesEmptyPass(FRDGBuilder& GraphBuilder, EShaderPlatform InShaderPlatform, FRDGTextureRef InTexture, const TArray<FIntPoint>& InTileOriginsInPixels, uint32 InTileSize, TSharedPtr<FRHIGPUBufferReadback> InReadback)
{
    SCOPE_CYCLE_COUNTER(STAT_OdysseyAreTextureTilesEmptyShader_Execute);
    DECLARE_GPU_STAT(OdysseyAreTextureTilesEmptyShader);
    RDG_EVENT_SCOPE(GraphBuilder, "OdysseyAreTextureTilesEmptyShader");
    RDG_EVENT_SCOPE_STAT(GraphBuilder, OdysseyAreTextureTilesEmptyShader, "OdysseyAreTextureTilesEmptyShader");

    if (InTileOriginsInPixels.IsEmpty() || !InReadback.IsValid())
        return;

    FGlobalShaderMap* const ShaderMap = GetGlobalShaderMap(InShaderPlatform);
    TShaderMapRef<FOdysseyAreTextureTilesEmptyShader> ComputeShader(ShaderMap);
    if (!ComputeShader.IsValid())
        return;

    //
    // Upload rectangle data.
    //
    TArray<FIntVector2> TileOriginsData;

    TileOriginsData.Reserve(InTileOriginsInPixels.Num());

    for (const FIntPoint& TileOrigin : InTileOriginsInPixels)
    {
        TileOriginsData.Emplace(TileOrigin.X, TileOrigin.Y);
    }

    FRDGBufferRef TileOriginsBuffer = CreateStructuredBuffer(
        GraphBuilder,
        TEXT("OdysseyTextureEmptyTileOrigins"),
        sizeof(FIntVector2),
        TileOriginsData.Num(),
        TileOriginsData.GetData(),
        sizeof(FIntVector2) *
        TileOriginsData.Num()
    );

    FRDGBufferSRVRef TileOriginsSRV = GraphBuilder.CreateSRV(TileOriginsBuffer);

    //
    // One uint per rectangle.
    //
    FRDGBufferRef ResultBuffer = GraphBuilder.CreateBuffer(
        FRDGBufferDesc::CreateBufferDesc(
            sizeof(uint32),
            InTileOriginsInPixels.Num()
        ),
        TEXT("OdysseyTextureRectsEmptyResult")
    );

    FRDGBufferUAVRef ResultUAV = GraphBuilder.CreateUAV(ResultBuffer, PF_R32_UINT);

    //
    // Initialize every rect as empty.
    //
    AddClearUAVPass(GraphBuilder, ResultUAV, 1u);

    FRDGTextureSRVDesc SRVDesc = FRDGTextureSRVDesc::CreateForMipLevel(InTexture, 0);

    FOdysseyAreTextureTilesEmptyShader::FParameters* PassParameters = GraphBuilder.AllocParameters<FOdysseyAreTextureTilesEmptyShader::FParameters>();
    PassParameters->InputTexture = GraphBuilder.CreateSRV(SRVDesc);
    PassParameters->TileOriginsInPixels = TileOriginsSRV;
    PassParameters->NumTiles = InTileOriginsInPixels.Num();
    PassParameters->TileSize = InTileSize;
    PassParameters->IsTileEmpty = ResultUAV;

    FComputeShaderUtils::AddPass(
        GraphBuilder,
        RDG_EVENT_NAME("ExecuteOdysseyAreTextureTilesEmptyShader"),
        GSupportsEfficientAsyncCompute ? ERDGPassFlags::AsyncCompute : ERDGPassFlags::Compute,
        ComputeShader,
        PassParameters,
        //One thread group per tile; the group size is set by the shader
        FIntVector(
            InTileOriginsInPixels.Num(),
            1,
            1
        )
    );

    AddEnqueueCopyPass(
        GraphBuilder,
        InReadback.Get(),
        ResultBuffer,
        sizeof(uint32) * InTileOriginsInPixels.Num()
    );
}

}
