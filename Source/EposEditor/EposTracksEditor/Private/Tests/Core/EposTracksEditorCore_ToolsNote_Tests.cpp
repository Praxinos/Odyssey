// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Containers/Array.h"
#include "ISequencer.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the tools of the notes which create no asset (Private/Tools/EposSequenceTools_Note.cpp):
// the deletion of a note (BoardSequenceTools / ShotSequenceTools::DeleteNote) and the list of the notes (GetAllNotes).
// The creation of a note creates an asset: see Assets/EposTracksEditorAssets_ToolsNote_Tests.cpp.
// The undo of the deletion of a note: see Undo/EposTracksEditorUndo_ToolsNote_Tests.cpp.
//
// The notes of these tests are transient objects, held by sections added to the note tracks by the tests.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-208: the inactive note sections, listed or not by GetAllNotes (every note section of these tests is active);
// - EPOS-BUG-209: GetAllNotes on a sequence without movie scene;
// - EPOS-BUG-017: a section of a board whose sequence is not in the compiled hierarchy of the Sequencer.
//
// Not tested either:
// - the order of the notes listed by GetAllNotes: it is owned by EposSequenceHelpers::GetNotes, GetAllNotes only forwards to it;
// - the selection of the Sequencer emptied by DeleteNote: selecting a section of a Sequencer without window is not verified.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Create a transient test shot of 48 frames holding an empty note track; the track is null if it is not created. */
static UShotSequence*
CreateToolsNoteCoreShot( FTestSequences& Sequences, ETestSequenceKind Kind, UMovieSceneNoteTrack*& OutNoteTrack )
{
    UShotSequence* Shot = Sequences.CreateShot( Kind );
    Shot->Resize( FramesToTicks( 48 ) );
    OutNoteTrack = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();

    return Shot;
}

/**
 * Add to a note track a section holding a new transient note.
 *
 * @param NoteTrack         The note track receiving the section.
 * @param StartFrame        The first displayed frame of the new section.
 * @param DurationInFrames  The duration of the new section, in displayed frames.
 * @return                  The new section, or null if it is not created.
 */
static UMovieSceneSection*
AddToolsNoteCoreNote( UMovieSceneNoteTrack* NoteTrack, int32 StartFrame, int32 DurationInFrames )
{
    return NoteTrack->AddNewNote( NewObject<UStoryNote>(), FrameToTick( StartFrame ), FramesToTicks( DurationInFrames ) );
}

/** Return the number of note tracks of the movie scene of a sequence. */
static int32
CountToolsNoteCoreNoteTracks( const UMovieSceneSequence* Sequence )
{
    int32 NoteTrackCount = 0;
    const TArray<UMovieSceneTrack*>& Tracks = Sequence->GetMovieScene()->GetTracks();
    for( const UMovieSceneTrack* Track : Tracks )
    {
        if( Cast<UMovieSceneNoteTrack>( Track ) )
        {
            NoteTrackCount++;
        }
    }

    return NoteTrackCount;
}

