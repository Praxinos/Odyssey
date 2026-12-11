// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "PixelFormat.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "RHIResources.h"

#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImageStream.h"
#include "OdysseyAnimationImageTexture.h"

#include "OdysseyAnimationTestUtils.h"

namespace Odyssey::AnimationImageStreamTests
{
/** The size of the test images, in pixels: not square, so that a swap of width and height shows. */
const FIntPoint ImageExtent(4, 2);

/** The number of test images of the tests that fill a stream: more than any capacity a stream may have. */
const int32 NumManyImages = 16;

/** Returns the pixels of the test image at an index: red tells the images apart, green the columns, blue the rows. */
TArray<FColor> MakeImagePixels(const int32 ImageIndex, const FIntPoint Extent)
{
    TArray<FColor> Pixels;
    Pixels.Reserve(Extent.X * Extent.Y);
    const uint8 Red = static_cast<uint8>(10 * (ImageIndex + 1));
    for (int32 Row = 0; Row < Extent.Y; Row++)
    {
        for (int32 Column = 0; Column < Extent.X; Column++)
        {
            const uint8 Green = static_cast<uint8>(10 * (Column + 1));
            const uint8 Blue = static_cast<uint8>(10 * (Row + 1));
            Pixels.Emplace(Red, Green, Blue, 255);
        }
    }
    return Pixels;
}

/** Returns uncompressed cooked images of the given sizes, each holding MakeImagePixels() of its index. */
TUniquePtr<FOdysseyAnimationCookedImages> MakeCookedImages(const TConstArrayView<FIntPoint> Extents)
{
    TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = MakeUnique<FOdysseyAnimationCookedImages>(PF_B8G8R8A8, Extents);
    const int32 NumImages = Extents.Num();
    for (int32 ImageIndex = 0; ImageIndex < NumImages; ImageIndex++)
    {
        // FColor is stored as BGRA8, the format of the block.
        const TArray<FColor> Pixels = MakeImagePixels(ImageIndex, Extents[ImageIndex]);
        const FMemoryView Block = MakeMemoryView(Pixels);
        CookedImages->WriteBlock(ImageIndex, Block);
    }
    return CookedImages;
}

/** Returns uncompressed cooked images of ImageExtent pixels, each holding MakeImagePixels() of its index. */
TUniquePtr<FOdysseyAnimationCookedImages> MakeCookedImages(const int32 NumImages)
{
    TArray<FIntPoint> Extents;
    Extents.Init(ImageExtent, NumImages);
    return MakeCookedImages(Extents);
}

/** Requests the images [0, Num) of a stream, the first shown the soonest. */
void RequestFirstImages(FOdysseyAnimationImageStream& Stream, const int32 Num)
{
    TArray<int32> Requested;
    Requested.Reserve(Num);
    for (int32 ImageIndex = 0; ImageIndex < Num; ImageIndex++)
    {
        Requested.Add(ImageIndex);
    }
    Stream.Request(Requested);
}

/** Returns the pixels of a texture a stream gave, read back from the GPU; empty before the first upload. */
TArray<FColor> ReadTexturePixels(const TSharedRef<const FOdysseyAnimationImageTexture>& ImageTexture, const FIntPoint Extent)
{
    TArray<FColor> Pixels;
    ENQUEUE_RENDER_COMMAND(OdysseyAnimationImageStreamTestRead)(
        [ImageTexture, Extent, &Pixels](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRHITexture* const Texture = ImageTexture->GetTexture_RenderThread();
            if (Texture == nullptr)
            {
                return;
            }

            const FIntRect Rect(FIntPoint::ZeroValue, Extent);
            RHICmdList.ReadSurfaceData(Texture, Rect, Pixels, FReadSurfaceDataFlags());
        });
    FlushRenderingCommands();
    return Pixels;
}

/** Checks that the texture a stream gave shows the test image at an index, of the given size. */
void CheckShowsImage(FAutomationTestBase& Test, const TSharedPtr<const FOdysseyAnimationImageTexture>& ImageTexture, const int32 ImageIndex, const FIntPoint Extent)
{
    const bool bHasTexture = ImageTexture.IsValid();
    if (!Test.TestTrue(TEXT("Stream gave a texture"), bHasTexture))
    {
        return;
    }

    const TSharedRef<const FOdysseyAnimationImageTexture> ImageTextureRef = ImageTexture.ToSharedRef();
    const TArray<FColor> Pixels = ReadTexturePixels(ImageTextureRef, Extent);
    const TArray<FColor> ExpectedPixels = MakeImagePixels(ImageIndex, Extent);
    const int32 NumPixels = Pixels.Num();
    const int32 NumExpectedPixels = ExpectedPixels.Num();
    if (!Test.TestEqual(TEXT("Number of pixels read back"), NumPixels, NumExpectedPixels))
    {
        return;
    }

    for (int32 PixelIndex = 0; PixelIndex < NumPixels; PixelIndex++)
    {
        const FString What = FString::Printf(TEXT("Pixel %d of the texture"), PixelIndex);
        if (!Test.TestEqual(*What, Pixels[PixelIndex], ExpectedPixels[PixelIndex]))
        {
            return;
        }
    }
}

/** Checks that the texture a stream gave shows the test image at an index, of ImageExtent pixels. */
void CheckShowsImage(FAutomationTestBase& Test, const TSharedPtr<const FOdysseyAnimationImageTexture>& ImageTexture, const int32 ImageIndex)
{
    CheckShowsImage(Test, ImageTexture, ImageIndex, ImageExtent);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamAcquireTest, "Odyssey.Animation.Stream.AcquireShowsImage", Odyssey::AnimationTests::EditorFlags)
/** The texture acquired for a requested image shows the pixels of that image, not of the one stored before it. */
bool FOdysseyAnimationImageStreamAcquireTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Requested[] = { 1 };
    Stream.Request(Requested);
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(1, EOdysseyAnimationLateImageBehaviour::Wait);
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, Texture, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamNearestTest, "Odyssey.Animation.Stream.NearestGivesReadImage", Odyssey::AnimationTests::EditorFlags)
/** A reader that does not wait gets the texture of an image whose block is already read. */
bool FOdysseyAnimationImageStreamNearestTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Requested[] = { 1 };
    Stream.Request(Requested);
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(1, EOdysseyAnimationLateImageBehaviour::Nearest);
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, Texture, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamAcquireTwiceTest, "Odyssey.Animation.Stream.AcquireTwiceShowsImage", Odyssey::AnimationTests::EditorFlags)
/** Acquiring again an image already sent to its texture still gives a texture showing it. */
bool FOdysseyAnimationImageStreamAcquireTwiceTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const TSharedPtr<const FOdysseyAnimationImageTexture> FirstTexture = Stream.Acquire(1, EOdysseyAnimationLateImageBehaviour::Wait);
    const TSharedPtr<const FOdysseyAnimationImageTexture> SecondTexture = Stream.Acquire(1, EOdysseyAnimationLateImageBehaviour::Wait);
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, SecondTexture, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamAcquiredLoadedTest, "Odyssey.Animation.Stream.AcquiredImageStaysLoaded", Odyssey::AnimationTests::EditorFlags)
/** An image is still loaded once its block was sent to its texture. */
bool FOdysseyAnimationImageStreamAcquiredLoadedTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(0, EOdysseyAnimationLateImageBehaviour::Wait);
    const bool bIsLoaded = Stream.IsLoaded(0);
    TestTrue(TEXT("Acquired image is loaded"), bIsLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamTwoStreamsTest, "Odyssey.Animation.Stream.TwoStreamsDifferentImages", Odyssey::AnimationTests::EditorFlags)
