// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the deletion of a note by the tools
// (ShotSequenceTools::DeleteNote, Private/Tools/EposSequenceTools_Note.cpp).
//
// Unlike the Core tests of these tools, these tests undo or redo the
// transaction the tool opens: they are in the Undo folder, and their names
// hold Undo.
//
// The tool opens the transaction itself ("Delete Note"): the tests open none.

#include "Misc/AutomationTest.h"

#include "Containers/Array.h"
#include "Editor.h"
#include "ISequencer.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Templates/Casts.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-243: the note track saving nothing itself when a section is removed from it (here the tool saves the track before removing the section);
// - EPOS-BUG-180: the transaction left by a note which is not created.
//
// Not tested either:
// - the undo of the creation of a note (ShotSequenceTools::CreateNote): the tool creates the asset of the note, which needs the folder
//   of the tests of the kind Assets;
// - the answer of an opened Sequencer to an undo: the Sequencer of each test is closed before the undo, so that only the data of the shot is tested.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Delete a note of a root test shot with the tool, through a Sequencer opened on the shot and closed before returning.
 *
 * The transaction of the deletion is the last one of the editor.
 */
static void
DeleteToolsNoteUndoNote( UShotSequence* Shot, UMovieSceneSection* NoteSection )
{
    FTestSpawningSequencer TestSequencer( Shot );
    ShotSequenceTools::DeleteNote( TestSequencer.Sequencer.Get(), TWeakObjectPtr<UMovieSceneSection>( NoteSection ) );
}

/** Return the message of the error raised when the note track of a test, or one of its notes, is not created. */
static const TCHAR*
GetToolsNoteUndoNotCreatedMessage()
{
    return TEXT( "The note track of the test shot, or one of its note sections, is not created: the test cannot run" );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteUndoOfDeleteNoteGivesTheSectionBackTest, "Odyssey.Epos.TracksEditor.ToolsNote.Undo.UndoOfDeleteNoteGivesTheSectionBackToItsTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteUndoOfDeleteNoteGivesTheSectionBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneSection* DeletedSection = NoteTrack ? AddTestNote( NoteTrack, 0, 24 ) : nullptr;
    UMovieSceneSection* KeptSection = NoteTrack ? AddTestNote( NoteTrack, 24, 24 ) : nullptr;
    if( !DeletedSection || !KeptSection )
    {
        AddError( GetToolsNoteUndoNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestTransactions Transactions;
    DeleteToolsNoteUndoNote( Shot, DeletedSection );
    TestEqual( TEXT( "The note track holds 1 section before the undo" ), NoteTrack->GetAllSections().Num(), 1 );

    TestTrue( TEXT( "The deletion of the note is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The note track holds its 2 sections again, once the deletion of 1 of its notes is undone" ), NoteTrack->GetAllSections().Num(), 2 );
    TestTrue( TEXT( "The note track holds the section of the deleted note again" ), NoteTrack->HasSection( *DeletedSection ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteUndoOfDeleteNoteOfLastNoteGivesTheTrackBackTest, "Odyssey.Epos.TracksEditor.ToolsNote.Undo.UndoOfDeleteNoteOfTheLastNoteGivesTheTrackBackToTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteUndoOfDeleteNoteOfLastNoteGivesTheTrackBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneSection* NoteSection = NoteTrack ? AddTestNote( NoteTrack, 0, 48 ) : nullptr;
    if( !NoteSection )
    {
        AddError( GetToolsNoteUndoNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestTransactions Transactions;
    DeleteToolsNoteUndoNote( Shot, NoteSection );
    TestEqual( TEXT( "The shot has no note track before the undo" ), FindTestNoteTracks( Shot ).Num(), 0 );

    TestTrue( TEXT( "The deletion of the note is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The shot has its note track again, once the deletion of the only note of the track is undone" ), FindTestNoteTracks( Shot ).Num(), 1 );
    TestTrue( TEXT( "The note track holds the section of the deleted note again" ), NoteTrack->HasSection( *NoteSection ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsNoteRedoOfDeleteNoteOfLastNoteRemovesTheTrackAgainTest, "Odyssey.Epos.TracksEditor.ToolsNote.Undo.RedoOfDeleteNoteOfTheLastNoteRemovesTheTrackAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsNoteRedoOfDeleteNoteOfLastNoteRemovesTheTrackAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneNoteTrack* NoteTrack = nullptr;
    UShotSequence* Shot = CreateTestShotWithNoteTrack( Sequences, ETestSequenceKind::Transient, NoteTrack );
    UMovieSceneSection* NoteSection = NoteTrack ? AddTestNote( NoteTrack, 0, 48 ) : nullptr;
    if( !NoteSection )
    {
        AddError( GetToolsNoteUndoNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestTransactions Transactions;
    DeleteToolsNoteUndoNote( Shot, NoteSection );
    GEditor->UndoTransaction();
    if( FindTestNoteTracks( Shot ).Num() != 1 )
    {
        AddError( TEXT( "The undo of the deletion of the note does not give the note track back to the shot: the redo cannot be tested" ) );
        return false;
    }

    TestTrue( TEXT( "The deletion of the note is redone" ), GEditor->RedoTransaction() );

    TestEqual( TEXT( "The shot has no note track anymore, once the deletion of the only note of the track is redone" ), FindTestNoteTracks( Shot ).Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
