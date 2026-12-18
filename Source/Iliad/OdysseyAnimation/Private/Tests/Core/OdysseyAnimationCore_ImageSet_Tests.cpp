// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UObject/Package.h"

#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationImageSet.h"
#include "OdysseyAnimationRunChanges.h"
#include "OdysseyAnimationRunTable.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingCompositionEntry.h"

#include "Tests/OdysseyAnimationTestUtils.h"

/** An image set tells which runs of frames still show their saved image, trusts loaded images, and keeps dirty the images it cannot render. */
namespace Odyssey::AnimationImageSetTests
{
/** The width and the height of the images of the tests, in pixels. */
inline constexpr int32 ImageWidth = 2;
inline constexpr int32 ImageHeight = 2;

/** A source of cells shown one after the other, each rendered from one node the test revises. */
class FCellSource : public IOdysseyRenderingAbility
{
public:
    /** Creates a source of one cell per exposure, starting at frame 0. */
    explicit FCellSource(const TConstArrayView<int32> InExposures)
        : Exposures(InExposures)
    {
        CellIds.Reserve(Exposures.Num());
        Revisions.Reserve(Exposures.Num());
        for (int32 CellIndex = 0; CellIndex < Exposures.Num(); CellIndex++)
        {
            const FGuid CellId = FGuid::NewGuid();
            CellIds.Add(CellId);
            Revisions.Add(1);
        }
    }

    /** Gives a cell a revision it never had, as an edit of its content does. */
    void Revise(const int32 CellIndex)
    {
        Revisions[CellIndex]++;
    }

    /** Changes the number of frames showing a cell. */
    void SetExposure(const int32 CellIndex, const int32 Exposure)
    {
        Exposures[CellIndex] = Exposure;
    }

    /** Returns the entry of the cell shown at a frame; nothing outside the frames. */
    virtual TArray<FOdysseyRenderingCompositionEntry> GetRenderingComposition(EOdysseyRenderingType iRenderType, int iFrameIndex) const override
    {
        int32 CellEnd = 0;
        for (int32 CellIndex = 0; CellIndex < Exposures.Num(); CellIndex++)
        {
            CellEnd += Exposures[CellIndex];
            if (iFrameIndex < CellEnd)
            {
                const FOdysseyRenderingCompositionEntry Entry(CellIds[CellIndex], Revisions[CellIndex]);
                return {Entry};
            }
        }
        return {};
    }

    /** Returns the rect of an image of ImageWidth x ImageHeight. */
    virtual FIntRect GetDefaultRenderRect() const override
    {
        return FIntRect(0, 0, ImageWidth, ImageHeight);
    }

    /** Returns the frames of the cells, from 0. */
    virtual FInt32Range GetFrameRange() const override
    {
        int32 NumFrames = 0;
        for (const int32 Exposure : Exposures)
        {
            NumFrames += Exposure;
        }
        return FInt32Range::Inclusive(0, NumFrames - 1);
    }

private:
    /** The number of frames showing each cell. */
    TArray<int32> Exposures;

    /** The node each cell is rendered from. */
    TArray<FGuid> CellIds;

