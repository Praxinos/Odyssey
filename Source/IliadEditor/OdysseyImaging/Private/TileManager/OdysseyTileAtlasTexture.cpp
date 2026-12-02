// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTileAtlasTexture.h"

#include "RHI.h"
#include "RHICommandList.h"

FRHITextureCreateDesc
FOdysseyTileAtlasTexture::GetTextureDesc(uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles, EOdysseyTileAtlasUsage InUsage)
{
    const FOdysseyTileAtlasLayout AtlasLayout(static_cast<int32>(InTileSize), static_cast<int32>(InNumTiles));
    ETextureCreateFlags UsageFlags = ETextureCreateFlags::RenderTargetable;
    if (InUsage == EOdysseyTileAtlasUsage::Cache)
    {
        UsageFlags = ETextureCreateFlags::None;
    }

    FRHITextureCreateDesc Desc = FRHITextureCreateDesc::Create2D(TEXT("FOdysseyTileAtlasTexture"));
    const FIntPoint Extent = AtlasLayout.GetExtent();
    Desc.SetExtent(Extent);
    Desc.SetFormat(InTileFormat);
    Desc.SetClearValue(FClearValueBinding::Transparent);
    Desc.SetFlags(ETextureCreateFlags::ShaderResource | UsageFlags);
    return Desc;
}

FOdysseyTileAtlasTexture::FOdysseyTileAtlasTexture(FRHICommandList& InRHICmdList, uint32 InTileSize, EPixelFormat InTileFormat, uint32 InNumTiles,
    EOdysseyTileAtlasUsage InUsage)
    : Layout(static_cast<int32>(InTileSize), static_cast<int32>(InNumTiles))
    , Usage(InUsage)
{
    const FRHITextureCreateDesc CreateDesc = GetTextureDesc(InTileSize, InTileFormat, InNumTiles, InUsage);

    Texture = InRHICmdList.CreateTexture(CreateDesc);
    SizeInBytes = GetSizeInBytes(CreateDesc);
#if RHI_ENABLE_RESOURCE_INFO
    FRHIResourceInfo Info;
    if (Texture->GetResourceInfo(Info))
    {
        SizeInBytes = FMath::Max<uint64>(SizeInBytes, Info.VRamAllocation.AllocationSize);
    }
#endif
}

//static
uint64
FOdysseyTileAtlasTexture::GetSizeInBytes(const FRHITextureCreateDesc& InDesc)
{
    // The RHI may allocate more than the texels for alignment; the largest of both counts.
    const uint64 TexelBytes = uint64(InDesc.Extent.X) * InDesc.Extent.Y * GPixelFormats[InDesc.Format].BlockBytes;
    const uint64 PlatformBytes = RHICalcTexturePlatformSize(InDesc).Size;
    return FMath::Max(TexelBytes, PlatformBytes);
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
    const int32 TileSize = Layout.GetTileSize();
    const FIntPoint TileExtent(TileSize, TileSize);
    return FIntRect(Position, Position + TileExtent);
}

FIntPoint
FOdysseyTileAtlasTexture::GetTilePosition(uint32 InTileIndexInAtlas) const
{
    return Layout.GetSlotOrigin(static_cast<int32>(InTileIndexInAtlas));
}

uint64
FOdysseyTileAtlasTexture::GetSizeInBytes() const
{
    return SizeInBytes;
}

uint32
FOdysseyTileAtlasTexture::GetCapacity() const
{
    return static_cast<uint32>(Layout.GetCapacity());
}

EOdysseyTileAtlasUsage
FOdysseyTileAtlasTexture::GetUsage() const
{
    return Usage;
}
