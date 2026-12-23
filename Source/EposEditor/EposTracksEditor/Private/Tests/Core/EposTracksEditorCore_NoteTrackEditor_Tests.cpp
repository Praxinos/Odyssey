// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "AssetRegistry/AssetData.h"
#include "Containers/Array.h"
#include "Containers/Set.h"
#include "Containers/UnrealString.h"
#include "Delegates/IDelegateInstance.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "GenericPlatform/GenericApplication.h"
#include "ISequencer.h"
#include "ISequencerTrackEditor.h"
#include "Input/DragAndDrop.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Internationalization/Text.h"
#include "Layout/Geometry.h"
#include "Layout/Visibility.h"
#include "LevelSequence.h"
#include "Math/Range.h"
#include "Math/Vector2D.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Tracks/MovieSceneAudioTrack.h"
#include "Types/SlateEnums.h"
#include "UObject/Object.h"
#include "UObject/ScriptInterface.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "Board/BoardSequence.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "NoteTrack/NoteSection.h"
#include "NoteTrack/NoteTrackEditor.h"
#include "NoteTrack/SNoteSectionContent.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/Access/EposTracksEditorTestAccess_NoteSectionContent.h"
#include "Tests/Access/EposTracksEditorTestAccess_NoteTrackEditor.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the editor of the note track (FNoteTrackEditor), of the section it displays (FNoteSection) and of the content of that section
// (SNoteSectionContent, without any painting).
//
// The track editor tested is an instance created by its factory on the Sequencer of the test, like the Sequencer creates its own one.
// OnInitialize is not called on it: the Sequencer already mapped the command of the notes with its own instance.
// The tests of its private handlers create the instance themselves, to keep its class: the handlers are reached through
// FNoteTrackEditor::FTest, and those of the content of the section through SNoteSectionContent::FTest (Tests/Access).
//
// A note of these tests is a transient object, never an asset: the handlers tested here receive the note, they do not create it.
// The handlers creating the asset of the note are tested in the Assets tests of this category.
//
// The dragged assets are given by an operation which builds neither thumbnail nor window (see FNoteTrackEditorTestAssetDragDropOp):
// nothing is rendered by the editor run by the tests.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-178: SupportsSequence without sequence;
// - EPOS-BUG-179: OnDrop without track;
// - EPOS-BUG-180: OnNoteTextCommited when the note is not created;
// - EPOS-BUG-181: what HandleAssetAdded returns, and the transaction it records, for a read-only sequence
//   (only the absence of a new track is tested), HandleAssetAdded without focused movie scene;
// - EPOS-BUG-182: the text of a section which is not a note section;
// - EPOS-BUG-183: a text committed while the section or its Sequencer is released;
// - EPOS-BUG-239: a note added with a negative duration;
// - EPOS-BUG-243: the note track saving nothing itself for the undo;
// - EPOS-BUG-249: a note dropped on a row already taken (the row asked by the drop tested here is free);
// - suspected bug reported by this step, without id yet (NoteTrackEditor.cpp:178 and 302-305): the range OnAllowDrop gives to the drop
//   is the whole playback range, whatever the frame under the cursor (GetReferenceRange ignores its frame).
//
// Not tested either:
// - a note attached to an object binding (HandleAssetAdded and OnDrop with a target binding): the resolution of the binding by
//   the Sequencer of the tests, and the selection of the new section, were not verified by a run;
// - the title of a note section (always empty) and the handlers which only forward (IsResizable, GetIconBrush, MakeSectionInterface);
// - Ctrl + double click on a section holding a note, and the edit button of the section: they open the editor of the note;
// - the display name given to the track added by the menu entry Note Track: it is the default display name of a note track.

// Every range below is given in displayed frames: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A drag of assets which builds neither the thumbnail nor the window following the cursor.
 *
 * FAssetDragDropOp::New renders the thumbnail of the first asset and opens a window: this one only stores the assets,
 * which is all the track editors read.
 */