    /** The revision of the node of each cell. */
    TArray<uint64> Revisions;
};

/** Returns the opaque pixels of an image of ImageWidth x ImageHeight, all of one color named by a seed. */
TArray<FColor> MakeColors(const uint8 Seed)
{
    TArray<FColor> Pixels;
    Pixels.Init(FColor(Seed, 20, 30, 255), ImageWidth * ImageHeight);
    return Pixels;
}

/** Returns a buffer holding the pixels of MakeColors(), as a render gives them. */
FSharedBuffer MakePixels(const uint8 Seed)
{
    const TArray<FColor> Pixels = MakeColors(Seed);
    const FMemoryView PixelsView = MakeMemoryView(Pixels);
    return FSharedBuffer::Clone(PixelsView);
}

/**
 * Updates the runs of a set as a save does, rendering each run that reuses no image.
 *
 * @param Set The images
 * @param Source The source the runs come from
 * @param PreviousRuns The runs that index the images of Set
 * @param Seeds For each run, the seed of the pixels to render when it reuses no image; 0 for a run left unrendered
 * @return The runs after the update
 */
FOdysseyAnimationRunTable UpdateRuns(FOdysseyAnimationImageSet& Set, const FCellSource& Source, const FOdysseyAnimationRunTable& PreviousRuns, const TConstArrayView<uint8> Seeds)
{
    const FOdysseyAnimationRunChanges Changes = Set.FindChangedRuns(Source, PreviousRuns);
    check(Changes.Runs.Num() == Seeds.Num());

    TArray<FSharedBuffer> RenderedPixels;
    RenderedPixels.SetNum(Seeds.Num());
    for (int32 RunIndex = 0; RunIndex < Seeds.Num(); RunIndex++)
    {
        const bool bIsReused = Changes.Runs[RunIndex].ReusedImageIndex != INDEX_NONE;
        if (!bIsReused && Seeds[RunIndex] != 0)
        {
            RenderedPixels[RunIndex] = MakePixels(Seeds[RunIndex]);
        }
    }

    UPackage* const Owner = GetTransientPackage();
    return Set.UpdateRuns(Owner, Changes, RenderedPixels);
}

/** Checks the status a set gives each run of a source. */
void TestStatuses(FAutomationTestBase& Test, const FOdysseyAnimationImageSet& Set, const FCellSource& Source, const FOdysseyAnimationRunTable& PreviousRuns, const TConstArrayView<EOdysseyAnimationRunImageStatus> Expected)
{
    const FOdysseyAnimationRunChanges Changes = Set.FindChangedRuns(Source, PreviousRuns);
    if (!Test.TestEqual(TEXT("Run count"), Changes.Runs.Num(), Expected.Num()))
    {
        return;
    }

    for (int32 RunIndex = 0; RunIndex < Expected.Num(); RunIndex++)
    {
        const FString Label = FString::Printf(TEXT("Status of run %d"), RunIndex);
        const int32 Status = static_cast<int32>(Changes.Runs[RunIndex].Status);
        const int32 ExpectedStatus = static_cast<int32>(Expected[RunIndex]);
        Test.TestEqual(Label, Status, ExpectedStatus);
    }
}

/** Returns an image of ImageWidth x ImageHeight whose pixels are those of MakeColors(), but the last, which has the given alpha. */
FOdysseyAnimationImage MakeImage(const uint8 Seed, const uint8 LastAlpha)
{
    TArray<FColor> Pixels = MakeColors(Seed);
    Pixels.Last().A = LastAlpha;
    return Odyssey::AnimationTests::MakeImage(Pixels, FIntPoint(ImageWidth, ImageHeight), EOdysseyAnimationImageState::UpToDate);
}

/** Returns the bytes Serialize() writes for a set. */
TArray<uint8> SaveSet(FOdysseyAnimationImageSet& Set)
{
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes, true);
    Set.Serialize(Writer, nullptr);
    return Bytes;
}

/** Returns the set Serialize() reads from bytes. */
FOdysseyAnimationImageSet LoadSet(const TConstArrayView<uint8> Bytes)
{
    FOdysseyAnimationImageSet Set;
    FMemoryReaderView Reader(Bytes, true);
    Set.Serialize(Reader, nullptr);
    return Set;
}

/** Returns a set as a save then a load leave it: with its images, and without what tells which content renders them. */
FOdysseyAnimationImageSet Reload(FOdysseyAnimationImageSet& Set)
{
    const TArray<uint8> Bytes = SaveSet(Set);
    return LoadSet(Bytes);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetChangesNoImageTest, "Odyssey.Animation.ImageSet.Changes.NewRunHasNoImage", Odyssey::AnimationTests::EditorFlags)
/** The runs of a source no image was saved for are reported without an image. */
bool FOdysseyAnimationImageSetChangesNoImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2, 3});
    const FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    TestStatuses(*this, Set, Source, NoRun, {EOdysseyAnimationRunImageStatus::NoImage, EOdysseyAnimationRunImageStatus::NoImage});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetChangesRevisedTest, "Odyssey.Animation.ImageSet.Changes.RevisedRunDiffers", Odyssey::AnimationTests::EditorFlags)
