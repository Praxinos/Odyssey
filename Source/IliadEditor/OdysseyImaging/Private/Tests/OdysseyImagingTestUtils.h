// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Compression/CompressedBuffer.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/NotNull.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Templates/UniquePtr.h"
#include "Templates/UnrealTemplate.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRasterContent.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"
#include "TileManager/OdysseyTileDiskCacheFile.h"
#include "TileManager/OdysseyTileManager.h"

#include <ULIS>

/**
 * Access to the private members of the tile manager, for the automation tests only. At global scope under this name: the
 * tile manager and its tile writer declare it a friend.
 */
struct FOdysseyTileManagerTestAccess
{
    /** Returns the number of tiles uploaded to the GPU since the session began. */
    static uint64 UploadCount()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const FOdysseyTileManagerStats& Stats = Manager.GetStats();
        return Stats.GetGPUUploadCount();
    }
    /** Sets the budget of the GPU cache itself, in bytes, and waits for the render thread to apply it. */
    static void Budget(uint64 Bytes)
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.GPUCache.SetBudget(Bytes);
        FlushRenderingCommands();
    }
    /** Evicts from memory, with budgets of zero, every tile buffer that may be released. */
    static void EvictCPU()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.Eviction.EvictTiles(0, 0);
    }
    /** Returns the number of atlases of the GPU cache. */
    static int32 AtlasCount()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        return Manager.GPUCache.GetNumAtlasesForTests();
    }
    /** Returns true when every texture of the GPU cache is in a cache atlas. */
    static bool IsCompacted()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        return Manager.GPUCache.IsCompactedForTests();
    }
    /** Returns true when the GPU cache holds the data of a tile at the given tile size and pixel format. */
    static bool IsCached(FOdysseyTileId Id, int32 Size = 32, EPixelFormat Format = PF_R8G8B8A8)
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        TSharedPtr<FOdysseyTileManager::FTile> Tile;
        if (Manager.Table.FindTile(Id, Tile) != EOdysseyTileLookup::Found)
        {
            return false;
        }

        FScopeLock TileLock(&Tile->Mutex);
        const TSharedPtr<FOdysseyTileManager::FTileData> Data = Tile->TileData.IsReady() ? Tile->TileData.Get() : nullptr;
        if (!Data)
        {
            return false;
        }

        const FOdysseyTileGPUCache::FKey Key{Data.Get(), Size, Format};
        return Manager.GPUCache.ContainsForTests(Key);
    }
    /** Tries to start the readback of a tile, when the tile exists. */
    static void Poll(FOdysseyTileManager& Manager, FOdysseyTileId Id)
    {
        TSharedPtr<FOdysseyTileManager::FTile> Tile;
        if (Manager.Table.FindTile(Id, Tile) == EOdysseyTileLookup::Found)
        {
            Manager.Writer.TryStartReadback(Tile);
        }
    }
    /** Moves the tile writer's pending readbacks whose GPU copies are ready to started. */
    static void PollReadbacks()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        Manager.Writer.PollReadbacks();
    }
    /** Returns the number of tiles whose readback has not started. */
    static int64 NumPendingReadbacks()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        return Manager.Writer.GetNumPendingReadbacks();
    }
    /** Returns the number of live slots in the tile table. */
    static int64 NumLiveSlots()
    {
        const FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const FOdysseyTileTable::FSlotCounts SlotCounts = Manager.Table.CountSlots();
        return SlotCounts.NumLiveSlots;
    }
    /** Returns the number of distinct tile data in the store. */
    static int64 UniqueTileDataCount()
    {
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        const FOdysseyTileManager::FTileCounts Counts = Manager.CreateTileCounts();
        return Counts.NumUniqueTileData;
    }
    /**
     * Makes InFile the file the tile buffers are cached to and reloaded from, and returns the file it replaces; first waits
     * until every tile is cached. Game thread only.
     */
    static TUniquePtr<FOdysseyTileDiskCacheFile> ExchangeDiskCacheFile(TUniquePtr<FOdysseyTileDiskCacheFile> InFile)
    {
        check(IsInGameThread());
        FOdysseyTileManager& Manager = FOdysseyTileManager::Get();
        // The tile manager reads this file without a lock: no write of a tile may be in flight when the file changes.
        Manager.WaitUntilAllTilesAreCached();
        // One exchange: GetDiskCacheFile() never sees a null file.
        Swap(Manager.CacheFile, InFile);
        return InFile;
    }
};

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

