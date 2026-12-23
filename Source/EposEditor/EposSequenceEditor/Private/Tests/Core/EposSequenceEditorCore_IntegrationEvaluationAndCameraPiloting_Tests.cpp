// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "evaluation and camera piloting": the user locks the viewport to the camera cuts of a board, moves the time
// from a shot to another one, removes the lock, and closes the Sequencer.
//
// Modules crossed: EposSequenceEditor (Blueprint library locking the viewport, Board customization giving its Sequencer to the library, playback context
// and spawn register of the Sequencer), EposTracks (single camera cut track and section of the shots, their track instance, the handler cutting the
// level viewports), EposSequence (boards playing the shots), EposTracksEditor (tool creating the spawnable camera of a shot).
//
// Links guarded:
// - lock: the lock set through the library reaches the track instance of the single camera cuts, which is evaluated for the shot played at the time
//   of the board and cuts the level viewport of the world given by the playback context to the camera bound in this shot;
// - time: the shot played at the new time gives its own camera to the viewport, and a camera spawned again by the spawn register is the one cut to;
// - release: the lock removed through the library, and the Sequencer closed, give the viewport back with the view it had.
//
// Tests of the kind Core: the boards and the shots are in-memory sequences, the cameras are actors of the world of the editor destroyed at the end
// of each test, no transaction is opened by the tests and nothing is written on disk.

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Editor.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "LevelEditorViewport.h"
#include "Math/Vector.h"
#include "Misc/AutomationTest.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/UniquePtr.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "OdysseyAnimation.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "Tools/EposSequenceTools.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-035: the blend between two camera cuts, never asked to the handler: the view modifiers of the viewport previewer have no effect;
// - EPOS-BUG-036: a track instance input whose section is not a single camera cut section;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-081: a selected actor taken as playback client by the playback context;
// - EPOS-BUG-291: the ejection of an actor while the viewport is locked by a camera cut;
// - EPOS-BUG-333: the lock buttons of the track editors, which toggle the lock through a linker they do not check.
// Not tested either:
// - the camera cuts in a game world (FCameraCutGameHandler): no game is started;
// - the storyboard viewport of the real editor: the test viewport client has no widget, and nothing is rendered (the tests run with -nullrhi).

// Every frame below is a displayed frame of the board, 1000 ticks each.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Error of a test whose board playing two shots with a camera is not built. */
static const TCHAR* const IntegrationEvaluationAndCameraPilotingBoardNotBuiltMessage = TEXT( "The board playing two shots with a camera is not built, or its Sequencer is not the one of the Epos library: the test cannot run" );

/** Error of a test whose viewport is not cut to the camera of the first shot once the lock is set. */
static const TCHAR* const IntegrationEvaluationAndCameraPilotingNotCutMessage = TEXT( "The viewport is not cut to the camera of the first shot once it is locked to the camera cuts: the test cannot run" );

/**
 * Withdraws the cinematic control from the level viewports existing when it is created, and gives it back on destruction.
 *
 * The handler of the camera cuts cuts EVERY level viewport of the played world which allows the cinematic control: without this fixture,
 * the level viewports of the host editor would be moved to the cameras of the tests, with their aspect ratio.
 * A viewport without cinematic control is left as it is by the handler.
 *
 * How to use it: declare it before the test viewport client (FTestLevelViewportClient), which then is the only viewport the camera cuts drive.
 */
struct FTestIntegrationEvaluationAndCameraPilotingOtherViewports
{
    FTestIntegrationEvaluationAndCameraPilotingOtherViewports()
    {
        const TArray<FLevelEditorViewportClient*>& Clients = GEditor->GetLevelViewportClients();
        for( FLevelEditorViewportClient* Client : Clients )
        {
            if( Client && Client->AllowsCinematicControl() )
            {
                Client->SetAllowCinematicControl( false );
                CinematicClients.Add( Client );
            }
        }
    }

