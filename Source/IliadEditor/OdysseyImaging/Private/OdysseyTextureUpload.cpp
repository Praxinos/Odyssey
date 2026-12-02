// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyTextureUpload.h"

#include "RenderGraphBuilder.h"
#include "RHICommandList.h"

/** The RDG access of the copy pass that fills an uploaded texture. */
BEGIN_SHADER_PARAMETER_STRUCT(FOdysseyTextureUploadParameters, )
    RDG_TEXTURE_ACCESS(Texture, ERHIAccess::CopyDest)
END_SHADER_PARAMETER_STRUCT()

namespace Odyssey::TextureUpload
{
FRDGTextureRef AddUploadedTexture(FRDGBuilder& GraphBuilder, FIntPoint Extent, EPixelFormat PixelFormat, FSharedBuffer Pixels, const TCHAR* Name)
{
    const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(Extent, PixelFormat, FClearValueBinding::Transparent, TexCreate_ShaderResource);
    const FRDGTextureRef Texture = GraphBuilder.CreateTexture(Desc, Name);
    FOdysseyTextureUploadParameters* Parameters = GraphBuilder.AllocParameters<FOdysseyTextureUploadParameters>();
    Parameters->Texture = Texture;
    const uint32 Pitch = uint32(Extent.X) * GPixelFormats[PixelFormat].BlockBytes;
    GraphBuilder.AddPass(RDG_EVENT_NAME("Odyssey.TextureUpload"), Parameters, ERDGPassFlags::Copy | ERDGPassFlags::NeverCull,
        [Texture, Pixels = MoveTemp(Pixels), Extent, Pitch](FRHICommandList& RHICmdList) -> void
        {
            const FUpdateTextureRegion2D Region(0, 0, 0, 0, Extent.X, Extent.Y);
            FRHITexture* const TextureRHI = Texture->GetRHI();
            const uint8* const Bytes = static_cast<const uint8*>(Pixels.GetData());
            RHICmdList.UpdateTexture2D(TextureRHI, 0, Region, Pitch, Bytes);
        });
    return Texture;
}
}