/** The space in which two channels are compared. */
enum class EStepSpace : uint8
{
    /** The values themselves. */
    Linear,
    /** Their sRGB encoded bytes. */
    SRGBEncoded,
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

/** Returns the difference between two channels, in steps of 1/255 of the given space. */
inline double StepDifference(float Expected, float Actual, EStepSpace Space)
{
    if (Space == EStepSpace::SRGBEncoded)
    {
        const FColor ExpectedByte = FLinearColor(Expected, 0.f, 0.f, 1.f).ToFColorSRGB();
        const FColor ActualByte = FLinearColor(Actual, 0.f, 0.f, 1.f).ToFColorSRGB();
        return FMath::Abs(int32(ExpectedByte.R) - int32(ActualByte.R));
    }
    return FMath::Abs(double(Expected) - double(Actual)) * 255.0;
}

/** Returns the largest difference between the channels of two pixels, in steps; colors are compared in ColorSpace, alpha always in linear steps. */
inline double PixelDifference(FLinearColor Expected, FLinearColor Actual, EStepSpace ColorSpace)
{
    const double Red = StepDifference(Expected.R, Actual.R, ColorSpace);
    const double Green = StepDifference(Expected.G, Actual.G, ColorSpace);
    const double Blue = StepDifference(Expected.B, Actual.B, ColorSpace);
    const double Alpha = StepDifference(Expected.A, Actual.A, EStepSpace::Linear);
    return FMath::Max(FMath::Max3(Red, Green, Blue), Alpha);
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
 * Returns true where the sparse stroke pattern of a seed paints: diagonal stripes of two painted bands out of three, which
 * move with the seed. The other pixels are fully transparent, as a stroke leaves most pixels untouched.
 */
inline bool IsPatternStrokePainted(int32 PixelX, int32 PixelY, int32 Seed)
{
    return (PixelX / 7 + PixelY / 5 + Seed) % 3 != 0;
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

/** Returns the opaque color of the pixel at (X, Y) of the source pattern of a seed, the one MakeSourceTexture() writes. */
inline FColor SourcePatternColor(int32 X, int32 Y, uint8 Seed)
{
    return FColor((X * 7 + Y * 3 + Seed) % 251, (X * 5 + Y * 11 + Seed) % 251, (X + Y * 13 + Seed) % 251, 255);
}

/**
 * Creates a linear RGBA8 transient texture of the source pattern of a seed, SourcePatternColor(), or of transparent pixels
 * when bEmpty is set, and waits until it can be read.
 */
inline TStrongObjectPtr<UTexture2D> MakeSourceTexture(int32 Width, int32 Height, uint8 Seed, bool bEmpty = false)
{
    const FIntPoint Size(Width, Height);
    return CreatePatternTexture(Size, [Seed, bEmpty](int32 PixelX, int32 PixelY) -> FColor
    {
        if (bEmpty)
        {
            return FColor::Transparent;
        }
        return SourcePatternColor(PixelX, PixelY, Seed);
    });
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

/**
 * Compares pixels held in rows of Width pixels with the expected ones, within the rounding of a float round trip.
 * A pixel count that differs, or else the first pixel that differs, is added to the test as an error.
 *
 * @param Test The test receiving the errors.
 * @param What The label prefixed to the errors.
 * @param Expected The expected pixels, which cannot be empty.
 * @param Actual The pixels to check.
 * @param Width The number of pixels of a row, to report the position of a pixel that differs.
 * @return True when every pixel matches.
 */
inline bool ComparePixels(FAutomationTestBase& Test, const TCHAR* What, const TArray<FLinearColor>& Expected, const TArray<FLinearColor>& Actual, int32 Width)
{
    const int32 ExpectedNum = Expected.Num();
    if (Expected.IsEmpty())
    {
        Test.AddError(FString::Printf(TEXT("%s: no expected pixel to compare with"), What));
        return false;
    }

    const int32 ActualNum = Actual.Num();
    const FString CountMessage = FString::Printf(TEXT("%s: pixel count"), What);
    if (!Test.TestEqual(CountMessage, ActualNum, ExpectedNum))
    {
        return false;
    }

    for (int32 Index = 0; Index < ExpectedNum; ++Index)
    {
        const FLinearColor& ExpectedPixel = Expected[Index];
        const FLinearColor& ActualPixel = Actual[Index];
        if (!ActualPixel.Equals(ExpectedPixel, 0.0001f))
        {
            const FString ExpectedText = ExpectedPixel.ToString();
            const FString ActualText = ActualPixel.ToString();
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), What, Index % Width, Index / Width, *ExpectedText, *ActualText));
            return false;
        }
    }
    return true;
}

/** The width and height, in pixels, of the image of the edit session tests, MakeEditSessionImage(). */
inline constexpr int32 EditSessionImageSize = 80;

/**
 * Creates the image of the edit session tests: transactional, RGBA32F, of EditSessionImageSize pixels a side, of opaque pixels
 * whose color depends on their position, spanning 2x2 tiles of 64 pixels.
 */
inline TStrongObjectPtr<UOdysseyTiledImage> MakeEditSessionImage()
{
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>(GetTransientPackage(), NAME_None, RF_Transactional));
    Image->Initialize(64, EOdysseyTiledImageFormat::RGBA32F);
    ::ULIS::FBlock Block(EditSessionImageSize, EditSessionImageSize, ::ULIS::Format_RGBAF);
    for (int32 Y = 0; Y < EditSessionImageSize; ++Y)
    {
        for (int32 X = 0; X < EditSessionImageSize; ++X)
        {
            float* Pixel = reinterpret_cast<float*>(Block.PixelBits(static_cast<uint16>(X), static_cast<uint16>(Y)));
            Pixel[0] = X / float(EditSessionImageSize);
            Pixel[1] = Y / float(EditSessionImageSize);
            Pixel[2] = 0.5f;
            Pixel[3] = 1.0f;
        }
    }
    Odyssey::TiledImage::CopyFromBlock(*Image, Block, FIntRect(0, 0, EditSessionImageSize, EditSessionImageSize), FIntPoint::ZeroValue);
    return Image;
}

