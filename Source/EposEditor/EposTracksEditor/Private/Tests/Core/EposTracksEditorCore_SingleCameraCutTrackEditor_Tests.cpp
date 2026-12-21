// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "DragAndDrop/ActorDragDropGraphEdOp.h"
#include "DragAndDrop/DecoratedDragDropOp.h"
#include "Engine/StaticMeshActor.h"
#include "Framework/Commands/InputBindingManager.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "ISequencerSection.h"
#include "ISequencerTrackEditor.h"
#include "Input/DragAndDrop.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Internationalization/Text.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "TrackEditorThumbnail/TrackEditorThumbnailPool.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "UObject/NameTypes.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "SingleCameraCutTrack/SingleCameraCutSection.h"
#include "SingleCameraCutTrack/SingleCameraCutTrackEditor.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-178: SupportsSequence without sequence;
// - EPOS-BUG-184: a camera cut added to a read-only movie scene;
// - EPOS-BUG-185, EPOS-BUG-247: the level sequences accepted by SupportsSequence, and what a camera cut does in them;
// - EPOS-BUG-186: a drop holding actors without camera next to a camera (each drop of these tests holds one actor);
// - EPOS-BUG-187: OnRelease on a track editor whose commands were never bound (the track editors created by these tests are never released);
// - EPOS-BUG-188: a trailing resize at or before the frame 0;
// - EPOS-BUG-192: the key chord of the lock command (the command is executed by its name, not by its chord);
// - EPOS-BUG-215: the thumbnail keys of a cut without camera binding, or whose camera has no transform track (no default key);
// - EPOS-BUG-019: the order of the thumbnail keys when several channels of the camera are keyed at different times (one channel is keyed here);
// - not yet in the list (reported by the review of these tests): the start of the range previewed by OnAllowDrop, which is the dragged frame
//   while the cut created by the drop always starts at the frame 0 (only the end of the preview is asserted).
// Not tested either:
// - the menus (add track entry, camera picker, binding picker, context menu of the section), the lock button of the outliner and its tooltip:
//   their handlers are private, or lambdas of the menu builders;
// - the undo of a dropped camera: the fixtures of the Sequencer are not proven with undo;
// - the selection of the section created by a drop: it depends on the tree of the Sequencer, refreshed by its widget;
// - what is painted or rendered (thumbnails, red frame of a section without camera, height and padding of the section).
// The texts are compared through their source string: the displayed one depends on the language of the editor.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Binding which no test shot of the single camera cut track editor holds. */
static const FGuid SingleCameraCutTrackEditorMissingCameraGuid( 0x44444444, 0x44444444, 0x44444444, 0x44444444 );

/**
 * A transient shot of 48 frames whose camera cut track is an empty single camera cut track, like the one the track editor adds.
 */
