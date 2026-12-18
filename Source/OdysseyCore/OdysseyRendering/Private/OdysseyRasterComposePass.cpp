// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyRasterComposePass.h"

#include "GlobalShader.h"
#include "Math/Color.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "ShaderParameterStruct.h"

/** The compute shader of Odyssey::Rendering::AddRasterComposePass(), OdysseyRasterCompose.usf. */
class FOdysseyRasterComposeShader : public FGlobalShader
{
public:
    DECLARE_GLOBAL_SHADER(FOdysseyRasterComposeShader);
    SHADER_USE_PARAMETER_STRUCT(FOdysseyRasterComposeShader, FGlobalShader);

    BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
        // FOdysseyRasterComposeInputs::Base, Stroke, Mask and Output.
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, BaseAtlas)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, StrokeAtlas)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float>, MaskAtlas)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputAtlas)
        // FOdysseyRasterComposeInputs::TileOrigins, one per slot.
        SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<int2>, TileOrigins)
        // The layout of the atlases, as FOdysseyTileAtlasLayout.
        SHADER_PARAMETER(uint32, TileSize)
        SHADER_PARAMETER(uint32, NumColumns)
        SHADER_PARAMETER(uint32, NumTiles)
        // 1 when MaskAtlas holds a mask; it is bound to another atlas otherwise.
        SHADER_PARAMETER(uint32, bHasMask)
        // A value of EOdysseyRasterComposeEncoding.
        SHADER_PARAMETER(uint32, Encoding)
        // 1 for EOdysseyRasterComposeAlpha::KeepBase.
        SHADER_PARAMETER(uint32, bKeepBaseAlpha)
        // FOdysseyBlendSettings, the modes as their EOdysseyColorBlendMode and EOdysseyAlphaBlendMode values.
        SHADER_PARAMETER(float, Opacity)
        SHADER_PARAMETER(uint32, ColorMode)
        SHADER_PARAMETER(uint32, AlphaMode)
        // FLinearColor::sRGBToLinearTable, four values per entry.
        SHADER_PARAMETER_ARRAY(FVector4f, DecodeTable, [64])
    END_SHADER_PARAMETER_STRUCT()

    /** Compiles the shader for the platforms supporting compute shaders. */
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

IMPLEMENT_GLOBAL_SHADER(FOdysseyRasterComposeShader, "/OdysseyShaders/Private/OdysseyRasterCompose.usf", "MainCS", SF_Compute);

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyRasterCompose, Log, All);

namespace Odyssey::Rendering
{
void AddRasterComposePass(FRDGBuilder& GraphBuilder, const FOdysseyRasterComposeInputs& Inputs)
{
    if (!Inputs.Base || !Inputs.Stroke || !Inputs.Output)
    {
        UE_LOGF(LogOdysseyRasterCompose, Warning, "Cannot compose: the base, stroke or output atlas is missing.");
        return;
    }

    if (!Inputs.Layout)
    {
        UE_LOGF(LogOdysseyRasterCompose, Warning, "Cannot compose: the atlas layout is missing.");
        return;
    }

    if (Inputs.TileOrigins.Num() != Inputs.Layout->GetNumTiles())
    {
        UE_LOGF(LogOdysseyRasterCompose, Warning, "Cannot compose: %d tile origins for %d slots.", Inputs.TileOrigins.Num(), Inputs.Layout->GetNumTiles());
        return;
    }
    RDG_EVENT_SCOPE(GraphBuilder, "Odyssey.RasterCompose");

    const FOdysseyTileAtlasLayout& Layout = *Inputs.Layout;
    TArray<FIntVector2> Origins;
    Origins.Reserve(Inputs.TileOrigins.Num());
    for (const FIntPoint& Origin : Inputs.TileOrigins)
    {
        Origins.Emplace(Origin.X, Origin.Y);
    }
    const FRDGBufferRef OriginsBuffer = CreateStructuredBuffer(GraphBuilder, TEXT("Odyssey.RasterCompose.TileOrigins"),
        sizeof(FIntVector2), Origins.Num(), Origins.GetData(), sizeof(FIntVector2) * Origins.Num());

    FOdysseyRasterComposeShader::FParameters* Parameters = GraphBuilder.AllocParameters<FOdysseyRasterComposeShader::FParameters>();
    Parameters->BaseAtlas = Inputs.Base;
    Parameters->StrokeAtlas = Inputs.Stroke;
    // The shader reads the mask only when there is one; any texture binds the slot otherwise.
    Parameters->MaskAtlas = Inputs.Stroke;
    Parameters->bHasMask = 0u;
    if (Inputs.Mask)
    {
        Parameters->MaskAtlas = Inputs.Mask;
        Parameters->bHasMask = 1u;
    }
    Parameters->OutputAtlas = GraphBuilder.CreateUAV(Inputs.Output);
    Parameters->TileOrigins = GraphBuilder.CreateSRV(OriginsBuffer);
    Parameters->TileSize = static_cast<uint32>(Layout.GetTileSize());
    Parameters->NumColumns = static_cast<uint32>(Layout.GetNumColumns());
    Parameters->NumTiles = static_cast<uint32>(Layout.GetNumTiles());
    Parameters->Encoding = static_cast<uint32>(Inputs.Encoding);
    Parameters->bKeepBaseAlpha = static_cast<uint32>(Inputs.Alpha == EOdysseyRasterComposeAlpha::KeepBase);
    Parameters->Opacity = FMath::Clamp(Inputs.Blend.Opacity, 0.f, 1.f);
    Parameters->ColorMode = static_cast<uint32>(Inputs.Blend.Color);
    Parameters->AlphaMode = static_cast<uint32>(Inputs.Blend.Alpha);
    for (int32 Index = 0; Index < 64; ++Index)
    {
        const float* Values = &FLinearColor::sRGBToLinearTable[Index * 4];
        Parameters->DecodeTable[Index] = FVector4f(Values[0], Values[1], Values[2], Values[3]);
    }

    FGlobalShaderMap* const ShaderMap = GetGlobalShaderMap(GMaxRHIShaderPlatform);
    const TShaderMapRef<FOdysseyRasterComposeShader> Shader(ShaderMap);
    const FIntPoint Extent = Layout.GetExtent();
    const FIntVector GroupCount = FComputeShaderUtils::GetGroupCount(Extent, FIntPoint(8, 8));
    FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("Odyssey.RasterCompose %d tiles", Layout.GetNumTiles()),
        ERDGPassFlags::Compute, Shader, Parameters, GroupCount);
}
}