/**
 * Returns the pixels MakeEditSessionImage() writes, in rows of EditSessionImageSize pixels, from their specification rather than
 * from a render: the pixel at (X, Y) is (X / EditSessionImageSize, Y / EditSessionImageSize, 0.5, 1).
 */
[[nodiscard]] inline TArray<FLinearColor> MakeEditSessionImagePixels()
{
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(EditSessionImageSize * EditSessionImageSize);
    for (int32 PixelY = 0; PixelY < EditSessionImageSize; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < EditSessionImageSize; ++PixelX)
        {
            Pixels.Emplace(PixelX / float(EditSessionImageSize), PixelY / float(EditSessionImageSize), 0.5f, 1.0f);
        }
    }
    return Pixels;
}

/** Overwrites the pixels of Rect in OutPixels, held in rows of EditSessionImageSize pixels; the others are left as they are. */
inline void FillEditSessionPixels(TArray<FLinearColor>& OutPixels, const FIntRect& Rect, const FLinearColor& Color)
{
    for (int32 PixelY = Rect.Min.Y; PixelY < Rect.Max.Y; ++PixelY)
    {
        for (int32 PixelX = Rect.Min.X; PixelX < Rect.Max.X; ++PixelX)
        {
            OutPixels[PixelY * EditSessionImageSize + PixelX] = Color;
        }
    }
}

/** Renders the tiles of an image of MakeEditSessionImage() and reads them as linear colors; empty, with the reason logged, when they cannot be read. */
inline TArray<FLinearColor> ReadEditSessionImage(const UOdysseyTiledImage& Image)
{
    const FIntPoint CanvasSize(EditSessionImageSize, EditSessionImageSize);
    return Odyssey::ImagingTests::RenderLinearPixels(&Image, CanvasSize);
}