/** A run whose content was revised since its image was rendered is reported as differing; the other run still matches. */
bool FOdysseyAnimationImageSetChangesRevisedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    Source.Revise(0);
    TestStatuses(*this, Set, Source, Runs, {EOdysseyAnimationRunImageStatus::ReferenceDiffers, EOdysseyAnimationRunImageStatus::Matched});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetChangesNoReferenceTest, "Odyssey.Animation.ImageSet.Changes.LoadedImageHasNoReference", Odyssey::AnimationTests::EditorFlags)
/** Every run of a loaded set is reported with an up to date image nothing vouches for. */
bool FOdysseyAnimationImageSetChangesNoReferenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    Set = Reload(Set);
    TestStatuses(*this, Set, Source, Runs, {EOdysseyAnimationRunImageStatus::NoReference, EOdysseyAnimationRunImageStatus::NoReference});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetInitializeReferencesTest, "Odyssey.Animation.ImageSet.InitializeReferencesFromRuns.ReferencesEachRun", Odyssey::AnimationTests::EditorFlags)
/** Initializing the references makes every run of the unchanged source match its image again. */
bool FOdysseyAnimationImageSetInitializeReferencesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    Set = Reload(Set);
    Set.InitializeReferencesFromRuns(Source, Runs);
    TestStatuses(*this, Set, Source, Runs, {EOdysseyAnimationRunImageStatus::Matched, EOdysseyAnimationRunImageStatus::Matched});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetInitializeReferencesSharedTest, "Odyssey.Animation.ImageSet.InitializeReferencesFromRuns.SharedImageMatchesEachRun", Odyssey::AnimationTests::EditorFlags)
/** Two runs of different contents sharing one image, for they render the same pixels, both match it once the references are initialized. */
bool FOdysseyAnimationImageSetInitializeReferencesSharedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 40});
    const TConstArrayView<FOdysseyAnimationImage> Images = Set.GetImages();
    if (!TestEqual(TEXT("Shared image count"), Images.Num(), 1))
    {
        return false;
    }

    Set = Reload(Set);
    Set.InitializeReferencesFromRuns(Source, Runs);
    TestStatuses(*this, Set, Source, Runs, {EOdysseyAnimationRunImageStatus::Matched, EOdysseyAnimationRunImageStatus::Matched});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetInitializeReferencesRangeTest, "Odyssey.Animation.ImageSet.InitializeReferencesFromRuns.SkipsOtherFrameRange", Odyssey::AnimationTests::EditorFlags)
/** Runs saved for fewer frames than the source has give no reference: no run matches. */
bool FOdysseyAnimationImageSetInitializeReferencesRangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    Set = Reload(Set);
    Source.SetExposure(1, 4);
    Set.InitializeReferencesFromRuns(Source, Runs);
    TestStatuses(*this, Set, Source, Runs, {EOdysseyAnimationRunImageStatus::NoReference, EOdysseyAnimationRunImageStatus::NoReference});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetInitializeReferencesMixedRunTest, "Odyssey.Animation.ImageSet.InitializeReferencesFromRuns.SkipsRunOfSeveralContents", Odyssey::AnimationTests::EditorFlags)
/** A saved run whose frames show several contents gives no reference, while the run showing one content does. */
bool FOdysseyAnimationImageSetInitializeReferencesMixedRunTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FCellSource Source({2, 3, 1});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80, 120});
    Set = Reload(Set);

    // The same six frames, the third now showing the first cell: the saved second run spans two contents.
    Source.SetExposure(0, 3);
    Source.SetExposure(1, 2);
    Set.InitializeReferencesFromRuns(Source, Runs);
    TestStatuses(*this, Set, Source, Runs, {EOdysseyAnimationRunImageStatus::Matched, EOdysseyAnimationRunImageStatus::NoReference, EOdysseyAnimationRunImageStatus::Matched});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetUpdateDirtyTest, "Odyssey.Animation.ImageSet.Update.UnrenderedRunKeepsDirtyImage", Odyssey::AnimationTests::EditorFlags)
