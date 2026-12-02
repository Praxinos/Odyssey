// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/NotNull.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyRasterContent.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"

#include <ULIS>

/** Fixtures shared by the automation tests of the OdysseyImaging module. */
namespace Odyssey::ImagingTests
{
/** A BGRA8 raster content owned by the transient package, and the image holding it. */
struct FTestRasterContent
{
    /** The image property of the content, which the content creates. */
    TObjectPtr<UOdysseyTiledImage> Image;
    /** Keeps the image from the garbage collection, as no UObject references it. */
    TStrongObjectPtr<UOdysseyTiledImage> RootedImage;
    /** The content under test. */
    TSharedPtr<FOdysseyRasterContent> Content;
    /** What the content answers when asked whether its alpha is locked. */
    bool bAlphaLocked = false;
};

/** Returns the BGRA8 pixel of a block. */
inline FColor GetBlockPixel(const ::ULIS::FBlock& Block, FIntPoint Position)
{
    const uint8* Pixel = Block.PixelBits(static_cast<uint16>(Position.X), static_cast<uint16>(Position.Y));
    return FColor(Pixel[2], Pixel[1], Pixel[0], Pixel[3]);
}

/** Sets the BGRA8 pixel of a block. */
inline void SetBlockPixel(::ULIS::FBlock& Block, FIntPoint Position, FColor Color)
{
    uint8* Pixel = Block.PixelBits(static_cast<uint16>(Position.X), static_cast<uint16>(Position.Y));
    Pixel[0] = Color.B;
    Pixel[1] = Color.G;
    Pixel[2] = Color.R;
    Pixel[3] = Color.A;
}

/** Returns a new transparent BGRA8 block. */
inline TSharedRef<::ULIS::FBlock> CreateTransparentBlock(FIntPoint Size)
{
    TSharedRef<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Size.X, Size.Y, ::ULIS::Format_BGRA8);
    uint8* const Bits = Block->Bits();
    const uint64 BytesTotal = Block->BytesTotal();
    FMemory::Memzero(Bits, BytesTotal);
    return Block;
}

/** Returns true when two colors differ by at most one step on each channel, as 8-bit round trips do. */
inline bool IsNearlyEqualColor(FColor Expected, FColor Actual)
{
    const bool bRedNear = FMath::Abs(Expected.R - Actual.R) <= 1;
    const bool bGreenNear = FMath::Abs(Expected.G - Actual.G) <= 1;
    const bool bBlueNear = FMath::Abs(Expected.B - Actual.B) <= 1;
    const bool bAlphaNear = FMath::Abs(Expected.A - Actual.A) <= 1;
    return bRedNear && bGreenNear && bBlueNear && bAlphaNear;
}

/** Returns a deterministic byte of a pattern, from the position of a pixel, a channel and a seed. */
inline uint8 PatternByte(int32 PixelX, int32 PixelY, int32 Channel, int32 Seed)
{
    uint32 Hash = uint32(PixelX) * 73856093u ^ uint32(PixelY) * 19349663u ^ uint32(Channel + 1) * 83492791u ^ uint32(Seed) * 2654435761u;
    Hash ^= Hash >> 13;
    Hash *= 0x5bd1e995u;
    Hash ^= Hash >> 15;
    return static_cast<uint8>(Hash & 0xFF);
}

/**
 * Creates a BGRA8 content of the given size and color encoding, without pixels, whose alpha is locked when the bAlphaLocked
 * member of the returned fixture is set; null, with the reason logged, when it cannot be created.
 */
inline TSharedPtr<FTestRasterContent> CreateRasterContent(FIntPoint Size, EOdysseyBlockEncoding Encoding)
{
    const bool bSRGB = Encoding == EOdysseyBlockEncoding::SRGB;
    TSharedPtr<FTestRasterContent> Test = MakeShared<FTestRasterContent>();
    const TWeakPtr<FTestRasterContent> WeakTest = Test;
    UPackage* const TransientPackage = GetTransientPackage();
    const FGuid ContentId = FGuid::NewGuid();
    Test->Content = MakeShared<FOdysseyRasterContent>(*TransientPackage, ContentId, Test->Image,
        [Size, bSRGB]() -> FOdysseyRasterContent::FDescription
        {
            FOdysseyRasterContent::FDescription Description;
            Description.Size = Size;
            Description.Format = ::ULIS::Format_BGRA8;
            Description.bSRGB = bSRGB;
            return Description;
        },
        [](const TArray<FIntRect>&) -> void
        {
        },
        [WeakTest]() -> bool
        {
            const TSharedPtr<FTestRasterContent> PinnedTest = WeakTest.Pin();
            return PinnedTest && PinnedTest->bAlphaLocked;
        });
    if (!Test->Content->EnsureImage())
    {
        UE_LOGF(LogTemp, Error, "Cannot create the image of a %dx%d test raster content.", Size.X, Size.Y);
        return nullptr;
    }

    Test->RootedImage.Reset(Test->Image);
    return Test;
}