/** Clears an area of the target of a session over an image of MakeEditSessionImage(), as a tool would draw into it. */
inline void ClearEditSessionTarget(FOdysseyRasterEditSession& Session, const FIntRect& Rect)
{
    ::ULIS::FBlock Transparent(EditSessionImageSize, EditSessionImageSize, ::ULIS::Format_RGBAF);
    FMemory::Memzero(Transparent.Bits(), Transparent.BytesTotal());
    Odyssey::TiledImage::CopyBlockToRenderTarget(*Session.GetTarget(), EOdysseyTiledImageFormat::RGBA32F, Transparent, { Rect });
    Session.Invalidate({ Rect });
}

/**
 * Begins a session over the whole of an image of MakeEditSessionImage(), whose alpha the writer owns.
 * @return The session, or null, with the errors added to the test, when it did not begin or is not active.
 */
inline TSharedPtr<FOdysseyRasterEditSession> BeginImageEditSession(FAutomationTestBase& Test, const FGuid& Id, UOdysseyTiledImage& Image)
{
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(Id, Image, FIntPoint(EditSessionImageSize, EditSessionImageSize));
    if (!Test.TestTrue(TEXT("Begin a session"), Session.IsValid()))
    {
        return nullptr;
    }

    const bool bActive = Session->IsActive();
    if (!Test.TestTrue(TEXT("A new session is active"), bActive))
    {
        return nullptr;
    }
    return Session;
}

/** Returns the raw value of a channel, in memory order. */
inline double GetBlockChannelValue(const ::ULIS::FBlock& Block, int32 X, int32 Y, int32 Channel)
{
    const uint8* Pixel = Block.PixelBits(static_cast<uint16>(X), static_cast<uint16>(Y));
    const ::ULIS::eFormat Format = Block.Format();
    if (ULIS_R_FLOATING(Format))
    {
        return reinterpret_cast<const float*>(Pixel)[Channel];
    }
    if (ULIS_R_DEPTH(Format) == 2)
    {
        return reinterpret_cast<const uint16*>(Pixel)[Channel];
    }
    return Pixel[Channel];
}

/** Fills a block with a pattern depending on Seed. Every pixel is opaque enough to be kept in its tile. */
inline TSharedPtr<::ULIS::FBlock> MakePatternBlock(int32 Width, int32 Height, ::ULIS::eFormat Format, int32 Seed)
{
    TSharedPtr<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Width, Height, Format);
    const bool bFloating = ULIS_R_FLOATING(Format) != 0;
    const bool b16Bits = ULIS_R_DEPTH(Format) == 2;
    for (int32 Y = 0; Y < Height; ++Y)
    {
        for (int32 X = 0; X < Width; ++X)
        {
            uint8* Pixel = Block->PixelBits(static_cast<uint16>(X), static_cast<uint16>(Y));
            for (int32 Channel = 0; Channel < 4; ++Channel)
            {
                const int32 Value = 32 + (X * 7 + Y * 13 + Channel * 31 + Seed) % 224;
                if (bFloating)
                {
                    reinterpret_cast<float*>(Pixel)[Channel] = Value / 256.f;
                }
                else if (b16Bits)
                {
                    reinterpret_cast<uint16*>(Pixel)[Channel] = static_cast<uint16>(Value * 256 + (X + Y) % 200);
                }
                else
                {
                    Pixel[Channel] = static_cast<uint8>(Value);
                }
            }
        }
    }
    return Block;
}

/**
 * Checks that Actual, read at ActualOrigin, matches Expected (at ExpectedOrigin) over Size, on the raw values of the four
 * channels, within Tolerance; the first value that differs is added to the test as an error.
 * A null Expected means transparent pixels.
 */