    ~FTestIntegrationEvaluationAndCameraPilotingOtherViewports()
    {
        // A viewport destroyed since is not touched
        const TArray<FLevelEditorViewportClient*>& Clients = GEditor->GetLevelViewportClients();
        for( FLevelEditorViewportClient* Client : CinematicClients )
        {
            if( Clients.Contains( Client ) )
            {
                Client->SetAllowCinematicControl( true );
            }
        }
    }

    FTestIntegrationEvaluationAndCameraPilotingOtherViewports( const FTestIntegrationEvaluationAndCameraPilotingOtherViewports& ) = delete;
    FTestIntegrationEvaluationAndCameraPilotingOtherViewports& operator=( const FTestIntegrationEvaluationAndCameraPilotingOtherViewports& ) = delete;

private:
    /** The level viewports which allowed the cinematic control when the fixture was created. */
    TArray<FLevelEditorViewportClient*> CinematicClients;
};

/**
 * A board played by a Sequencer of the kind FTestSpawningSequencer, whose two shots each show a camera of the world of the editor
 * through their single camera cut:
 *
 *   Board:   [0, 24) FirstShot, camera FirstCamera at (1000, 0, 50)      [24, 48) SecondShot, camera SecondCamera at (0, 2000, 80)
 *
 * Each camera is an actor of the level bound to its shot; the camera cut of a shot spans the 24 frames of the shot.
 * The board stays the focused sequence, and the time is on its frame 0.
 * The view of the test viewport (Viewport) is at (100, 200, 300), looking along the Y axis. It is the only level viewport allowing the cinematic control.
 * The Sequencer does not lock the viewports to the camera cuts until the test asks for it, and gives a viewport its view back when it is unlocked.
 */
struct FTestIntegrationEvaluationAndCameraPilotingBoard
{
    FTestIntegrationEvaluationAndCameraPilotingBoard()
    {
        Board = Sequences.CreateBoard();
        FirstShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
        SecondShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );

        FirstCamera = SpawnTestCineCamera( Actors, FVector( 1000., 0., 50. ) );
        SecondCamera = SpawnTestCineCamera( Actors, FVector( 0., 2000., 80. ) );
        if( !FirstCamera || !SecondCamera )
        {
            return;
        }

        const UMovieSceneSingleCameraCutSection* FirstCameraCut = AddTestSingleCameraCut( *FirstShot, PossessTestActor( *FirstShot, *FirstCamera ) );
        const UMovieSceneSingleCameraCutSection* SecondCameraCut = AddTestSingleCameraCut( *SecondShot, PossessTestActor( *SecondShot, *SecondCamera ) );

        const UMovieSceneSubSection* FirstShotSection = FTestSequences::AddSection( Board, FirstShot, 0, 24 );
        const UMovieSceneSubSection* SecondShotSection = FTestSequences::AddSection( Board, SecondShot, 24, 24 );
        Board->Resize( FramesToTicks( 48 ) );
        if( !FirstCameraCut || !SecondCameraCut || !FirstShotSection || !SecondShotSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );

