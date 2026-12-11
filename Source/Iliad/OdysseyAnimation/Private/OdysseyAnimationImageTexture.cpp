// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationImageTexture.h"

#include "PixelFormat.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "RHIResources.h"
#include "ScreenPass.h"

FOdysseyAnimationImageTexture::~FOdysseyAnimationImageTexture() = default;

FOdysseyAnimationImageTexture::FOdysseyAnimationImageTexture() = default;

void
FOdysseyAnimationImageTexture::Upload(const FOdysseyAnimationCookedImageDesc& Desc, FIoBuffer Block)
{
    check(IsInGameThread());

    // The command keeps this holder and the bytes alive until the render thread has copied them.
    TSharedRef<FOdysseyAnimationImageTexture> Self = AsShared();
    ENQUEUE_RENDER_COMMAND(OdysseyAnimationImageTextureUpload)(
        [Self, Desc, Block = MoveTemp(Block)](FRHICommandListImmediate& RHICmdList) -> void
        {
            Self->Upload_RenderThread(RHICmdList, Desc, Block);
        });
}

FRHITexture*
FOdysseyAnimationImageTexture::GetTexture_RenderThread() const
{
    check(IsInRenderingThread());
    return Texture.GetReference();
}

void
FOdysseyAnimationImageTexture::AddDrawPass(FRDGBuilder& GraphBuilder, const FRDGTextureRef Destination, const FIntRect& SourceRect, const FIntRect& DestinationRect) const
{
    check(IsInRenderingThread());
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationImageTexture::AddDrawPass);

    if (!Texture.IsValid())
    {
        return;
    }

    const TRefCountPtr<IPooledRenderTarget> PooledTexture = CreateRenderTarget(Texture, TEXT("OdysseyAnimationImage"));
    const FRDGTextureRef Source = GraphBuilder.RegisterExternalTexture(PooledTexture);
    const FIntPoint SourceSize = SourceRect.Size();
    const FIntPoint DestinationSize = DestinationRect.Size();
    AddDrawTexturePass(GraphBuilder, FScreenPassViewInfo(), Source, Destination, SourceRect.Min, SourceSize, DestinationRect.Min, DestinationSize);
}

void
FOdysseyAnimationImageTexture::Upload_RenderThread(FRHICommandListImmediate& RHICmdList, const FOdysseyAnimationCookedImageDesc& Desc, const FIoBuffer& Block)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationImageTexture::Upload_RenderThread);

    bool bCanReceiveBlock = false;
    if (Texture.IsValid())
    {
        const FRHITextureDesc& TextureDesc = Texture->GetDesc();
        bCanReceiveBlock = TextureDesc.Extent == Desc.Extent && TextureDesc.Format == Desc.PixelFormat;
    }

    if (!bCanReceiveBlock)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyAnimationImageTexture::CreateTexture);
        // sRGB: the images of an animation are sRGB encoded, as the textures they replace.
        FRHITextureCreateDesc CreateDesc = FRHITextureCreateDesc::Create2D(TEXT("OdysseyAnimationImage"), Desc.Extent, Desc.PixelFormat);
        CreateDesc.SetNumMips(Desc.NumMips);
        CreateDesc.SetFlags(ETextureCreateFlags::ShaderResource | ETextureCreateFlags::SRGB);
        CreateDesc.SetInitialState(ERHIAccess::SRVMask);
        Texture = RHICmdList.CreateTexture(CreateDesc);
    }

    // The whole extent, which is made of whole blocks of the pixel format.
    const FPixelFormatInfo& FormatInfo = GPixelFormats[Desc.PixelFormat];
    const uint32 NumBlocksPerRow = static_cast<uint32>(FormatInfo.GetBlockCountForWidth(Desc.Extent.X));
    const uint32 Pitch = NumBlocksPerRow * FormatInfo.BlockBytes;
    const FUpdateTextureRegion2D Region(0, 0, 0, 0, Desc.Extent.X, Desc.Extent.Y);
    const uint8* const Bytes = Block.GetData();
    RHICmdList.UpdateTexture2D(Texture, 0, Region, Pitch, Bytes);
}
