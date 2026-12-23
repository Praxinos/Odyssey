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
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/StaticMeshActor.h"
#include "Framework/Commands/InputBindingManager.h"
#include "Framework/Commands/InputChord.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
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
#include "MovieSceneTrackEditor.h"
#include "Styling/SlateTypes.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "TrackEditorThumbnail/TrackEditorThumbnailPool.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "UObject/NameTypes.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "SingleCameraCutTrack/SingleCameraCutSection.h"
#include "SingleCameraCutTrack/SingleCameraCutTrackEditor.h"
#include "Tests/Access/EposTracksEditorTestAccess_SingleCameraCutSection.h"
#include "Tests/Access/EposTracksEditorTestAccess_SingleCameraCutTrackEditor.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-178: SupportsSequence without sequence;
// - EPOS-BUG-184: a camera cut added to a read-only movie scene, and the track found or created in it;
// - EPOS-BUG-185, EPOS-BUG-247: the level sequences accepted by SupportsSequence, and what a camera cut does in them;
// - EPOS-BUG-186: a drop holding actors without camera next to a camera (each drop of these tests holds one actor);
// - EPOS-BUG-187: OnRelease on a track editor whose commands were never bound (the track editors created by these tests are never released);
// - EPOS-BUG-188: a trailing resize at or before the frame 0;
// - EPOS-BUG-192: the key chord of the lock command (the command is executed by its name, not by its chord; the chord the tooltip
//   of the lock button shows is read from the registered command, not expected as a literal);
// - EPOS-BUG-215: the thumbnail keys of a cut without camera binding, or whose camera has no transform track (no default key);
// - EPOS-BUG-019: the order of the thumbnail keys when several channels of the camera are keyed at different times (one channel is keyed here);
// - not yet in the list (reported by the review of these tests): the start of the range previewed by OnAllowDrop, which is the dragged frame
//   while the cut created by the drop always starts at the frame 0 (only the end of the preview is asserted).
// Not tested either:
// - the menus themselves (add track entry, camera picker, binding picker) and the lock button of the outliner: only their handlers
//   are called, through the access of the tests (Tests/Access); the lambdas of the menu builders and the column of the lock button are
//   not reachable here (the Slate tests of SingleCameraCut click them). The context menu of a camera cut is built here without being opened;
// - a camera hidden from the outliner, which the camera picker refuses: only the engine hides an actor from the outliner;
// - the camera of a cut bound to a spawnable which is not spawned (its template);
// - a camera set by the context menu of a cut whose movie scene is read-only, or without camera;
// - the undo of a dropped or picked camera: only the undo of the added track and of the camera set by the context menu are tested
//   (Undo tests of this category);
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
        return AddTestSingleCameraCut( *Track, CameraGuid );
    }

    /** Add a camera binding to the shot, bound to no object. */
    FGuid AddCameraBinding()
    {
        return MovieScene->AddPossessable( FString( TEXT( "Camera" ) ), ACineCameraActor::StaticClass() );
    }

    /** Add a binding to the shot, and bind an actor of the world of the editor to it. */
    FGuid PossessActor( AActor* Actor )
    {
        return PossessTestActor( *Shot, *Actor );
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

    /** Return the camera cut of the shot holding exactly one, or null. */
    UMovieSceneSingleCameraCutSection* GetCut() const
    {
        return GetOnlySingleCameraCut( *Track );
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

/**
 * Build the context menu of a camera cut in a new menu, and return the texts this menu shows, from top to bottom:
 * the titles of its parts, in upper case like a menu shows them, and the labels of its entries.
 *
 * The menu is not opened: its widget is built without window.
 */
static TArray<FString>
BuildSingleCameraCutTrackEditorContextMenuTexts( FSingleCameraCutSection& Interface )
{
    FMenuBuilder MenuBuilder( /* bInShouldCloseWindowAfterMenuSelection */ true, nullptr );
    Interface.BuildSectionContextMenu( MenuBuilder, FGuid() );

    TArray<FString> MenuTexts;
    AddTestWidgetTexts( MenuBuilder.MakeWidget(), MenuTexts );

    return MenuTexts;
}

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

/**
 * Return a single camera cut track editor created on a Sequencer, like the Sequencer creates its own one.
 *
 * It is typed, so that the access of the tests (FSingleCameraCutTrackEditor::FTest) reaches its non-public members.
 */
static TSharedRef<FSingleCameraCutTrackEditor>
MakeSingleCameraCutTrackEditorForTest( const TSharedPtr<ISequencer>& Sequencer )
{
    return MakeShared<FSingleCameraCutTrackEditor>( Sequencer.ToSharedRef() );
}

/**
 * Return what the tooltip of the lock button shows after its sentence: a space then the key chord of the lock command,
 * or nothing when the command has no key chord.
 *
 * The key chord is the one of the user of the editor: it is read from the registered command, not expected as a literal.
 */
static FString
GetSingleCameraCutTrackEditorLockChordSuffix()
{
    const TSharedPtr<FUICommandInfo> LockCommand = FindSingleCameraCutTrackEditorLockCommand();
    if( !LockCommand.IsValid() )
    {
        return FString();
    }

    const TSharedRef<const FInputChord> LockChord = LockCommand->GetFirstValidChord();

    return LockChord->IsValidChord() ? FString( TEXT( " " ) ) + LockChord->GetInputText().BuildSourceString() : FString();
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

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryCanExecuteWithoutCameraCutTrackTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AddTrackEntryCanExecuteWithoutCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryCanExecuteWithoutCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );

    const bool bCanExecute = FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutTrackMenuEntryCanExecute( *TrackEditor );

    TestTrue( TEXT( "The entry adding the single camera cut track can be executed in a shot without camera cut track" ), bCanExecute );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryCannotExecuteWithCameraCutTrackTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AddTrackEntryCannotExecuteWithCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryCannotExecuteWithCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );

    const bool bCanExecute = FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutTrackMenuEntryCanExecute( *TrackEditor );

    TestFalse( TEXT( "The entry adding the single camera cut track cannot be executed in a shot which already has its camera cut track" ), bCanExecute );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryIsVisibleInAShotTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AddTrackEntryIsVisibleInAShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryIsVisibleInAShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );

    const bool bVisible = FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutTrackMenuEntryIsVisible( *TrackEditor );

    TestTrue( TEXT( "The entry adding the single camera cut track is shown while a shot is focused" ), bVisible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryIsNotVisibleInABoardTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AddTrackEntryIsNotVisibleInABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryIsNotVisibleInABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateBoard() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );

    const bool bVisible = FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutTrackMenuEntryIsVisible( *TrackEditor );

    // The track editor exists in a board only for the shots the board plays (see SupportsBoardSequences)
    TestFalse( TEXT( "The entry adding the single camera cut track is hidden while a board is focused" ), bVisible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryAddsTheSingleCameraCutTrackTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AddTrackEntryAddsTheSingleCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAddTrackEntryAddsTheSingleCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    // The entry reuses a camera cut track the shot already has: the test would then pass without the entry adding anything
    if( Shot->GetMovieScene()->GetCameraCutTrack() )
    {
        AddError( TEXT( "The shot of the test already has a camera cut track: the test cannot run" ) );
        return false;
    }
    // The track editor records its change in the history of the editor: the scope forgets it at the end of the test
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( TestSequencer.Sequencer );

    FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutTrackMenuEntryExecute( *TrackEditor );

    const UMovieSceneSingleCameraCutTrack* AddedTrack = Cast<UMovieSceneSingleCameraCutTrack>( Shot->GetMovieScene()->GetCameraCutTrack() );
    TestNotNull( TEXT( "The entry gives to a shot without camera cut track a camera cut track which is a single camera cut track" ), AddedTrack );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorFindOrCreateTrackReusesTheTrackOfTheShotTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.FindOrCreateTrackReusesTheTrackOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorFindOrCreateTrackReusesTheTrackOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );

    const UMovieSceneSingleCameraCutTrack* FoundTrack = FSingleCameraCutTrackEditor::FTest::FindOrCreateSingleCameraCutTrack( *TrackEditor );

    TestTrue( TEXT( "The track found in a shot which already has its single camera cut track is this track" ), FoundTrack == TestShot.Track );
    TestTrue( TEXT( "The camera cut track of the shot is still the one it had" ), TestShot.MovieScene->GetCameraCutTrack() == TestShot.Track );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAddKeyInternalAddsACutShowingTheBindingTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AddKeyInternalAddsACutShowingTheBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAddKeyInternalAddsACutShowingTheBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const FGuid CameraGuid = TestShot.AddCameraBinding();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( TestSequencer.Sequencer );

    FSingleCameraCutTrackEditor::FTest::AddKeyInternal( *TrackEditor, FrameToTick( 0 ), CameraGuid );

    const UMovieSceneSingleCameraCutSection* Cut = TestShot.GetCut();
    if( TestNotNull( TEXT( "A key added at the frame 0 of an empty single camera cut track adds a camera cut" ), Cut ) )
    {
        TestTrue( TEXT( "The camera cut added by the key shows the binding given with the key" ), Cut->GetCameraBindingID().GetGuid() == CameraGuid );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorAddKeyInternalReportsTheCutItCreatesTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.AddKeyInternalReportsTheCutItCreates", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorAddKeyInternalReportsTheCutItCreatesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const FGuid CameraGuid = TestShot.AddCameraBinding();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( TestSequencer.Sequencer );

    const FKeyPropertyResult Result = FSingleCameraCutTrackEditor::FTest::AddKeyInternal( *TrackEditor, FrameToTick( 0 ), CameraGuid );

    // The Sequencer is told of the change, and selects the new cut, from what this result reports
    TestTrue( TEXT( "A key added to a single camera cut track reports the track as modified" ), Result.bTrackModified );
    const UMovieSceneSingleCameraCutSection* Cut = TestShot.GetCut();
    if( TestNotNull( TEXT( "A key added at the frame 0 of an empty single camera cut track adds a camera cut" ), Cut )
        && TestEqual( TEXT( "A key added to a single camera cut track reports 1 created section" ), Result.SectionsCreated.Num(), 1 ) )
    {
        TestTrue( TEXT( "The section reported as created by the key is the camera cut of the shot" ), Result.SectionsCreated[0].Get() == Cut );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorPickedBindingBecomesTheCameraOfTheCutTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.PickedBindingBecomesTheCameraOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorPickedBindingBecomesTheCameraOfTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const FGuid CameraGuid = TestShot.AddCameraBinding();
    const FMovieSceneObjectBindingID PickedBindingID = UE::MovieScene::FRelativeObjectBindingID( CameraGuid );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( TestSequencer.Sequencer );

    FSingleCameraCutTrackEditor::FTest::CreateNewSectionFromBinding( *TrackEditor, PickedBindingID );

    const UMovieSceneSingleCameraCutSection* Cut = TestShot.GetCut();
    if( TestNotNull( TEXT( "A binding of the shot picked for an empty single camera cut track adds a camera cut" ), Cut ) )
    {
        TestTrue( TEXT( "The camera cut added by the binding picker shows the picked binding" ), Cut->GetCameraBindingID().GetGuid() == CameraGuid );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorCameraIsPickableTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.CameraIsPickable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorCameraIsPickableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );

    const bool bPickable = FSingleCameraCutTrackEditor::FTest::IsCameraPickable( *TrackEditor, Camera );

    TestTrue( TEXT( "A camera of the world is offered by the camera picker of the single camera cut track" ), bPickable );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorActorWithoutCameraIsNotPickableTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.ActorWithoutCameraIsNotPickable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorActorWithoutCameraIsNotPickableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    const AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !MeshActor )
    {
        AddError( TEXT( "The actor of the test is not spawned" ) );
        return false;
    }
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );

    const bool bPickable = FSingleCameraCutTrackEditor::FTest::IsCameraPickable( *TrackEditor, MeshActor );

    TestFalse( TEXT( "An actor of the world without camera component is not offered by the camera picker of the single camera cut track" ), bPickable );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorPickedCameraBecomesTheCameraOfTheCutTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.PickedCameraBecomesTheCameraOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorPickedCameraBecomesTheCameraOfTheCutTest::RunTest( const FString& Parameters )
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
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( TestSequencer.Sequencer );

    FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutComboButtonMenuEntryExecute( *TrackEditor, Camera );
    TestSequencer.Refresh();

    const UMovieSceneSingleCameraCutSection* Cut = TestShot.GetCut();
    if( TestNotNull( TEXT( "A camera of the world picked for an empty single camera cut track adds a camera cut" ), Cut ) )
    {
        const UCameraComponent* CutCamera = Cut->GetFirstCamera( TestSequencer.GetPlayer(), MovieSceneSequenceID::Root );
        TestTrue( TEXT( "The camera cut added by the camera picker shows the picked camera" ), CutCamera == Camera->GetCineCameraComponent() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorPickedBoundCameraKeepsItsBindingTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.PickedBoundCameraKeepsItsBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorPickedBoundCameraKeepsItsBindingTest::RunTest( const FString& Parameters )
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
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( TestSequencer.Sequencer );

    FSingleCameraCutTrackEditor::FTest::HandleAddSingleCameraCutComboButtonMenuEntryExecute( *TrackEditor, Camera );

    TestEqual( TEXT( "A picked camera which already has a binding in the shot gets no second binding" ), TestShot.MovieScene->GetPossessableCount(), 1 );
    const UMovieSceneSingleCameraCutSection* Cut = TestShot.GetCut();
    if( TestNotNull( TEXT( "A camera of the world picked for an empty single camera cut track adds a camera cut" ), Cut ) )
    {
        TestTrue( TEXT( "The camera cut added by the camera picker shows the binding the camera already had" ), Cut->GetCameraBindingID().GetGuid() == CameraGuid );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorLockButtonIsUncheckedWhileTheViewportIsNotLockedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.LockButtonIsUncheckedWhileTheViewportIsNotLocked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorLockButtonIsUncheckedWhileTheViewportIsNotLockedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );
    // This only stores the state of the lock in the Sequencer: nothing is saved
    BareSequencer.Sequencer->SetPerspectiveViewportCameraCutEnabled( false );

    const ECheckBoxState LockState = FSingleCameraCutTrackEditor::FTest::IsCameraLocked( *TrackEditor );

    TestTrue( TEXT( "The lock button of the single camera cut track is unchecked while the viewport is not locked to the camera cuts" ), LockState == ECheckBoxState::Unchecked );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorLockButtonIsCheckedWhileTheViewportIsLockedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.LockButtonIsCheckedWhileTheViewportIsLocked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorLockButtonIsCheckedWhileTheViewportIsLockedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );
    // This only stores the state of the lock in the Sequencer: nothing is saved
    BareSequencer.Sequencer->SetPerspectiveViewportCameraCutEnabled( true );

    const ECheckBoxState LockState = FSingleCameraCutTrackEditor::FTest::IsCameraLocked( *TrackEditor );

    TestTrue( TEXT( "The lock button of the single camera cut track is checked while the viewport is locked to the camera cuts" ), LockState == ECheckBoxState::Checked );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorLockButtonTooltipOffersToLockTheUnlockedViewportTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.LockButtonTooltipOffersToLockTheUnlockedViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorLockButtonTooltipOffersToLockTheUnlockedViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );
    // This only stores the state of the lock in the Sequencer: nothing is saved
    BareSequencer.Sequencer->SetPerspectiveViewportCameraCutEnabled( false );

    const FText ToolTip = FSingleCameraCutTrackEditor::FTest::GetLockCameraToolTip( *TrackEditor );

    TestEqual( TEXT( "The tooltip of the lock button offers to lock the viewport while it is not locked to the camera cuts" ), ToolTip.BuildSourceString(), FString( TEXT( "Lock Viewport to Camera Cuts" ) ) + GetSingleCameraCutTrackEditorLockChordSuffix() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutTrackEditorLockButtonTooltipOffersToUnlockTheLockedViewportTest, "Odyssey.Epos.TracksEditor.SingleCameraCutTrackEditor.LockButtonTooltipOffersToUnlockTheLockedViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutTrackEditorLockButtonTooltipOffersToUnlockTheLockedViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedRef<FSingleCameraCutTrackEditor> TrackEditor = MakeSingleCameraCutTrackEditorForTest( BareSequencer.Sequencer );
    // This only stores the state of the lock in the Sequencer: nothing is saved
    BareSequencer.Sequencer->SetPerspectiveViewportCameraCutEnabled( true );

    const FText ToolTip = FSingleCameraCutTrackEditor::FTest::GetLockCameraToolTip( *TrackEditor );

    TestEqual( TEXT( "The tooltip of the lock button offers to unlock the viewport while it is locked to the camera cuts" ), ToolTip.BuildSourceString(), FString( TEXT( "Unlock Viewport from Camera Cuts" ) ) + GetSingleCameraCutTrackEditorLockChordSuffix() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionCameraOfTheWorldCanBeSelectedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.CameraOfTheWorldCanBeSelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionCameraOfTheWorldCanBeSelectedTest::RunTest( const FString& Parameters )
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
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( FGuid() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const bool bCanSelect = FSingleCameraCutSection::FTest::CanSelectCameraActor( *SectionInterface.Interface, Camera );

    TestTrue( TEXT( "The context menu of a camera cut can select a camera which is in a world" ), bCanSelect );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionNoCameraCannotBeSelectedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.NoCameraCannotBeSelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionNoCameraCannotBeSelectedTest::RunTest( const FString& Parameters )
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

    const bool bCanSelect = FSingleCameraCutSection::FTest::CanSelectCameraActor( *SectionInterface.Interface, nullptr );

    TestFalse( TEXT( "The context menu of a camera cut cannot select a camera which does not exist" ), bCanSelect );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionCameraOutOfAnyWorldCannotBeSelectedTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.CameraOutOfAnyWorldCannotBeSelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionCameraOutOfAnyWorldCannotBeSelectedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    // Like the template of a spawnable camera which is not spawned: an actor owned by the movie scene, in no level
    ACineCameraActor* CameraTemplate = NewObject<ACineCameraActor>( TestShot.MovieScene, NAME_None, RF_Transient );
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( FGuid() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const bool bCanSelect = FSingleCameraCutSection::FTest::CanSelectCameraActor( *SectionInterface.Interface, CameraTemplate );

    TestFalse( TEXT( "The context menu of a camera cut cannot select a camera which is in no world" ), bCanSelect );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionContextMenuListsTheOtherCamerasSortedByLabelTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.ContextMenuListsTheOtherCamerasSortedByLabel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionContextMenuListsTheOtherCamerasSortedByLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    ACineCameraActor* CutCamera = SpawnTestLabelledCineCamera( Actors, TEXT( "Epos Menu Cut Camera" ) );
    // Spawned against the order of their labels: the world gives its actors in the order of their creation
    const ACineCameraActor* ZetaCamera = SpawnTestLabelledCineCamera( Actors, TEXT( "Epos Menu Zeta" ) );
    const ACineCameraActor* AlphaCamera = SpawnTestLabelledCineCamera( Actors, TEXT( "Epos Menu Alpha" ) );
    if( !CutCamera || !ZetaCamera || !AlphaCamera )
    {
        AddError( TEXT( "The cameras of the test are not spawned" ) );
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.PossessActor( CutCamera ) );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const TArray<FString> MenuTexts = BuildSingleCameraCutTrackEditorContextMenuTexts( *SectionInterface.Interface );

    // The world of the user may hold other cameras, listed too: only the order of the cameras of the test is known
    const int32 TitleIndex = MenuTexts.IndexOfByKey( FString( TEXT( "CHANGE CAMERA" ) ) );
    const int32 AlphaIndex = MenuTexts.IndexOfByKey( FString( TEXT( "Epos Menu Alpha" ) ) );
    const int32 ZetaIndex = MenuTexts.IndexOfByKey( FString( TEXT( "Epos Menu Zeta" ) ) );
    if( TestTrue( TEXT( "The context menu of a camera cut has a 'Change Camera' part" ), TitleIndex != INDEX_NONE )
        && TestTrue( TEXT( "The context menu of a camera cut shows the first other camera in the order of the labels" ), AlphaIndex != INDEX_NONE )
        && TestTrue( TEXT( "The context menu of a camera cut shows the last other camera in the order of the labels" ), ZetaIndex != INDEX_NONE ) )
    {
        TestTrue( TEXT( "The other cameras of the context menu of a camera cut are under the title 'Change Camera'" ), TitleIndex < AlphaIndex );
        TestTrue( TEXT( "The other cameras of the context menu of a camera cut are in the order of their labels" ), AlphaIndex < ZetaIndex );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionContextMenuDoesNotOfferToChangeToTheCameraOfTheCutTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.ContextMenuDoesNotOfferToChangeToTheCameraOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionContextMenuDoesNotOfferToChangeToTheCameraOfTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    ACineCameraActor* CutCamera = SpawnTestLabelledCineCamera( Actors, TEXT( "Epos Menu Cut Camera" ) );
    // The other camera tells that the cameras of the world are listed by the menu
    const ACineCameraActor* OtherCamera = SpawnTestLabelledCineCamera( Actors, TEXT( "Epos Menu Other Camera" ) );
    if( !CutCamera || !OtherCamera )
    {
        AddError( TEXT( "The cameras of the test are not spawned" ) );
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.PossessActor( CutCamera ) );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );

    const TArray<FString> MenuTexts = BuildSingleCameraCutTrackEditorContextMenuTexts( *SectionInterface.Interface );

    // The label of the camera of the cut is still in the menu, inside the text of its 'Select' entry
    if( TestTrue( TEXT( "The context menu of a camera cut lists the cameras of the world: it shows the other camera of the test" ), MenuTexts.Contains( FString( TEXT( "Epos Menu Other Camera" ) ) ) )
        && TestTrue( TEXT( "The context menu of a camera cut knows the camera of the cut: it offers to select it" ), MenuTexts.Contains( FString( TEXT( "Select Epos Menu Cut Camera" ) ) ) ) )
    {
        TestFalse( TEXT( "The context menu of a camera cut has an entry changing its camera to the camera it already shows" ), MenuTexts.Contains( FString( TEXT( "Epos Menu Cut Camera" ) ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionSelectCameraEntrySelectsTheCameraTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.SelectCameraEntrySelectsTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionSelectCameraEntrySelectsTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTrackEditorTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    FTestEditorActors Actors;
    // Gives back to the user the selection of the editor at the end of the test
    FTestEditorWorldScope WorldScope;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned" ) );
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( FGuid() );
    FTestBareSequencer BareSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( BareSequencer.Sequencer, *Section );
    const USelection* SelectedActors = GEditor->GetSelectedActors();
    if( SelectedActors->IsSelected( Camera ) )
    {
        AddError( TEXT( "The camera of the test is selected before the entry is executed: the test cannot run" ) );
        return false;
    }

    FSingleCameraCutSection::FTest::HandleSelectCameraMenuEntryExecute( *SectionInterface.Interface, Camera );

    TestTrue( TEXT( "The entry of the context menu of a camera cut selecting a camera selects this camera in the editor" ), SelectedActors->IsSelected( Camera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionSetCameraEntryShowsTheBindingOfTheCameraTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.SetCameraEntryShowsTheBindingOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionSetCameraEntryShowsTheBindingOfTheCameraTest::RunTest( const FString& Parameters )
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
    // The cut first shows another binding of the shot, bound to no object
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.AddCameraBinding() );
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( TestSequencer.Sequencer, *Section );

    FSingleCameraCutSection::FTest::HandleSetCameraMenuEntryExecute( *SectionInterface.Interface, Camera );

    TestTrue( TEXT( "A camera cut whose camera is changed to a camera already bound in the shot shows the binding of this camera" ), Section->GetCameraBindingID().GetGuid() == CameraGuid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSingleCameraCutSectionSetCameraEntryBindsTheCameraWithoutBindingTest, "Odyssey.Epos.TracksEditor.SingleCameraCutSection.SetCameraEntryBindsTheCameraWithoutBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSingleCameraCutSectionSetCameraEntryBindsTheCameraWithoutBindingTest::RunTest( const FString& Parameters )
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
    // The cut first shows a binding of the shot bound to no object
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( TestShot.AddCameraBinding() );
    FTestSpawningSequencer TestSequencer( TestShot.Shot );
    const FSingleCameraCutTrackEditorTestSectionInterface SectionInterface( TestSequencer.Sequencer, *Section );

    FSingleCameraCutSection::FTest::HandleSetCameraMenuEntryExecute( *SectionInterface.Interface, Camera );
    TestSequencer.Refresh();

    const UCameraComponent* CutCamera = Section->GetFirstCamera( TestSequencer.GetPlayer(), MovieSceneSequenceID::Root );
    TestTrue( TEXT( "A camera cut whose camera is changed to a camera without binding in the shot shows this camera" ), CutCamera == Camera->GetCineCameraComponent() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
