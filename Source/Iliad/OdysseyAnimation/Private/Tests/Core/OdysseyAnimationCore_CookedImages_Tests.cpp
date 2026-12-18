// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "PixelFormat.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#include "OdysseyAnimationCookedImageDesc.h"
#include "OdysseyAnimationCookedImageRead.h"
#include "OdysseyAnimationCookedImages.h"

#include "Tests/OdysseyAnimationTestUtils.h"

namespace Odyssey::AnimationCookedImagesTests
{
/** The bytes of the block of the first test image: 2x1 BGRA8 pixels. */
const uint8 FirstBlock[] = { 1, 2, 3, 4, 5, 6, 7, 8 };

/** The bytes of the block of the second test image: 1x1 BGRA8 pixel. */
const uint8 SecondBlock[] = { 9, 10, 11, 12 };

/** Returns uncompressed cooked images of 2x1 then 1x1 pixels, holding FirstBlock and SecondBlock. */
FOdysseyAnimationCookedImages MakeCookedImages()
{
    const FIntPoint Extents[] = { FIntPoint(2, 1), FIntPoint(1, 1) };
    FOdysseyAnimationCookedImages CookedImages(PF_B8G8R8A8, Extents);
    const FMemoryView FirstView = MakeMemoryView(FirstBlock);
    const FMemoryView SecondView = MakeMemoryView(SecondBlock);
    CookedImages.WriteBlock(0, FirstView);
    CookedImages.WriteBlock(1, SecondView);
    return CookedImages;
}

/** Checks that reading the second image of cooked images gives SecondBlock. */
void CheckSecondBlock(FAutomationTestBase& Test, const FOdysseyAnimationCookedImages& CookedImages)
{
    FOdysseyAnimationCookedImageRead Read = CookedImages.CreateReadRequest(1, AIOP_Normal);
    Read.Wait();
    const bool bIsLoaded = Read.IsLoaded();
    if (!Test.TestTrue(TEXT("Read is loaded"), bIsLoaded))
    {
        return;
    }

    const FMemoryView Block = Read.GetBlock();
    const FMemoryView ExpectedBlock = MakeMemoryView(SecondBlock);
    const bool bHasExpectedBytes = Block.EqualBytes(ExpectedBlock);
    Test.TestTrue(TEXT("Block of the second image"), bHasExpectedBytes);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedImagesReadTest, "Odyssey.Animation.CookedImages.ReadGivesBlockOfImage", Odyssey::AnimationTests::EditorFlags)
/** Reading an image gives its own block, not the block of the image stored before it. */
bool FOdysseyAnimationCookedImagesReadTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationCookedImages CookedImages = Odyssey::AnimationCookedImagesTests::MakeCookedImages();
    Odyssey::AnimationCookedImagesTests::CheckSecondBlock(*this, CookedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedImagesDescTest, "Odyssey.Animation.CookedImages.DescGivesBlockSize", Odyssey::AnimationTests::EditorFlags)
/** The block of a 12x8 BC3 image is 3x2 blocks of 16 bytes. */
bool FOdysseyAnimationCookedImagesDescTest::RunTest(const FString& Parameters)
{
    const FIntPoint Extents[] = { FIntPoint(12, 8) };
    const FOdysseyAnimationCookedImages CookedImages(PF_DXT5, Extents);
    const FOdysseyAnimationCookedImageDesc Desc = CookedImages.GetImageDesc(0);
    TestEqual(TEXT("Block size"), Desc.ByteSize, static_cast<int64>(96));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedImagesSerializeTest, "Odyssey.Animation.CookedImages.SerializeKeepsBlocks", Odyssey::AnimationTests::EditorFlags)
/** Cooked images loaded from an archive give the format, the size and the block of each image they were saved with. */
bool FOdysseyAnimationCookedImagesSerializeTest::RunTest(const FString& Parameters)
{
    FOdysseyAnimationCookedImages Saved = Odyssey::AnimationCookedImagesTests::MakeCookedImages();
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    Saved.Serialize(Writer, nullptr);

    FOdysseyAnimationCookedImages Loaded;
    FMemoryReader Reader(Bytes, true);
    Loaded.Serialize(Reader, nullptr);

    const int32 NumImages = Loaded.Num();
    if (!TestEqual(TEXT("Number of images"), NumImages, 2))
    {
        return false;
    }

    const FOdysseyAnimationCookedImageDesc Desc = Loaded.GetImageDesc(1);
    const FString FormatName = GetPixelFormatString(Desc.PixelFormat);
    const FString ExpectedFormatName(TEXT("PF_B8G8R8A8"));
    TestEqual(TEXT("Pixel format"), FormatName, ExpectedFormatName);
    TestEqual(TEXT("Extent of the second image"), Desc.Extent, FIntPoint(1, 1));
    Odyssey::AnimationCookedImagesTests::CheckSecondBlock(*this, Loaded);
    return true;
}
#endif
