// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#include "OdysseyAnimationRun.h"
#include "OdysseyAnimationRunTable.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationRunTableTests
{
/** Returns a table starting at frame 10, of a run of two frames showing image 0 then a run of three frames showing image 1. */
FOdysseyAnimationRunTable MakeRunTable()
{
    TArray<FOdysseyAnimationRun> Runs;
    Runs.Emplace(0, 2);
    Runs.Emplace(1, 3);
    return FOdysseyAnimationRunTable(10, MoveTemp(Runs));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableFindRunTest, "Odyssey.Animation.RunTable.FindRun", Odyssey::AnimationEditorTests::Flags)
/** A frame belongs to the run whose exposure covers it, counted from the first frame of the table; a frame outside the runs has none. */
bool FOdysseyAnimationRunTableFindRunTest::RunTest(const FString& Parameters)
{
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationRunTableTests::MakeRunTable();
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
    const FOdysseyAnimationRunTable RunTable = Odyssey::AnimationRunTableTests::MakeRunTable();
    const FInt32Range FrameRange = RunTable.GetFrameRange();
    TestTrue(TEXT("Frames 10 to 14"), FrameRange == FInt32Range::Inclusive(10, 14));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRunTableCookedLoadTest, "Odyssey.Animation.RunTable.CookedLoadFindsRuns", Odyssey::AnimationEditorTests::Flags)
/** A table loaded from unversioned properties, as a cooked package stores them, finds the run of a frame. */
bool FOdysseyAnimationRunTableCookedLoadTest::RunTest(const FString& Parameters)
{
    UScriptStruct* const Struct = FOdysseyAnimationRunTable::StaticStruct();
    FOdysseyAnimationRunTable Saved = Odyssey::AnimationRunTableTests::MakeRunTable();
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
