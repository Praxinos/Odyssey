// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo of what the editor of the single camera cut track and the context menu of its section record:
// the single camera cut track added to a shot (FSingleCameraCutTrackEditor::HandleAddSingleCameraCutTrackMenuEntryExecute),
// and the camera given to a camera cut (FSingleCameraCutSection::HandleSetCameraMenuEntryExecute).
//
// Unlike the Core tests of this category, these tests undo the transaction opened by the tested code:
// they are in the Undo folder, and their names hold Undo.
//
// The tests open no transaction themselves. The handlers are private: they are called through the access of the tests (Tests/Access).

#include "CineCameraActor.h"
#include "Editor.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "TrackEditorThumbnail/TrackEditorThumbnailPool.h"

#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "SingleCameraCutTrack/SingleCameraCutSection.h"
#include "SingleCameraCutTrack/SingleCameraCutTrackEditor.h"
#include "Tests/Access/EposTracksEditorTestAccess_SingleCameraCutSection.h"
#include "Tests/Access/EposTracksEditorTestAccess_SingleCameraCutTrackEditor.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-184: the track added to a read-only movie scene.
//
// Not tested either:
// - the undo of a camera cut added by a drop, by the camera picker or by the binding picker;
// - the undo of a camera set by the context menu when the camera has no binding in the shot: the binding is created
//   before the transaction of the camera cut is opened;
// - the redo.

// The track editor and the section interface tested are instances created on the Sequencer of the test, like the Sequencer creates its own ones.
//
// Every duration below is given in displayed frames: 1 displayed frame = 1000 ticks.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorUndoOfAddedTrackRemovesTheTrackTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.Undo.UndoOfAddedTrackRemovesTheSingleCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorUndoOfAddedTrackRemovesTheTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    UMovieScene* MovieScene = Shot->GetMovieScene();
    FTestTransactions Transactions;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeShared<FSingleCameraCutTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );
    FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutTrackMenuEntryExecute( *TrackEditor );
    TestNotNull( TEXT( "The shot has a camera cut track before the undo" ), MovieScene->GetCameraCutTrack() );

    TestTrue( TEXT( "The addition of the single camera cut track is undone" ), GEditor->UndoTransaction() );

    TestNull( TEXT( "The shot, which had no camera cut track, has none once the addition of the single camera cut track is undone" ), MovieScene->GetCameraCutTrack() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionUndoOfSetCameraRestoresThePreviousBindingTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.Undo.UndoOfSetCameraRestoresThePreviousBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionUndoOfSetCameraRestoresThePreviousBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    MovieScene->SetPlaybackRange( FramesToRange( 0, 48 ) );
    UMovieSceneSingleCameraCutTrack* Track = Cast<UMovieSceneSingleCameraCutTrack>( MovieScene->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() ) );
    if( !Track )
    {
        AddError( TEXT( "The single camera cut track is not added to the shot: the test cannot run" ) );
        return false;
    }
    FTestTransactions Transactions;
    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    // The camera already has its binding in the shot: the entry creates none, and records only the change of the camera cut
    const FGuid CameraGuid = MovieScene->AddPossessable( Camera->GetName(), Camera->GetClass() );
    Shot->BindPossessableObject( CameraGuid, *Camera, Camera->GetWorld() );
    // The cut first shows another binding of the shot, bound to no object
    const FGuid PreviousGuid = MovieScene->AddPossessable( FString( TEXT( "PreviousCamera" ) ), ACineCameraActor::StaticClass() );
    UMovieSceneSingleCameraCutSection* Section = Track->AddNewSingleCameraCut( UE::MovieScene::FRelativeObjectBindingID( PreviousGuid ), FrameToTick( 0 ) );
    FTestSpawningSequencer TestSequencer( Shot );
    // Nothing is drawn by the test: the pool only lets the interface of the section be built
    const TSharedPtr<FTrackEditorThumbnailPool> ThumbnailPool = MakeShared<FTrackEditorThumbnailPool>( TestSequencer.Sequencer );
    const TSharedRef<FSingleCameraCutSection> SectionInterface = MakeShared<FSingleCameraCutSection>( TestSequencer.Sequencer, ThumbnailPool, *Section );
    FSingleCameraCutSection::FTest::HandleSetCameraMenuEntryExecute( *SectionInterface, Camera );
    TestTrue( TEXT( "The camera cut shows the binding of the given camera before the undo" ), Section->GetCameraBindingID().GetGuid() == CameraGuid );

    TestTrue( TEXT( "The change of the camera of the camera cut is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The camera cut shows the binding it had once the change of its camera is undone" ), Section->GetCameraBindingID().GetGuid() == PreviousGuid );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
