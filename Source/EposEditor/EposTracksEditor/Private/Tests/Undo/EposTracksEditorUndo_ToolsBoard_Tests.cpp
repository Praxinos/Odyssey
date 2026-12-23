// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the tools of the board track (Private/Tools/EposSequenceTools_Board.cpp):
// the creation of the board track of the focused sequence.
//
// Unlike the Core tests of these tools, these tests undo or redo the
// transaction opened by the tool: they are in the Undo folder, and
// their names hold Undo.
//
// The tests open no transaction themselves: the transaction is the one
// BoardSequenceTools::FindOrCreateCinematicBoardTrack opens.

#include "Editor.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// No behavior tested here is tied to a suspected bug (Documentation/Tests/EposSuspectedBugs.md).
//
// Not tested:
// - the undo of a section inserted or cloned (CinematicBoardTrackTools::InsertBoard, InsertShot, CloneSection): these tools create an asset,
//   which an Undo test must not do; the undo removes the section and leaves the asset;
// - the answer of an opened Sequencer to an undo: it is not verified without a window. The Sequencer of each test is closed before the undo.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Create a transient test board without any board track. Nothing of it is created inside a transaction. */
static UBoardSequence*
CreateToolsBoardUndoBoardWithoutTrack( FTestSequences& Sequences )
{
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneCinematicBoardTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );
    if( BoardTrack )
    {
        Board->GetMovieScene()->RemoveTrack( *BoardTrack );
    }

    return Board;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardUndoCreatedBoardTrackIsRemovedTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Undo.UndoOfFindOrCreateCinematicBoardTrackRemovesTheCreatedBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardUndoCreatedBoardTrackIsRemovedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateToolsBoardUndoBoardWithoutTrack( Sequences );
    FTestTransactions Transactions;
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    const UMovieSceneCinematicBoardTrack* CreatedTrack = BoardSequenceTools::FindOrCreateCinematicBoardTrack( TestSequencer.Sequencer.Get() );
    if( !TestNotNull( TEXT( "A board track is created for a board which had none" ), CreatedTrack ) )
    {
        return false;
    }
    TestSequencer.Close();

    TestTrue( TEXT( "The creation of the board track is undone" ), GEditor->UndoTransaction() );

    TestNull( TEXT( "The board has no board track once the creation of its board track is undone" ), FTestSequences::GetBoardTrack( Board ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardUndoCreatedBoardTrackIsRestoredByRedoTest, "Odyssey.Epos.TracksEditor.ToolsBoard.Undo.RedoOfFindOrCreateCinematicBoardTrackRestoresTheCreatedBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardUndoCreatedBoardTrackIsRestoredByRedoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateToolsBoardUndoBoardWithoutTrack( Sequences );
    FTestTransactions Transactions;
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    const UMovieSceneCinematicBoardTrack* CreatedTrack = BoardSequenceTools::FindOrCreateCinematicBoardTrack( TestSequencer.Sequencer.Get() );
    if( !TestNotNull( TEXT( "A board track is created for a board which had none" ), CreatedTrack ) )
    {
        return false;
    }
    TestSequencer.Close();
    GEditor->UndoTransaction();

    TestTrue( TEXT( "The creation of the board track is redone" ), GEditor->RedoTransaction() );

    TestTrue( TEXT( "The board track of the board is the created one again once its creation is redone" ), FTestSequences::GetBoardTrack( Board ) == CreatedTrack );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