class FNoteTrackEditorTestAssetDragDropOp
    : public FAssetDragDropOp
{
public:
    /** Create the drag of the given objects. */
    static TSharedRef<FNoteTrackEditorTestAssetDragDropOp> Make( const TArray<UObject*>& DraggedObjects )
    {
        TArray<FAssetData> DraggedAssets;
        for( UObject* DraggedObject : DraggedObjects )
        {
            DraggedAssets.Add( FAssetData( DraggedObject ) );
        }

        TSharedRef<FNoteTrackEditorTestAssetDragDropOp> Operation = MakeShared<FNoteTrackEditorTestAssetDragDropOp>();
        Operation->Init( MoveTemp( DraggedAssets ), TArray<FString>(), TScriptInterface<IAssetFactoryInterface>() );

        return Operation;
    }

protected:
    /** Build no thumbnail: it would be rendered. */
    virtual void InitThumbnail() override
    {
    }
};

/** Create a transient test shot whose playback range covers the frames 0 to 48, without any track. */
static UShotSequence*
CreateNoteTrackEditorTestShot( FTestSequences& Sequences, ETestSequenceKind Kind = ETestSequenceKind::Transient )
{
    UShotSequence* Shot = Sequences.CreateShot( Kind );
    Shot->Resize( FramesToTicks( 48 ) );

    return Shot;
}

/** Create a transient note with a text. */
static UStoryNote*
CreateNoteTrackEditorTestNote( const TCHAR* Text = TEXT( "Remember the umbrella" ) )
{
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = Text;

    return Note;
}

/** Create an editor of the note track on a Sequencer, like the Sequencer creates its own one. */
static TSharedRef<ISequencerTrackEditor>
CreateNoteTrackEditorForTest( const TSharedPtr<ISequencer>& Sequencer )
{
    return FNoteTrackEditor::CreateTrackEditor( Sequencer.ToSharedRef() );
}

/** Return the event of the drag of the given objects as assets. */
static FDragDropEvent
MakeNoteTrackEditorTestAssetDragEvent( const TArray<UObject*>& DraggedObjects )
{
    return FDragDropEvent( FPointerEvent(), FNoteTrackEditorTestAssetDragDropOp::Make( DraggedObjects ) );
}

/** Return the event of a drag which is not a drag of assets. Its operation is never constructed, so it opens no window. */
static FDragDropEvent
MakeNoteTrackEditorTestOtherDragEvent()
{
    return FDragDropEvent( FPointerEvent(), MakeShared<FDragDropOperation>() );
}

/** Return the parameters of a drop on a track, on a row, at the frame 0, for a range covering the frames 0 to 48. */
static FSequencerDragDropParams
MakeNoteTrackEditorTestDropParams( UMovieSceneTrack* Track, int32 RowIndex = INDEX_NONE )
{
    return FSequencerDragDropParams( Track, RowIndex, FGuid(), FrameToTick( 0 ), FramesToRange( 0, 48 ) );
}

/** Return the lines of the tooltip of a note section, the empty ones included. */
static TArray<FString>
GetNoteTrackEditorTestToolTipLines( const FNoteSection& NoteSection )
{
    TArray<FString> Lines;
    NoteSection.GetSectionToolTip().ToString().ParseIntoArray( Lines, TEXT( "\n" ), /* InCullEmpty */ false );

    return Lines;
}

/** Return the event of a mouse button double click made while a Ctrl key is down. */
static FPointerEvent
MakeNoteTrackEditorTestCtrlDoubleClickEvent()
{
    const FModifierKeysState CtrlDown( /* bInIsLeftShiftDown */ false, /* bInIsRightShiftDown */ false, /* bInIsLeftControlDown */ true, /* bInIsRightControlDown */ false,
                                       /* bInIsLeftAltDown */ false, /* bInIsRightAltDown */ false, /* bInIsLeftCommandDown */ false, /* bInIsRightCommandDown */ false, /* bInAreCapsLocked */ false );

    return FPointerEvent( /* InPointerIndex */ 0u, FVector2f::ZeroVector, FVector2f::ZeroVector, TSet<FKey>(), EKeys::LeftMouseButton, /* InWheelDelta */ 0.f, CtrlDown );
}

/** Return the message of the error raised when the note track of a test is not created. */
static const TCHAR*
GetNoteTrackEditorTestTrackNotCreatedMessage()
{
    return TEXT( "The note track is not created in the movie scene of the test shot: the test cannot run" );
}

/** Return the message of the error raised when the note section of a test is not created. */
static const TCHAR*
GetNoteTrackEditorTestSectionNotCreatedMessage()
{
    return TEXT( "The note section is not created in the note track of the test shot: the test cannot run" );
}

/**
 * Counts the notifications "track value changed" a Sequencer receives while the fixture lives.
 *
 * The other kinds of notification are not counted: the Sequencer of the tests may send some itself.
 */
