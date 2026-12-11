// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "PixelFormat.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/Package.h"

#include "OdysseyAnimationCookedImageDesc.h"
#include "OdysseyAnimationCookedImageRead.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationCooker.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationImageState.h"
#include "OdysseyAnimationRun.h"
#include "OdysseyAnimationRunTable.h"

#include "OdysseyAnimationTestUtils.h"

namespace Odyssey::AnimationCookerTests
{
/** Returns Size.X * Size.Y pixels: red tells the images apart, green the pixels of an image; the first pixel has the given alpha. */
TArray<FColor> MakePixels(const int32 ImageIndex, const FIntPoint Size, const uint8 FirstAlpha)
{
    const int32 NumPixels = Size.X * Size.Y;
    TArray<FColor> Pixels;
    Pixels.Reserve(NumPixels);
    const uint8 Red = static_cast<uint8>(50 * (ImageIndex + 1));
    for (int32 PixelIndex = 0; PixelIndex < NumPixels; PixelIndex++)
    {
        const uint8 Green = static_cast<uint8>(10 * (PixelIndex + 1));
        Pixels.Emplace(Red, Green, 30, 255);
    }
    Pixels[0].A = FirstAlpha;
    return Pixels;
}

/** Returns an image of an animation holding the given pixels. */
FOdysseyAnimationImage MakeImage(const TConstArrayView<FColor> Pixels, const FIntPoint Size, const EOdysseyAnimationImageState State)
{
    UPackage* const Owner = GetTransientPackage();
    const FMemoryView PixelsView = MakeMemoryView(Pixels);
    const FSharedBuffer PixelsBuffer = FSharedBuffer::Clone(PixelsView);
    return FOdysseyAnimationImage::Create(Owner, Size, PixelsBuffer, State);
}

/** Returns up to date images of the given size, each holding MakePixels() of its index. */
TArray<FOdysseyAnimationImage> MakeImages(const int32 NumImages, const FIntPoint Size, const uint8 FirstAlpha)
{
    TArray<FOdysseyAnimationImage> Images;
    Images.Reserve(NumImages);
    for (int32 ImageIndex = 0; ImageIndex < NumImages; ImageIndex++)
    {
        const TArray<FColor> Pixels = MakePixels(ImageIndex, Size, FirstAlpha);
        FOdysseyAnimationImage Image = MakeImage(Pixels, Size, EOdysseyAnimationImageState::UpToDate);
        Images.Add(MoveTemp(Image));
    }
    return Images;
}

/** Returns runs of one frame, one per image and in the same order. */
FOdysseyAnimationRunTable MakeRunTable(const int32 NumImages)
{
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Reserve(NumImages);
    for (int32 ImageIndex = 0; ImageIndex < NumImages; ImageIndex++)
    {
        Runs.Emplace(ImageIndex, 1);
    }
    return FOdysseyAnimationRunTable(0, MoveTemp(Runs));
}

/** Cooks images for a platform, with the given kind of compression and no platform entry. */
TUniquePtr<FOdysseyAnimationCookedImages> Cook(
    const TNotNull<const ITargetPlatform*> Platform,
    const TConstArrayView<FOdysseyAnimationImage> Images,
    const FOdysseyAnimationRunTable& RunTable,
    const TextureCompressionSettings CompressionSettings)
{
    const FOdysseyAnimationCompression Compression = Odyssey::AnimationTests::MakeCompression(CompressionSettings);
    const FOdysseyAnimationCookFormatResolver Resolver(Compression, Odyssey::AnimationTests::NoCompressionEntry, Odyssey::AnimationTests::NoCompressionEntry);
    return FOdysseyAnimationCooker::Cook(TEXTVIEW("TestAnimation"), Images, RunTable, Resolver, Platform);
}

/** Cooks up to date images of the given size for Windows; null, with a test error, without the Windows platform. */
TUniquePtr<FOdysseyAnimationCookedImages> CookForWindows(FAutomationTestBase& Test, const int32 NumImages, const FIntPoint Size, const uint8 FirstAlpha, const TextureCompressionSettings CompressionSettings)
{
    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindWindowsPlatform(Test);
    if (Platform == nullptr)
    {
        return nullptr;
    }

    const TArray<FOdysseyAnimationImage> Images = MakeImages(NumImages, Size, FirstAlpha);
    const FOdysseyAnimationRunTable RunTable = MakeRunTable(NumImages);
    return Cook(Platform, Images, RunTable, CompressionSettings);
}

/** Checks the pixel format of the first cooked image, by name. */
void CheckFirstPixelFormat(FAutomationTestBase& Test, const FOdysseyAnimationCookedImages& CookedImages, const TCHAR* const ExpectedFormatName)
{
    const int32 NumImages = CookedImages.Num();
    if (!Test.TestEqual(TEXT("Number of cooked images"), NumImages, 1))
    {
        return;
    }

    const FOdysseyAnimationCookedImageDesc Desc = CookedImages.GetImageDesc(0);
    const FString FormatName = GetPixelFormatString(Desc.PixelFormat);
    const FString ExpectedFormatNameString(ExpectedFormatName);
    Test.TestEqual(TEXT("Pixel format"), FormatName, ExpectedFormatNameString);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerPixelsTest, "Odyssey.Animation.Cook.Images.UncompressedKeepsPixelsOfEachImage", Odyssey::AnimationTests::EditorFlags)
/** Cooked without compression, the block of the second image holds the pixels of the second image. */
bool FOdysseyAnimationCookerPixelsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const FIntPoint Size(2, 2);
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = CookForWindows(*this, 2, Size, 255, TC_EditorIcon);
    if (!CookedImages.IsValid())
    {
        return false;
    }