/** A revised run left unrendered keeps its previous pixels, in an image that is dirty. */
bool FOdysseyAnimationImageSetUpdateDirtyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    const TConstArrayView<FOdysseyAnimationImage> InitialImages = Set.GetImages();
    const FIoHash FirstHash = InitialImages[0].GetPixelsHash();
    Source.Revise(0);
    const FOdysseyAnimationRunTable UpdatedRuns = UpdateRuns(Set, Source, Runs, {0, 0});
    const TConstArrayView<FOdysseyAnimationRun> UpdatedRunsView = UpdatedRuns.GetRuns();
    const TConstArrayView<FOdysseyAnimationImage> Images = Set.GetImages();
    const bool bHasRuns = TestEqual(TEXT("Run count"), UpdatedRunsView.Num(), 2);
    const bool bHasImages = TestEqual(TEXT("Image count"), Images.Num(), 2);
    if (!bHasRuns || !bHasImages)
    {
        return false;
    }

    const FOdysseyAnimationImage& FirstImage = Images[UpdatedRunsView[0].ImageIndex];
    const FOdysseyAnimationImage& SecondImage = Images[UpdatedRunsView[1].ImageIndex];
    TestTrue(TEXT("The unrendered run keeps its previous pixels"), FirstImage.GetPixelsHash() == FirstHash);
    TestTrue(TEXT("The image of the unrendered run is dirty"), FirstImage.GetState() == EOdysseyAnimationImageState::Dirty);
    TestTrue(TEXT("The image of the unchanged run is up to date"), SecondImage.GetState() == EOdysseyAnimationImageState::UpToDate);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetUpdateDirtyStatusTest, "Odyssey.Animation.ImageSet.Update.DirtyImageIsReportedDirty", Odyssey::AnimationTests::EditorFlags)
/** The run of a dirty image is reported dirty, so that it is rendered when rendering is possible again. */
bool FOdysseyAnimationImageSetUpdateDirtyStatusTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    Source.Revise(0);
    const FOdysseyAnimationRunTable UpdatedRuns = UpdateRuns(Set, Source, Runs, {0, 0});
    TestStatuses(*this, Set, Source, UpdatedRuns, {EOdysseyAnimationRunImageStatus::Dirty, EOdysseyAnimationRunImageStatus::Matched});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetUpdateSharedDirtyTest, "Odyssey.Animation.ImageSet.Update.SharedImageGoesDirtyForEachRun", Odyssey::AnimationTests::EditorFlags)
/** An image two runs share goes dirty for both when one of them is revised and left unrendered. */
bool FOdysseyAnimationImageSetUpdateSharedDirtyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 40});
    Source.Revise(0);
    const FOdysseyAnimationRunTable UpdatedRuns = UpdateRuns(Set, Source, Runs, {0, 0});
    const TConstArrayView<FOdysseyAnimationImage> Images = Set.GetImages();
    if (!TestEqual(TEXT("Shared image count"), Images.Num(), 1))
    {
        return false;
    }

    TestStatuses(*this, Set, Source, UpdatedRuns, {EOdysseyAnimationRunImageStatus::Dirty, EOdysseyAnimationRunImageStatus::Dirty});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetUpdateRenderedTest, "Odyssey.Animation.ImageSet.Update.RenderedDirtyImageIsUpToDate", Odyssey::AnimationTests::EditorFlags)
