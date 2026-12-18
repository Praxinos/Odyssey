// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#include "OdysseyAnimationRun.h"
#include "OdysseyAnimationRunTable.h"

#include "Tests/OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationEditorCoreRunTableTests
{
/** Returns a table starting at frame 10, of a run of two frames showing image 0 then a run of three frames showing image 1. */
FOdysseyAnimationRunTable MakeRunTable()
{
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Emplace(0, 2);
    Runs.Emplace(1, 3);
    return FOdysseyAnimationRunTable(10, MoveTemp(Runs));
}

/** Returns a table starting at frame 0, of five runs of two frames showing the images 0, 1, 0, 2 and 3. */
FOdysseyAnimationRunTable MakeLongRunTable()
{
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Emplace(0, 2);
    Runs.Emplace(1, 2);
    Runs.Emplace(0, 2);
    Runs.Emplace(2, 2);
    Runs.Emplace(3, 2);
    return FOdysseyAnimationRunTable(0, MoveTemp(Runs));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingForwardTest, "Odyssey.Animation.RunTable.UpcomingImages.Forward", Odyssey::AnimationEditorTests::Flags)
/** A reader going forward shows the image of its frame, then the images of the next runs, each once. */
bool FOdysseyAnimationRunTableUpcomingForwardTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeLongRunTable();
    const FInt32Range ReadRange = FInt32Range::Inclusive(0, 9);
    // Frame 3 is in the run of image 1; the next runs show the images 0 then 2.
    const TArray<int32> Images = RunTable.FindUpcomingImages(3, EOdysseyAnimationReadDirection::Forward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 1, 0, 2 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingBackwardTest, "Odyssey.Animation.RunTable.UpcomingImages.Backward", Odyssey::AnimationEditorTests::Flags)
/** A reader going backward shows the image of its frame, then the images of the previous runs. */
bool FOdysseyAnimationRunTableUpcomingBackwardTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeLongRunTable();
    const FInt32Range ReadRange = FInt32Range::Inclusive(0, 9);
    // Frame 8 is in the run of image 3; the previous runs show the images 2 then 0.
    const TArray<int32> Images = RunTable.FindUpcomingImages(8, EOdysseyAnimationReadDirection::Backward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 3, 2, 0 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingLoopTest, "Odyssey.Animation.RunTable.UpcomingImages.LoopsInReadRange", Odyssey::AnimationEditorTests::Flags)
/** Past the last run of its range, a reader shows the first run of the range, not the run after the range. */
bool FOdysseyAnimationRunTableUpcomingLoopTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeLongRunTable();
    // The runs of the images 1, 0 and 2.
    const FInt32Range ReadRange = FInt32Range::Inclusive(2, 7);
    const TArray<int32> Images = RunTable.FindUpcomingImages(6, EOdysseyAnimationReadDirection::Forward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 2, 1, 0 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingBackwardLoopTest, "Odyssey.Animation.RunTable.UpcomingImages.LoopsBackwardInReadRange", Odyssey::AnimationEditorTests::Flags)
/** Before the first run of its range, a reader going backward shows the last run of the range, not the run before the range. */
bool FOdysseyAnimationRunTableUpcomingBackwardLoopTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeLongRunTable();
    // The runs of the images 1, 0 and 2.
    const FInt32Range ReadRange = FInt32Range::Inclusive(2, 7);
    const TArray<int32> Images = RunTable.FindUpcomingImages(2, EOdysseyAnimationReadDirection::Backward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 1, 2, 0 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingWideRangeTest, "Odyssey.Animation.RunTable.UpcomingImages.RangeWiderThanTable", Odyssey::AnimationEditorTests::Flags)
/** A reader whose range goes past the frames of the table loops over the frames of the table. */
bool FOdysseyAnimationRunTableUpcomingWideRangeTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeLongRunTable();
    const FInt32Range ReadRange = FInt32Range::Inclusive(-5, 20);
    // Frame 8 is in the last run, of image 3; the first runs show the images 0 then 1.
    const TArray<int32> Images = RunTable.FindUpcomingImages(8, EOdysseyAnimationReadDirection::Forward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 3, 0, 1 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingFirstFrameTest, "Odyssey.Animation.RunTable.UpcomingImages.TableNotStartingAtFrameZero", Odyssey::AnimationEditorTests::Flags)
/** The frames of a reader are those of the animation: a table that starts at frame 10 finds the run of frame 12 from there. */
bool FOdysseyAnimationRunTableUpcomingFirstFrameTest::RunTest(const FString& Parameters)
{
    // Frames 10-11 show image 0 and frames 12-14 image 1.
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeRunTable();
    const FInt32Range ReadRange = FInt32Range::Inclusive(10, 14);
    const TArray<int32> Images = RunTable.FindUpcomingImages(12, EOdysseyAnimationReadDirection::Forward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 1, 0 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingFewTest, "Odyssey.Animation.RunTable.UpcomingImages.RangeWithFewImages", Odyssey::AnimationEditorTests::Flags)
/** A range that shows fewer distinct images than asked gives each of them once. */
bool FOdysseyAnimationRunTableUpcomingFewTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeLongRunTable();
    // The runs of the images 0, 1 and 0.
    const FInt32Range ReadRange = FInt32Range::Inclusive(0, 5);
    const TArray<int32> Images = RunTable.FindUpcomingImages(0, EOdysseyAnimationReadDirection::Forward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 0, 1 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingOutsideTest, "Odyssey.Animation.RunTable.UpcomingImages.FrameOutsideTable", Odyssey::AnimationEditorTests::Flags)
/** A reader showing a frame the table does not hold shows no image. */
bool FOdysseyAnimationRunTableUpcomingOutsideTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeLongRunTable();
    const FInt32Range ReadRange = FInt32Range::Inclusive(0, 9);
    const TArray<int32> Images = RunTable.FindUpcomingImages(10, EOdysseyAnimationReadDirection::Forward, ReadRange, 3);
    const int32 NumImages = Images.Num();
    TestEqual(TEXT("Number of upcoming images"), NumImages, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableUpcomingNoImageTest, "Odyssey.Animation.RunTable.UpcomingImages.RunWithoutImage", Odyssey::AnimationEditorTests::Flags)
/** A run that has no image gives none, and the reader goes on to the next run. */
bool FOdysseyAnimationRunTableUpcomingNoImageTest::RunTest(const FString& Parameters)
{
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Emplace(0, 1);
    Runs.Emplace(INDEX_NONE, 1);
    Runs.Emplace(1, 1);
    const FOdysseyAnimationRunTable RunTable(0, MoveTemp(Runs));
    const FInt32Range ReadRange = FInt32Range::Inclusive(0, 2);
    const TArray<int32> Images = RunTable.FindUpcomingImages(0, EOdysseyAnimationReadDirection::Forward, ReadRange, 3);
    const TArray<int32> ExpectedImages = { 0, 1 };
    TestEqual(TEXT("Upcoming images"), Images, ExpectedImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableFindRunTest, "Odyssey.Animation.RunTable.FindRun", Odyssey::AnimationEditorTests::Flags)
/** A frame belongs to the run whose exposure covers it, counted from the first frame of the table; a frame outside the runs has none. */
bool FOdysseyAnimationRunTableFindRunTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeRunTable();
    TestEqual(TEXT("Run of frame 9"), RunTable.FindRun(9), static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("Run of frame 10"), RunTable.FindRun(10), 0);
    TestEqual(TEXT("Run of frame 11"), RunTable.FindRun(11), 0);
    TestEqual(TEXT("Run of frame 12"), RunTable.FindRun(12), 1);
    TestEqual(TEXT("Run of frame 14"), RunTable.FindRun(14), 1);
    TestEqual(TEXT("Run of frame 15"), RunTable.FindRun(15), static_cast<int32>(INDEX_NONE));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableFrameRangeTest, "Odyssey.Animation.RunTable.FrameRange", Odyssey::AnimationEditorTests::Flags)
/** The frame range of a table starts at its first frame and lasts the sum of the exposures of its runs. */
bool FOdysseyAnimationRunTableFrameRangeTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationEditorCoreRunTableTests::MakeRunTable();
    const FInt32Range FrameRange = RunTable.GetFrameRange();
    TestTrue(TEXT("Frames 10 to 14"), FrameRange == FInt32Range::Inclusive(10, 14));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableCookedLoadTest, "Odyssey.Animation.RunTable.CookedLoadFindsRuns", Odyssey::AnimationEditorTests::Flags)
/** A table loaded from unversioned properties, as a cooked package stores them, finds the run of a frame. */
bool FOdysseyAnimationRunTableCookedLoadTest::RunTest(const FString& Parameters)
{
    UScriptStruct* const Struct = FOdysseyAnimationRunTable::StaticStruct();
    FOdysseyAnimationRunTable Saved = Odyssey::AnimationEditorCoreRunTableTests::MakeRunTable();
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes);
    Writer.SetUseUnversionedPropertySerialization(true);
    Struct->SerializeItem(Writer, &Saved, nullptr);

    FOdysseyAnimationRunTable Loaded;
    FMemoryReader Reader(Bytes);
    Reader.SetUseUnversionedPropertySerialization(true);
    Struct->SerializeItem(Reader, &Loaded, nullptr);
    TestEqual(TEXT("Run of frame 9"), Loaded.FindRun(9), static_cast<int32>(INDEX_NONE));
    TestEqual(TEXT("Run of frame 11"), Loaded.FindRun(11), 0);
    TestEqual(TEXT("Run of frame 14"), Loaded.FindRun(14), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableEmptyTest, "Odyssey.Animation.RunTable.EmptyHasNoFrame", Odyssey::AnimationEditorTests::Flags)
/** A table without runs holds no frame. */
bool FOdysseyAnimationRunTableEmptyTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable;
    TestEqual(TEXT("Run of frame 0"), RunTable.FindRun(0), static_cast<int32>(INDEX_NONE));
    const FInt32Range FrameRange = RunTable.GetFrameRange();
    const int32 FirstFrame = FrameRange.GetLowerBoundValue();
    const int32 LastFrame = FrameRange.GetUpperBoundValue();
    TestEqual(TEXT("Frame count"), LastFrame - FirstFrame + 1, 0);
    return true;
}
#endif