struct FSingleCameraCutTrackEditorTestShot
{
    FSingleCameraCutTrackEditorTestShot()
    {
        Shot = Sequences.CreateShot();
        MovieScene = Shot->GetMovieScene();
        MovieScene->SetPlaybackRange( FramesToRange( 0, 48 ) );
        Track = Cast<UMovieSceneSingleCameraCutTrack>( MovieScene->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() ) );
    }

    FSingleCameraCutTrackEditorTestShot( const FSingleCameraCutTrackEditorTestShot& ) = delete;
    FSingleCameraCutTrackEditorTestShot& operator=( const FSingleCameraCutTrackEditorTestShot& ) = delete;

    /** Add the camera cut of the shot, showing a binding: it spans the 48 frames of the shot. */
    UMovieSceneSingleCameraCutSection* AddCut( const FGuid& CameraGuid )
    {
        return Track->AddNewSingleCameraCut( UE::MovieScene::FRelativeObjectBindingID( CameraGuid ), FrameToTick( 0 ) );
    }

    /** Add a camera binding to the shot, bound to no object. */
    FGuid AddCameraBinding()
    {
        return MovieScene->AddPossessable( FString( TEXT( "Camera" ) ), ACineCameraActor::StaticClass() );
    }

    /** Add a binding to the shot, and bind an actor of the world of the editor to it. */
    FGuid PossessActor( AActor* Actor )
    {
        const FGuid Guid = MovieScene->AddPossessable( Actor->GetName(), Actor->GetClass() );
        Shot->BindPossessableObject( Guid, *Actor, Actor->GetWorld() );

        return Guid;
    }

    /** Add a transform track with one section without end to a binding of the shot, and return this section. */
    UMovieSceneSection* AddTransformSection( const FGuid& Guid )
    {
        UMovieSceneTrack* TransformTrack = MovieScene->AddTrack<UMovieScene3DTransformTrack>( Guid );
        UMovieSceneSection* TransformSection = TransformTrack->CreateNewSection();
        TransformSection->SetRange( TRange<FFrameNumber>::All() );
        TransformTrack->AddSection( *TransformSection );

        return TransformSection;
    }

    /** Return the number of camera cuts of the shot. */
    int32 GetCutCount() const
    {
        return Track->GetAllSections().Num();
    }

    /** Return the camera cut of the shot, or null if it has none. */
    UMovieSceneSingleCameraCutSection* GetCut() const
    {
        const TArray<UMovieSceneSection*>& Sections = Track->GetAllSections();

        return Sections.Num() > 0 ? Cast<UMovieSceneSingleCameraCutSection>( Sections[0] ) : nullptr;
    }

    /** Owner of the shot. */
    FTestSequences Sequences;

    /** The shot holding the track. */
    UShotSequence* Shot = nullptr;

    /** The movie scene of the shot. */
    UMovieScene* MovieScene = nullptr;

    /** The single camera cut track, null if the movie scene refuses it. */
    UMovieSceneSingleCameraCutTrack* Track = nullptr;
};

/**
 * The interface the Sequencer uses to display a camera cut section, built like the track editor does.
 *
 * Declare it after the Sequencer of the test: it must be destroyed before the Sequencer is closed.
 */
struct FSingleCameraCutTrackEditorTestSectionInterface
{
    FSingleCameraCutTrackEditorTestSectionInterface( const TSharedPtr<ISequencer>& Sequencer, UMovieSceneSection& Section )
        : ThumbnailPool( MakeShared<FTrackEditorThumbnailPool>( Sequencer ) )
        , Interface( MakeShared<FSingleCameraCutSection>( Sequencer, ThumbnailPool, Section ) )
    {
    }

    FSingleCameraCutTrackEditorTestSectionInterface( const FSingleCameraCutTrackEditorTestSectionInterface& ) = delete;
    FSingleCameraCutTrackEditorTestSectionInterface& operator=( const FSingleCameraCutTrackEditorTestSectionInterface& ) = delete;

    /** The pool the interface would draw its thumbnails with: nothing is drawn by the tests. */
    TSharedPtr<FTrackEditorThumbnailPool> ThumbnailPool;

    /** The interface of the section. */
    TSharedRef<FSingleCameraCutSection> Interface;
};

/** Add a key to the X location of a transform section, at a displayed frame. */
static void
AddSingleCameraCutTrackEditorLocationKey( UMovieSceneSection* TransformSection, int32 Frame )
{
    TransformSection->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>( 0 )->AddLinearKey( FrameToTick( Frame ), 1.0 );
}

/** Return times in seconds separated by commas. */
static FString
SingleCameraCutTrackEditorSecondsToString( const TArray<double>& Seconds )
{
    return FString::JoinBy( Seconds, TEXT( "," ), []( double Second ) { return FString::SanitizeFloat( Second ); } );
}

/**
 * Return the drag of actors of the outliner, as the track editor receives it.
 *
 * The cursor decorator of the drag is not built: no window is created.
 */
static TSharedRef<FActorDragDropGraphEdOp>
MakeSingleCameraCutTrackEditorActorDrag( const TArray<AActor*>& Actors )
{
    TSharedRef<FActorDragDropGraphEdOp> Operation = MakeShared<FActorDragDropGraphEdOp>();
    for( AActor* Actor : Actors )
    {
        Operation->Actors.Add( TWeakObjectPtr<AActor>( Actor ) );
    }

    return Operation;
}

/** Return the drop parameters of a track, at a displayed frame. */
static FSequencerDragDropParams
MakeSingleCameraCutTrackEditorDropParams( UMovieSceneTrack* Track, int32 Frame )
{
    return FSequencerDragDropParams( Track, 0, FGuid(), FrameToTick( Frame ), TRange<FFrameNumber>::Empty() );
}

