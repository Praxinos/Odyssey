// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "DerivedDataCacheKey.h"
#include "Engine/TextureDefines.h"
#include "Interfaces/ITargetPlatform.h"
#include "Interfaces/ITextureFormat.h"
#include "Interfaces/ITextureFormatManagerModule.h"
#include "IO/IoHash.h"
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "PixelFormat.h"
#include "TextureFormatManager.h"
#include "UObject/Package.h"

#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookAlpha.h"
#include "OdysseyAnimationCookFormat.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationImageCompressor.h"
#include "OdysseyAnimationImageState.h"

#include "OdysseyAnimationTestUtils.h"

namespace Odyssey::AnimationImageCompressorTests
{
/** The size of the test image: a multiple of neither 4 nor 6 in width, and not a multiple of 4 in height. */
const FIntPoint ImageSize(10, 6);

/** Returns the color of a pixel of the test image: every pixel differs from its neighbors, in color and in alpha. */
FColor MakeColor(const int32 Column, const int32 Row)
{
    const uint8 Red = static_cast<uint8>(Column * 25);
    const uint8 Green = static_cast<uint8>(Row * 40);
    const uint8 Blue = static_cast<uint8>((Column + Row) * 15);
    const uint8 Alpha = static_cast<uint8>(255 - Column * 10);
    return FColor(Red, Green, Blue, Alpha);
}

/**
 * Returns the test image extended to Extent: outside the image, a pixel has the color of the nearest pixel of the image.
 * With Extent equal to ImageSize, returns the test image.
 */
TArray<FColor> MakePixels(const FIntPoint Extent)
{
    TArray<FColor> Pixels;
    Pixels.Reserve(Extent.X * Extent.Y);
    for (int32 Row = 0; Row < Extent.Y; Row++)
    {
        const int32 ImageRow = FMath::Min(Row, ImageSize.Y - 1);
        for (int32 Column = 0; Column < Extent.X; Column++)
        {
            const int32 ImageColumn = FMath::Min(Column, ImageSize.X - 1);
            const FColor Color = MakeColor(ImageColumn, ImageRow);
            Pixels.Add(Color);
        }
    }
    return Pixels;
}

/** Returns the bytes of pixels. */
FMemoryView MakeView(const TConstArrayView<FColor> Pixels)
{
    const FColor* const Data = Pixels.GetData();
    const uint64 NumBytes = static_cast<uint64>(Pixels.Num()) * sizeof(FColor);
    return MakeMemoryView(Data, NumBytes);
}

/** Returns whether two buffers hold the same bytes; a null buffer equals nothing. */
bool HaveSameBytes(const FSharedBuffer& Left, const FSharedBuffer& Right)
{
    if (Left.IsNull() || Right.IsNull())
    {
        return false;
    }

    const FMemoryView LeftView = Left.GetView();
    const FMemoryView RightView = Right.GetView();
    return LeftView.EqualBytes(RightView);
}

/**
 * Returns the format of an encoder no installed platform resolves to, for an sRGB image that keeps alpha.
 *
 * @param Test The running test
 * @param FormatName The name the encoder knows the format by
 * @param PixelFormat The pixel format the encoder gives for that name, with alpha
 * @param CompressionQuality The quality given to the encoder: the size of ASTC blocks, or -1 for the default
 * @return The format, or an unset optional, with a warning that the test is skipped, when the editor has no such encoder
 */
TOptional<FOdysseyAnimationCookFormat> MakeEncoderFormat(FAutomationTestBase& Test, const FName FormatName, const EPixelFormat PixelFormat, const int32 CompressionQuality)
{
    ITextureFormatManagerModule* const FormatManager = GetTextureFormatManager();
    const ITextureFormat* Encoder = nullptr;
    if (FormatManager != nullptr)
    {
        Encoder = FormatManager->FindTextureFormat(FormatName);
    }

    if (Encoder == nullptr)
    {
        TStringBuilder<128> Message;
        Message << TEXT("SKIPPED: the texture encoder of ") << FormatName << TEXT(" is not installed.");
        const FString MessageString = Message.ToString();
        Test.AddWarning(MessageString);
        return {};
    }

    FOdysseyAnimationCookFormat Format;
    Format.BuildSettings.TextureFormatName = FormatName;
    Format.BuildSettings.BaseTextureFormatName = FormatName;
    Format.BuildSettings.BaseTextureFormat = Encoder;
    Format.BuildSettings.bSRGB = true;
    Format.BuildSettings.MipGenSettings = TMGS_NoMipmaps;
    Format.BuildSettings.CompressionQuality = CompressionQuality;
    Format.PixelFormat = PixelFormat;
    Format.Alpha = EOdysseyAnimationCookAlpha::Kept;
    return Format;
}

/** Says whether two images are expected to share a cache key. */
enum class EExpectedKeys : uint8
{
    /** Both images have the same key. */
    Same,