/** Rendering the run of a dirty image replaces it by an up to date image of the rendered pixels. */
bool FOdysseyAnimationImageSetUpdateRenderedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    Source.Revise(0);
    const FOdysseyAnimationRunTable DirtyRuns = UpdateRuns(Set, Source, Runs, {0, 0});
    const FOdysseyAnimationRunTable RenderedRuns = UpdateRuns(Set, Source, DirtyRuns, {120, 0});
    TestStatuses(*this, Set, Source, RenderedRuns, {EOdysseyAnimationRunImageStatus::Matched, EOdysseyAnimationRunImageStatus::Matched});
    const TConstArrayView<FOdysseyAnimationImage> Images = Set.GetImages();
    if (!TestEqual(TEXT("Image count"), Images.Num(), 2))
    {
        return false;
    }

    const FSharedBuffer ExpectedPixels = MakePixels(120);
    const FSharedBuffer RenderedPixels = Images[0].GetPixels();
    const FMemoryView ExpectedView = ExpectedPixels.GetView();
    const FMemoryView RenderedView = RenderedPixels.GetView();
    const bool bHasRenderedPixels = RenderedView.EqualBytes(ExpectedView);
    TestTrue(TEXT("The first image holds the rendered pixels"), bHasRenderedPixels);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetSerializeUpToDateTest, "Odyssey.Animation.ImageSet.Serialize.KeepsUpToDateImages", Odyssey::AnimationTests::EditorFlags)
/** Images saved by this renderer load up to date. */
bool FOdysseyAnimationImageSetSerializeUpToDateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    UpdateRuns(Set, Source, NoRun, {40, 80});
    const TArray<uint8> Bytes = SaveSet(Set);
    const FOdysseyAnimationImageSet Loaded = LoadSet(Bytes);
    const TConstArrayView<FOdysseyAnimationImage> Images = Loaded.GetImages();
    if (!TestEqual(TEXT("Loaded image count"), Images.Num(), 2))
    {
        return false;
    }

    TestTrue(TEXT("The first loaded image is up to date"), Images[0].GetState() == EOdysseyAnimationImageState::UpToDate);
    TestTrue(TEXT("The second loaded image is up to date"), Images[1].GetState() == EOdysseyAnimationImageState::UpToDate);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetSerializeRendererTest, "Odyssey.Animation.ImageSet.Serialize.OtherRendererMakesImagesDirty", Odyssey::AnimationTests::EditorFlags)
/** Images saved with the revision of another renderer load dirty. */
bool FOdysseyAnimationImageSetSerializeRendererTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    UpdateRuns(Set, Source, NoRun, {40, 80});
    TArray<uint8> Bytes = SaveSet(Set);

    // The save starts with the revision of the renderer: any other value names another renderer.
    Bytes[0] ^= 0xFF;
    const FOdysseyAnimationImageSet Loaded = LoadSet(Bytes);
    const TConstArrayView<FOdysseyAnimationImage> Images = Loaded.GetImages();
    if (!TestEqual(TEXT("Loaded image count"), Images.Num(), 2))
    {
        return false;
    }

    TestTrue(TEXT("The first loaded image is dirty"), Images[0].GetState() == EOdysseyAnimationImageState::Dirty);
    TestTrue(TEXT("The second loaded image is dirty"), Images[1].GetState() == EOdysseyAnimationImageState::Dirty);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageOpaqueTest, "Odyssey.Animation.Image.Alpha.OpaquePixelsHaveNoAlpha", Odyssey::AnimationTests::EditorFlags)
/** An image created from pixels that are all opaque tells it has no alpha. */
bool FOdysseyAnimationImageOpaqueTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FOdysseyAnimationImage Image = MakeImage(40, 255);
    const bool bHasAlpha = Image.HasAlpha();
    TestFalse(TEXT("An opaque image has alpha"), bHasAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageTransparentTest, "Odyssey.Animation.Image.Alpha.OneTransparentPixelHasAlpha", Odyssey::AnimationTests::EditorFlags)
/** An image created from pixels whose last one alone is not opaque tells it has alpha. */
bool FOdysseyAnimationImageTransparentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FOdysseyAnimationImage Image = MakeImage(40, 254);
    const bool bHasAlpha = Image.HasAlpha();
    TestTrue(TEXT("An image with a transparent pixel has alpha"), bHasAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSerializeAlphaTest, "Odyssey.Animation.Image.Serialize.LoadedAlphaIsTheSavedOne", Odyssey::AnimationTests::EditorFlags)
