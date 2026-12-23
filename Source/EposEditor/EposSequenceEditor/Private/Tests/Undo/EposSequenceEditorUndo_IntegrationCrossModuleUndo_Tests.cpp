// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "undo crossing the modules": the user does ONE action with a tool of the storyboard, which changes several objects
// owned by several modules, then undoes it ONCE, and redoes it ONCE.
//
// Modules crossed: EposTracksEditor (tools opening the transaction: CinematicBoardTrackTools::InsertShot, BoardSequenceTools::CreateNote),
// EposTracks (board track receiving the section and closing the gaps of its sections, note track), EposSequence (boards and shots resizing themselves,
// search of the parent boards through the asset registry, resize of the parents), EposNamingConvention and EposSequenceEditor (factories of the new
// shot and of the new note, created through the naming convention).
//
// Links guarded:
// - insertion of a shot in a board of the storyboard: the transaction opened by the tool is still opened when the board track asks its board to resize
//   itself, and when the board resizes the section playing it in the storyboard, moves the following board and resizes the storyboard. One undo gives
//   back the section list of the board, the range of the board, the two sections of the storyboard and the range of the storyboard; one redo gives
//   the resized storyboard again;
// - creation of a note in a shot of a board, asked from the board: the transaction opened by the tool of the shots covers the note track added
//   to the shot played by the section. One undo removes the note of the shot, one redo gives it back.
//
// Tests of the kind Undo: each test undoes, or undoes then redoes, the transaction the tool opens itself; the tests open none.
// They also need assets, like the tests of the kind Assets: the inserted shot and the note are created by the tools through the naming convention,
// and the parent of a board is only found when it is an asset. The assets are created in the sandbox folder of the module
// (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted at the end of each test; none is saved in a file.
//
// The Sequencer of each test is closed before the undo: only the data of the sequences is tested, not the answer of an opened Sequencer to an undo.

#include "Containers/Array.h"
#include "Editor.h"
#include "ISequencer.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-233, EPOS-BUG-234, EPOS-BUG-243: the board track and the note track saving nothing themselves when their sections change
//   (here the tools and the engine save them before);
// - EPOS-BUG-279: the transaction left by a note which is not created;
// - EPOS-BUG-281: the asset of the note left in its folder by the undo of the creation of the note (the asset of the inserted shot is left the same way:
//   no test here asserts what becomes of an asset created by an undone action);
// - EPOS-BUG-138, EPOS-BUG-154, EPOS-BUG-258, EPOS-BUG-326: the clone of a section and of its content, so the undo of a clone;
// - EPOS-BUG-264, EPOS-BUG-265, EPOS-BUG-275: the actors left or lost by the creation of a camera or of an animation, so the undo of this creation.
// Not tested either:
// - the undo of the creation of a camera with its animation (binding, camera cut, spawnable actors, animation asset): the transaction holds actors
//   spawned and destroyed while it was opened, and spawnable actors the Sequencer destroys when it is closed; what one undo gives back was not derived
//   without running it;
// - the undo of the clone of a section: the clone of an empty shot crosses the same link as the insertion of a shot, and the clone of the content of
//   a shot needs a camera;
// - the answer of an opened Sequencer to an undo (tree, selection, spawned actors): the Sequencer of each test is closed before the undo.

// Every frame below is a displayed frame of the storyboard, 1000 ticks each.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Return the number of sections of the board track of a board, 0 when it has no board track. */
static int32
CountIntegrationCrossModuleUndoBoardSections( const UBoardSequence& Board )
{
    const UMovieSceneCinematicBoardTrack* BoardTrack = Board.GetMovieScene()->FindTrack<UMovieSceneCinematicBoardTrack>();

    return BoardTrack ? BoardTrack->GetAllSections().Num() : 0;
}

/** Return the number of note sections held by the note tracks of a shot. */
static int32
CountIntegrationCrossModuleUndoNotes( const UShotSequence& Shot )
{
    int32 NoteCount = 0;
    const TArray<UMovieSceneTrack*>& Tracks = Shot.GetMovieScene()->GetTracks();
    for( const UMovieSceneTrack* Track : Tracks )
    {
        const UMovieSceneNoteTrack* NoteTrack = Cast<UMovieSceneNoteTrack>( Track );
        if( NoteTrack )
        {
            NoteCount += NoteTrack->GetAllSections().Num();
        }
    }

    return NoteCount;
}

/**
 * Return whether the storyboard of a test is the one built by FTestIntegrationStoryboard::BuildHierarchy() with its default arguments:
 *
 *   Root:        [0, 48) Boards[0]                  [48, 96) Boards[1]
 *   Boards[0]:   [0, 24) Shots[0]    [24, 48) Shots[1]
 */