/** A stream keeps showing its image while another stream over the same animation fills its places with other images. */
bool FOdysseyAnimationImageStreamTwoStreamsTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream FirstStream(*CookedImages);
    FOdysseyAnimationImageStream SecondStream(*CookedImages);
    const int32 Capacity = FirstStream.GetCapacity();
    Odyssey::AnimationImageStreamTests::RequestFirstImages(FirstStream, Capacity);
    const TSharedPtr<const FOdysseyAnimationImageTexture> FirstTexture = FirstStream.Acquire(0, EOdysseyAnimationLateImageBehaviour::Wait);

    // One image more than the places of a stream, none of them the image of the first stream.
    for (int32 ImageIndex = 1; ImageIndex <= Capacity + 1; ImageIndex++)
    {
        const TSharedPtr<const FOdysseyAnimationImageTexture> OtherTexture = SecondStream.Acquire(ImageIndex, EOdysseyAnimationLateImageBehaviour::Wait);
    }
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, FirstTexture, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamOutlivedTest, "Odyssey.Animation.Stream.TextureOutlivesStream", Odyssey::AnimationTests::EditorFlags)
/** An acquired texture keeps showing its image after its stream is destroyed. */
bool FOdysseyAnimationImageStreamOutlivedTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    TSharedPtr<const FOdysseyAnimationImageTexture> Texture;
    {
        FOdysseyAnimationImageStream Stream(*CookedImages);
        Texture = Stream.Acquire(1, EOdysseyAnimationLateImageBehaviour::Wait);
    }
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, Texture, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamEvictionTest, "Odyssey.Animation.Stream.RingEviction", Odyssey::AnimationTests::EditorFlags)
/** An image that leaves the requested window is no longer held by the stream. */
bool FOdysseyAnimationImageStreamEvictionTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 FirstWindow[] = { 0 };
    Stream.Request(FirstWindow);
    const bool bWasLoaded = Stream.IsLoaded(0);
    if (!TestTrue(TEXT("First image is loaded while requested"), bWasLoaded))
    {
        return false;
    }

    const int32 SecondWindow[] = { 1 };
    Stream.Request(SecondWindow);
    const bool bIsLoaded = Stream.IsLoaded(0);
    TestFalse(TEXT("First image is loaded after leaving the window"), bIsLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamOverlapTest, "Odyssey.Animation.Stream.OverlappingRequestMovesWindow", Odyssey::AnimationTests::EditorFlags)