    /** Each image has its own key. */
    Different
};

/** The text PixelsHash is computed from. */
const FMemoryView PixelsHashSource = MakeMemoryView("OdysseyAnimationImageCompressorTests");

/** The hash standing for the pixels of an image in the tests of the cache key. */
const FIoHash PixelsHash = FIoHash::HashBuffer(PixelsHashSource);

/**
 * Checks whether two images have the same cache key.
 *
 * @param Test The running test
 * @param FirstSize The size of the first image
 * @param FirstFormat The format of the first block, or an unset optional when the test could not resolve it
 * @param SecondSize The size of the second image
 * @param SecondFormat The format of the second block, or an unset optional when the test could not resolve it
 * @param ExpectedKeys Whether the keys are expected to be equal
 * @return False when the check could not run: a format or a key is missing
 */
bool CheckCacheKeys(FAutomationTestBase& Test, const FIntPoint FirstSize, const TOptional<FOdysseyAnimationCookFormat>& FirstFormat, const FIntPoint SecondSize, const TOptional<FOdysseyAnimationCookFormat>& SecondFormat, const EExpectedKeys ExpectedKeys)
{
    if (!FirstFormat.IsSet() || !SecondFormat.IsSet())
    {
        return false;
    }

    const TOptional<UE::DerivedData::FCacheKey> FirstKey = FOdysseyAnimationImageCompressor::CreateCacheKey(PixelsHash, FirstSize, *FirstFormat);
    const TOptional<UE::DerivedData::FCacheKey> SecondKey = FOdysseyAnimationImageCompressor::CreateCacheKey(PixelsHash, SecondSize, *SecondFormat);
    const bool bHasFirstKey = FirstKey.IsSet();
    const bool bHasSecondKey = SecondKey.IsSet();
    Test.TestTrue(TEXT("First key created"), bHasFirstKey);
    Test.TestTrue(TEXT("Second key created"), bHasSecondKey);
    if (!bHasFirstKey || !bHasSecondKey)
    {
        return false;
    }

    const bool bHaveSameKey = *FirstKey == *SecondKey;
    const bool bExpectsSameKey = ExpectedKeys == EExpectedKeys::Same;
    Test.TestEqual(TEXT("Same key"), bHaveSameKey, bExpectsSameKey);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressExtentTest, "Odyssey.Animation.Cook.Compress.ExtentRoundsUpToBlocks", Odyssey::AnimationTests::EditorFlags)
/** A block covers the image rounded up to whole blocks of its pixel format, in each direction. */
bool FOdysseyAnimationCompressExtentTest::RunTest(const FString& Parameters)
{
    const FIntPoint Size(10, 6);
    const FIntPoint BC3Extent = FOdysseyAnimationImageCompressor::GetBlockAlignedExtent(Size, PF_DXT5);
    const FIntPoint AstcExtent = FOdysseyAnimationImageCompressor::GetBlockAlignedExtent(Size, PF_ASTC_6x6);
    const FIntPoint UncompressedExtent = FOdysseyAnimationImageCompressor::GetBlockAlignedExtent(Size, PF_B8G8R8A8);
    TestEqual(TEXT("Blocks of 4x4"), BC3Extent, FIntPoint(12, 8));
    TestEqual(TEXT("Blocks of 6x6"), AstcExtent, FIntPoint(12, 6));
    TestEqual(TEXT("Blocks of 1x1"), UncompressedExtent, FIntPoint(10, 6));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressBC3SizeTest, "Odyssey.Animation.Cook.Compress.BC3BlockFillsExtent", Odyssey::AnimationTests::EditorFlags)
/** A 10x6 image compressed to BC3 gives the 96 bytes of 12x8 pixels: 3x2 blocks of 16 bytes. */
bool FOdysseyAnimationCompressBC3SizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    if (!Format.IsSet())
    {
        return false;
    }

    const TArray<FColor> Pixels = MakePixels(ImageSize);
    const FMemoryView PixelsView = MakeView(Pixels);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, ImageSize, *Format, TEXTVIEW("BC3BlockFillsExtent"));
    const uint64 BlockSize = Block.GetSize();
    TestEqual(TEXT("Block size"), BlockSize, static_cast<uint64>(96));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressAstcSizeTest, "Odyssey.Animation.Cook.Compress.Astc6x6BlockFillsExtent", Odyssey::AnimationTests::EditorFlags)