struct FNoteTrackEditorTestTrackValueNotifications
{
    explicit FNoteTrackEditorTestTrackValueNotifications( const TSharedPtr<ISequencer>& InSequencer )
        : Sequencer( InSequencer )
    {
        Handle = Sequencer->OnMovieSceneDataChanged().AddLambda( [this]( EMovieSceneDataChangeType DataChangeType )
                                                                 {
                                                                     if( DataChangeType == EMovieSceneDataChangeType::TrackValueChanged )
                                                                     {
                                                                         ++Num;
                                                                     }
                                                                 } );
    }

    ~FNoteTrackEditorTestTrackValueNotifications()
    {
        Sequencer->OnMovieSceneDataChanged().Remove( Handle );
    }

    FNoteTrackEditorTestTrackValueNotifications( const FNoteTrackEditorTestTrackValueNotifications& ) = delete;
    FNoteTrackEditorTestTrackValueNotifications& operator=( const FNoteTrackEditorTestTrackValueNotifications& ) = delete;

    /** Number of notifications "track value changed" received since the fixture was created. */
    int32 Num = 0;

private:
    TSharedPtr<ISequencer> Sequencer;
    FDelegateHandle Handle;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorSupportsTypeAcceptsNoteTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.SupportsTypeAcceptsNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorSupportsTypeAcceptsNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( CreateNoteTrackEditorTestShot( Sequences ) );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );

    TestTrue( TEXT( "The editor of the note track edits the tracks of the class of the note track" ), TrackEditor->SupportsType( UMovieSceneNoteTrack::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorSupportsTypeRefusesAnotherTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.SupportsTypeRefusesAnotherTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorSupportsTypeRefusesAnotherTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( CreateNoteTrackEditorTestShot( Sequences ) );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );

    TestFalse( TEXT( "The editor of the note track does not edit the tracks of the class of the audio track" ), TrackEditor->SupportsType( UMovieSceneAudioTrack::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorSupportsSequenceAcceptsShotTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.SupportsSequenceAcceptsSequenceDeclaringNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorSupportsSequenceAcceptsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );

    // A shot declares the note track as supported (UShotSequence::IsTrackSupportedImpl)
    TestTrue( TEXT( "The editor of the note track is offered for a shot, which declares the note track as supported" ), TrackEditor->SupportsSequence( Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorSupportsSequenceAcceptsLevelSequenceTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.SupportsSequenceAcceptsLevelSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorSupportsSequenceAcceptsLevelSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( CreateNoteTrackEditorTestShot( Sequences ) );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );
    // A level sequence does not declare the note track, which is a track of the plugin, as supported
    ULevelSequence* LevelSequence = NewObject<ULevelSequence>();

    TestTrue( TEXT( "The editor of the note track is offered for a level sequence, which does not declare the note track" ), TrackEditor->SupportsSequence( LevelSequence ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorResizeSetsRowHeightOfTrackWithoutSectionTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.ResizeSetsRowHeightOfTrackWithoutSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorResizeSetsRowHeightOfTrackWithoutSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );

    TrackEditor->Resize( 80.f, Track );

    TestEqual( TEXT( "A note track without section resized to a height of 80 has rows of a height of 80" ), Track->GetRowHeight(), 80 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorResizeRoundsHeightTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.ResizeRoundsHeightToNearestInteger", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorResizeRoundsHeightTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );

    TrackEditor->Resize( 80.75f, Track );

    TestEqual( TEXT( "A note track without section resized to a height of 80.75 has rows of a height of 81" ), Track->GetRowHeight(), 81 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorResizeDividesHeightByNumberOfRowsTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.ResizeDividesHeightByNumberOfRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorResizeDividesHeightByNumberOfRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    // The only note is on the row 2: the track shows the rows 0, 1 and 2
    const UMovieSceneSection* Section = Track->AddNewNoteOnRow( CreateNoteTrackEditorTestNote(), FrameToTick( 0 ), FramesToTicks( 48 ), 2 );
    if( !Section || Section->GetRowIndex() != 2 )
    {
        AddError( TEXT( "The note section is not created on the row 2 of the note track: the test cannot run" ) );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );

    TrackEditor->Resize( 90.f, Track );

    TestEqual( TEXT( "A note track showing 3 rows resized to a height of 90 has rows of a height of 30" ), Track->GetRowHeight(), 30 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorHandleAssetAddedRefusesOtherAssetTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.HandleAssetAddedRefusesAssetWhichIsNotANote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorHandleAssetAddedRefusesOtherAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UShotSequence* OtherAsset = Sequences.CreateShot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );

    const bool bHandled = TrackEditor->HandleAssetAdded( OtherAsset, FGuid() );

    TestFalse( TEXT( "The editor of the note track does not handle an added asset which is a shot" ), bHandled );
    TestNull( TEXT( "No note track is created in the focused shot for an added asset which is a shot" ), Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorHandleAssetAddedCreatesNoteTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.HandleAssetAddedOfNoteCreatesNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorHandleAssetAddedCreatesNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );

    const bool bHandled = TrackEditor->HandleAssetAdded( CreateNoteTrackEditorTestNote(), FGuid() );

    TestTrue( TEXT( "The editor of the note track handles an added asset which is a note" ), bHandled );
    TestNotNull( TEXT( "A note track is created in the focused shot, which had none, for an added note" ), Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorHandleAssetAddedAddsSectionHoldingNoteTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.HandleAssetAddedOfNoteAddsSectionHoldingNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorHandleAssetAddedAddsSectionHoldingNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );
    UStoryNote* Note = CreateNoteTrackEditorTestNote();

    TrackEditor->HandleAssetAdded( Note, FGuid() );

    const UMovieSceneNoteSection* Section = GetOnlyNoteSection( Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );
    if( TestNotNull( TEXT( "The note track of the focused shot holds 1 note section once a note is added" ), Section ) )
    {
        TestTrue( TEXT( "The section created for an added note holds that note" ), Section->GetNote() == Note );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorHandleAssetAddedSectionCoversPlaybackRangeTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.HandleAssetAddedOfNoteAddsSectionOverPlaybackRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorHandleAssetAddedSectionCoversPlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );
    // The time is in the middle of the shot: the section does not start at the time
    TestSequencer.GoToFrame( 24 );

    TrackEditor->HandleAssetAdded( CreateNoteTrackEditorTestNote(), FGuid() );

    const UMovieSceneNoteSection* Section = GetOnlyNoteSection( Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );
    if( TestNotNull( TEXT( "The note track of the focused shot holds 1 note section once a note is added" ), Section ) )
    {
        TestTrue( TEXT( "The section of a note added at the frame 24 of a shot playing the frames 0 to 48 covers the frames 0 to 48" ), Section->GetRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorHandleAssetAddedReusesExistingNoteTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.HandleAssetAddedOfNoteReusesExistingNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorHandleAssetAddedReusesExistingNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* ExistingTrack = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !ExistingTrack )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );
    UStoryNote* Note = CreateNoteTrackEditorTestNote();

    TrackEditor->HandleAssetAdded( Note, FGuid() );

    const UMovieSceneNoteSection* Section = GetOnlyNoteSection( ExistingTrack );
    if( TestNotNull( TEXT( "The note track the focused shot already had holds 1 note section once a note is added" ), Section ) )
    {
        TestTrue( TEXT( "The section added to the note track the focused shot already had holds the added note" ), Section->GetNote() == Note );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorHandleAssetAddedAddsNoteToFocusedSequenceTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.HandleAssetAddedOfNoteAddsNoteToFocusedSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorHandleAssetAddedAddsNoteToFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences, ETestSequenceKind::InMemoryAsset );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !ShotSection )
    {
        AddError( TEXT( "The section playing the test shot is not created in the test board: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );
    if( !TestSequencer.Focus( *ShotSection ) )
    {
        AddError( TEXT( "The shot of the section of the test board is not focused: the test cannot run" ) );
        return false;
    }

    TrackEditor->HandleAssetAdded( CreateNoteTrackEditorTestNote(), FGuid() );

    TestNotNull( TEXT( "A note track is created in the shot focused in the Sequencer for an added note" ), Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );
    TestNull( TEXT( "No note track is created in the root board, which is not the focused sequence, for an added note" ), Board->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorHandleAssetAddedAddsNoTrackToReadOnlySequenceTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.HandleAssetAddedOfNoteAddsNoTrackToReadOnlySequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorHandleAssetAddedAddsNoTrackToReadOnlySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    Shot->GetMovieScene()->SetReadOnly( true );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );

    TrackEditor->HandleAssetAdded( CreateNoteTrackEditorTestNote(), FGuid() );

    TestNull( TEXT( "No note track is created in a focused shot which is read-only for an added note" ), Shot->GetMovieScene()->FindTrack<UMovieSceneNoteTrack>() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnAllowDropRefusesOtherTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnAllowDropRefusesTrackWhichIsNotANoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnAllowDropRefusesOtherTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( CreateNoteTrackEditorTestShot( Sequences ) );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );
    UMovieSceneAudioTrack* AudioTrack = NewObject<UMovieSceneAudioTrack>();
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestAssetDragEvent( { CreateNoteTrackEditorTestNote() } );
    FSequencerDragDropParams DropParams = MakeNoteTrackEditorTestDropParams( AudioTrack );

    TestFalse( TEXT( "A dragged note is not allowed to be dropped on an audio track by the editor of the note track" ), TrackEditor->OnAllowDrop( DragEvent, DropParams ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnAllowDropRefusesDragWithoutAssetTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnAllowDropRefusesDragWhichIsNotADragOfAssets", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnAllowDropRefusesDragWithoutAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestOtherDragEvent();
    FSequencerDragDropParams DropParams = MakeNoteTrackEditorTestDropParams( Track );

    TestFalse( TEXT( "A drag which is not a drag of assets is not allowed to be dropped on a note track" ), TrackEditor->OnAllowDrop( DragEvent, DropParams ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnAllowDropRefusesAssetsWithoutNoteTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnAllowDropRefusesAssetsWithoutNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnAllowDropRefusesAssetsWithoutNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UShotSequence* OtherAsset = Sequences.CreateShot();
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestAssetDragEvent( { OtherAsset } );
    FSequencerDragDropParams DropParams = MakeNoteTrackEditorTestDropParams( Track );

    TestFalse( TEXT( "A dragged asset which is a shot is not allowed to be dropped on a note track" ), TrackEditor->OnAllowDrop( DragEvent, DropParams ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnAllowDropAcceptsNoteTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnAllowDropAcceptsNoteOnNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnAllowDropAcceptsNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestAssetDragEvent( { CreateNoteTrackEditorTestNote() } );
    FSequencerDragDropParams DropParams = MakeNoteTrackEditorTestDropParams( Track );

    TestTrue( TEXT( "A dragged note is allowed to be dropped on a note track" ), TrackEditor->OnAllowDrop( DragEvent, DropParams ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnDropRefusesOtherTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnDropRefusesTrackWhichIsNotANoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnDropRefusesOtherTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( CreateNoteTrackEditorTestShot( Sequences ) );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );
    UMovieSceneAudioTrack* AudioTrack = NewObject<UMovieSceneAudioTrack>();
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestAssetDragEvent( { CreateNoteTrackEditorTestNote() } );

    const FReply Reply = TrackEditor->OnDrop( DragEvent, MakeNoteTrackEditorTestDropParams( AudioTrack ) );

    TestFalse( TEXT( "A note dropped on an audio track is not handled by the editor of the note track" ), Reply.IsEventHandled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnDropRefusesDragWithoutAssetTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnDropRefusesDragWhichIsNotADragOfAssets", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnDropRefusesDragWithoutAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( BareSequencer.Sequencer );
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestOtherDragEvent();

    const FReply Reply = TrackEditor->OnDrop( DragEvent, MakeNoteTrackEditorTestDropParams( Track ) );

    TestFalse( TEXT( "A drag which is not a drag of assets, dropped on a note track, is not handled" ), Reply.IsEventHandled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnDropOfAssetsWithoutNoteAddsNothingTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnDropOfAssetsWithoutNoteAddsNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnDropOfAssetsWithoutNoteAddsNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UShotSequence* OtherAsset = Sequences.CreateShot();
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestAssetDragEvent( { OtherAsset } );

    const FReply Reply = TrackEditor->OnDrop( DragEvent, MakeNoteTrackEditorTestDropParams( Track ) );

    TestFalse( TEXT( "A dropped asset which is a shot is not handled by the editor of the note track" ), Reply.IsEventHandled() );
    TestEqual( TEXT( "The note track holds no section once an asset which is a shot is dropped on it" ), Track->GetAllSections().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnDropOfNoteAddsSectionHoldingNoteTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnDropOfNoteAddsSectionHoldingNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnDropOfNoteAddsSectionHoldingNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );
    UStoryNote* Note = CreateNoteTrackEditorTestNote();
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestAssetDragEvent( { Note } );

    const FReply Reply = TrackEditor->OnDrop( DragEvent, MakeNoteTrackEditorTestDropParams( Track ) );

    TestTrue( TEXT( "A note dropped on a note track is handled" ), Reply.IsEventHandled() );
    const UMovieSceneNoteSection* Section = GetOnlyNoteSection( Track );
    if( TestNotNull( TEXT( "The note track holds 1 note section once a note is dropped on it" ), Section ) )
    {
        TestTrue( TEXT( "The section created for a dropped note holds that note" ), Section->GetNote() == Note );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorOnDropOfNoteGoesToAskedRowTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.OnDropOfNoteOnFreeRowAddsSectionOnThatRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorOnDropOfNoteGoesToAskedRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<ISequencerTrackEditor> TrackEditor = CreateNoteTrackEditorForTest( TestSequencer.Sequencer );
    const FDragDropEvent DragEvent = MakeNoteTrackEditorTestAssetDragEvent( { CreateNoteTrackEditorTestNote() } );

    TrackEditor->OnDrop( DragEvent, MakeNoteTrackEditorTestDropParams( Track, 2 ) );

    const UMovieSceneNoteSection* Section = GetOnlyNoteSection( Track );
    if( TestNotNull( TEXT( "The note track holds 1 note section once a note is dropped on it" ), Section ) )
    {
        TestEqual( TEXT( "The section of a note dropped on the row 2 of a note track without section is on the row 2" ), Section->GetRowIndex(), 2 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionHeightIsRowHeightOfTrackTest, "Odyssey.Epos.TracksEditor.NoteSection.SectionHeightIsRowHeightOfTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionHeightIsRowHeightOfTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* Section = Track->AddNewNote( CreateNoteTrackEditorTestNote(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );

    Track->SetRowHeight( 80 );

    TestEqual( TEXT( "A note section of a track whose rows have a height of 80 has a height of 80" ), NoteSection->GetSectionHeight(), 80.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionToolTipShowsNoteTextTest, "Odyssey.Epos.TracksEditor.NoteSection.ToolTipShowsTextOfNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionToolTipShowsNoteTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* Section = Track->AddNewNote( CreateNoteTrackEditorTestNote( TEXT( "Remember the umbrella" ) ), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );

    const TArray<FString> ToolTipLines = GetNoteTrackEditorTestToolTipLines( *NoteSection );

    // The tooltip starts with an empty line, then shows the text of the note
    if( TestTrue( TEXT( "The tooltip of a note section has a second line" ), ToolTipLines.IsValidIndex( 1 ) ) )
    {
        TestEqual( TEXT( "The second line of the tooltip of a note section is the text of its note" ), ToolTipLines[1], FString( TEXT( "Remember the umbrella" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionToolTipWithoutNoteHasEmptyTextTest, "Odyssey.Epos.TracksEditor.NoteSection.ToolTipOfSectionWithoutNoteHasEmptyText", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionToolTipWithoutNoteHasEmptyTextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* Section = Track->AddNewNote( nullptr, FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );

    const TArray<FString> ToolTipLines = GetNoteTrackEditorTestToolTipLines( *NoteSection );

    if( TestTrue( TEXT( "The tooltip of a note section without note has a second line" ), ToolTipLines.IsValidIndex( 1 ) ) )
    {
        TestEqual( TEXT( "The second line of the tooltip of a note section without note is empty" ), ToolTipLines[1], FString() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentToolbarIsCollapsedBeforeHoverTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.ToolbarIsCollapsedBeforeHover", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentToolbarIsCollapsedBeforeHoverTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* Section = Track->AddNewNote( CreateNoteTrackEditorTestNote(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );

    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );

    TestTrue( TEXT( "The toolbar of the content of a note section the cursor never entered is collapsed" ), Content->OptionalWidgetsVisibility() == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentToolbarIsVisibleWhileHoveredTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.ToolbarIsVisibleWhileHovered", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentToolbarIsVisibleWhileHoveredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* Section = Track->AddNewNote( CreateNoteTrackEditorTestNote(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );

    Content->OnMouseEnter( FGeometry(), FPointerEvent() );

    TestTrue( TEXT( "The toolbar of the content of a note section is visible once the cursor entered the content" ), Content->OptionalWidgetsVisibility() == EVisibility::Visible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentToolbarIsCollapsedOnceHoverEndsTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.ToolbarIsCollapsedOnceHoverEnds", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentToolbarIsCollapsedOnceHoverEndsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* Section = Track->AddNewNote( CreateNoteTrackEditorTestNote(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );
    Content->OnMouseEnter( FGeometry(), FPointerEvent() );

    Content->OnMouseLeave( FPointerEvent() );

    TestTrue( TEXT( "The toolbar of the content of a note section is collapsed once the cursor left the content" ), Content->OptionalWidgetsVisibility() == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentCtrlDoubleClickWithoutNoteIsNotHandledTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.CtrlDoubleClickOnSectionWithoutNoteIsNotHandled", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentCtrlDoubleClickWithoutNoteIsNotHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    UMovieSceneNoteTrack* Track = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !Track )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    UMovieSceneSection* Section = Track->AddNewNote( nullptr, FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );

    const FReply Reply = Content->OnMouseButtonDoubleClick( FGeometry(), MakeNoteTrackEditorTestCtrlDoubleClickEvent() );

    // With a note, this double click opens the editor of the note: there is none to open here
    TestFalse( TEXT( "A double click made with Ctrl down on the content of a note section without note is not handled" ), Reply.IsEventHandled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorAddNoteTrackMenuEntryAddsNoteTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.AddNoteTrackMenuEntryAddsNoteTrackToFocusedSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorAddNoteTrackMenuEntryAddsNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteTrackEditor> TrackEditor = MakeShared<FNoteTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );

    FNoteTrackEditor::FTest::HandleAddNoteTrackMenuEntryExecute( *TrackEditor );

    TestEqual( TEXT( "The focused shot, which had no note track, has 1 note track once the menu entry Note Track is executed" ), FindTestNoteTracks( Shot ).Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorAddNoteTrackMenuEntryAddsSecondNoteTrackTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.AddNoteTrackMenuEntryAddsNoteTrackNextToExistingOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorAddNoteTrackMenuEntryAddsSecondNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* ExistingTrack = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, ExistingTrack );
    if( !ExistingTrack )
    {
        AddError( GetNoteTrackEditorTestTrackNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteTrackEditor> TrackEditor = MakeShared<FNoteTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );

    FNoteTrackEditor::FTest::HandleAddNoteTrackMenuEntryExecute( *TrackEditor );

    // Unlike an added note, the menu entry does not reuse the note track of the sequence
    TestEqual( TEXT( "The focused shot, which had 1 note track, has 2 note tracks once the menu entry Note Track is executed" ), FindTestNoteTracks( Shot ).Num(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteTrackEditorAddNoteTrackMenuEntryAddsNoTrackToReadOnlySequenceTest, "Odyssey.Epos.TracksEditor.NoteTrackEditor.AddNoteTrackMenuEntryAddsNoTrackToReadOnlySequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteTrackEditorAddNoteTrackMenuEntryAddsNoTrackToReadOnlySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateNoteTrackEditorTestShot( Sequences );
    Shot->GetMovieScene()->SetReadOnly( true );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );
    const TSharedRef<FNoteTrackEditor> TrackEditor = MakeShared<FNoteTrackEditor>( TestSequencer.Sequencer.ToSharedRef() );

    FNoteTrackEditor::FTest::HandleAddNoteTrackMenuEntryExecute( *TrackEditor );

    TestEqual( TEXT( "A focused shot which is read-only has no note track once the menu entry Note Track is executed" ), FindTestNoteTracks( Shot ).Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentNoteTextIsTextOfNoteTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.NoteTextIsTextOfNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentNoteTextIsTextOfNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( CreateNoteTrackEditorTestNote( TEXT( "Remember the umbrella" ) ), FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );

    const FText NoteText = SNoteSectionContent::FTest::GetNoteText( *Content );

    TestEqual( TEXT( "The text shown by the content of a note section is the text of its note" ), NoteText.ToString(), FString( TEXT( "Remember the umbrella" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentNoteTextWithoutNoteIsEmptyTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.NoteTextOfSectionWithoutNoteIsEmpty", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentNoteTextWithoutNoteIsEmptyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( nullptr, FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>() );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );

    const FText NoteText = SNoteSectionContent::FTest::GetNoteText( *Content );

    TestTrue( TEXT( "The text shown by the content of a note section without note is empty" ), NoteText.IsEmpty() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentTextCommittedWithEnterSetsTextOfNoteTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.TextCommittedWithEnterSetsTextOfNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentTextCommittedWithEnterSetsTextOfNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    UStoryNote* Note = CreateNoteTrackEditorTestNote( TEXT( "Remember the umbrella" ) );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( Note, FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>( BareSequencer.Sequencer ) );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );

    SNoteSectionContent::FTest::OnNoteTextCommited( *Content, FText::FromString( TEXT( "Bring the raincoat" ) ), ETextCommit::OnEnter );

    TestEqual( TEXT( "The text of the note is the text committed with Enter in the content of its section" ), Note->Text, FString( TEXT( "Bring the raincoat" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentTextCommittedWithEnterNotifiesSequencerTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.TextCommittedWithEnterNotifiesSequencerOfChangedValue", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentTextCommittedWithEnterNotifiesSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( CreateNoteTrackEditorTestNote( TEXT( "Remember the umbrella" ) ), FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>( BareSequencer.Sequencer ) );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );
    FNoteTrackEditorTestTrackValueNotifications Notifications( BareSequencer.Sequencer );

    SNoteSectionContent::FTest::OnNoteTextCommited( *Content, FText::FromString( TEXT( "Bring the raincoat" ) ), ETextCommit::OnEnter );

    TestEqual( TEXT( "The Sequencer is notified once of a changed track value when another text is committed with Enter in the content of a note section" ), Notifications.Num, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentTextCommittedWithoutEnterKeepsTextOfNoteTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.TextCommittedWithoutEnterKeepsTextOfNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentTextCommittedWithoutEnterKeepsTextOfNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    UStoryNote* Note = CreateNoteTrackEditorTestNote( TEXT( "Remember the umbrella" ) );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( Note, FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>( BareSequencer.Sequencer ) );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );

    // The focus leaves the text while another text is typed: the edition is given up
    SNoteSectionContent::FTest::OnNoteTextCommited( *Content, FText::FromString( TEXT( "Bring the raincoat" ) ), ETextCommit::OnUserMovedFocus );

    TestEqual( TEXT( "The text of the note is unchanged when another text is committed without Enter in the content of its section" ), Note->Text, FString( TEXT( "Remember the umbrella" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentSameTextCommittedDoesNotNotifySequencerTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.SameTextCommittedWithEnterDoesNotNotifySequencer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentSameTextCommittedDoesNotNotifySequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( CreateNoteTrackEditorTestNote( TEXT( "Remember the umbrella" ) ), FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>( BareSequencer.Sequencer ) );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );
    FNoteTrackEditorTestTrackValueNotifications Notifications( BareSequencer.Sequencer );

    SNoteSectionContent::FTest::OnNoteTextCommited( *Content, FText::FromString( TEXT( "Remember the umbrella" ) ), ETextCommit::OnEnter );

    TestEqual( TEXT( "The Sequencer is not notified of a changed track value when the text of the note is committed again with Enter" ), Notifications.Num, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorNoteSectionContentTextCommittedWithoutNoteDoesNotNotifySequencerTest, "Odyssey.Epos.TracksEditor.NoteSectionContent.TextCommittedWithEnterOnSectionWithoutNoteDoesNotNotifySequencer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorNoteSectionContentTextCommittedWithoutNoteDoesNotNotifySequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* Track = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, Track );
    UMovieSceneSection* Section = Track ? Track->AddNewNote( nullptr, FrameToTick( 0 ), FramesToTicks( 48 ) ) : nullptr;
    if( !Section )
    {
        AddError( GetNoteTrackEditorTestSectionNotCreatedMessage() );
        return false;
    }
    FTestBareSequencer BareSequencer( Shot );
    const TSharedRef<FNoteSection> NoteSection = MakeShared<FNoteSection>( *Section, TWeakPtr<ISequencer>( BareSequencer.Sequencer ) );
    const TSharedRef<SNoteSectionContent> Content = SNew( SNoteSectionContent, NoteSection );
    FNoteTrackEditorTestTrackValueNotifications Notifications( BareSequencer.Sequencer );

    SNoteSectionContent::FTest::OnNoteTextCommited( *Content, FText::FromString( TEXT( "Bring the raincoat" ) ), ETextCommit::OnEnter );

    // There is no note to receive the text: nothing changes, so nothing is notified
    TestEqual( TEXT( "The Sequencer is not notified of a changed track value when a text is committed with Enter in the content of a note section without note" ), Notifications.Num, 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