        // The default of the engine, set here so that the test does not depend on it
        bRestoresViewports = FTestSpawningSequencer::SetSetting( TEXT( "bRestoreOriginalViewportOnCameraCutUnlock" ), TEXT( "true" ) );
    }

    FTestIntegrationEvaluationAndCameraPilotingBoard( const FTestIntegrationEvaluationAndCameraPilotingBoard& ) = delete;
    FTestIntegrationEvaluationAndCameraPilotingBoard& operator=( const FTestIntegrationEvaluationAndCameraPilotingBoard& ) = delete;

    /** Return whether the Sequencer is opened with the board focused, is the one the Epos library works on, and gives their view back to the viewports. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer.IsValid() && bRestoresViewports
               && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Board
               && UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == TestSequencer->Sequencer;
    }

    FTestLevelViewportSelectionShowFlags SelectionShowFlags;
    FTestSelectionHistory SelectionHistory;
    FTestSequences Sequences;
    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    FTestIntegrationEvaluationAndCameraPilotingOtherViewports OtherViewports;
    FTestLevelViewportClient Viewport;

    UBoardSequence* Board = nullptr;

    /** The shot played over the frames [0, 24) of the board. */
    UShotSequence* FirstShot = nullptr;

    /** The shot played over the frames [24, 48) of the board. */
    UShotSequence* SecondShot = nullptr;

    /** The camera of FirstShot, at (1000, 0, 50), or null if it is not spawned. */
    ACineCameraActor* FirstCamera = nullptr;

    /** The camera of SecondShot, at (0, 2000, 80), or null if it is not spawned. */
    ACineCameraActor* SecondCamera = nullptr;

    /** Whether the Sequencer gives a viewport its view back when it is unlocked from the camera cuts. */
    bool bRestoresViewports = false;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A board played by a Sequencer of the kind FTestSpawningSequencer, whose second shot holds a spawnable camera and a spawnable animation actor
 * created by BoardSequenceTools::CreateCameraWithAnimation:
 *
 *   Board: [0, 24) EmptyShot    [24, 72) Shot
 *
 * The board stays the focused sequence, and the time is on its frame 24, the first frame of Shot: the camera of Shot is spawned by the spawn register.
 * The tool pilots the new camera in the test viewport (Viewport), and stops the camera cuts in the viewports.
 * The board and its shots are in-memory assets, like the tools of BoardSequenceTools need.
 * The test viewport is the only level viewport allowing the cinematic control.
 */
struct FTestIntegrationEvaluationAndCameraPilotingSpawnedCameraBoard
{
    FTestIntegrationEvaluationAndCameraPilotingSpawnedCameraBoard()
    {
        UOdysseyAnimation* Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 ), 0, 24 );
        UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 48 );
        const UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 24, 48 );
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

    FTestIntegrationEvaluationAndCameraPilotingSpawnedCameraBoard( const FTestIntegrationEvaluationAndCameraPilotingSpawnedCameraBoard& ) = delete;
    FTestIntegrationEvaluationAndCameraPilotingSpawnedCameraBoard& operator=( const FTestIntegrationEvaluationAndCameraPilotingSpawnedCameraBoard& ) = delete;

    /** Return whether the Sequencer is opened with the board still focused, and is the one the Epos library works on. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer.IsValid()
               && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == Board
               && UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == TestSequencer->Sequencer;
    }

    /** Return the number of cameras spawned in the world of the editor since the fixture was created. */
    int32 GetSpawnedCameraCount() const
    {
        return WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num();
    }

    /** Return the camera spawned in the world of the editor since the fixture was created, or null when there is not exactly one. */
    ACineCameraActor* GetOnlySpawnedCamera() const
    {
        const TArray<ACineCameraActor*> Cameras = WorldScope.GetNewActorsOfClass<ACineCameraActor>();

        return Cameras.Num() == 1 ? Cameras[0] : nullptr;
    }

    FTestLevelViewportSelectionShowFlags SelectionShowFlags;

    /** The tool selects the camera and the animation it creates: the details panels of the level editor are kept empty (see the fixture). */
    FTestLevelEditorDetailsWithoutObject DetailsWithoutObject;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSelectionHistory SelectionHistory;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestIntegrationEvaluationAndCameraPilotingOtherViewports OtherViewports;
    FTestLevelViewportClient Viewport;

    UBoardSequence* Board = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/** Return the actor a level viewport is cut to by the camera cuts of a Sequencer, or null when no camera cut drives it. */