/** Return the message of the error raised when the note track of a test, or one of its notes, is not created. */
static const TCHAR*
GetToolsNoteCoreNotCreatedMessage()
{
    return TEXT( "The note track of the test shot, or one of its note sections, is not created: the test cannot run" );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteDeleteNoteRemovesTheSectionOfTheNoteTest, "Odyssey.Epos.TracksEditor.ToolsNote.DeleteNoteRemovesTheSectionOfTheNoteFromItsTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteDeleteNoteRemovesTheSectionOfTheNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneSection* DeletedSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 0, 24 ) : nullptr;
    UMovieSceneSection* KeptSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 24, 24 ) : nullptr;
    if( !DeletedSection || !KeptSection )
    {
        AddError( GetToolsNoteCoreNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::DeleteNote( TestSequencer.Sequencer.Get(), TWeakObjectPtr<UMovieSceneSection>( DeletedSection ) );

    TestFalse( TEXT( "The note track does not hold the section of the deleted note anymore" ), NoteTrack->HasSection( *DeletedSection ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteDeleteNoteKeepsTheOtherNoteOfTheTrackTest, "Odyssey.Epos.TracksEditor.ToolsNote.DeleteNoteKeepsTheOtherNoteOfTheTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteDeleteNoteKeepsTheOtherNoteOfTheTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneSection* DeletedSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 0, 24 ) : nullptr;
    UMovieSceneSection* KeptSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 24, 24 ) : nullptr;
    if( !DeletedSection || !KeptSection )
    {
        AddError( GetToolsNoteCoreNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::DeleteNote( TestSequencer.Sequencer.Get(), TWeakObjectPtr<UMovieSceneSection>( DeletedSection ) );

    TestEqual( TEXT( "The shot still has its note track, once 1 of its 2 notes is deleted" ), CountToolsNoteCoreNoteTracks( Shot ), 1 );
    const TArray<UMovieSceneSection*>& NoteSections = NoteTrack->GetAllSections();
    if( TestEqual( TEXT( "The note track holds 1 section, once 1 of its 2 notes is deleted" ), NoteSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The section left in the note track is the one of the other note" ), NoteSections[0] == KeptSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteDeleteNoteOfLastNoteRemovesTheTrackTest, "Odyssey.Epos.TracksEditor.ToolsNote.DeleteNoteOfTheLastNoteOfATrackRemovesTheTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteDeleteNoteOfLastNoteRemovesTheTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneSection* NoteSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 0, 48 ) : nullptr;
    if( !NoteSection )
    {
        AddError( GetToolsNoteCoreNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    ShotSequenceTools::DeleteNote( TestSequencer.Sequencer.Get(), TWeakObjectPtr<UMovieSceneSection>( NoteSection ) );

    TestEqual( TEXT( "The shot has no note track anymore, once the only note of its note track is deleted" ), CountToolsNoteCoreNoteTracks( Shot ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteDeleteNoteWithoutSectionKeepsTheNotesTest, "Odyssey.Epos.TracksEditor.ToolsNote.DeleteNoteWithoutNoteSectionKeepsTheNotesOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteDeleteNoteWithoutSectionKeepsTheNotesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneSection* NoteSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 0, 48 ) : nullptr;
    if( !NoteSection )
    {
        AddError( GetToolsNoteCoreNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    // The section of a note destroyed since it was listed: its weak pointer is not valid anymore
    ShotSequenceTools::DeleteNote( TestSequencer.Sequencer.Get(), TWeakObjectPtr<UMovieSceneSection>() );

    TestEqual( TEXT( "The shot still has its note track, once a note section which does not exist anymore is deleted" ), CountToolsNoteCoreNoteTracks( Shot ), 1 );
    TestEqual( TEXT( "The note track still holds its 1 section, once a note section which does not exist anymore is deleted" ), NoteTrack->GetAllSections().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteBoardDeleteNoteRemovesTheNoteOfTheShotOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsNote.DeleteNoteOfBoardSectionRemovesTheNoteOfTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteBoardDeleteNoteRemovesTheNoteOfTheShotOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::InMemoryAsset, NoteTrack );
    UMovieSceneSection* NoteSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 0, 48 ) : nullptr;
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !NoteSection || !ShotSection )
    {
        AddError( TEXT( "The note section of the test shot, or the section of the shot in the test board, is not created: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    // The board is the focused sequence: the note is the one of the shot played by the given section of the board
    BoardSequenceTools::DeleteNote( TestSequencer.Sequencer.Get(), *ShotSection, TWeakObjectPtr<UMovieSceneSection>( NoteSection ) );

    TestEqual( TEXT( "The shot of the section has no note track anymore, once its only note is deleted from the board" ), CountToolsNoteCoreNoteTracks( Shot ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteGetAllNotesListsTheNotesOfTheFocusedSequenceTest, "Odyssey.Epos.TracksEditor.ToolsNote.GetAllNotesListsTheNotesOfTheFocusedSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteGetAllNotesListsTheNotesOfTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::InMemoryAsset, NoteTrack );
    UMovieSceneSection* NoteSection = NoteTrack ? AddToolsNoteCoreNote( NoteTrack, 0, 48 ) : nullptr;
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !NoteSection || !ShotSection )
    {
        AddError( TEXT( "The note section of the test shot, or the section of the shot in the test board, is not created: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    if( !TestSequencer.Focus( *ShotSection ) )
    {
        AddError( TEXT( "The shot of the section of the test board is not focused: the test cannot run" ) );
        return false;
    }

    // The root board has no note: only the focused shot has one
    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> Notes = ShotSequenceTools::GetAllNotes( TestSequencer.Sequencer.Get() );

    if( TestEqual( TEXT( "1 note is listed when the focused shot has 1 note" ), Notes.Num(), 1 ) )
    {
        TestTrue( TEXT( "The listed note is the note section of the focused shot" ), Notes[0].Get() == NoteSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteBoardGetAllNotesListsTheNotesOfTheShotOfTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsNote.GetAllNotesOfBoardSectionListsTheNotesOfTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteBoardGetAllNotesListsTheNotesOfTheShotOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UMovieSceneNoteTrack* FirstNoteTrack = nullptr;
    UShotSequence* FirstShot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::InMemoryAsset, FirstNoteTrack );
    UMovieSceneNoteTrack* SecondNoteTrack = nullptr;
    UShotSequence* SecondShot = CreateToolsNoteCoreShot( Sequences, ETestSequenceKind::InMemoryAsset, SecondNoteTrack );
    UMovieSceneSection* FirstNoteSection = FirstNoteTrack ? AddToolsNoteCoreNote( FirstNoteTrack, 0, 48 ) : nullptr;
    UMovieSceneSection* SecondNoteSection = SecondNoteTrack ? AddToolsNoteCoreNote( SecondNoteTrack, 0, 48 ) : nullptr;
    UMovieSceneSubSection* FirstShotSection = FTestSequences::AddSection( Board, FirstShot, 0, 48 );
    UMovieSceneSubSection* SecondShotSection = FTestSequences::AddSection( Board, SecondShot, 48, 48 );
    if( !FirstNoteSection || !SecondNoteSection || !FirstShotSection || !SecondShotSection )
    {
        AddError( TEXT( "A note section of the test shots, or a section of the test board, is not created: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> Notes = BoardSequenceTools::GetAllNotes( TestSequencer.Sequencer.Get(), *SecondShotSection );

    if( TestEqual( TEXT( "1 note is listed for the section of a board playing a shot with 1 note" ), Notes.Num(), 1 ) )
    {
        TestTrue( TEXT( "The listed note is the note section of the shot played by the given section, not the one of the other shot of the board" ), Notes[0].Get() == SecondNoteSection );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