static bool
IsIntegrationCrossModuleUndoStoryboardAsBuilt( const FTestIntegrationStoryboard& Storyboard )
{
    return CountIntegrationCrossModuleUndoBoardSections( *Storyboard.Boards[0] ) == 2
           && Storyboard.Boards[0]->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 48 )
           && Storyboard.BoardSections[0]->GetTrueRange() == FramesToRange( 0, 48 )
           && Storyboard.BoardSections[1]->GetTrueRange() == FramesToRange( 48, 96 )
           && Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 96 );
}

/**
 * Return whether the storyboard of a test is the built one with a third shot of 24 frames at the end of its first board:
 *
 *   Root:        [0, 72) Boards[0]                                      [72, 120) Boards[1]
 *   Boards[0]:   [0, 24) Shots[0]    [24, 48) Shots[1]    [48, 72) the inserted shot
 */
static bool
IsIntegrationCrossModuleUndoStoryboardWithInsertedShot( const FTestIntegrationStoryboard& Storyboard )
{
    return CountIntegrationCrossModuleUndoBoardSections( *Storyboard.Boards[0] ) == 3
           && Storyboard.Boards[0]->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 72 )
           && Storyboard.BoardSections[0]->GetTrueRange() == FramesToRange( 0, 72 )
           && Storyboard.BoardSections[1]->GetTrueRange() == FramesToRange( 72, 120 )
           && Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 120 );
}

/**
 * Build the storyboard of a test (2 boards of 2 shots of 24 frames), then insert with the tool, like the user does in ONE action, a third shot
 * of 24 frames at the end of its first board. The first board then lasts 72 frames: its section in the storyboard is resized, the second board
 * is moved after it, and the storyboard lasts 120 frames.
 *
 * The transactions of the editor are forgotten once the storyboard is built: the only transaction left is the one of the insertion.
 * The Sequencer is closed before returning.
 *
 * @return  Whether the storyboard is built, and resized by the insertion as said above.
 */
static bool
BuildIntegrationCrossModuleUndoStoryboardWithInsertedShot( FTestIntegrationStoryboard& Storyboard )
{
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || !IsIntegrationCrossModuleUndoStoryboardAsBuilt( Storyboard ) || !Storyboard.FocusBoard( 0 ) )
    {
        return false;
    }

    // The storyboard is built with the tools: their transactions are not the action under test
    ResetTestTransactions();

    const UMovieSceneSubSection* InsertedSection = CinematicBoardTrackTools::InsertShot( Storyboard.GetSequencer(), FrameToTick( 48 ), FramesToTicks( 24 ) );

    // Only the data of the sequences is tested
    Storyboard.Close();

    return InsertedSection != nullptr && IsIntegrationCrossModuleUndoStoryboardWithInsertedShot( Storyboard );
}

/**
 * Build the storyboard of a test (2 boards of 2 shots of 24 frames), then create with the tool of the boards, like the user does in ONE action,
 * a note in the second shot of its first board (Shots[1]), which held none.
 *
 * The transactions of the editor are forgotten once the storyboard is built: the only transaction left is the one of the creation of the note.
 * The Sequencer is closed before returning.
 *
 * @return  Whether the storyboard is built, and its second shot holds one note.
 */
static bool
BuildIntegrationCrossModuleUndoStoryboardWithNote( FTestIntegrationStoryboard& Storyboard )
{
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || CountIntegrationCrossModuleUndoNotes( *Storyboard.Shots[1] ) != 0 || !Storyboard.FocusBoard( 0 ) )
    {
        return false;
    }

    // The storyboard is built with the tools: their transactions are not the action under test
    ResetTestTransactions();

    const UMovieSceneSubSection& ShotSection = *Storyboard.ShotSections[1];
    BoardSequenceTools::CreateNote( Storyboard.GetSequencer(), ShotSection, ShotSection.GetInclusiveStartFrame() );

    // Only the data of the sequences is tested
    Storyboard.Close();

    return CountIntegrationCrossModuleUndoNotes( *Storyboard.Shots[1] ) == 1;
}

/** Return the message of the error raised when the shot of a test is not inserted in the storyboard as expected. */
static const TCHAR*
GetIntegrationCrossModuleUndoShotNotInsertedMessage()
{
    return TEXT( "The storyboard of the test is not built, or the shot inserted at the end of its first board does not resize it as expected: the test cannot check the undo" );
}

