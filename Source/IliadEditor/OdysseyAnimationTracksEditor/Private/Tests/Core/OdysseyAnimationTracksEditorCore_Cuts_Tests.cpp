// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "LevelSequence.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "UObject/GarbageCollection.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineSectionEditorData.h"
#include "Tests/OdysseyAnimationTracksEditorTestUtils.h"

/** Declarations local to the Core tests of the cuts of the timeline sections. */
namespace Odyssey::AnimationTracksEditorCoreCutsTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsEditorDataTest, "Odyssey.Animation.Timeline.Cuts.EditorDataReused",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** A section has no cut editor data until it is asked for, then always gets the same. */
bool FOdysseyAnimationTimelineCutsEditorDataTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    TestNull(TEXT("Section starts without editor data"), Fixture.Section->GetCutChannelEditorData());
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    UOdysseyAnimationTimelineSectionEditorData* const SecondData = Fixture.GetData();
    TestEqual(TEXT("GetOrCreate reuses the same object"), SecondData, Data);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsEditorDataGarbageCollectionTest, "Odyssey.Animation.Timeline.Cuts.EditorDataSurvivesGarbageCollection",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** The cut editor data of a section is kept alive by the section alone: a garbage collection does not destroy it. */
bool FOdysseyAnimationTimelineCutsEditorDataGarbageCollectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* const Data = Fixture.GetData();
    TWeakObjectPtr<UOdysseyAnimationTimelineSectionEditorData> WeakData(Data);
    CollectGarbage(RF_NoFlags);
    const bool bDataAlive = WeakData.IsValid();
    TestTrue(TEXT("The section keeps its editor data alive through garbage collection"), bDataAlive);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsModuleIsEditorOnlyTest, "Odyssey.Animation.Timeline.Cuts.ModuleIsEditorOnly",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** The cut editor data lives in an editor module, which is not cooked. */
bool FOdysseyAnimationTimelineCutsModuleIsEditorOnlyTest::RunTest(const FString& Parameters)
{
    const UClass* const EditorDataClass = UOdysseyAnimationTimelineSectionEditorData::StaticClass();
    const UPackage* const ModulePackage = EditorDataClass->GetOutermost();
    const bool bEditorOnly = ModulePackage->HasAnyPackageFlags(PKG_EditorOnly);
    TestTrue(TEXT("The cut editor data is not cooked"), bEditorOnly);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsChannelModuleIsEditorOnlyTest, "Odyssey.Animation.Timeline.Cuts.ChannelModuleIsEditorOnly",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/**
 * The cut channel struct lives in an editor module, which is not cooked.
 * The section holds its editor data as an object so that the channel stays out of the runtime module:
 * moving the struct to the runtime module fails here, while the test of the editor data class still passes.
 */
bool FOdysseyAnimationTimelineCutsChannelModuleIsEditorOnlyTest::RunTest(const FString& Parameters)
{
    const UScriptStruct* const ChannelStruct = FOdysseyAnimationCutChannel::StaticStruct();
    const UPackage* const ChannelPackage = ChannelStruct->GetOutermost();
    const bool bChannelEditorOnly = ChannelPackage->HasAnyPackageFlags(PKG_EditorOnly);
    TestTrue(TEXT("The cut channel is not cooked"), bChannelEditorOnly);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsBuildTest, "Odyssey.Animation.Timeline.Cuts.Build",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** The cut channel of a section holds one key per cell start, and one for the end of the last cell. */
bool FOdysseyAnimationTimelineCutsBuildTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsDragTest, "Odyssey.Animation.Timeline.Cuts.DragMovesExposures",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** Dragging a cut keeps its key while interactive, then moves the exposure of the cells on both sides of it. */
bool FOdysseyAnimationTimelineCutsDragTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3)) { return false; }
    const TArray<FKeyHandle> Handles = {Channel.GetHandle(1)};
    Channel.SetKeyTimes(Handles, TArray<FFrameNumber>{FFrameNumber(3)});
    Data->UpdateAnimationCutChannel(Handles, EPropertyChangeType::Interactive);
    TestEqual(TEXT("Interactive drag preserves handles"), Channel.GetHandle(1), Handles[0]);
    Data->UpdateAnimationCutChannel(Handles, EPropertyChangeType::ValueSet);
    TestEqual(TEXT("Previous exposure follows the cut"), Fixture.First->GetExposure(), 3);
    TestEqual(TEXT("Following exposure follows the cut"), Fixture.Second->GetExposure(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsDragClampTest, "Odyssey.Animation.Timeline.Cuts.DragClamp",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** A cut dragged past the end of the next cell is clamped so that this cell keeps one frame. */
bool FOdysseyAnimationTimelineCutsDragClampTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3))
    {
        return false;
    }

    const TArray<FKeyHandle> Handles = {Channel.GetHandle(1)};
    Channel.SetKeyTimes(Handles, TArray<FFrameNumber>{FFrameNumber(99)});
    Data->UpdateAnimationCutChannel(Handles, EPropertyChangeType::ValueSet);
    TestEqual(TEXT("Constraints prevent empty cells"), Fixture.Second->GetExposure(), 1);
    TestEqual(TEXT("The previous cell takes the other frames"), Fixture.First->GetExposure(), 4);
    TestEqual(TEXT("Constraints clamp the key time"), Channel.GetTimes()[1], FFrameNumber(4));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsCompositionTest, "Odyssey.Animation.Timeline.Cuts.RebuildOnComposition",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** Editing the exposure of a cell moves the cuts. */