static AActor*
GetIntegrationEvaluationAndCameraPilotingCutCamera( const FLevelEditorViewportClient& ViewportClient )
{
    return ViewportClient.GetCinematicActorLock().GetLockedActor();
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Lock of the viewport to the camera cuts
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationEvaluationAndCameraPilotingLockedViewportIsCutToTheCameraOfTheShotAtTheTimeTest, "Odyssey.Epos.Integration.EvaluationAndCameraPiloting.LockedViewportIsCutToTheCameraOfTheShotAtTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationEvaluationAndCameraPilotingLockedViewportIsCutToTheCameraOfTheShotAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationEvaluationAndCameraPilotingBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( IntegrationEvaluationAndCameraPilotingBoardNotBuiltMessage );
        return true;
    }

    // The frame 10 of the board is inside the section [0, 24) of the first shot
    TestBoard.TestSequencer->GoToFrame( 10 );

    // Without it, the test would pass with a viewport cut whatever the lock is
    if( GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) )
    {
        AddError( TEXT( "The viewport is already cut to a camera before it is locked to the camera cuts: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    TestTrue( TEXT( "The viewport locked to the camera cuts is cut to the camera of the first shot while the time is on the frame 10 of the board" ), GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) == TestBoard.FirstCamera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationEvaluationAndCameraPilotingLockedViewportTakesTheViewOfTheCameraOfTheShotTest, "Odyssey.Epos.Integration.EvaluationAndCameraPiloting.LockedViewportTakesTheViewOfTheCameraOfTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationEvaluationAndCameraPilotingLockedViewportTakesTheViewOfTheCameraOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationEvaluationAndCameraPilotingBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( IntegrationEvaluationAndCameraPilotingBoardNotBuiltMessage );
        return true;
    }

    // The frame 10 of the board is inside the section [0, 24) of the first shot, whose camera is at (1000, 0, 50)
    TestBoard.TestSequencer->GoToFrame( 10 );
    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    TestEqual( TEXT( "The view of the viewport locked to the camera cuts is at the location of the camera of the first shot while the time is on the frame 10 of the board" ), TestBoard.Viewport.Client->GetViewLocation(), FVector( 1000., 0., 50. ) );

    return true;
}

//---
// Time moved to another shot
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationEvaluationAndCameraPilotingTimeMovedToAnotherShotCutsTheViewportToItsCameraTest, "Odyssey.Epos.Integration.EvaluationAndCameraPiloting.TimeMovedToAnotherShotCutsTheViewportToItsCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationEvaluationAndCameraPilotingTimeMovedToAnotherShotCutsTheViewportToItsCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationEvaluationAndCameraPilotingBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( IntegrationEvaluationAndCameraPilotingBoardNotBuiltMessage );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 10 );
    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    // Without it, the test would pass with a viewport cut to the camera of the second shot whatever the time is
    if( GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) != TestBoard.FirstCamera )
    {
        AddError( IntegrationEvaluationAndCameraPilotingNotCutMessage );
        return true;
    }

    // The frame 30 of the board is inside the section [24, 48) of the second shot
    TestBoard.TestSequencer->GoToFrame( 30 );

    TestTrue( TEXT( "The viewport locked to the camera cuts is cut to the camera of the second shot once the time is moved to the frame 30 of the board" ), GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) == TestBoard.SecondCamera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationEvaluationAndCameraPilotingCameraSpawnedAgainIsTheCameraTheViewportIsCutToTest, "Odyssey.Epos.Integration.EvaluationAndCameraPiloting.CameraSpawnedAgainIsTheCameraTheViewportIsCutTo", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationEvaluationAndCameraPilotingCameraSpawnedAgainIsTheCameraTheViewportIsCutToTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationEvaluationAndCameraPilotingSpawnedCameraBoard TestBoard;
    const ACineCameraActor* FirstCamera = TestBoard.IsBuilt() ? TestBoard.GetOnlySpawnedCamera() : nullptr;
    if( !FirstCamera )
    {
        AddError( TEXT( "The board holding a shot with a spawnable camera is not built, or its camera is not spawned on the frame 24 of the board: the test cannot run" ) );
        return true;
    }

    // The user locks the viewport to the camera cuts: it is no more the pilot of the camera the tool created
    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    if( GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) != FirstCamera )
    {
        AddError( TEXT( "The viewport is not cut to the spawned camera of the shot once it is locked to the camera cuts: the test cannot run" ) );
        return true;
    }

    // The time leaves the shot for the empty one (the camera is destroyed), then comes back inside the section [24, 72) of the shot (another camera is spawned)
    TestBoard.TestSequencer->GoToFrame( 0 );

    // Without the destruction, the viewport would still be cut to the first camera, whatever the camera cut does with a new one
    if( TestBoard.GetSpawnedCameraCount() != 0 )
    {
        AddError( TEXT( "The camera is not destroyed when the time leaves its shot: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 30 );

    const ACineCameraActor* SecondCamera = TestBoard.GetOnlySpawnedCamera();
    if( !SecondCamera )
    {
        AddError( TEXT( "The camera of the shot is not spawned again when the time comes back inside the shot: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The viewport locked to the camera cuts is cut to the camera spawned again once the time is back inside the shot" ), GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) == SecondCamera );

    return true;
}

//---
// Viewport given back
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationEvaluationAndCameraPilotingRemovedLockGivesItsViewBackToTheViewportTest, "Odyssey.Epos.Integration.EvaluationAndCameraPiloting.RemovedLockGivesItsViewBackToTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationEvaluationAndCameraPilotingRemovedLockGivesItsViewBackToTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationEvaluationAndCameraPilotingBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( IntegrationEvaluationAndCameraPilotingBoardNotBuiltMessage );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 10 );
    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    // Without it, the test would pass with a viewport whose view never moved
    if( !TestBoard.Viewport.Client->GetViewLocation().Equals( FVector( 1000., 0., 50. ) ) )
    {
        AddError( TEXT( "The view of the viewport is not at the location of the camera of the first shot once it is locked to the camera cuts: the test cannot run" ) );
        return true;
    }

    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( false );

    // The view of the test viewport before the lock: (100, 200, 300)
    TestEqual( TEXT( "The view of the viewport is back at the location it had before the lock once the lock to the camera cuts is removed" ), TestBoard.Viewport.Client->GetViewLocation(), FVector( 100., 200., 300. ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationEvaluationAndCameraPilotingClosedSequencerUnlocksTheViewportFromTheCameraTest, "Odyssey.Epos.Integration.EvaluationAndCameraPiloting.ClosedSequencerUnlocksTheViewportFromTheCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationEvaluationAndCameraPilotingClosedSequencerUnlocksTheViewportFromTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationEvaluationAndCameraPilotingBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( IntegrationEvaluationAndCameraPilotingBoardNotBuiltMessage );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 10 );
    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    // Without it, the test would pass with a viewport the camera cuts never drove. The camera is an actor of the level: it still exists once the Sequencer is closed
    if( GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) != TestBoard.FirstCamera )
    {
        AddError( IntegrationEvaluationAndCameraPilotingNotCutMessage );
        return true;
    }

    TestBoard.TestSequencer->Close();

    TestNull( TEXT( "The viewport is cut to no camera once the Sequencer which locked it to its camera cuts is closed" ), GetIntegrationEvaluationAndCameraPilotingCutCamera( *TestBoard.Viewport.Client ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationEvaluationAndCameraPilotingClosedSequencerGivesItsViewBackToTheViewportTest, "Odyssey.Epos.Integration.EvaluationAndCameraPiloting.ClosedSequencerGivesItsViewBackToTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationEvaluationAndCameraPilotingClosedSequencerGivesItsViewBackToTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationEvaluationAndCameraPilotingBoard TestBoard;
    if( !TestBoard.IsBuilt() )
    {
        AddError( IntegrationEvaluationAndCameraPilotingBoardNotBuiltMessage );
        return true;
    }

    TestBoard.TestSequencer->GoToFrame( 10 );
    UEposSequenceEditorBlueprintLibrary::SetLockCameraCutToViewport( true );

    // Without it, the test would pass with a viewport whose view never moved
    if( !TestBoard.Viewport.Client->GetViewLocation().Equals( FVector( 1000., 0., 50. ) ) )
    {
        AddError( TEXT( "The view of the viewport is not at the location of the camera of the first shot once it is locked to the camera cuts: the test cannot run" ) );
        return true;
    }

    TestBoard.TestSequencer->Close();

    // The view of the test viewport before the lock: (100, 200, 300)
    TestEqual( TEXT( "The view of the viewport is back at the location it had before the lock once the Sequencer which locked it to its camera cuts is closed" ), TestBoard.Viewport.Client->GetViewLocation(), FVector( 100., 200., 300. ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