    const int32 NumImages = CookedImages->Num();
    if (!TestEqual(TEXT("Number of cooked images"), NumImages, 2))
    {
        return false;
    }

    FOdysseyAnimationCookedImageRead Read = CookedImages->CreateReadRequest(1, AIOP_Normal);
    Read.Wait();
    const FMemoryView Block = Read.GetBlock();
    const TArray<FColor> ExpectedPixels = MakePixels(1, Size, 255);
    const FMemoryView ExpectedBlock = MakeMemoryView(ExpectedPixels);
    const bool bHasExpectedBytes = Block.EqualBytes(ExpectedBlock);
    TestTrue(TEXT("Block of the second image holds its pixels"), bHasExpectedBytes);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerExtentTest, "Odyssey.Animation.Cook.Images.ExtentIsBlockAligned", Odyssey::AnimationTests::EditorFlags)
/** A 5x3 image cooked to a format of 4x4 blocks is stored as 8x4 pixels. */
bool FOdysseyAnimationCookerExtentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = CookForWindows(*this, 1, FIntPoint(5, 3), 255, TC_Default);
    if (!CookedImages.IsValid())
    {
        return false;
    }

    const int32 NumImages = CookedImages->Num();
    if (!TestEqual(TEXT("Number of cooked images"), NumImages, 1))
    {
        return false;
    }

    const FOdysseyAnimationCookedImageDesc Desc = CookedImages->GetImageDesc(0);
    TestEqual(TEXT("Extent"), Desc.Extent, FIntPoint(8, 4));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerOpaqueTest, "Odyssey.Animation.Cook.Images.OpaqueImagesDropAlpha", Odyssey::AnimationTests::EditorFlags)
/** An animation whose pixels are all opaque is cooked on Windows to BC1, which stores no alpha. */
bool FOdysseyAnimationCookerOpaqueTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = CookForWindows(*this, 1, FIntPoint(4, 4), 255, TC_Default);
    if (!CookedImages.IsValid())
    {
        return false;
    }

    CheckFirstPixelFormat(*this, *CookedImages, TEXT("PF_DXT1"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerAlphaTest, "Odyssey.Animation.Cook.Images.OneTransparentPixelKeepsAlpha", Odyssey::AnimationTests::EditorFlags)
/** An animation with one pixel that is not opaque is cooked on Windows to BC3, which stores alpha. */
bool FOdysseyAnimationCookerAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = CookForWindows(*this, 1, FIntPoint(4, 4), 128, TC_Default);
    if (!CookedImages.IsValid())
    {
        return false;
    }

    CheckFirstPixelFormat(*this, *CookedImages, TEXT("PF_DXT5"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerAlphaSharedTest, "Odyssey.Animation.Cook.Images.AlphaOfOneImageAppliesToAll", Odyssey::AnimationTests::EditorFlags)
/** An opaque image is cooked with alpha when another image of its animation has a pixel that is not opaque. */
bool FOdysseyAnimationCookerAlphaSharedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindWindowsPlatform(*this);
    if (Platform == nullptr)
    {
        return false;
    }

    const FIntPoint Size(4, 4);
    const TArray<FColor> OpaquePixels = MakePixels(0, Size, 255);
    const TArray<FColor> TransparentPixels = MakePixels(1, Size, 128);
    TArray<FOdysseyAnimationImage> Images;
    Images.Reserve(3);
    FOdysseyAnimationImage OpaqueImage = MakeImage(OpaquePixels, Size, EOdysseyAnimationImageState::UpToDate);
    FOdysseyAnimationImage TransparentImage = MakeImage(TransparentPixels, Size, EOdysseyAnimationImageState::UpToDate);
    FOdysseyAnimationImage LastOpaqueImage = MakeImage(OpaquePixels, Size, EOdysseyAnimationImageState::UpToDate);
    // The transparent image is neither the first nor the last.
    Images.Add(MoveTemp(OpaqueImage));
    Images.Add(MoveTemp(TransparentImage));
    Images.Add(MoveTemp(LastOpaqueImage));
    const FOdysseyAnimationRunTable RunTable = MakeRunTable(3);
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Cook(Platform, Images, RunTable, TC_Default);

    const int32 NumImages = CookedImages->Num();
    if (!TestEqual(TEXT("Number of cooked images"), NumImages, 3))
    {
        return false;
    }

    const FOdysseyAnimationCookedImageDesc OpaqueDesc = CookedImages->GetImageDesc(0);
    const FString FormatName = GetPixelFormatString(OpaqueDesc.PixelFormat);
    const FString ExpectedFormatName(TEXT("PF_DXT5"));
    TestEqual(TEXT("Pixel format of the opaque image"), FormatName, ExpectedFormatName);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerSavedAlphaTest, "Odyssey.Animation.Cook.Images.AlphaComesFromTheSavedImage", Odyssey::AnimationTests::EditorFlags)
/** The alpha of a cook is the one saved with each image, not one found by reading pixels: an image saved as having alpha keeps it though its pixels are opaque. */
bool FOdysseyAnimationCookerSavedAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const FIntPoint Size(4, 4);
    const TArray<FColor> OpaquePixels = MakePixels(0, Size, 255);
    FOdysseyAnimationImage OpaqueImage = MakeImage(OpaquePixels, Size, EOdysseyAnimationImageState::UpToDate);
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    OpaqueImage.Serialize(Writer, nullptr);

    // A saved image starts with its size, of two int32, and its state, of one byte; whether it has alpha follows.
    const int32 AlphaOffset = 2 * sizeof(int32) + sizeof(uint8);
    if (!TestTrue(TEXT("The saved image is longer than its header"), Bytes.Num() > AlphaOffset))
    {
        return false;
    }

    const int32 SavedAlpha = Bytes[AlphaOffset];
    if (!TestEqual(TEXT("An opaque image is saved without alpha"), SavedAlpha, 0))
    {
        return false;
    }

    Bytes[AlphaOffset] = 1;
    TArray<FOdysseyAnimationImage> Images;
    FOdysseyAnimationImage& LoadedImage = Images.AddDefaulted_GetRef();
    FMemoryReader Reader(Bytes, true);
    LoadedImage.Serialize(Reader, nullptr);
    const FIntPoint LoadedSize = LoadedImage.GetSize();
    TestEqual(TEXT("The changed byte is not one of the size"), LoadedSize, Size);

    const EOdysseyAnimationCookAlpha Alpha = FOdysseyAnimationCooker::FindAlpha(Images);
    TestTrue(TEXT("The cook keeps the alpha the image was saved with"), Alpha == EOdysseyAnimationCookAlpha::Kept);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerStaleTest, "Odyssey.Animation.Cook.Images.StaleImageIsAnError", Odyssey::AnimationTests::EditorFlags)
