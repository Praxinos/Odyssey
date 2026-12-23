// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Proofs of the shared fixtures. Remove once the category files cover them.
//
// Each test checks one real behavior of the module through a fixture of Tests/EposSequenceEditorTestUtils.h,
// or that a fixture gives back what it changed.

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "CineCameraActor.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Factories/Factory.h"
#include "Framework/Docking/TabManager.h"
#include "ISequencer.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Misc/FeedbackContext.h"
#include "Misc/FrameRate.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerSettings.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/NameTypes.h"
#include "UObject/Package.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardHelpers.h"
#include "Board/BoardSequence.h"
#include "Board/BoardSequenceFactoryNew.h"
#include "EposMovieSceneSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceEditorToolkit.h"
#include "OdysseyAnimation.h"
#include "Settings/EposSequenceEditorSettings.h"
#include "Settings/EposTracksSettings.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time;
// - EPOS-BUG-074: the editor opened without any level viewport;
// - EPOS-BUG-076: an editor destroyed without having been initialized or closed;
// - EPOS-BUG-078: the extension of the toolbar of the level viewports removed with the one of the level sequence editor;
// - EPOS-BUG-081: a selected actor taken as playback client by the playback context.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * A board played by a Sequencer of the kind FTestSpawningSequencer, whose second shot holds a spawnable camera and a spawnable animation actor
 * created by BoardSequenceTools::CreateCameraWithAnimation:
 *
 *   Board: [0, 24) EmptyShot    [24, 72) Shot
 *
 * The board stays the focused sequence, and the time is on its frame 24, the start of Shot: the camera of Shot is spawned.
 * The board and its shots are in-memory assets, like the tools of BoardSequenceTools need.
 */