bool FOdysseyAnimationTimelineCutsCompositionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3))
    {
        return false;
    }

    Fixture.First->SetExposure(5);
    TestEqual(TEXT("Composition changes rebuild cuts"), Channel.GetTimes()[1], FFrameNumber(5));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsOffsetTest, "Odyssey.Animation.Timeline.Cuts.RebuildOnOffset",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** Offsetting the start of the animation in its section moves the cuts. */
bool FOdysseyAnimationTimelineCutsOffsetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    Fixture.First->SetExposure(5);
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3))
    {
        return false;
    }

    Fixture.Section->SetStartFrameOffset(1);
    TestEqual(TEXT("Section signature changes rebuild cuts"), Channel.GetTimes()[1], FFrameNumber(4));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsDuplicateTest, "Odyssey.Animation.Timeline.Cuts.Duplicate",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** A duplicated section does not share the editor data of the original: it builds its own cuts. */
bool FOdysseyAnimationTimelineCutsDuplicateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    UMovieScene* const MovieScene = Fixture.Sequence->GetMovieScene();
    UOdysseyAnimationTimelineSection* const NewCopy = DuplicateObject<UOdysseyAnimationTimelineSection>(Fixture.Section.Get(), MovieScene);
    TStrongObjectPtr<UOdysseyAnimationTimelineSection> Copy(NewCopy);
    TestNull(TEXT("Duplication resets the generic editor data reference"), Copy->GetCutChannelEditorData());
    UOdysseyAnimationTimelineSectionEditorData* CopyData = UOdysseyAnimationTimelineSectionEditorData::GetOrCreate(*Copy);
    TestNotEqual(TEXT("Duplicated section owns separate editor data"), CopyData, Data);
    TestEqual(TEXT("Duplicated cuts are reconstructed"), CopyData->GetAnimationCutChannel().GetNumKeys(), 3);
    // Detach the copy from the animation before the copy is released.
    Copy->SetAnimation(nullptr);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsClearTest, "Odyssey.Animation.Timeline.Cuts.ClearAnimation",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/** A section whose animation is removed has no cut, and the edits of its former animation do not bring them back. */
bool FOdysseyAnimationTimelineCutsClearTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3))
    {
        return false;
    }

    Fixture.Section->SetAnimation(nullptr);
    TestEqual(TEXT("Clearing animation clears its cuts"), Channel.GetNumKeys(), 0);
    Fixture.First->SetExposure(6);
    TestEqual(TEXT("Detached animation does not repopulate cuts"), Channel.GetNumKeys(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsEmptyUpdateTest, "Odyssey.Animation.Timeline.Cuts.EmptyUpdateIsIgnored",
    Odyssey::AnimationTracksEditorCoreCutsTests::Flags)

/**
 * An update without key handles, e.g. from an empty selection, does nothing:
 * it neither applies a pending move of a cut to the exposures of the cells, nor rebuilds the cuts from the cells.
 */
bool FOdysseyAnimationTimelineCutsEmptyUpdateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    UOdysseyAnimationTimelineSectionEditorData* const Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3))
    {
        return false;
    }

    // Move the middle cut from frame 2 to frame 3 without applying it: exposures stay 2 and 3, so the cuts no longer match the cells.
    const FKeyHandle MovedHandle = Channel.GetHandle(1);
    const TArray<FKeyHandle> MovedHandles = {MovedHandle};
    const TArray<FFrameNumber> MovedTimes = {FFrameNumber(3)};
    Channel.SetKeyTimes(MovedHandles, MovedTimes);

    // UpdateAnimationCutChannel() must return early: FOdysseyAnimationCutChannel::Update() asserts when given no keys.
    const TArray<FKeyHandle> NoHandles;
    Data->UpdateAnimationCutChannel(NoHandles, EPropertyChangeType::ValueSet);
    const int FirstExposure = Fixture.First->GetExposure();
    TestEqual(TEXT("An empty update does not apply the pending move to the first cell"), FirstExposure, 2);
    const int SecondExposure = Fixture.Second->GetExposure();
    TestEqual(TEXT("An empty update does not apply the pending move to the second cell"), SecondExposure, 3);
    const int32 NumKeys = Channel.GetNumKeys();
    if (!TestEqual(TEXT("An empty update keeps all cuts"), NumKeys, 3))
    {
        return false;
    }

    const TArrayView<const FFrameNumber> Times = Channel.GetTimes();
    TestEqual(TEXT("An empty update does not rebuild the moved cut from the cells"), Times[1], FFrameNumber(3));
    return true;
}
#endif