/** A loaded image has the alpha it was saved with, not one found again from its pixels: opaque pixels saved as having alpha load with alpha. */
bool FOdysseyAnimationImageSerializeAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FOdysseyAnimationImage OpaqueImage = MakeImage(40, 255);
    const TArray<FColor> OpaquePixels = MakeColors(40);
    const TOptional<FOdysseyAnimationImage> LoadedImageOrUnset = Odyssey::AnimationTests::MakeOpaqueImageSavedWithAlpha(*this, OpaquePixels, FIntPoint(ImageWidth, ImageHeight));
    if (!LoadedImageOrUnset.IsSet())
    {
        return false;
    }

    const FOdysseyAnimationImage& LoadedImage = *LoadedImageOrUnset;
    const bool bHasOpaquePixels = LoadedImage.HasSamePixelsAs(OpaqueImage);
    if (!TestTrue(TEXT("The loaded image holds the opaque pixels"), bHasOpaquePixels))
    {
        return false;
    }

    const bool bHasAlpha = LoadedImage.HasAlpha();
    TestTrue(TEXT("Opaque pixels saved as having alpha load with alpha"), bHasAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetUpdateAlphaTest, "Odyssey.Animation.ImageSet.Update.RenderedImageTellsItsAlpha", Odyssey::AnimationTests::EditorFlags)
/** The image an update makes from rendered pixels with a transparent pixel tells it has alpha. */
bool FOdysseyAnimationImageSetUpdateAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunChanges Changes = Set.FindChangedRuns(Source, NoRun);
    TArray<FColor> Pixels = MakeColors(40);
    Pixels[0].A = 0;
    const FMemoryView PixelsView = MakeMemoryView(Pixels);
    const FSharedBuffer RenderedPixels = FSharedBuffer::Clone(PixelsView);
    UPackage* const Owner = GetTransientPackage();
    Set.UpdateRuns(Owner, Changes, {RenderedPixels});
    const TConstArrayView<FOdysseyAnimationImage> Images = Set.GetImages();
    if (!TestEqual(TEXT("Image count"), Images.Num(), 1))
    {
        return false;
    }

    const bool bHasAlpha = Images[0].HasAlpha();
    TestTrue(TEXT("The rendered image has alpha"), bHasAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetSerializeAlphaTest, "Odyssey.Animation.ImageSet.Serialize.KeepsAlphaOfEachImage", Odyssey::AnimationTests::EditorFlags)
/** An opaque image and an image with alpha, saved in this order, load as an opaque image and an image with alpha. */
bool FOdysseyAnimationImageSetSerializeAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    FOdysseyAnimationImageSet Set;
    FOdysseyAnimationImage OpaqueImage = MakeImage(40, 255);
    FOdysseyAnimationImage TransparentImage = MakeImage(80, 0);
    Set.AddImage(MoveTemp(OpaqueImage));
    Set.AddImage(MoveTemp(TransparentImage));
    const FOdysseyAnimationImageSet Loaded = Reload(Set);
    const TConstArrayView<FOdysseyAnimationImage> Images = Loaded.GetImages();
    if (!TestEqual(TEXT("Loaded image count"), Images.Num(), 2))
    {
        return false;
    }

    const bool bFirstHasAlpha = Images[0].HasAlpha();
    const bool bSecondHasAlpha = Images[1].HasAlpha();
    TestFalse(TEXT("The loaded opaque image has alpha"), bFirstHasAlpha);
    TestTrue(TEXT("The loaded transparent image has alpha"), bSecondHasAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageSetMarkDirtyTest, "Odyssey.Animation.ImageSet.MarkDirty.EveryRunIsReportedDirty", Odyssey::AnimationTests::EditorFlags)
/** Once every image is made dirty, every run of the unchanged source is reported dirty. */
bool FOdysseyAnimationImageSetMarkDirtyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationImageSetTests;
    const FCellSource Source({2, 3});
    FOdysseyAnimationImageSet Set;
    const FOdysseyAnimationRunTable NoRun;
    const FOdysseyAnimationRunTable Runs = UpdateRuns(Set, Source, NoRun, {40, 80});
    Set.MarkImagesDirty();
    TestStatuses(*this, Set, Source, Runs, {EOdysseyAnimationRunImageStatus::Dirty, EOdysseyAnimationRunImageStatus::Dirty});
    return true;
}
#endif