/** A 10x6 image compressed to ASTC 6x6 gives the 32 bytes of 12x6 pixels: 2x1 blocks of 16 bytes. */
bool FOdysseyAnimationCompressAstcSizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    // The quality 3 gives blocks of 6x6 pixels.
    const TOptional<FOdysseyAnimationCookFormat> Format = MakeEncoderFormat(*this, TEXT("ASTC_RGBA"), PF_ASTC_6x6, 3);
    if (!Format.IsSet())
    {
        return true;
    }

    const TArray<FColor> Pixels = MakePixels(ImageSize);
    const FMemoryView PixelsView = MakeView(Pixels);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, ImageSize, *Format, TEXTVIEW("Astc6x6BlockFillsExtent"));
    const uint64 BlockSize = Block.GetSize();
    TestEqual(TEXT("Block size"), BlockSize, static_cast<uint64>(32));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressEtc2Test, "Odyssey.Animation.Cook.Compress.Etc2BlockFillsExtent", Odyssey::AnimationTests::EditorFlags)
/** An encoder that only takes linear float pixels, as the ETC2 one, compresses a 10x6 image to the 96 bytes of 3x2 blocks. */
bool FOdysseyAnimationCompressEtc2Test::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> Format = MakeEncoderFormat(*this, TEXT("ETC2_RGBA"), PF_ETC2_RGBA, -1);
    if (!Format.IsSet())
    {
        return true;
    }

    const TArray<FColor> Pixels = MakePixels(ImageSize);
    const FMemoryView PixelsView = MakeView(Pixels);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, ImageSize, *Format, TEXTVIEW("Etc2BlockFillsExtent"));
    const uint64 BlockSize = Block.GetSize();
    TestEqual(TEXT("Block size"), BlockSize, static_cast<uint64>(96));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressUncompressedTest, "Odyssey.Animation.Cook.Compress.UncompressedKeepsPixels", Odyssey::AnimationTests::EditorFlags)
/** An uncompressed block is the pixels of the image, without padding. */
bool FOdysseyAnimationCompressUncompressedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_EditorIcon, EOdysseyAnimationCookAlpha::Kept);
    if (!Format.IsSet())
    {
        return false;
    }

    const TArray<FColor> Pixels = MakePixels(ImageSize);
    const FMemoryView PixelsView = MakeView(Pixels);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, ImageSize, *Format, TEXTVIEW("UncompressedKeepsPixels"));
    const bool bIsNull = Block.IsNull();
    if (!TestFalse(TEXT("Block is null"), bIsNull))
    {
        return false;
    }

    const FMemoryView BlockView = Block.GetView();
    const bool bHasSameBytes = BlockView.EqualBytes(PixelsView);
    TestTrue(TEXT("Block equals the pixels"), bHasSameBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressPaddingTest, "Odyssey.Animation.Cook.Compress.PaddingRepeatsBorder", Odyssey::AnimationTests::EditorFlags)
/** The block of a 10x6 image is the block of the 12x8 image that repeats its last column and its last row. */
bool FOdysseyAnimationCompressPaddingTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    if (!Format.IsSet())
    {
        return false;
    }

    const FIntPoint PaddedSize(12, 8);
    const TArray<FColor> Pixels = MakePixels(ImageSize);
    const TArray<FColor> PaddedPixels = MakePixels(PaddedSize);
    const FMemoryView PixelsView = MakeView(Pixels);
    const FMemoryView PaddedPixelsView = MakeView(PaddedPixels);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, ImageSize, *Format, TEXTVIEW("PaddingRepeatsBorder"));
    const FSharedBuffer PaddedBlock = FOdysseyAnimationImageCompressor::CompressPixels(PaddedPixelsView, PaddedSize, *Format, TEXTVIEW("PaddingRepeatsBorder"));
    const bool bHaveSameBytes = HaveSameBytes(Block, PaddedBlock);
    TestTrue(TEXT("Same bytes"), bHaveSameBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressImageTest, "Odyssey.Animation.Cook.Compress.ImageGivesBlockOfItsPixels", Odyssey::AnimationTests::EditorFlags)