/** Return the message of the error raised when the note of a test is not created in the shot as expected. */
static const TCHAR*
GetIntegrationCrossModuleUndoNoteNotCreatedMessage()
{
    return TEXT( "The storyboard of the test is not built, or its second shot does not hold one note after the creation of a note: the test cannot check the undo" );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Insertion of a shot in a board of the storyboard
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoUndoOfInsertedShotRemovesItsSectionFromItsBoardTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.UndoOfInsertedShotRemovesItsSectionFromItsBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoUndoOfInsertedShotRemovesItsSectionFromItsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithInsertedShot( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoShotNotInsertedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    TestEqual( TEXT( "The board which played 2 shots before a third one was inserted plays 2 shots again once the insertion is undone" ), CountIntegrationCrossModuleUndoBoardSections( *Storyboard.Boards[0] ), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsPlaybackRangeBackToItsBoardTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.UndoOfInsertedShotGivesItsPlaybackRangeBackToItsBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsPlaybackRangeBackToItsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithInsertedShot( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoShotNotInsertedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    // The board lasted 48 frames with its 2 shots of 24 frames, and 72 frames with the inserted one
    TestTrue( TEXT( "The board which lasted 48 frames before a shot of 24 frames was inserted at its end plays the frames [0, 48) again once the insertion is undone" ), Storyboard.Boards[0]->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsRangeBackToTheSectionOfItsBoardTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.UndoOfInsertedShotGivesItsRangeBackToTheSectionOfItsBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsRangeBackToTheSectionOfItsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithInsertedShot( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoShotNotInsertedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    // The section of the storyboard playing the board was resized to [0, 72) by the insertion, done in the board
    TestTrue( TEXT( "The section of the storyboard playing the board in which a shot was inserted covers the frames [0, 48) again once the insertion is undone" ), Storyboard.BoardSections[0]->GetTrueRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsRangeBackToTheFollowingBoardTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.UndoOfInsertedShotGivesItsRangeBackToTheFollowingBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsRangeBackToTheFollowingBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithInsertedShot( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoShotNotInsertedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    // The section of the second board was moved to [72, 120) by the insertion, done in the first board
    TestTrue( TEXT( "The section of the storyboard following the board in which a shot was inserted covers the frames [48, 96) again once the insertion is undone" ), Storyboard.BoardSections[1]->GetTrueRange() == FramesToRange( 48, 96 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsPlaybackRangeBackToTheStoryboardTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.UndoOfInsertedShotGivesItsPlaybackRangeBackToTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoUndoOfInsertedShotGivesItsPlaybackRangeBackToTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithInsertedShot( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoShotNotInsertedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    // The storyboard lasted 96 frames with its 2 boards of 48 frames, and 120 frames with the inserted shot
    TestTrue( TEXT( "The storyboard which lasted 96 frames before a shot of 24 frames was inserted in its first board plays the frames [0, 96) again once the insertion is undone" ), Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 96 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoRedoOfInsertedShotResizesTheStoryboardAgainTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.RedoOfInsertedShotResizesTheStoryboardAgain", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoRedoOfInsertedShotResizesTheStoryboardAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithInsertedShot( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoShotNotInsertedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    // Without the undo, the redo would have nothing to give back
    if( !IsIntegrationCrossModuleUndoStoryboardAsBuilt( Storyboard ) )
    {
        AddError( TEXT( "The storyboard is not as it was built once the insertion of the shot is undone: the test cannot check the redo" ) );
        return true;
    }

    GEditor->RedoTransaction();

    // 2 boards of 48 frames, and the 24 frames of the shot inserted in the first one
    TestTrue( TEXT( "The storyboard plays the frames [0, 120) again once the insertion of a shot of 24 frames in its first board, undone, is redone" ), Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 120 ) );

    return true;
}

//---
// Creation of a note in a shot, from its board
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoUndoOfCreatedNoteRemovesTheNoteFromTheShotTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.UndoOfCreatedNoteRemovesTheNoteFromTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoUndoOfCreatedNoteRemovesTheNoteFromTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithNote( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoNoteNotCreatedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    TestEqual( TEXT( "The shot which held no note before one was created from the section of its board holds no note once the creation is undone" ), CountIntegrationCrossModuleUndoNotes( *Storyboard.Shots[1] ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCrossModuleUndoRedoOfCreatedNoteGivesTheNoteBackToTheShotTest, "Odyssey.Epos.Integration.CrossModuleUndo.Undo.RedoOfCreatedNoteGivesTheNoteBackToTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCrossModuleUndoRedoOfCreatedNoteGivesTheNoteBackToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    FTestTransactions Transactions;
    if( !BuildIntegrationCrossModuleUndoStoryboardWithNote( Storyboard ) )
    {
        AddError( GetIntegrationCrossModuleUndoNoteNotCreatedMessage() );
        return true;
    }

    GEditor->UndoTransaction();

    // Without the undo, the redo would have nothing to give back
    if( CountIntegrationCrossModuleUndoNotes( *Storyboard.Shots[1] ) != 0 )
    {
        AddError( TEXT( "The shot still holds a note once the creation of its note is undone: the test cannot check the redo" ) );
        return true;
    }

    GEditor->RedoTransaction();

    TestEqual( TEXT( "The shot holds its note again once the creation of the note from the section of its board, undone, is redone" ), CountIntegrationCrossModuleUndoNotes( *Storyboard.Shots[1] ), 1 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