/** An animation with a stale image is an error, and cooks no image. */
bool FOdysseyAnimationCookerStaleTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindWindowsPlatform(*this);
    if (Platform == nullptr)
    {
        return false;
    }

    AddExpectedError(TEXT("TestAnimation cannot be cooked: its saved images do not show its content"), EAutomationExpectedErrorFlags::Contains, 1);
    const FIntPoint Size(2, 2);
    const TArray<FColor> Pixels = MakePixels(0, Size, 255);
    TArray<FOdysseyAnimationImage> Images;
    FOdysseyAnimationImage StaleImage = MakeImage(Pixels, Size, EOdysseyAnimationImageState::Stale);
    Images.Add(MoveTemp(StaleImage));
    const FOdysseyAnimationRunTable RunTable = MakeRunTable(1);
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Cook(Platform, Images, RunTable, TC_EditorIcon);
    const int32 NumImages = CookedImages->Num();
    TestEqual(TEXT("Number of cooked images"), NumImages, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerNoImageTest, "Odyssey.Animation.Cook.Images.FrameWithoutImageIsAnError", Odyssey::AnimationTests::EditorFlags)
/** An animation with a frame that has no saved image is an error, and cooks no image. */
bool FOdysseyAnimationCookerNoImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindWindowsPlatform(*this);
    if (Platform == nullptr)
    {
        return false;
    }

    AddExpectedError(TEXT("TestAnimation cannot be cooked: some of its frames have no saved image"), EAutomationExpectedErrorFlags::Contains, 1);
    const TArray<FOdysseyAnimationImage> Images = MakeImages(1, FIntPoint(2, 2), 255);
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Emplace(0, 1);
    Runs.Emplace(INDEX_NONE, 1);
    const FOdysseyAnimationRunTable RunTable(0, MoveTemp(Runs));
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Cook(Platform, Images, RunTable, TC_EditorIcon);
    const int32 NumImages = CookedImages->Num();
    TestEqual(TEXT("Number of cooked images"), NumImages, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookerServerTest, "Odyssey.Animation.Cook.Images.ServerHasNoImage", Odyssey::AnimationTests::EditorFlags)
/** A server platform, which takes no texture, gets no cooked image and no error. */
bool FOdysseyAnimationCookerServerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookerTests;

    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindOptionalPlatform(*this, TEXTVIEW("WindowsServer"));
    if (Platform == nullptr)
    {
        return true;
    }

    const TArray<FOdysseyAnimationImage> Images = MakeImages(1, FIntPoint(2, 2), 255);
    const FOdysseyAnimationRunTable RunTable = MakeRunTable(1);
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Cook(Platform, Images, RunTable, TC_Default);
    const int32 NumImages = CookedImages->Num();
    TestEqual(TEXT("Number of cooked images"), NumImages, 0);
    return true;
}
#endif