inline bool CheckBlock(FAutomationTestBase& Test, const TCHAR* What, const ::ULIS::FBlock* Actual, FIntPoint ActualOrigin,
    const ::ULIS::FBlock* Expected, FIntPoint ExpectedOrigin, FIntPoint Size, double Tolerance)
{
    if (!Test.TestNotNull(What, Actual))
    {
        return false;
    }
    for (int32 Y = 0; Y < Size.Y; ++Y)
    {
        for (int32 X = 0; X < Size.X; ++X)
        {
            for (int32 Channel = 0; Channel < 4; ++Channel)
            {
                const double ExpectedValue = Expected ? GetBlockChannelValue(*Expected, ExpectedOrigin.X + X, ExpectedOrigin.Y + Y, Channel) : 0.0;
                const double ActualValue = GetBlockChannelValue(*Actual, ActualOrigin.X + X, ActualOrigin.Y + Y, Channel);
                if (FMath::Abs(ActualValue - ExpectedValue) > Tolerance)
                {
                    Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) channel %d: expected %f, got %f"),
                        What, X, Y, Channel, ExpectedValue, ActualValue));
                    return false;
                }
            }
        }
    }
    return true;
}

/** Creates an image without pixels, of 32-pixel tiles of the given format, created without RF_Transactional. */
inline TStrongObjectPtr<UOdysseyTiledImage> MakeEmptyImage(EOdysseyTiledImageFormat Format)
{
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>());
    Image->Initialize(32, Format);
    return Image;
}

/** Returns a compressed buffer whose bytes all equal InValue, which also sets its size: 1024 + InValue * 16 bytes. */
inline FCompressedBuffer CreateFilledCompressedBuffer(int32 InValue)
{
    FUniqueBuffer Raw = FUniqueBuffer::Alloc(1024 + InValue * 16);
    FMemory::Memset(Raw.GetData(), static_cast<uint8>(InValue), Raw.GetSize());
    const FSharedBuffer SharedRaw = Raw.MoveToShared();
    return FCompressedBuffer::Compress(SharedRaw);
}

/**
 * The folder where the tests of the module write files, Saved/Automation/Tmp/OdysseyImagingTests, which exists while this
 * object lives. No test of the module saves a package, so the folder is not mounted as a content root.
 * Declare one sandbox per test: a second one would empty the folder of the first. Declare it before the objects that
 * hold a file, a lock or a process working in the folder, so that they release it before the folder is emptied.
 */
class FTestAssetSandbox
{
public:
    /** Empties the sandbox folder, so that leftovers of a crashed run do no harm, and creates it. */
    FTestAssetSandbox()
    {
        Directory = GetDirectoryPath();
        EmptyDirectory();
        IFileManager& FileManager = IFileManager::Get();
        if (!FileManager.MakeDirectory(*Directory, true))
        {
            UE_LOGF(LogTemp, Warning, "Cannot create the sandbox folder %ls.", *Directory);
        }
    }

    /** Empties the sandbox folder. */
    ~FTestAssetSandbox()
    {
        EmptyDirectory();
    }

    UE_NONCOPYABLE(FTestAssetSandbox);

    /** Returns the full path of the sandbox folder, ending with a slash, whether a sandbox lives or not; creates nothing. */
    [[nodiscard]] static FString GetDirectoryPath()
    {
        const FString TransientDir = FPaths::AutomationTransientDir();
        const FString FullDirectory = FPaths::ConvertRelativePathToFull(TransientDir / TEXT("OdysseyImagingTests"));
        return FullDirectory + TEXT("/");
    }

    /** Returns the full path of the sandbox folder, ending with a slash. */
    [[nodiscard]] const FString& GetDirectory() const
    {
        return Directory;
    }

    /**
     * Returns the full path of a file of the sandbox folder with a new unique name; creates no file.
     * @param Extension The extension of the file, with its dot, such as ".dat".
     */
    [[nodiscard]] FString MakeFilePath(FStringView Extension) const
    {
        const FGuid Guid = FGuid::NewGuid();
        const FString Id = Guid.ToString(EGuidFormats::Digits);
        FString FilePath = Directory;
        FilePath.Append(Id);
        FilePath.Append(Extension);
        return FilePath;
    }

