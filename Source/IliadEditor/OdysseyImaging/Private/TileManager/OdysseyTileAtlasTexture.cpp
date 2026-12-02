// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileAtlasTexture.h"

#include "RHI.h"
#include "RHICommandList.h"

#include "OdysseyTileUtils.h"

FRHITextureCreateDesc
FOdysseyTileAtlasTexture::GetTextureDesc(uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles, EOdysseyTileAtlasUsage InUsage)
{
    const uint32 Height = FMath::RoundUpToPowerOfTwo((InNumTiles - 1) / Odyssey::TileUtils::MaxAtlasDimensionInTiles + 1);
    const uint32 Width = (InNumTiles - 1) / Height + 1;
    ETextureCreateFlags UsageFlags = ETextureCreateFlags::RenderTargetable;
    if (InUsage == EOdysseyTileAtlasUsage::Cache)
    {
        UsageFlags = ETextureCreateFlags::None;
    }

    FRHITextureCreateDesc Desc = FRHITextureCreateDesc::Create2D(TEXT("FOdysseyTileAtlasTexture"));
    Desc.SetExtent(Width * InTileSize, Height * InTileSize);
    Desc.SetFormat(InTileFormat);
    Desc.SetClearValue(FClearValueBinding::Transparent);
    Desc.SetFlags(ETextureCreateFlags::ShaderResource | UsageFlags);
    return Desc;
}

FOdysseyTileAtlasTexture::FOdysseyTileAtlasTexture(FRHICommandList& InRHICmdList, uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles,
    EOdysseyTileAtlasUsage InUsage)
    : TileSize(InTileSize)
    , Usage(InUsage)
{
    HeightInTiles = FMath::RoundUpToPowerOfTwo((InNumTiles - 1) / Odyssey::TileUtils::MaxAtlasDimensionInTiles + 1);
    WidthInTiles = (InNumTiles - 1) / HeightInTiles + 1;
    const FIntPoint AtlasSize(WidthInTiles * InTileSize, HeightInTiles * InTileSize);

    const FRHITextureCreateDesc CreateDesc = GetTextureDesc(InTileSize, InTileFormat, InNumTiles, InUsage);

    Texture = InRHICmdList.CreateTexture(CreateDesc);
    const uint64 TexelBytes = uint64(AtlasSize.X) * AtlasSize.Y * GPixelFormats[InTileFormat].BlockBytes;
    const uint64 PlatformBytes = RHICalcTexturePlatformSize(CreateDesc).Size;
    SizeInBytes = FMath::Max(TexelBytes, PlatformBytes);
#if RHI_ENABLE_RESOURCE_INFO
    FRHIResourceInfo Info;
    if (Texture->GetResourceInfo(Info))
    {
        SizeInBytes = FMath::Max<uint64>(SizeInBytes, Info.VRamAllocation.AllocationSize);
    }
#endif
}

FTextureRHIRef
FOdysseyTileAtlasTexture::GetTexture() const
{
    return Texture;
}

FIntRect
FOdysseyTileAtlasTexture::GetTileRect(uint32 InTileIndexInAtlas) const
{
    const FIntPoint Position = GetTilePosition(InTileIndexInAtlas);
    return FIntRect(
        Position,
        Position + FIntPoint(TileSize, TileSize)
    );
}

FIntPoint
FOdysseyTileAtlasTexture::GetTilePosition(uint32 InTileIndexInAtlas) const
{
    return FIntPoint(
        TileSize * (InTileIndexInAtlas % WidthInTiles),
        TileSize * (InTileIndexInAtlas / WidthInTiles)
    );
}

uint64
FOdysseyTileAtlasTexture::GetSizeInBytes() const
{
    return SizeInBytes;
}

uint32
FOdysseyTileAtlasTexture::GetCapacity() const
{
    return WidthInTiles * HeightInTiles;
}

EOdysseyTileAtlasUsage
FOdysseyTileAtlasTexture::GetUsage() const
{
    return Usage;
}
