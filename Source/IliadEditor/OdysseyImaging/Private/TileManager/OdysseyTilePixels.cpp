// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "TileManager/OdysseyTilePixels.h"

#include "Async/ParallelFor.h"

#include "TileManager/OdysseyTileUtils.h"

namespace Odyssey::TilePixels::Private
{
/** Returns true when the alpha of every pixel of InTile is 0, -0 counting as 0 and NaN as content, as the AddAreTextureTilesEmptyPass shader defines it; false for an unsupported InTileFormat. */
bool
IsTileEmpty(FMemoryView InTile, EPixelFormat InTileFormat)
{
    const uint8* Bytes = static_cast<const uint8*>(InTile.GetData());
    const uint64 BytesPerPixel = GPixelFormats[InTileFormat].BlockBytes;
    const uint64 NumPixels = InTile.GetSize() / BytesPerPixel;
    switch (InTileFormat)
    {
        case PF_R8G8B8A8:
        {
            for (uint64 Pixel = 0; Pixel < NumPixels; ++Pixel)
            {
                if (Bytes[Pixel * BytesPerPixel + 3] != 0)
                {
                    return false;
                }
            }
            return true;
        }
        case PF_FloatRGBA:
        {
            for (uint64 Pixel = 0; Pixel < NumPixels; ++Pixel)
            {
                uint16 Alpha;
                FMemory::Memcpy(&Alpha, Bytes + Pixel * BytesPerPixel + 6, sizeof(Alpha));
                // The sign bit excepted, any bit set is a non-zero value or a NaN.
                if ((Alpha & 0x7FFF) != 0)
                {
                    return false;
                }
            }
            return true;
        }
        case PF_A32B32G32R32F:
        {
            for (uint64 Pixel = 0; Pixel < NumPixels; ++Pixel)
            {
                float Alpha;
                FMemory::Memcpy(&Alpha, Bytes + Pixel * BytesPerPixel + 12, sizeof(Alpha));
                // A NaN is not equal to 0, as in the empty-tile shader.
                if (Alpha != 0.0f)
                {
                    return false;
                }
            }
            return true;
        }
        default:
        {
            // Unsupported formats are rejected, with a log, by FOdysseyTileManager::CreateTilesFromPixels().
            return false;
        }
    }
}
}

namespace Odyssey::TilePixels
{
TArray<FTileBuffer>
CreateTileBuffers(FIntPoint InPosition, FIntPoint InSize, FMemoryView InPixels, uint32 InTileSize, EPixelFormat InTileFormat)
{
    const uint64 BytesPerPixel = GPixelFormats[InTileFormat].BlockBytes;
    const uint64 SourcePitch = uint64(FMath::Max(InSize.X, 0)) * BytesPerPixel;
    const FIntRect Area(InPosition, InPosition + InSize);
    const TArray<FIntPoint> TileCoords = Odyssey::TileUtils::GetTileCoordsInRect(InTileSize, Area);
    const uint64 TileRowBytes = uint64(InTileSize) * BytesPerPixel;

    // Each tile gets its own buffer.
    TArray<FTileBuffer> TileBuffers;
    TileBuffers.SetNum(TileCoords.Num());
    ParallelFor(TileCoords.Num(), [&](int32 Index) -> void
    {
        TileBuffers[Index].TileCoord = TileCoords[Index];
        const FIntPoint TileOrigin = TileCoords[Index] * int32(InTileSize);
        const int32 FirstX = FMath::Max(TileOrigin.X, Area.Min.X);
        const int32 EndX = FMath::Min(TileOrigin.X + int32(InTileSize), Area.Max.X);
        FUniqueBuffer Tile = FUniqueBuffer::Alloc(TileRowBytes * InTileSize);
        FMemory::Memzero(Tile.GetData(), Tile.GetSize());
        uint8* TileBytes = static_cast<uint8*>(Tile.GetData());
        const uint8* SourceBytes = static_cast<const uint8*>(InPixels.GetData());
        for (uint32 Row = 0; Row < InTileSize; ++Row)
        {
            const int32 PixelY = TileOrigin.Y + int32(Row);
            if (PixelY < Area.Min.Y || PixelY >= Area.Max.Y || EndX <= FirstX)
            {
                continue;
            }
            const uint8* Source = SourceBytes + uint64(PixelY - Area.Min.Y) * SourcePitch + uint64(FirstX - Area.Min.X) * BytesPerPixel;
            uint8* Destination = TileBytes + Row * TileRowBytes + uint64(FirstX - TileOrigin.X) * BytesPerPixel;
            FMemory::Memcpy(Destination, Source, uint64(EndX - FirstX) * BytesPerPixel);
        }

        if (Private::IsTileEmpty(Tile.GetView(), InTileFormat))
        {
            return;
        }
        TileBuffers[Index].Hash = FIoHashBuilder::HashBuffer(Tile.GetView());
        TileBuffers[Index].Buffer = Tile.MoveToShared();
    });

    return TileBuffers;
}
}