/** A request sharing an image with the previous one holds exactly its own images. */
bool FOdysseyAnimationImageStreamOverlapTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(3);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 FirstWindow[] = { 0, 1 };
    Stream.Request(FirstWindow);
    const int32 SecondWindow[] = { 1, 2 };
    Stream.Request(SecondWindow);
    const bool bIsLeftLoaded = Stream.IsLoaded(0);
    const bool bIsSharedLoaded = Stream.IsLoaded(1);
    const bool bIsNewLoaded = Stream.IsLoaded(2);
    TestFalse(TEXT("Image of the first request only is loaded"), bIsLeftLoaded);
    TestTrue(TEXT("Image of both requests is loaded"), bIsSharedLoaded);
    TestTrue(TEXT("Image of the second request only is loaded"), bIsNewLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamCapacityTest, "Odyssey.Animation.Stream.RequestPastCapacityIsIgnored", Odyssey::AnimationTests::EditorFlags)
/** A request of one image more than the capacity does not load the last image. */
bool FOdysseyAnimationImageStreamCapacityTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Capacity = Stream.GetCapacity();
    if (!TestTrue(TEXT("Test has more images than the capacity"), Capacity < NumImages))
    {
        return false;
    }

    Odyssey::AnimationImageStreamTests::RequestFirstImages(Stream, Capacity + 1);
    const bool bIsLastKeptLoaded = Stream.IsLoaded(Capacity - 1);
    const bool bIsExtraLoaded = Stream.IsLoaded(Capacity);
    TestTrue(TEXT("Last image within the capacity is loaded"), bIsLastKeptLoaded);
    TestFalse(TEXT("Image past the capacity is loaded"), bIsExtraLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamDuplicateTest, "Odyssey.Animation.Stream.RepeatedIndexTakesOnePlace", Odyssey::AnimationTests::EditorFlags)
/** An image requested twice takes one place: the request still loads as many distinct images as the capacity. */
bool FOdysseyAnimationImageStreamDuplicateTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Capacity = Stream.GetCapacity();
    TArray<int32> Requested;
    Requested.Reserve(Capacity + 1);
    Requested.Add(0);
    for (int32 ImageIndex = 0; ImageIndex < Capacity; ImageIndex++)
    {
        Requested.Add(ImageIndex);
    }
    Stream.Request(Requested);
    const bool bIsLastLoaded = Stream.IsLoaded(Capacity - 1);
    TestTrue(TEXT("Last distinct image within the capacity is loaded"), bIsLastLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamNoImagePlaceTest, "Odyssey.Animation.Stream.NoImageIndexTakesNoPlace", Odyssey::AnimationTests::EditorFlags)