    /**
     * Creates a folder in the sandbox folder; logs a warning when it cannot be created.
     * @param Name The name of the folder, without slash.
     * @return The full path of the folder, without ending slash.
     */
    [[nodiscard]] FString MakeSubfolder(FStringView Name) const
    {
        FString Subfolder = Directory;
        Subfolder.Append(Name);
        IFileManager& FileManager = IFileManager::Get();
        if (!FileManager.MakeDirectory(*Subfolder, true))
        {
            UE_LOGF(LogTemp, Warning, "Cannot create the sandbox subfolder %ls.", *Subfolder);
        }

        return Subfolder;
    }

private:
    /**
     * Deletes the sandbox folder with its files and folders, read-only files included; logs a warning when one cannot be
     * deleted, as a file still open or a folder still locked.
     */
    void EmptyDirectory() const
    {
        IFileManager& FileManager = IFileManager::Get();
        if (!FileManager.DeleteDirectory(*Directory, false, true))
        {
            UE_LOGF(LogTemp, Warning, "Cannot empty the sandbox folder %ls.", *Directory);
        }
    }

private:
    /** The full path of the sandbox folder, ending with a slash. */
    FString Directory;
};

/** How the disk cache file put in place by FScopedFailingDiskCacheFile fails. */
enum class EDiskCacheFailure : uint8
{
    /** No file exists at its path: every read fails. No tile may be created meanwhile, as its write would create the file. */
    MissingFile,
    /** A directory has its path: every write fails. */
    UnwritableFile,
};

/**
 * While it lives, the tile manager caches its tile buffers in a failing file of the test instead of the session's cache
 * file, which is left untouched. Game thread only.
 */
class FScopedFailingDiskCacheFile
{
public:
    /**
     * Puts in place a cache file that fails as InFailure says, at a new unique path of the sandbox folder of the module.
     * MissingFile creates nothing on disk, not even the sandbox folder, and needs no sandbox. UnwritableFile creates a
     * directory in the sandbox folder.
     *
     * @param InFailure How the cache file fails.
     * @param Sandbox The sandbox of the test, which UnwritableFile needs: declared before this object, it empties its folder
     *     once the failing file is put away. Null for MissingFile.
     */
    explicit FScopedFailingDiskCacheFile(EDiskCacheFailure InFailure, const FTestAssetSandbox* Sandbox = nullptr)
    {
        const FString Directory = FTestAssetSandbox::GetDirectoryPath();
        const FGuid UniqueId = FGuid::NewGuid();
        const FString FileName = UniqueId.ToString(EGuidFormats::Digits) + TEXT(".dat");
        Path = Directory + FileName;

        if (InFailure == EDiskCacheFailure::UnwritableFile)
        {
            if (!Sandbox)
            {
                UE_LOGF(LogTemp, Error, "The unwritable disk cache file %ls needs the sandbox of its test.", *Path);
            }

            // A directory with the name of the file makes every open for writing fail.
            IFileManager& FileManager = IFileManager::Get();
            const bool bDirectoryCreated = FileManager.MakeDirectory(*Path, true);
            if (!bDirectoryCreated)
            {
                UE_LOGF(LogTemp, Error, "Cannot create the folder %ls of the failing disk cache file.", *Path);
            }
        }

        TUniquePtr<FOdysseyTileDiskCacheFile> FailingFile = MakeUnique<FOdysseyTileDiskCacheFile>(Path);
        SessionFile = FOdysseyTileManagerTestAccess::ExchangeDiskCacheFile(MoveTemp(FailingFile));
    }

    /** Puts the cache file of the session back, and removes what the failing file left on disk. */
    ~FScopedFailingDiskCacheFile()
    {
        TUniquePtr<FOdysseyTileDiskCacheFile> FailingFile = FOdysseyTileManagerTestAccess::ExchangeDiskCacheFile(MoveTemp(SessionFile));
        // Closes the failing file, which waits for the buffers still queued to it.
        FailingFile.Reset();

        // A tile whose write failed has no location on disk, so no tile refers to the failing file once it is gone.
        IFileManager& FileManager = IFileManager::Get();
        FileManager.Delete(*Path, false, false, true);
        FileManager.DeleteDirectory(*Path, false, true);
    }

    UE_NONCOPYABLE(FScopedFailingDiskCacheFile);

private:
    /** The path of the failing file. */
    FString Path;
    /** The cache file of the editor session, kept while the failing file replaces it. */
    TUniquePtr<FOdysseyTileDiskCacheFile> SessionFile;
};
}

#endif