struct FTestProofCameraBoard
{
    FTestProofCameraBoard()
    {
        Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 ), 0, 24 );
        Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 48 );
        ShotSection = FTestSequences::AddSection( Board, Shot, 24, 48 );
        if( !ShotSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );
        TestSequencer->GoToFrame( 24 );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        BoardSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), *ShotSection, FrameToTick( 24 ), CameraArgs, AnimationArgs );
        TestSequencer->Refresh();
    }

    FTestProofCameraBoard( const FTestProofCameraBoard& ) = delete;
    FTestProofCameraBoard& operator=( const FTestProofCameraBoard& ) = delete;

    /** Return whether the Sequencer is opened, with the board still focused. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Board;
    }

    /** Return the camera spawned in the world of the editor since the fixture was created, or null when there is not exactly one. */
    ACineCameraActor* GetOnlySpawnedCamera() const
    {
        const TArray<ACineCameraActor*> Cameras = WorldScope.GetNewActorsOfClass<ACineCameraActor>();

        return Cameras.Num() == 1 ? Cameras[0] : nullptr;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;
    UBoardSequence* Board = nullptr;
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot: [24, 72), or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/** Return whether the asset registry lists, among the assets of a class, the one of a package: the way BoardHelpers::FindParent looks for the boards. */
static bool
IsProofSequenceListedByAssetRegistry( const UClass* Class, FName PackageName )
{
    TArray<FAssetData> Assets;
    IAssetRegistry::GetChecked().GetAssetsByClass( Class->GetClassPathName(), Assets );

    return Assets.ContainsByPredicate( [PackageName]( const FAssetData& Asset ) { return Asset.PackageName == PackageName; } );
}

/** Return the number of actors selected in the editor. */
static int32
GetProofSelectedActorCount()
{
    return GEditor->GetSelectedActors()->Num();
}

/** Return whether the Sequencer tab of the level editor is opened. */
static bool
IsProofSequencerTabOpened()
{
    const TSharedPtr<FTabManager> TabManager = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetLevelEditorTabManager();

    return TabManager.IsValid() && TabManager->FindExistingLiveTab( LevelEditorTabIds::Sequencer ).IsValid();
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsTestBoardArrangesItsSectionsOnOneRowWhateverTheSettingTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.TestBoardArrangesItsSectionsOnOneRowWhateverTheSetting", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsTestBoardArrangesItsSectionsOnOneRowWhateverTheSettingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // With this setting, a board track created without the fixture puts its second section on the row 1
    TTestSettingsGuard<UEposTracksSettings> TracksSettings;
    TracksSettings.Settings->BoardTrackSettings.ArrangeSections = EArrangeSections::OnTwoRowsShifted;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSequences::AddSection( Board, Sequences.CreateShot(), 0, 24 );
    const UMovieSceneSubSection* SecondSection = FTestSequences::AddSection( Board, Sequences.CreateShot(), 24, 24 );
    if( !SecondSection )
    {
        AddError( TEXT( "The second section of the test board is not created: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The second section of a test board is on the row 0, while the setting of the board tracks asks for two rows" ), SecondSection->GetRowIndex(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsSettingsGuardGivesBackTheValuesOfTheUserTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.SettingsGuardGivesBackTheValuesOfTheUser", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsSettingsGuardGivesBackTheValuesOfTheUserTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UEposSequenceEditorSettings* Settings = GetMutableDefault<UEposSequenceEditorSettings>();
    const FFrameRate PreviousTickRate = Settings->BoardSettings.DefaultTickFrameRate;
    const FString PreviousPattern = Settings->InfoBarSettings.Pattern;
    const bool bPreviousDisplayPlaybackTrack = Settings->ViewportSettings.DisplayPlaybackTrack;

    {
        FTestSequenceEditorSettings SequenceEditorSettings;
        Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 777, 1 );
        Settings->InfoBarSettings.Pattern = TEXT( "pattern of the test" );
        Settings->ViewportSettings.DisplayPlaybackTrack = !bPreviousDisplayPlaybackTrack;
    }

    TestTrue( TEXT( "The tick rate of the new boards is the one of the user again once the settings fixture is destroyed" ), Settings->BoardSettings.DefaultTickFrameRate == PreviousTickRate );
    TestEqual( TEXT( "The pattern of the info bar is the one of the user again once the settings fixture is destroyed" ), Settings->InfoBarSettings.Pattern, PreviousPattern );
    TestTrue( TEXT( "The display of the playback track is the one of the user again once the settings fixture is destroyed" ), Settings->ViewportSettings.DisplayPlaybackTrack == bPreviousDisplayPlaybackTrack );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsBoardFactoryGivesTheRatesOfTheSettingsToANewBoardTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.BoardFactoryGivesTheRatesOfTheSettingsToANewBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsBoardFactoryGivesTheRatesOfTheSettingsToANewBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 12000, 1 );
    SequenceEditorSettings.Settings->BoardSettings.DefaultDisplayFrameRate = FFrameRate( 12, 1 );
    FTestTracksEditorSettings TracksEditorSettings;

    // The creation function of the factory is only reachable through the base class
    UFactory* Factory = NewObject<UBoardSequenceFactoryNew>();
    UPackage* Package = CreateTestPackage( TEXT( "FactoryBoard" ) );
    UBoardSequence* Board = Cast<UBoardSequence>( Factory->FactoryCreateNew( UBoardSequence::StaticClass(), Package, TEXT( "TestFactoryBoard" ), RF_Transient, nullptr, GWarn ) );
    if( !TestNotNull( TEXT( "The factory of the boards creates a board" ), Board ) )
    {
        return true;
    }

    TestTrue( TEXT( "The new board has the tick rate of the settings: 12000 ticks per second" ), Board->GetMovieScene()->GetTickResolution() == FFrameRate( 12000, 1 ) );
    TestTrue( TEXT( "The new board has the display rate of the settings: 12 frames per second" ), Board->GetMovieScene()->GetDisplayRate() == FFrameRate( 12, 1 ) );

    Board->MarkAsGarbage();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsInMemoryHierarchyGivesTheParentBoardsOfTheLeafShotTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.InMemoryHierarchyGivesTheParentBoardsOfTheLeafShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsInMemoryHierarchyGivesTheParentBoardsOfTheLeafShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 3, ETestSequenceKind::InMemoryAsset );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 3 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    const TArray<UEposMovieSceneSequence*> Parents = BoardHelpers::FindParents( Hierarchy.LeafShot );

    if( TestEqual( TEXT( "The leaf shot of a hierarchy of 3 in-memory boards has 4 sequences from the root board to itself" ), Parents.Num(), 4 ) )
    {
        TestTrue( TEXT( "The first sequence is the root board" ), Parents[0] == Hierarchy.Boards[0] );
        TestTrue( TEXT( "The second sequence is the board played by the root board" ), Parents[1] == Hierarchy.Boards[1] );
        TestTrue( TEXT( "The third sequence is the board playing the leaf shot" ), Parents[2] == Hierarchy.Boards[2] );
        TestTrue( TEXT( "The last sequence is the leaf shot" ), Parents[3] == Hierarchy.LeafShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsInMemorySequencesLeaveTheAssetRegistryWithTheirFixtureTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.InMemorySequencesLeaveTheAssetRegistryWithTheirFixture", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsInMemorySequencesLeaveTheAssetRegistryWithTheirFixtureTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FName BoardPackageName;
    FName ShotPackageName;
    bool bWasBoardListed = false;
    bool bWasShotListed = false;
    {
        FTestSequences Sequences;
        BoardPackageName = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset )->GetPackage()->GetFName();
        ShotPackageName = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset )->GetPackage()->GetFName();
        bWasBoardListed = IsProofSequenceListedByAssetRegistry( UBoardSequence::StaticClass(), BoardPackageName );
        bWasShotListed = IsProofSequenceListedByAssetRegistry( UShotSequence::StaticClass(), ShotPackageName );
    }

    // Without them the test would pass with sequences which were never declared
    if( !bWasBoardListed || !bWasShotListed )
    {
        AddError( TEXT( "The in-memory board or shot is not listed by the asset registry while its fixture exists: the test cannot run" ) );
        return true;
    }

    TestFalse( TEXT( "The asset registry does not list the in-memory board among the boards anymore once its fixture is destroyed" ), IsProofSequenceListedByAssetRegistry( UBoardSequence::StaticClass(), BoardPackageName ) );
    TestFalse( TEXT( "The asset registry does not list the in-memory shot among the shots anymore once its fixture is destroyed" ), IsProofSequenceListedByAssetRegistry( UShotSequence::StaticClass(), ShotPackageName ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsGetSubSequenceHierarchyGivesTheSectionsDownToTheFocusedShotTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.GetSubSequenceHierarchyGivesTheSectionsDownToTheFocusedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsGetSubSequenceHierarchyGivesTheSectionsDownToTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 3 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 3 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 2 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 3 boards is not focused: the test cannot run" ) );
        return true;
    }

    const TArray<UMovieSceneSubSection*> SubSections = UEposSequenceEditorBlueprintLibrary::GetSubSequenceHierarchy();

    if( TestEqual( TEXT( "The hierarchy of the leaf shot focused under 3 boards holds 3 sections" ), SubSections.Num(), 3 ) )
    {
        TestTrue( TEXT( "The first section is the one of the root board" ), SubSections[0] == Hierarchy.Sections[0] );
        TestTrue( TEXT( "The second section is the one of the board played by the root board" ), SubSections[1] == Hierarchy.Sections[1] );
        TestTrue( TEXT( "The last section is the one playing the leaf shot" ), SubSections[2] == Hierarchy.Sections[2] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsFocusParentSequenceFocusesTheBoardAboveTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.FocusParentSequenceFocusesTheBoardAbove", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsFocusParentSequenceFocusesTheBoardAboveTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 3 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 3 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 2 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 3 boards is not focused: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::FocusParentSequence();

    TestTrue( TEXT( "The board playing the leaf shot is the focused sequence after focusing the parent of the leaf shot" ), UEposSequenceEditorBlueprintLibrary::GetFocusedEposSequence() == Hierarchy.Boards[2] );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsSpawningSequencerSpawnsTheCameraOnlyInsideItsShotTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.SpawningSequencerSpawnsTheCameraOnlyInsideItsShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsSpawningSequencerSpawnsTheCameraOnlyInsideItsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestProofCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The world holds the camera of the shot while the time is on the frame 24 of the board, inside the section of the shot" ), TestBoard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 1 );

    TestBoard.TestSequencer->GoToFrame( 0 );

    TestEqual( TEXT( "The world holds no camera while the time is on the frame 0 of the board, inside the section of the empty shot" ), TestBoard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsEposSpawnRegisterPilotsTheCameraSpawnedAfterThePilotedOneTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.EposSpawnRegisterPilotsTheCameraSpawnedAfterThePilotedOne", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsEposSpawnRegisterPilotsTheCameraSpawnedAfterThePilotedOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestProofCameraBoard TestBoard;
    ACineCameraActor* FirstCamera = TestBoard.IsBuilt() ? TestBoard.GetOnlySpawnedCamera() : nullptr;
    if( !FirstCamera )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built, or its camera is not spawned: the test cannot run" ) );
        return true;
    }

    // The user pilots the camera in the viewport, then leaves the shot (the camera is destroyed) and comes back (another camera is spawned)
    TestBoard.Viewport.Client->SetActorLock( FirstCamera );
    TestBoard.TestSequencer->GoToFrame( 0 );

    // Without the destruction, the viewport would still pilot the first camera, whatever the spawn register does
    if( TestBoard.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num() != 0 )
    {
        AddError( TEXT( "The piloted camera is not destroyed when the time leaves its shot: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 24 );

    ACineCameraActor* SecondCamera = TestBoard.GetOnlySpawnedCamera();
    if( !TestNotNull( TEXT( "The camera of the shot is spawned again when the time comes back inside the shot" ), SecondCamera ) )
    {
        return true;
    }

    TestTrue( TEXT( "The viewport which piloted the destroyed camera pilots the camera spawned after it" ), TestBoard.Viewport.Client->IsActorLocked( SecondCamera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsClosedSpawningSequencerLeavesNoActorInTheWorldTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.ClosedSpawningSequencerLeavesNoActorInTheWorld", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsClosedSpawningSequencerLeavesNoActorInTheWorldTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestProofCameraBoard TestBoard;
    if( !TestBoard.IsBuilt() || TestBoard.WorldScope.GetNewActors().Num() != 2 )
    {
        AddError( TEXT( "The board holding a shot with a camera is not built, or its camera and its animation actor are not spawned: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->Close();

    TestEqual( TEXT( "The world holds no spawned actor once the Sequencer is closed" ), TestBoard.WorldScope.GetNewActors().Num(), 0 );
    TestFalse( TEXT( "The Epos library has no more Sequencer once the Sequencer is closed" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsToolkitGivesItsRootBoardToTheEposLibraryTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.ToolkitGivesItsRootBoardToTheEposLibrary", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsToolkitGivesItsRootBoardToTheEposLibraryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::Transient, 48 ), 0, 48 );

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The root sequence of the Epos library is the board the editor is opened on" ), UEposSequenceEditorBlueprintLibrary::GetRootEposSequence() == Board );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsToolkitSwitchesTheLevelViewportToTheStoryboardTypeTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.ToolkitSwitchesTheLevelViewportToTheStoryboardType", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsToolkitSwitchesTheLevelViewportToTheStoryboardTypeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The host project may start with a viewport already of the storyboard type
    FTestLevelViewportTypes LevelViewportTypes;
    if( FTestLevelViewportTypes::GetTypes().Num() == 0 || !FTestLevelViewportTypes::SetTypes( TEXT( "Default" ) ) )
    {
        AddError( TEXT( "The level editor has no level viewport, or they do not take the default type: the test cannot run" ) );
        return true;
    }

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    FTestSequenceEditorToolkit Editor( Board );
    if( !Editor.IsOpened() )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
        return true;
    }

    int32 StoryboardViewportCount = 0;
    for( const TPair<FName, FName>& ViewportType : FTestLevelViewportTypes::GetTypes() )
    {
        if( ViewportType.Value == FName( TEXT( "Storyboard" ) ) )
        {
            ++StoryboardViewportCount;
        }
    }

    TestEqual( TEXT( "One level viewport is of the storyboard type once the editor is opened, while all were of the default type" ), StoryboardViewportCount, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsClosedToolkitLeavesTheLevelEditorAsBeforeTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.ClosedToolkitLeavesTheLevelEditorAsBefore", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsClosedToolkitLeavesTheLevelEditorAsBeforeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // All the viewports of the default type: the editor then switches one, which its fixture must switch back
    FTestLevelViewportTypes LevelViewportTypes;
    if( FTestLevelViewportTypes::GetTypes().Num() == 0 || !FTestLevelViewportTypes::SetTypes( TEXT( "Default" ) ) )
    {
        AddError( TEXT( "The level editor has no level viewport, or they do not take the default type: the test cannot run" ) );
        return true;
    }

    const USequencerSettings* SequencerSettings = USequencerSettingsContainer::GetOrCreate<USequencerSettings>( TEXT( "EposSequencerEditor" ) );
    UAssetEditorSubsystem* AssetEditorSubsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();

    const int32 PreviousViewportCount = FTestLevelViewportTypes::GetTypes().Num();
    const int32 PreviousClientCount = GEditor->GetLevelViewportClients().Num();
    const FString PreviousMovieRendererName = SequencerSettings->GetMovieRendererName();
    const int32 PreviousEditedAssetCount = AssetEditorSubsystem->GetAllEditedAssets().Num();
    const int32 PreviousSelectedActorCount = GetProofSelectedActorCount();
    const bool bWasSequencerTabOpened = IsProofSequencerTabOpened();

    TWeakPtr<FEposSequenceEditorToolkit> WeakToolkit;
    bool bWasViewportSwitched = false;
    {
        FTestSequences Sequences;
        UBoardSequence* Board = Sequences.CreateBoard();
        FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::Transient, 48 ), 0, 48 );

        FTestSequenceEditorToolkit Editor( Board );
        if( !Editor.IsOpened() )
        {
            AddError( TEXT( "The editor of the Epos sequences is not opened on the test board: the test cannot run" ) );
            return true;
        }

        WeakToolkit = Editor.Toolkit;
        for( const TPair<FName, FName>& ViewportType : FTestLevelViewportTypes::GetTypes() )
        {
            bWasViewportSwitched |= ViewportType.Value == FName( TEXT( "Storyboard" ) );
        }
    }

    // Without the switch, the test would pass with a fixture which restores no viewport
    if( !bWasViewportSwitched )
    {
        AddError( TEXT( "The opened editor switched no level viewport to the storyboard type: the test cannot check that its fixture switches it back" ) );
        return true;
    }

    TestFalse( TEXT( "The editor is destroyed once its fixture is destroyed" ), WeakToolkit.IsValid() );
    TestFalse( TEXT( "The Epos library has no more Sequencer once the editor is closed" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() );

    const TMap<FName, FName> ViewportTypes = FTestLevelViewportTypes::GetTypes();
    TestEqual( TEXT( "The level editor has as many level viewports as before the editor was opened" ), ViewportTypes.Num(), PreviousViewportCount );
    for( const TPair<FName, FName>& ViewportType : ViewportTypes )
    {
        TestEqual( *FString::Printf( TEXT( "The level viewport '%s' is of the default type again once the editor is closed" ), *ViewportType.Key.ToString() ), ViewportType.Value, FName( TEXT( "Default" ) ) );
    }

    TestEqual( TEXT( "The editor has as many level viewport clients as before the editor was opened" ), GEditor->GetLevelViewportClients().Num(), PreviousClientCount );
    TestTrue( TEXT( "The current level viewport client is one of the level viewport clients of the editor" ), GEditor->GetLevelViewportClients().Contains( GCurrentLevelEditingViewportClient ) );
    TestEqual( TEXT( "The movie renderer of the settings of the Epos Sequencer is the one of the user again" ), SequencerSettings->GetMovieRendererName(), PreviousMovieRendererName );
    TestEqual( TEXT( "The asset editor subsystem edits as many assets as before the editor was opened" ), AssetEditorSubsystem->GetAllEditedAssets().Num(), PreviousEditedAssetCount );
    TestEqual( TEXT( "As many actors are selected as before the editor was opened" ), GetProofSelectedActorCount(), PreviousSelectedActorCount );
    TestTrue( TEXT( "The Sequencer tab of the level editor is opened or closed as before the editor was opened" ), IsProofSequencerTabOpened() == bWasSequencerTabOpened );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