/** The index of a run without image takes no place: the request still loads as many images as the capacity. */
bool FOdysseyAnimationImageStreamNoImagePlaceTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Capacity = Stream.GetCapacity();
    TArray<int32> Requested;
    Requested.Reserve(Capacity + 1);
    Requested.Add(INDEX_NONE);
    for (int32 ImageIndex = 0; ImageIndex < Capacity; ImageIndex++)
    {
        Requested.Add(ImageIndex);
    }
    Stream.Request(Requested);
    const bool bIsLastLoaded = Stream.IsLoaded(Capacity - 1);
    TestTrue(TEXT("Last image within the capacity is loaded"), bIsLastLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamSeekTest, "Odyssey.Animation.Stream.SeekOutsideWindow", Odyssey::AnimationTests::EditorFlags)
/** Acquiring an image that was not requested, with every place of the stream taken, shows that image. */
bool FOdysseyAnimationImageStreamSeekTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Capacity = Stream.GetCapacity();
    Odyssey::AnimationImageStreamTests::RequestFirstImages(Stream, Capacity);

    const int32 SoughtIndex = NumImages - 1;
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(SoughtIndex, EOdysseyAnimationLateImageBehaviour::Wait);
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, Texture, SoughtIndex);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamSeekReplacesTest, "Odyssey.Animation.Stream.SeekReplacesLastRequested", Odyssey::AnimationTests::EditorFlags)
/** An image acquired without being requested takes the place of the last image of the request, and of no other. */
bool FOdysseyAnimationImageStreamSeekReplacesTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Capacity = Stream.GetCapacity();
    Odyssey::AnimationImageStreamTests::RequestFirstImages(Stream, Capacity);
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(NumImages - 1, EOdysseyAnimationLateImageBehaviour::Wait);

    const bool bIsFirstLoaded = Stream.IsLoaded(0);
    const bool bIsLastLoaded = Stream.IsLoaded(Capacity - 1);
    TestTrue(TEXT("First image of the request is loaded"), bIsFirstLoaded);
    TestFalse(TEXT("Last image of the request is loaded"), bIsLastLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamReorderTest, "Odyssey.Animation.Stream.LaterRequestReordersImages", Odyssey::AnimationTests::EditorFlags)
/** A request that reverses the order of the held images makes the former first image the one a seek replaces. */
bool FOdysseyAnimationImageStreamReorderTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Capacity = Stream.GetCapacity();
    Odyssey::AnimationImageStreamTests::RequestFirstImages(Stream, Capacity);
    TArray<int32> Reversed;
    Reversed.Reserve(Capacity);
    for (int32 ImageIndex = Capacity - 1; ImageIndex >= 0; ImageIndex--)
    {
        Reversed.Add(ImageIndex);
    }
    Stream.Request(Reversed);
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(NumImages - 1, EOdysseyAnimationLateImageBehaviour::Wait);

    const bool bIsFormerFirstLoaded = Stream.IsLoaded(0);
    const bool bIsFormerLastLoaded = Stream.IsLoaded(Capacity - 1);
    TestFalse(TEXT("Image now shown the latest is loaded"), bIsFormerFirstLoaded);
    TestTrue(TEXT("Image now shown the soonest is loaded"), bIsFormerLastLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamRepeatedSeekTest, "Odyssey.Animation.Stream.RepeatedSeeksKeepPreviousImage", Odyssey::AnimationTests::EditorFlags)