/** An image the cache has no block for is compressed to the block of its pixels. */
bool FOdysseyAnimationCompressImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    if (!Format.IsSet())
    {
        return false;
    }

    // Pixels no earlier run compressed: the cache has no block for them.
    const FGuid RunId = FGuid::NewGuid();
    TArray<FColor> Pixels = MakePixels(ImageSize);
    Pixels[0] = FColor(RunId.A);
    Pixels[1] = FColor(RunId.B);
    Pixels[2] = FColor(RunId.C);
    Pixels[3] = FColor(RunId.D);
    const FMemoryView PixelsView = MakeView(Pixels);
    const FSharedBuffer ExpectedBlock = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, ImageSize, *Format, TEXTVIEW("ImageGivesBlockOfItsPixels"));

    UPackage* const Owner = GetTransientPackage();
    const FSharedBuffer ImagePixels = FSharedBuffer::Clone(PixelsView);
    const FOdysseyAnimationImage Image = FOdysseyAnimationImage::Create(Owner, ImageSize, ImagePixels, EOdysseyAnimationImageState::UpToDate);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::Compress(Image, *Format, TEXTVIEW("ImageGivesBlockOfItsPixels"));
    const bool bHaveSameBytes = HaveSameBytes(Block, ExpectedBlock);
    TestTrue(TEXT("Same bytes"), bHaveSameBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressSameKeyTest, "Odyssey.Animation.Cook.Compress.CacheKeyIsStable", Odyssey::AnimationTests::EditorFlags)
/** The same pixels, size and format give the same cache key: a block cached once is found again. */
bool FOdysseyAnimationCompressSameKeyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> FirstFormat = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    const TOptional<FOdysseyAnimationCookFormat> SecondFormat = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    return CheckCacheKeys(*this, ImageSize, FirstFormat, ImageSize, SecondFormat, EExpectedKeys::Same);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressFormatKeyTest, "Odyssey.Animation.Cook.Compress.CacheKeyFollowsFormat", Odyssey::AnimationTests::EditorFlags)
/** The same image has a different cache key in BC3 and in BC7. */
bool FOdysseyAnimationCompressFormatKeyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> BC3Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    const TOptional<FOdysseyAnimationCookFormat> BC7Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_BC7, EOdysseyAnimationCookAlpha::Kept);
    return CheckCacheKeys(*this, ImageSize, BC3Format, ImageSize, BC7Format, EExpectedKeys::Different);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressAlphaKeyTest, "Odyssey.Animation.Cook.Compress.CacheKeyFollowsAlpha", Odyssey::AnimationTests::EditorFlags)
/** The same image has a different cache key with and without alpha, in a format that stores both the same way. */
bool FOdysseyAnimationCompressAlphaKeyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> KeptFormat = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_BC7, EOdysseyAnimationCookAlpha::Kept);
    const TOptional<FOdysseyAnimationCookFormat> DroppedFormat = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_BC7, EOdysseyAnimationCookAlpha::Dropped);
    return CheckCacheKeys(*this, ImageSize, KeptFormat, ImageSize, DroppedFormat, EExpectedKeys::Different);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressSizeKeyTest, "Odyssey.Animation.Cook.Compress.CacheKeyFollowsSize", Odyssey::AnimationTests::EditorFlags)
/** The same bytes read as images of two sizes that cover the same blocks have different cache keys. */
bool FOdysseyAnimationCompressSizeKeyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    // 10x6 and 12x5: 60 pixels each, both covering 12x8.
    const FIntPoint OtherSize(12, 5);
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    return CheckCacheKeys(*this, ImageSize, Format, OtherSize, Format, EExpectedKeys::Different);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressWrongSizeTest, "Odyssey.Animation.Cook.Compress.WrongPixelCountIsAnError", Odyssey::AnimationTests::EditorFlags)
/** Pixels that do not fill the given size give no block, with an error. */
bool FOdysseyAnimationCompressWrongSizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageCompressorTests;

    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    if (!Format.IsSet())
    {
        return false;
    }

    AddExpectedError(TEXT("240 bytes are not a BGRA8 image of 10x7"), EAutomationExpectedErrorFlags::Contains, 1);
    const TArray<FColor> Pixels = MakePixels(ImageSize);
    const FMemoryView PixelsView = MakeView(Pixels);
    const FIntPoint WrongSize(10, 7);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, WrongSize, *Format, TEXTVIEW("WrongPixelCountIsAnError"));
    const bool bIsNull = Block.IsNull();
    TestTrue(TEXT("Block is null"), bIsNull);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCompressEmptySizeTest, "Odyssey.Animation.Cook.Compress.EmptySizeIsAnError", Odyssey::AnimationTests::EditorFlags)
/** An image of no pixel gives no block, with an error. */
bool FOdysseyAnimationCompressEmptySizeTest::RunTest(const FString& Parameters)
{
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept);
    if (!Format.IsSet())
    {
        return false;
    }

    AddExpectedError(TEXT("0 bytes are not a BGRA8 image of 0x0"), EAutomationExpectedErrorFlags::Contains, 1);
    const FIntPoint EmptySize(0, 0);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(FMemoryView(), EmptySize, *Format, TEXTVIEW("EmptySizeIsAnError"));
    const bool bIsNull = Block.IsNull();
    TestTrue(TEXT("Block is null"), bIsNull);
    return true;
}
#endif
