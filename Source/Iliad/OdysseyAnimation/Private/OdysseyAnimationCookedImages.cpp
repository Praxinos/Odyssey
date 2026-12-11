// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationCookedImages.h"

#include "UObject/Object.h"

#include "OdysseyAnimationLog.h"

FOdysseyAnimationCookedImages::FOdysseyAnimationCookedImages()
{
    // Without this flag a cook stores the blocks inline, and loading the animation loads every image.
    Blocks.SetBulkDataFlags(BULKDATA_Force_NOT_InlinePayload);
}

#if WITH_EDITOR
FOdysseyAnimationCookedImages::FOdysseyAnimationCookedImages(const EPixelFormat InPixelFormat, const TConstArrayView<FIntPoint> Extents)
    : FOdysseyAnimationCookedImages()
{
    check(InPixelFormat != PF_Unknown);
    PixelFormat = InPixelFormat;

    const FPixelFormatInfo& FormatInfo = GPixelFormats[PixelFormat];
    const int32 NumImages = Extents.Num();
    int64 NumBlockBytes = 0;
    Images.Reserve(NumImages);
    for (const FIntPoint& Extent : Extents)
    {
        check(Extent.X % FormatInfo.BlockSizeX == 0);
        check(Extent.Y % FormatInfo.BlockSizeY == 0);

        const uint64 ByteSize = FormatInfo.Get2DImageSizeInBytes(Extent.X, Extent.Y);
        FImage& Image = Images.AddDefaulted_GetRef();
        Image.Offset = NumBlockBytes;
        Image.ByteSize = static_cast<int64>(ByteSize);
        Image.Extent = Extent;
        NumBlockBytes += Image.ByteSize;
    }

    if (NumBlockBytes > 0)
    {
        Blocks.Lock(LOCK_READ_WRITE);
        uint8* const Bytes = Blocks.Realloc(NumBlockBytes);
        // A block never written is saved as zeros, not as what the memory held.
        FMemory::Memzero(Bytes, NumBlockBytes);
        Blocks.Unlock();
    }
}

void
FOdysseyAnimationCookedImages::WriteBlock(const int32 Index, const FMemoryView Block)
{
    const FImage& Image = Images[Index];
    const uint64 NumBytes = Block.GetSize();
    check(static_cast<int64>(NumBytes) == Image.ByteSize);

    const void* const Source = Block.GetData();
    uint8* const Bytes = static_cast<uint8*>(Blocks.Lock(LOCK_READ_WRITE));
    FMemory::Memcpy(Bytes + Image.Offset, Source, NumBytes);
    Blocks.Unlock();
}
#endif

int32
FOdysseyAnimationCookedImages::Num() const
{
    return Images.Num();
}

FOdysseyAnimationCookedImageDesc
FOdysseyAnimationCookedImages::GetImageDesc(const int32 Index) const
{
    const FImage& Image = Images[Index];

    FOdysseyAnimationCookedImageDesc Desc;
    Desc.PixelFormat = PixelFormat;
    Desc.NumMips = NumMips;
    Desc.Extent = Image.Extent;
    Desc.ByteSize = Image.ByteSize;
    return Desc;
}

FOdysseyAnimationCookedImageRead
FOdysseyAnimationCookedImages::CreateReadRequest(const int32 Index, const EAsyncIOPriorityAndFlags Priority) const
{
    const FImage& Image = Images[Index];
    return FOdysseyAnimationCookedImageRead(Blocks, Image.Offset, Image.ByteSize, Priority);
}

void
FOdysseyAnimationCookedImages::Serialize(FArchive& Ar, UObject* Owner)
{
    // By name, as a texture does: the value of a pixel format is not stable between engine versions.
    const bool bIsLoading = Ar.IsLoading();
    FString PixelFormatName = GetPixelFormatString(PixelFormat);
    Ar << PixelFormatName;
    if (bIsLoading)
    {
        PixelFormat = GetPixelFormatFromString(*PixelFormatName);
    }

    Ar << NumMips;
    Ar << Images;
    Blocks.Serialize(Ar, Owner);

    const bool bHasUnknownFormat = bIsLoading && PixelFormat == PF_Unknown && !Images.IsEmpty();
    if (bHasUnknownFormat)
    {
        const FString OwnerPath = GetPathNameSafe(Owner);
        UE_LOGF(LogOdysseyAnimation, Error, "%ls: the cooked images have the unknown pixel format %ls; no image is kept.", *OwnerPath, *PixelFormatName);
        Images.Empty();
    }
}