/** After more seeks than the stream has places, the image of the previous seek is still held. */
bool FOdysseyAnimationImageStreamRepeatedSeekTest::RunTest(const FString& Parameters)
{
    const int32 NumImages = Odyssey::AnimationImageStreamTests::NumManyImages;
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(NumImages);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Capacity = Stream.GetCapacity();
    Odyssey::AnimationImageStreamTests::RequestFirstImages(Stream, Capacity);

    // Images the request did not name; two seeks more than the places.
    const int32 FirstSoughtIndex = Capacity;
    const int32 LastSoughtIndex = FirstSoughtIndex + Capacity + 1;
    if (!TestTrue(TEXT("Test has enough images"), LastSoughtIndex < NumImages))
    {
        return false;
    }

    for (int32 ImageIndex = FirstSoughtIndex; ImageIndex <= LastSoughtIndex; ImageIndex++)
    {
        const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(ImageIndex, EOdysseyAnimationLateImageBehaviour::Wait);
    }
    const bool bIsPreviousLoaded = Stream.IsLoaded(LastSoughtIndex - 1);
    TestTrue(TEXT("Image of the previous seek is loaded"), bIsPreviousLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamReplaceTest, "Odyssey.Animation.Stream.ReplacedPlaceShowsNewImage", Odyssey::AnimationTests::EditorFlags)
/** An image acquired after the stream dropped the image it showed is drawn with its own pixels. */
bool FOdysseyAnimationImageStreamReplaceTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 FirstWindow[] = { 0 };
    Stream.Request(FirstWindow);
    const TSharedPtr<const FOdysseyAnimationImageTexture> FirstTexture = Stream.Acquire(0, EOdysseyAnimationLateImageBehaviour::Wait);

    const int32 SecondWindow[] = { 1 };
    Stream.Request(SecondWindow);
    const TSharedPtr<const FOdysseyAnimationImageTexture> SecondTexture = Stream.Acquire(1, EOdysseyAnimationLateImageBehaviour::Wait);
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, SecondTexture, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamOtherExtentTest, "Odyssey.Animation.Stream.ReplacedPlaceTakesOtherSize", Odyssey::AnimationTests::EditorFlags)
/** An image of another size than the image its place showed before is drawn whole. */
bool FOdysseyAnimationImageStreamOtherExtentTest::RunTest(const FString& Parameters)
{
    const FIntPoint LargeExtent(8, 4);
    const FIntPoint Extents[] = { Odyssey::AnimationImageStreamTests::ImageExtent, LargeExtent };
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(Extents);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 FirstWindow[] = { 0 };
    Stream.Request(FirstWindow);
    const TSharedPtr<const FOdysseyAnimationImageTexture> FirstTexture = Stream.Acquire(0, EOdysseyAnimationLateImageBehaviour::Wait);

    const int32 SecondWindow[] = { 1 };
    Stream.Request(SecondWindow);
    const TSharedPtr<const FOdysseyAnimationImageTexture> SecondTexture = Stream.Acquire(1, EOdysseyAnimationLateImageBehaviour::Wait);
    Odyssey::AnimationImageStreamTests::CheckShowsImage(*this, SecondTexture, 1, LargeExtent);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamNoImageTest, "Odyssey.Animation.Stream.NoImageIndexHasNoTexture", Odyssey::AnimationTests::EditorFlags)
/** Acquiring the index of a run that has no image gives no texture. */
bool FOdysseyAnimationImageStreamNoImageTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(INDEX_NONE, EOdysseyAnimationLateImageBehaviour::Wait);
    const bool bHasTexture = Texture.IsValid();
    TestFalse(TEXT("Run without image has a texture"), bHasTexture);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamPastImagesTest, "Odyssey.Animation.Stream.IndexPastImagesHasNoTexture", Odyssey::AnimationTests::EditorFlags)
/** Acquiring the index that follows the last image gives no texture. */
bool FOdysseyAnimationImageStreamPastImagesTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const TSharedPtr<const FOdysseyAnimationImageTexture> Texture = Stream.Acquire(2, EOdysseyAnimationLateImageBehaviour::Wait);
    const bool bHasTexture = Texture.IsValid();
    TestFalse(TEXT("Index past the images has a texture"), bHasTexture);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamPastImagesRequestTest, "Odyssey.Animation.Stream.IndexPastImagesIsNotLoaded", Odyssey::AnimationTests::EditorFlags)
/** Requesting the index that follows the last image loads nothing for it. */
bool FOdysseyAnimationImageStreamPastImagesRequestTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    FOdysseyAnimationImageStream Stream(*CookedImages);
    const int32 Requested[] = { 2 };
    Stream.Request(Requested);
    const bool bIsLoaded = Stream.IsLoaded(2);
    TestFalse(TEXT("Index past the images is loaded"), bIsLoaded);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageStreamNoImageLoadedTest, "Odyssey.Animation.Stream.NoImageIndexIsNotLoaded", Odyssey::AnimationTests::EditorFlags)
/** The index of a run without image is not loaded, even in a stream with free places. */
bool FOdysseyAnimationImageStreamNoImageLoadedTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FOdysseyAnimationCookedImages> CookedImages = Odyssey::AnimationImageStreamTests::MakeCookedImages(2);
    const FOdysseyAnimationImageStream Stream(*CookedImages);
    const bool bIsLoaded = Stream.IsLoaded(INDEX_NONE);
    TestFalse(TEXT("Run without image is loaded"), bIsLoaded);
    return true;
}
#endif
