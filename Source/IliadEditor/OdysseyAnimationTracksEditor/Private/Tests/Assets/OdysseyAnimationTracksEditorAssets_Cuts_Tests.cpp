// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "LevelSequence.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineSectionEditorData.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "Tests/OdysseyAnimationTracksEditorTestUtils.h"

/** Declarations local to the Assets tests of the cuts of the timeline sections. */
namespace Odyssey::AnimationTracksEditorAssetsCutsTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataPersistenceTest, "Odyssey.Animation.Timeline.Cuts.Persistence",
    Odyssey::AnimationTracksEditorAssetsCutsTests::Flags)

/** The cut editor data of a section is not saved with its sequence: the reloaded section has none. */
bool FOdysseyAnimationEditorDataPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTimelineCutsTests;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    UPackage* Package = Sandbox.CreatePackage();
    TStrongObjectPtr<ULevelSequence> Sequence(NewObject<ULevelSequence>(Package, TEXT("Sequence"), RF_Public | RF_Transactional));
    Sequence->Initialize();
    UOdysseyAnimationTimelineTrack* Track = Sequence->GetMovieScene()->AddTrack<UOdysseyAnimationTimelineTrack>();
    if (!TestNotNull(TEXT("Create sequence track"), Track)) { return false; }
    UOdysseyAnimationTimelineSection* Section = CastChecked<UOdysseyAnimationTimelineSection>(Track->CreateNewSection());
    Section->SetRange(TRange<FFrameNumber>(0, 20));
    Track->AddSection(*Section);
    UOdysseyAnimationTimelineSectionEditorData* Data = UOdysseyAnimationTimelineSectionEditorData::GetOrCreate(*Section);
    // Without this reference, the absence of editor data after loading would prove nothing.
    UObject* const ReferencedData = Section->GetCutChannelEditorData();
    if (!TestEqual(TEXT("The saved section references its editor data"), ReferencedData, static_cast<UObject*>(Data)))
    {
        return false;
    }

    const bool bSaved = Sandbox.Save(Package, Sequence.Get());
    if (!TestTrue(TEXT("Save sequence containing editor data"), bSaved))
    {
        return false;
    }

    UPackage* const LoadedPackage = Sandbox.LoadFromDisk(Package, TEXT("_Original"));
    if (!TestNotNull(TEXT("Reload sequence package"), LoadedPackage)) { return false; }
    ULevelSequence* LoadedSequence = FindObject<ULevelSequence>(LoadedPackage, TEXT("Sequence"));
    if (!TestNotNull(TEXT("Reload sequence"), LoadedSequence)) { return false; }
    const TArray<UMovieSceneTrack*>& Tracks = LoadedSequence->GetMovieScene()->GetTracks();
    if (!TestEqual(TEXT("Sequence track persists"), Tracks.Num(), 1)) { return false; }
    UOdysseyAnimationTimelineSection* LoadedSection = CastChecked<UOdysseyAnimationTimelineSection>(Tracks[0]->GetAllSections()[0]);
    TestNull(TEXT("Editor data is not persisted in the asset"), LoadedSection->GetCutChannelEditorData());
    return true;
}
#endif