/** Creates a linear BGRA8 content of the given size whose committed pixels are all of one color; null, with the reason logged, when it cannot be created. */
inline TSharedPtr<FTestRasterContent> CreateFilledRasterContent(FIntPoint Size, FColor Color)
{
    TSharedPtr<FTestRasterContent> Test = CreateRasterContent(Size, EOdysseyBlockEncoding::Linear);
    if (!Test)
    {
        return nullptr;
    }

    const TSharedRef<::ULIS::FBlock> Filled = CreateTransparentBlock(Size);
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            SetBlockPixel(*Filled, FIntPoint(PixelX, PixelY), Color);
        }
    }

    if (!Odyssey::TiledImage::SetFromBlock(*Test->Image, *Filled, EOdysseyBlockEncoding::Linear))
    {
        UE_LOGF(LogTemp, Error, "Cannot fill the image of a %dx%d test raster content.", Size.X, Size.Y);
        return nullptr;
    }
    return Test;
}

/** Creates a linear RGBA8 transient texture whose pixel at (X, Y) is GetColor(X, Y), and waits until it can be read. */
inline TStrongObjectPtr<UTexture2D> CreatePatternTexture(FIntPoint Size, TFunctionRef<FColor(int32, int32)> GetColor)
{
    UTexture2D* const NewTexture = UTexture2D::CreateTransient(Size.X, Size.Y, PF_R8G8B8A8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    Texture->SRGB = false;
    FTexturePlatformData* const PlatformData = Texture->GetPlatformData();
    FByteBulkData& BulkData = PlatformData->Mips[0].BulkData;
    uint8* const Bytes = static_cast<uint8*>(BulkData.Lock(LOCK_READ_WRITE));
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            const FColor Pixel = GetColor(PixelX, PixelY);
            const int32 Offset = (PixelY * Size.X + PixelX) * 4;
            Bytes[Offset] = Pixel.R;
            Bytes[Offset + 1] = Pixel.G;
            Bytes[Offset + 2] = Pixel.B;
            Bytes[Offset + 3] = Pixel.A;
        }
    }
    BulkData.Unlock();
    Texture->UpdateResource();
    FlushRenderingCommands();
    return Texture;
}

/** Reads an 8-bit render target as it is stored, without gamma conversion; false, with the reason logged, when it cannot be read. */
inline bool ReadColorPixels(TNotNull<UTextureRenderTarget2D*> Target, TArray<FColor>& OutPixels)
{
    FlushRenderingCommands();
    FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
    if (!Resource)
    {
        UE_LOGF(LogTemp, Error, "Cannot read %ls: it has no resource.", *Target->GetName());
        return false;
    }

    FReadSurfaceDataFlags Flags(RCM_UNorm);
    Flags.SetLinearToGamma(false);
    const bool bRead = Resource->ReadPixels(OutPixels, Flags);
    if (!bRead)
    {
        UE_LOGF(LogTemp, Error, "Cannot read the pixels of %ls.", *Target->GetName());
    }
    return bRead;
}

/** Creates a linear RGBA32F render target in the transient package, cleared to the default clear color. */
inline TStrongObjectPtr<UTextureRenderTarget2D> CreateFloatTarget(FIntPoint Size)
{
    UPackage* const TransientPackage = GetTransientPackage();
    UTextureRenderTarget2D* const NewTarget = NewObject<UTextureRenderTarget2D>(TransientPackage);
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewTarget);
    Target->InitCustomFormat(Size.X, Size.Y, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

/** Reads a render target as linear colors once the rendering commands are done; empty, with the reason logged, when it cannot be read. */
inline TArray<FLinearColor> ReadLinearPixels(TNotNull<UTextureRenderTarget2D*> Target)
{
    FlushRenderingCommands();
    TArray<FLinearColor> Pixels;
    FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
    if (!Resource)
    {
        UE_LOGF(LogTemp, Error, "Cannot read %ls: it has no resource.", *Target->GetName());
        return {};
    }

    // The linear color reader ignores the gamma conversion flag, so the default flags read the stored values.
    if (!Resource->ReadLinearColorPixels(Pixels))
    {
        UE_LOGF(LogTemp, Error, "Cannot read the pixels of %ls.", *Target->GetName());
        return {};
    }
    return Pixels;
}

/** Renders the canvas of an image, from the origin, into a new float target and reads it as linear colors; empty, with the reason logged, when it cannot be read. */
inline TArray<FLinearColor> RenderLinearPixels(TNotNull<const UOdysseyTiledImage*> Image, FIntPoint Size)
{
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = CreateFloatTarget(Size);
    const FIntRect Canvas(FIntPoint::ZeroValue, Size);
    Image->Render(Target.Get(), Canvas, FIntPoint::ZeroValue);
    return ReadLinearPixels(Target.Get());
}
}

#endif
