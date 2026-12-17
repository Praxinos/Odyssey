// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "EditorValidatorSubsystem.h"
#include "HAL/FileManager.h"
#include "LevelSequence.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "MovieScene.h"
#include "ScopedTransaction.h"
#include "UObject/GarbageCollection.h"
#include "UObject/Linker.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineSectionEditorData.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "OdysseyLayerStack.h"
#include "OdysseyAnimationEditorData.h"

namespace Odyssey::AnimationTimelineCutsTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** A section of a 24 fps sequence on frames 0 to 20, showing an animation of one layer of two cells exposed on 2 and 3 frames. */
struct FCutsFixture
{
    /** The sequence holding the section. */
    TStrongObjectPtr<ULevelSequence> Sequence;
    /** The animation the section shows. */
    TStrongObjectPtr<UOdysseyAnimation> Animation;
    /** The section of the sequence, showing the animation. */
    TStrongObjectPtr<UOdysseyAnimationTimelineSection> Section;
    /** The first cell of the animation, exposed on 2 frames. */
    UOdysseyAnimationCell* First = nullptr;
    /** The second cell of the animation, exposed on 3 frames. */
    UOdysseyAnimationCell* Second = nullptr;

    /** Creates the sequence, the animation and the section. */
    FCutsFixture()
    {
        ULevelSequence* const NewSequence = NewObject<ULevelSequence>();
        Sequence.Reset(NewSequence);
        Sequence->Initialize();
        UMovieScene* const MovieScene = Sequence->GetMovieScene();
        MovieScene->SetTickResolutionDirectly(FFrameRate(24, 1));
        UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>();
        Animation.Reset(NewAnimation);
        Animation->Init(16, 16, EOdysseyAnimationFormat::BGRA8, 24.f);
        UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation.Get());
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
        UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
        UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
        First = Layer->AddCell(RasterCellClass);
        Second = Layer->AddCell(RasterCellClass);
        First->SetExposure(2);
        Second->SetExposure(3);
        UOdysseyAnimationTimelineSection* const NewSection = NewObject<UOdysseyAnimationTimelineSection>(MovieScene);
        Section.Reset(NewSection);
        Section->SetRange(TRange<FFrameNumber>(0, 20));
        Section->SetAnimation(Animation.Get());
    }

    /** Returns the editor data of the section, created on the first call. */
    UOdysseyAnimationTimelineSectionEditorData* GetData() const
    {
        return UOdysseyAnimationTimelineSectionEditorData::GetOrCreate(*Section);
    }
};

/**
 * Replaces the editor transaction buffer with a private one for its lifetime,
 * so that a test neither records into the user's undo history nor depends on it.
 */
class FScopedTestTransactionBuffer
{
public:
    /** Installs a new private buffer as the editor transaction buffer. */
    FScopedTestTransactionBuffer()
        : TestBuffer(MakeBuffer())
        , OriginalBuffer(GEditor->Trans.Get())
        , Guard(GEditor->Trans, TestBuffer.Get())
    {
    }

private:
    /** Creates an initialized transaction buffer in the transient package. */
    static UTransBuffer* MakeBuffer()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTransBuffer* Buffer = NewObject<UTransBuffer>(TransientPackage);
        Buffer->Initialize(1024 * 1024);
        return Buffer;
    }

    /** The buffer the editor records into during the test. */
    TStrongObjectPtr<UTransBuffer> TestBuffer;
    /** Keeps the user's buffer alive while it is not referenced by the editor. */
    TStrongObjectPtr<UTransactor> OriginalBuffer;
    /** Swaps GEditor->Trans for TestBuffer and restores the user's buffer on destruction. */
    TGuardValue<TObjectPtr<UTransactor>> Guard;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsEditorDataTest, "Odyssey.Animation.Timeline.Cuts.EditorDataReused",
    Odyssey::AnimationTimelineCutsTests::Flags)

/**
 * A section has no cut editor data until it is asked for, then always gets the same, kept alive by the section alone.
 * The editor data lives in an editor module, which is not cooked.
 */
bool FOdysseyAnimationTimelineCutsEditorDataTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FCutsFixture Fixture;
    TestNull(TEXT("Section starts without editor data"), Fixture.Section->GetCutChannelEditorData());
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    UOdysseyAnimationTimelineSectionEditorData* const SecondData = Fixture.GetData();
    TestEqual(TEXT("GetOrCreate reuses the same object"), SecondData, Data);

    TWeakObjectPtr<UOdysseyAnimationTimelineSectionEditorData> WeakData(Data);
    CollectGarbage(RF_NoFlags);
    TestTrue(TEXT("The section keeps its editor data alive through garbage collection"), WeakData.IsValid());

    TestTrue(TEXT("The cut editor data is not cooked"), UOdysseyAnimationTimelineSectionEditorData::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("The cut channel is not cooked"), FOdysseyAnimationCutChannel::StaticStruct()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsBuildTest, "Odyssey.Animation.Timeline.Cuts.Build",
    Odyssey::AnimationTimelineCutsTests::Flags)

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
    Odyssey::AnimationTimelineCutsTests::Flags)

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
    Odyssey::AnimationTimelineCutsTests::Flags)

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
    Odyssey::AnimationTimelineCutsTests::Flags)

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
    Odyssey::AnimationTimelineCutsTests::Flags)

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsUndoTest, "Odyssey.Animation.Timeline.Cuts.RebuildOnUndo",
    Odyssey::AnimationTimelineCutsTests::Flags)

