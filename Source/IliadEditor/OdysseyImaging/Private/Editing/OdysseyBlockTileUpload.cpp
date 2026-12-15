// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Editing/OdysseyBlockTileUpload.h"

#include "Async/ParallelFor.h"
#include "RenderGraphBuilder.h"

#include "OdysseyTextureUpload.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyBlockTileUpload, Log, All);

namespace
{
/**
 * Returns the pixel format matching the channel count, depth, numeric type and channel order of a ULIS format, PF_Unknown
 * when there is none. Bytes are sent as stored.
 */
EPixelFormat FindPixelFormat(::ULIS::eFormat Format)
{
    const uint32 NumChannels = ULIS_R_CHANNELS(Format);
    const uint32 Depth = ULIS_R_DEPTH(Format);
    const bool bFloating = ULIS_R_FLOATING(Format) != 0;
    const bool bAlpha = ULIS_R_ALPHA(Format) != 0;
    // Reverse and swap: 0 for RGBA, 3 for BGRA.
    const uint32 Order = ULIS_R_RS(Format);
    if (NumChannels == 1 && !bAlpha && bFloating && Depth == 4)
    {
        return PF_R32_FLOAT;
    }

    if (NumChannels != 3 || !bAlpha)
    {
        return PF_Unknown;
    }

    if (!bFloating && Depth == 1 && Order == 3)
    {
        return PF_B8G8R8A8;
    }

    if (Order != 0)
    {
        return PF_Unknown;
    }

    if (!bFloating && Depth == 1)
    {
        return PF_R8G8B8A8;
    }

    if (!bFloating && Depth == 2)
    {
        return PF_R16G16B16A16_UNORM;
    }

    if (bFloating && Depth == 4)
    {
        return PF_A32B32G32R32F;
    }
    return PF_Unknown;
}
}

FOdysseyBlockTileUpload FOdysseyBlockTileUpload::Create(const ::ULIS::FBlock& Block, TConstArrayView<FIntPoint> TileCoords, const FOdysseyTileAtlasLayout Layout)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyBlockTileUpload::Create);

    FOdysseyBlockTileUpload Upload;
    const ::ULIS::eFormat BlockFormat = static_cast<::ULIS::eFormat>(Block.Format());
    const EPixelFormat PixelFormat = FindPixelFormat(BlockFormat);
    if (PixelFormat == PF_Unknown)
    {
        UE_LOGF(LogOdysseyBlockTileUpload, Warning, "Cannot upload tiles: block format %u has no matching pixel format.", uint32(BlockFormat));
        return Upload;
    }

    if (TileCoords.Num() > Layout.GetNumTiles())
    {
        UE_LOGF(LogOdysseyBlockTileUpload, Warning, "Cannot upload %d tiles into an atlas of %d slots.", TileCoords.Num(), Layout.GetNumTiles());
        return Upload;
    }

    const int32 TileSize = Layout.GetTileSize();
    const FIntPoint Extent = Layout.GetExtent();
    const int64 BytesPerPixel = Block.BytesPerPixel();
    const int64 Pitch = int64(Extent.X) * BytesPerPixel;
    FUniqueBuffer Memory = FUniqueBuffer::Alloc(uint64(Pitch) * Extent.Y);
    uint8* const Atlas = static_cast<uint8*>(Memory.GetData());
    const uint64 AtlasSize = Memory.GetSize();
    FMemory::Memzero(Atlas, AtlasSize);
    const FIntRect BlockRect(0, 0, Block.Width(), Block.Height());
    ParallelFor(TileCoords.Num(), [&](int32 Index) -> void
    {
        const FIntPoint TileOrigin = TileCoords[Index] * TileSize;
        FIntRect Rect(TileOrigin, TileOrigin + FIntPoint(TileSize, TileSize));
        Rect.Clip(BlockRect);
        if (Rect.Width() <= 0 || Rect.Height() <= 0)
        {
            return;
        }

        const FIntPoint Slot = Layout.GetSlotOrigin(Index) + (Rect.Min - TileOrigin);
        const int64 RowBytes = int64(Rect.Width()) * BytesPerPixel;
        for (int32 Row = 0; Row < Rect.Height(); ++Row)
        {
            const uint8* Source = Block.PixelBits(static_cast<uint16>(Rect.Min.X), static_cast<uint16>(Rect.Min.Y + Row));
            uint8* Destination = Atlas + (Slot.Y + Row) * Pitch + Slot.X * BytesPerPixel;
            FMemory::Memcpy(Destination, Source, RowBytes);
        }
    });

    Upload.Memory = Memory.MoveToShared();
    Upload.PixelFormat = PixelFormat;
    Upload.Extent = Extent;
    return Upload;
}

bool FOdysseyBlockTileUpload::IsValid() const
{
    return !Memory.IsNull();
}

EPixelFormat FOdysseyBlockTileUpload::GetPixelFormat() const
{
    return PixelFormat;
}

FRDGTextureRef FOdysseyBlockTileUpload::AddAtlas(FRDGBuilder& GraphBuilder) const
{
    if (!IsValid())
    {
        UE_LOGF(LogOdysseyBlockTileUpload, Warning, "Cannot add the atlas of an invalid tile upload.");
        return nullptr;
    }

    return Odyssey::TextureUpload::AddUploadedTexture(GraphBuilder, Extent, PixelFormat, Memory, TEXT("Odyssey.BlockTileUpload"));
}
