// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileWriteSource.h"

#include "Engine/Texture.h"
#include "PooledRenderTarget.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIGlobals.h"
#include "TextureResource.h"

#include "OdysseyTextureUpload.h"
#include "TileManager/OdysseyTileManagerLog.h"

FOdysseyTileWriteSource
FOdysseyTileWriteSource::FromTexture(TNotNull<const UTexture*> InTexture)
{
    FOdysseyTileWriteSource Source;
    const FTextureResource* Resource = InTexture->GetResource();
    if (!Resource)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "Cannot write tiles from %ls: it has no resource.", *InTexture->GetName());
        return Source;
    }

    const int32 SurfaceWidth = static_cast<int32>(InTexture->GetSurfaceWidth());
    const int32 SurfaceHeight = static_cast<int32>(InTexture->GetSurfaceHeight());
    const FIntPoint Extent(SurfaceWidth, SurfaceHeight);
    if (Extent.X <= 0 || Extent.Y <= 0)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "Cannot write tiles from %ls: its size is %dx%d.", *InTexture->GetName(), Extent.X, Extent.Y);
        return Source;
    }

    Source.TextureResource = Resource;
    Source.Extent = Extent;
    return Source;
}

FOdysseyTileWriteSource
FOdysseyTileWriteSource::FromPixels(FIntPoint InExtent, EPixelFormat InPixelFormat, FSharedBuffer InPixels)
{
    FOdysseyTileWriteSource Source;
    const int64 MaxDimension = int64(GetMax2DTextureDimension());
    if (InExtent.X <= 0 || InExtent.Y <= 0 || InExtent.X > MaxDimension || InExtent.Y > MaxDimension)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "Cannot write tiles from pixels of size %dx%d: the size must be positive and at most %lld.",
            InExtent.X, InExtent.Y, MaxDimension);
        return Source;
    }

    const FPixelFormatInfo& FormatInfo = GPixelFormats[InPixelFormat];
    if (!FormatInfo.Supported || FormatInfo.BlockSizeX != 1 || FormatInfo.BlockSizeY != 1)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "Cannot write tiles from pixels of format %ls: it is unsupported or block compressed.",
            FormatInfo.Name);
        return Source;
    }

    const uint64 RequiredBytes = uint64(InExtent.X) * uint64(InExtent.Y) * FormatInfo.BlockBytes;
    if (InPixels.GetSize() < RequiredBytes)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "Cannot write tiles from %llu bytes of pixels: %dx%d pixels of %ls need %llu.",
            InPixels.GetSize(), InExtent.X, InExtent.Y, FormatInfo.Name, RequiredBytes);
        return Source;
    }

    Source.Pixels = MoveTemp(InPixels).MakeOwned();
    Source.PixelFormat = InPixelFormat;
    Source.Extent = InExtent;
    return Source;
}

bool
FOdysseyTileWriteSource::IsValid() const
{
    return Extent.X > 0 && Extent.Y > 0;
}

FIntPoint
FOdysseyTileWriteSource::GetExtent() const
{
    return Extent;
}

FRDGTextureRef
FOdysseyTileWriteSource::RegisterTexture(FRDGBuilder& GraphBuilder) const
{
    check(IsValid());
    if (!Pixels.IsNull())
    {
        return Odyssey::TextureUpload::AddUploadedTexture(GraphBuilder, Extent, PixelFormat, Pixels, TEXT("Odyssey.TileWriteSource"));
    }

    if (!TextureResource->TextureRHI)
    {
        UE_LOGF(LogOdysseyTileManager, Error, "The %dx%d texture of a tile write was released before the write: its tiles are transparent.",
            Extent.X, Extent.Y);
        return AddTransparentTexture(GraphBuilder);
    }

    const TRefCountPtr<IPooledRenderTarget> RenderTarget = CreateRenderTarget(TextureResource->TextureRHI, TEXT("FOdysseyTileWriter::CreateTiles"));
    return GraphBuilder.RegisterExternalTexture(RenderTarget);
}

FRDGTextureRef
FOdysseyTileWriteSource::AddTransparentTexture(FRDGBuilder& GraphBuilder) const
{
    const FRDGTextureDesc Desc = FRDGTextureDesc::Create2D(Extent, PF_B8G8R8A8, FClearValueBinding::Transparent,
        TexCreate_ShaderResource | TexCreate_RenderTargetable);
    const FRDGTextureRef Texture = GraphBuilder.CreateTexture(Desc, TEXT("Odyssey.TileWriteSource.Transparent"));
    AddClearRenderTargetPass(GraphBuilder, Texture, FLinearColor::Transparent);
    return Texture;
}