/** Undoing an exposure edit restores the exposure and moves the cuts back. */
bool FOdysseyAnimationTimelineCutsUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    FCutsFixture Fixture;
    Fixture.First->SetExposure(5);
    UOdysseyAnimationTimelineSectionEditorData* Data = Fixture.GetData();
    FOdysseyAnimationCutChannel& Channel = Data->GetAnimationCutChannel();
    if (!TestEqual(TEXT("Editor data builds all cuts"), Channel.GetNumKeys(), 3))
    {
        return false;
    }

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationEditorDataTests", "EditExposure", "Edit exposure for cut test"));
        Fixture.First->Modify();
        Fixture.First->SetExposure(3);
    }

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the exposure edit"), bUndone))
    {
        return false;
    }

    TestEqual(TEXT("Undo restores exposure"), Fixture.First->GetExposure(), 5);
    TestEqual(TEXT("Undo rebuilds cuts"), Channel.GetTimes()[1], FFrameNumber(5));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTimelineCutsDuplicateTest, "Odyssey.Animation.Timeline.Cuts.Duplicate",
    Odyssey::AnimationTimelineCutsTests::Flags)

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
    Odyssey::AnimationTimelineCutsTests::Flags)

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
    // An update without keys, e.g. from an empty selection, is ignored.
    Data->UpdateAnimationCutChannel({}, EPropertyChangeType::ValueSet);
    TestEqual(TEXT("An empty update leaves no cut"), Channel.GetNumKeys(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataPersistenceTest, "Odyssey.Animation.Timeline.Cuts.Persistence",
    Odyssey::AnimationTimelineCutsTests::Flags)

bool FOdysseyAnimationEditorDataPersistenceTest::RunTest(const FString& Parameters)
{
    FScopedDisableValidateOnSave DisableValidation;
    const FString Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Mount = TEXT("/OdysseyCutDataTest/");
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir() / TEXT("Odyssey-Plugin/Intermediate/OdysseyCutDataTests/"));
    FPackageName::RegisterMountPoint(Mount, Directory + TEXT("/"));
    ON_SCOPE_EXIT { FPackageName::UnRegisterMountPoint(Mount, Directory + TEXT("/")); };
    const FString PackageName = Mount + Id;
    UPackage* Package = CreatePackage(*PackageName);
    TStrongObjectPtr<ULevelSequence> Sequence(NewObject<ULevelSequence>(Package, TEXT("Sequence"), RF_Public | RF_Transactional));
    Sequence->Initialize();
    UOdysseyAnimationTimelineTrack* Track = Sequence->GetMovieScene()->AddTrack<UOdysseyAnimationTimelineTrack>();
    if (!TestNotNull(TEXT("Create sequence track"), Track)) { return false; }
    UOdysseyAnimationTimelineSection* Section = CastChecked<UOdysseyAnimationTimelineSection>(Track->CreateNewSection());
    Section->SetRange(TRange<FFrameNumber>(0, 20));
    Track->AddSection(*Section);
    UOdysseyAnimationTimelineSectionEditorData* Data = UOdysseyAnimationTimelineSectionEditorData::GetOrCreate(*Section);
    TestNotNull(TEXT("Editor data exists before saving"), Data);
    const FString Filename = Directory / (Id + TEXT(".uasset"));
    IFileManager::Get().MakeDirectory(*Directory, true);
    UPackage* LoadedPackage = nullptr;
    ON_SCOPE_EXIT
    {
        if (LoadedPackage) { ResetLoaders(LoadedPackage); }
        ResetLoaders(Package);
        IFileManager::Get().Delete(*Filename);
    };
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public;
    Args.SaveFlags = SAVE_NoError;
    if (!TestTrue(TEXT("Save sequence containing editor data"), UPackage::SavePackage(Package, Sequence.Get(), *Filename, Args))) { return false; }
    Package->Rename(*(PackageName + TEXT("_Original")), nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
    LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
    if (!TestNotNull(TEXT("Reload sequence package"), LoadedPackage)) { return false; }
    ULevelSequence* LoadedSequence = FindObject<ULevelSequence>(LoadedPackage, TEXT("Sequence"));
    if (!TestNotNull(TEXT("Reload sequence"), LoadedSequence)) { return false; }
    const TArray<UMovieSceneTrack*>& Tracks = LoadedSequence->GetMovieScene()->GetTracks();
    if (!TestEqual(TEXT("Sequence track persists"), Tracks.Num(), 1)) { return false; }
    UOdysseyAnimationTimelineSection* LoadedSection = CastChecked<UOdysseyAnimationTimelineSection>(Tracks[0]->GetAllSections()[0]);
    TestNull(TEXT("Editor data is not persisted in the asset"), LoadedSection->GetCutChannelEditorData());
    UOdysseyAnimationTimelineSectionEditorData* LoadedData = UOdysseyAnimationTimelineSectionEditorData::GetOrCreate(*LoadedSection);
    TestNotNull(TEXT("Editor data is recreated after loading"), LoadedData);
    TestEqual(TEXT("Recreated data belongs to the loaded section"), LoadedData->GetOuter(), static_cast<UObject*>(LoadedSection));
    return true;
}
#endif