/** Return the command locking the viewport to the camera cuts, or null when no Sequencer registered it. */
static TSharedPtr<FUICommandInfo>
FindSingleCameraCutTrackEditorLockCommand()
{
    return FInputBindingManager::Get().FindCommandInContext( FName( TEXT( "SingleCameraCutTrack" ) ), FName( TEXT( "ToggleLockCamera" ) ) );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorSupportsSingleCameraCutTracksTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.SupportsSingleCameraCutTracks", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorSupportsSingleCameraCutTracksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );

    const bool bSupported = TrackEditor->SupportsType( UMovieSceneSingleCameraCutTrack::StaticClass() );

    TestTrue( TEXT( "The single camera cut track editor edits the single camera cut tracks" ), bSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDoesNotSupportEngineCameraCutTracksTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DoesNotSupportEngineCameraCutTracks", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDoesNotSupportEngineCameraCutTracksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );

    const bool bSupported = TrackEditor->SupportsType( UMovieSceneCameraCutTrack::StaticClass() );

    TestFalse( TEXT( "The single camera cut track editor does not edit the camera cut tracks of the engine" ), bSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorSupportsShotSequencesTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.SupportsShotSequences", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorSupportsShotSequencesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );

    const bool bSupported = TrackEditor->SupportsSequence( Shot );

    TestTrue( TEXT( "The single camera cut track editor is available in a shot" ), bSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorSupportsBoardSequencesTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.SupportsBoardSequences", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorSupportsBoardSequencesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );

    const bool bSupported = TrackEditor->SupportsSequence( Board );

    // A Sequencer opened on a board only creates the track editors available in the board: the shots it plays need this one
    TestTrue( TEXT( "The single camera cut track editor is available in a board" ), bSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorSectionInterfaceIsTheSingleCameraCutOneTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.SectionInterfaceIsTheSingleCameraCutOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorSectionInterfaceIsTheSingleCameraCutOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( FGuid() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );

    const TSharedRef<ISequencerSection> SectionInterface = TrackEditor->MakeSectionInterface( *Section, *TestShot.Track, FGuid() );

    // The generic interface of the Sequencer gives no title to a section
    TestEqual( TEXT( "The interface the track editor makes for a camera cut is the one of the single camera cuts: it tells that the cut has no binding" ), SectionInterface->GetSectionTitle().BuildSourceString(), FString( TEXT( "No Object Binding specified." ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropOnAnotherTrackIsNotAllowedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropOnAnotherTrackIsNotAllowed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropOnAnotherTrackIsNotAllowedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( TestShot.Sequences.CreateBoard() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { Camera } ) );
    FSequencerDragDropParams DropParams = MakeSingleCameraCutTrackEditorDropParams( BoardTrack, 10 );

    const bool bAllowed = TrackEditor->OnAllowDrop( DragDropEvent, DropParams );

    TestFalse( TEXT( "A camera dragged over a board track is refused by the single camera cut track editor" ), bAllowed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropOfSomethingElseThanActorsIsNotAllowedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropOfSomethingElseThanActorsIsNotAllowed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropOfSomethingElseThanActorsIsNotAllowedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );
    const TSharedRef<FDecoratedDragDropOp> OtherDrag = MakeShared<FDecoratedDragDropOp>();
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, OtherDrag );
    FSequencerDragDropParams DropParams = MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 );

    const bool bAllowed = TrackEditor->OnAllowDrop( DragDropEvent, DropParams );

    TestFalse( TEXT( "A drag which is not a drag of actors is refused over a single camera cut track" ), bAllowed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropOfActorWithoutCameraIsNotAllowedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropOfActorWithoutCameraIsNotAllowed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropOfActorWithoutCameraIsNotAllowedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !MeshActor )
    {
        AddError( TEXT( "The actor of the test is not spawned" ) );
        return false;
    }
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { MeshActor } ) );
    FSequencerDragDropParams DropParams = MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 );

    const bool bAllowed = TrackEditor->OnAllowDrop( DragDropEvent, DropParams );

    TestFalse( TEXT( "A dragged actor without camera component is refused over a single camera cut track" ), bAllowed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropOfCameraIsAllowedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropOfCameraIsAllowed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropOfCameraIsAllowedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { Camera } ) );
    FSequencerDragDropParams DropParams = MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 );

    const bool bAllowed = TrackEditor->OnAllowDrop( DragDropEvent, DropParams );

    TestTrue( TEXT( "A dragged camera is accepted over a single camera cut track" ), bAllowed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAllowedDropSpansUntilTheEndOfTheShotTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AllowedDropSpansUntilTheEndOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAllowedDropSpansUntilTheEndOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( BareSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { Camera } ) );
    FSequencerDragDropParams DropParams = MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 );

    TrackEditor->OnAllowDrop( DragDropEvent, DropParams );

    // 48 frames of 1000 ticks
    TestEqual( TEXT( "A camera dragged over an empty track of a shot of 48 frames previews a cut ending at the frame 48" ), DropParams.FrameRange.GetUpperBoundValue().Value, 48000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropOnAnotherTrackIsNotHandledTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropOnAnotherTrackIsNotHandled", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropOnAnotherTrackIsNotHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( TestShot.Sequences.CreateBoard() );
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { Camera } ) );

    const FReply Reply = TrackEditor->OnDrop( DragDropEvent, MakeSingleCameraCutTrackEditorDropParams( BoardTrack, 10 ) );

    TestFalse( TEXT( "A camera dropped on a board track is not handled by the single camera cut track editor" ), Reply.IsEventHandled() );
    TestEqual( TEXT( "A camera dropped on a board track adds no camera cut to the shot" ), TestShot.GetCutCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropOfSomethingElseThanActorsIsNotHandledTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropOfSomethingElseThanActorsIsNotHandled", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropOfSomethingElseThanActorsIsNotHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    const TSharedRef<FDecoratedDragDropOp> OtherDrag = MakeShared<FDecoratedDragDropOp>();
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, OtherDrag );

    const FReply Reply = TrackEditor->OnDrop( DragDropEvent, MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 ) );

    TestFalse( TEXT( "A drop which is not a drop of actors is not handled by the single camera cut track editor" ), Reply.IsEventHandled() );
    TestEqual( TEXT( "A drop which is not a drop of actors adds no camera cut to the shot" ), TestShot.GetCutCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropWithoutActorIsNotHandledTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropWithoutActorIsNotHandled", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropWithoutActorIsNotHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( {} ) );

    const FReply Reply = TrackEditor->OnDrop( DragDropEvent, MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 ) );

    TestFalse( TEXT( "A drop of actors holding no actor is not handled by the single camera cut track editor" ), Reply.IsEventHandled() );
    TestEqual( TEXT( "A drop of actors holding no actor adds no camera cut to the shot" ), TestShot.GetCutCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDropOfCameraIsHandledTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DropOfCameraIsHandled", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDropOfCameraIsHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    // The engine pilots the current level viewport with a camera which gets its binding: this one, not the one of the user
    FTestLevelViewportClient ViewportClient;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { Camera } ) );

    const FReply Reply = TrackEditor->OnDrop( DragDropEvent, MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 ) );

    TestTrue( TEXT( "A camera dropped on a single camera cut track is handled by the single camera cut track editor" ), Reply.IsEventHandled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDroppedCameraBecomesTheCameraOfTheCutTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DroppedCameraBecomesTheCameraOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDroppedCameraBecomesTheCameraOfTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    // The engine pilots the current level viewport with a camera which gets its binding: this one, not the one of the user
    FTestLevelViewportClient ViewportClient;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { Camera } ) );

    TrackEditor->OnDrop( DragDropEvent, MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 ) );
    TestSequencer.Refresh();

    const UMovieSceneSingleCameraCutSection* Cut = TestShot.GetCut();
    if( TestNotNull( TEXT( "A camera dropped on an empty single camera cut track adds a camera cut" ), Cut ) )
    {
        const UCameraComponent* CutCamera = Cut->GetFirstCamera( TestSequencer.GetPlayer(), MovieSceneSequenceID::Root );
        TestTrue( TEXT( "The camera cut added by the drop shows the dropped camera" ), CutCamera == Camera->GetCineCameraComponent() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorDroppedBoundCameraKeepsItsBindingTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.DroppedBoundCameraKeepsItsBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorDroppedBoundCameraKeepsItsBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    const FGuid CameraGuid = TestShot.PossessActor( Camera );
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = FSingleCameraCutTrackEditor::CreateTrackEditor( TestSequencer.Sequencer.ToSharedRef() );
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, MakeSingleCameraCutTrackEditorActorDrag( { Camera } ) );

    TrackEditor->OnDrop( DragDropEvent, MakeSingleCameraCutTrackEditorDropParams( TestShot.Track, 10 ) );

    TestEqual( TEXT( "A dropped camera which already has a binding in the shot gets no second binding" ), TestShot.MovieScene->GetPossessableCount(), 1 );
    const UMovieSceneSingleCameraCutSection* Cut = TestShot.GetCut();
    if( TestNotNull( TEXT( "A camera dropped on an empty single camera cut track adds a camera cut" ), Cut ) )
    {
        TestTrue( TEXT( "The camera cut added by the drop shows the binding the camera already had" ), Cut->GetCameraBindingID().GetGuid() == CameraGuid );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorLockCommandLocksTheViewportToTheCameraCutsTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.LockCommandLocksTheViewportToTheCameraCuts", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorLockCommandLocksTheViewportToTheCameraCutsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedPtr<FUICommandInfo> LockCommand = FindSingleCameraCutTrackEditorLockCommand();
    if( !TestTrue( TEXT( "A Sequencer opened on a shot registers the command toggling the lock of the viewport to the camera cuts" ), LockCommand.IsValid() ) )
    {
        return false;
    }

    const bool bExecuted = BareSequencer.Sequencer->GetCommandBindings()->ExecuteAction( LockCommand.ToSharedRef() );

    TestTrue( TEXT( "A Sequencer opened on a shot executes the command toggling the lock of the viewport to the camera cuts" ), bExecuted );
    TestTrue( TEXT( "The command locks the viewport to the camera cuts when it is not locked" ), BareSequencer.Sequencer->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorLockCommandUnlocksTheLockedViewportTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.LockCommandUnlocksTheLockedViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorLockCommandUnlocksTheLockedViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedPtr<FUICommandInfo> LockCommand = FindSingleCameraCutTrackEditorLockCommand();
    if( !TestTrue( TEXT( "A Sequencer opened on a shot registers the command toggling the lock of the viewport to the camera cuts" ), LockCommand.IsValid() ) )
    {
        return false;
    }
    // This only stores the state of the lock in the Sequencer: nothing is saved
    BareSequencer.Sequencer->SetPerspectiveViewportCameraCutEnabled( true );

    const bool bExecuted = BareSequencer.Sequencer->GetCommandBindings()->ExecuteAction( LockCommand.ToSharedRef() );

    TestTrue( TEXT( "A Sequencer opened on a shot executes the command toggling the lock of the viewport to the camera cuts" ), bExecuted );
    TestFalse( TEXT( "The command unlocks the viewport from the camera cuts when it is locked" ), BareSequencer.Sequencer->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionTitleIsTheLabelOfTheCameraTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.TitleIsTheLabelOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionTitleIsTheLabelOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    Camera->SetActorLabel( TEXT( "CutTitleCamera" ), /* bMarkDirty */ false );
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.PossessActor( Camera ) );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const FText Title = SectionInterface.Interface->GetSectionTitle();

    TestEqual( TEXT( "The title of a camera cut is the label of its camera" ), Title.BuildSourceString(), FString( TEXT( "CutTitleCamera" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionTitleTellsNoBindingIsSpecifiedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.TitleTellsNoBindingIsSpecified", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionTitleTellsNoBindingIsSpecifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( FGuid() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const FText Title = SectionInterface.Interface->GetSectionTitle();

    TestEqual( TEXT( "The title of a camera cut without binding tells that no binding is specified" ), Title.BuildSourceString(), FString( TEXT( "No Object Binding specified." ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionTitleTellsTheBindingIsMissingTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.TitleTellsTheBindingIsMissing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionTitleTellsTheBindingIsMissingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTrackEditorMissingCameraGuid );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const FText Title = SectionInterface.Interface->GetSectionTitle();

    TestEqual( TEXT( "The title of a camera cut whose binding is not in the shot tells that the binding is missing" ), Title.BuildSourceString(), FString( TEXT( "Object Binding / Bound Object is missing!" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionViewCameraIsTheCameraOfTheCutTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.ViewCameraIsTheCameraOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionViewCameraIsTheCameraOfTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.PossessActor( Camera ) );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const UCameraComponent* ViewCamera = SectionInterface.Interface->GetViewCamera();

    TestTrue( TEXT( "The thumbnails of a camera cut are seen through the camera of the cut" ), ViewCamera == Camera->GetCineCameraComponent() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionTrailingResizeMovesTheEndTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.TrailingResizeMovesTheEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionTrailingResizeMovesTheEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.AddCameraBinding() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    SectionInterface.Interface->ResizeSection( SSRM_TrailingEdge, FrameToTick( 24 ) );

    TestTrue( TEXT( "The end of a camera cut of 48 frames dragged to the frame 24 gives a cut on the frames [0, 24)" ), Section->GetRange() == FramesToRange( 0, 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionLeadingResizeIsIgnoredTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.LeadingResizeIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionLeadingResizeIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.AddCameraBinding() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    SectionInterface.Interface->ResizeSection( SSRM_LeadingEdge, FrameToTick( 12 ) );

    TestTrue( TEXT( "The start of a camera cut of 48 frames dragged to the frame 12 leaves the cut on the frames [0, 48)" ), Section->GetRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionSingleTimeIsStoredAsThumbnailOffsetTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.SingleTimeIsStoredAsThumbnailOffset", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionSingleTimeIsStoredAsThumbnailOffsetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.AddCameraBinding() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    SectionInterface.Interface->SetSingleTime( 1.5 );

    TestEqual( TEXT( "The single thumbnail of a camera cut starting at the frame 0, asked at 1.5 seconds, is drawn 1.5 seconds after the start of the cut" ), Section->GetThumbnailReferenceOffset(), 1.5f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionThumbnailKeysAreTheCameraKeyTimesInSecondsTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.ThumbnailKeysAreTheCameraKeyTimesInSeconds", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionThumbnailKeysAreTheCameraKeyTimesInSecondsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const FGuid CameraGuid = TestShot.AddCameraBinding();
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( CameraGuid );
    UMovieSceneSection* TransformSection = TestShot.AddTransformSection( CameraGuid );
    AddSingleCameraCutTrackEditorLocationKey( TransformSection, 12 );
    AddSingleCameraCutTrackEditorLocationKey( TransformSection, 36 );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const TArray<double> ThumbnailKeys = SectionInterface.Interface->GetThumbnailKeys();

    TestEqual( TEXT( "A camera keyed at the frames 12 and 36, at 24 frames per second, gives thumbnails at 0.5 and 1.5 seconds" ), SingleCameraCutTrackEditorSecondsToString( ThumbnailKeys ), FString( TEXT( "0.5,1.5" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionThumbnailKeyIsTheCutStartWithoutCameraKeyTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.ThumbnailKeyIsTheCutStartWithoutCameraKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionThumbnailKeyIsTheCutStartWithoutCameraKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const FGuid CameraGuid = TestShot.AddCameraBinding();
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( CameraGuid );
    TestShot.AddTransformSection( CameraGuid );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const TArray<double> ThumbnailKeys = SectionInterface.Interface->GetThumbnailKeys();

    TestEqual( TEXT( "A camera whose transform has no key gives one thumbnail, at the start of the cut" ), SingleCameraCutTrackEditorSecondsToString( ThumbnailKeys ), FString( TEXT( "0.0" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionThumbnailKeysFollowTheChangesOfTheShotTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.ThumbnailKeysFollowTheChangesOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionThumbnailKeysFollowTheChangesOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const FGuid CameraGuid = TestShot.AddCameraBinding();
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( CameraGuid );
    UMovieSceneSection* TransformSection = TestShot.AddTransformSection( CameraGuid );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    AddSingleCameraCutTrackEditorLocationKey( TransformSection, 24 );
    BareSequencer.Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::TrackValueChanged );

    const TArray<double> ThumbnailKeys = SectionInterface.Interface->GetThumbnailKeys();
    TestEqual( TEXT( "A key added to the camera at the frame 24, once the Sequencer is told, gives a thumbnail at 1 second" ), SingleCameraCutTrackEditorSecondsToString( ThumbnailKeys ), FString( TEXT( "1.0" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
