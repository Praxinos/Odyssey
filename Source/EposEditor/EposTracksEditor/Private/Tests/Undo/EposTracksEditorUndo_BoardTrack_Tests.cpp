// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the editions of the board track:
// sections added, removed, moved, resized and renamed.
//
// Unlike the Core tests of the tracks, these tests open transactions,
// and undo or redo them: they are in the Undo folder, and their names
// hold Undo.
//
// The board track opens no transaction itself. Each test opens the
// transaction and makes the calls of the code which edits the track in
// the editor, named in the test.

#include "Editor.h"
#include "Internationalization/Text.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "ScopedTransaction.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/UnrealType.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-024, EPOS-BUG-025, EPOS-BUG-026: the undo of a section moved or resized by an edition of its SectionRange property;
// - EPOS-BUG-029: the undo of a first sequence added without a duration;
// - EPOS-BUG-031: the undo of a move started on a track whose sections are not stored in time order
//   (the move tested here starts on a track stored in time order, with no hole);
// - EPOS-BUG-034: the undo in the middle of a drag (the move tested here gets its final step before the undo).
//
// Not tested either:
// - the locked sections, as the result is not specified (EPOS-BUG-219, EPOS-BUG-221, EPOS-BUG-227);
// - the undo of a note added to, or removed from, a note track: the note track saves nothing itself (no Modify in
//   UMovieSceneNoteTrack), the transaction and the Modify are owned by FNoteTrackEditor::OnNoteTextCommited and
//   ShotSequenceTools::DeleteNote. The first one creates a note asset on disk, the second one needs a Sequencer
//   whose immediate refresh and whose answer to an undo are not verified without a window.

// Every range below is given in displayed frames: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A transient test board whose board track holds three shots in a row, on one row:
 * A over the frames 0 to 24, B over the frames 24 to 72, C over the frames 72 to 96.
 *
 * Nothing of it is created inside a transaction.
 *
 * It is not the three sections board of the Core tests of the board track: here, like the shots inserted in a board by the editor,
 * each shot has a playback range of the duration of its section. The resize of a section resizes its shot (BoardHelpers::ResizeChildSequence),
 * and the undo must find a shot in the state the editor gives it.
 */
struct FUndoBoardTrackTestBoard
{
    explicit FUndoBoardTrackTestBoard( FTestSequences& Sequences )
    {
        Board = Sequences.CreateBoard();
        Track = FTestSequences::GetBoardTrack( Board );
        if( !Track )
        {
            return;
        }

        // The rows of the sections do not depend on the settings of the user
        Track->SetArrangeSections( EArrangeSections::OnOneRow );

        SectionA = AddShot( Sequences, 0, 24 );
        SectionB = AddShot( Sequences, 24, 48 );
        SectionC = AddShot( Sequences, 72, 24 );
    }

    /** Return the message of the error raised when the board of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The board track of the test board, or one of its three sections, is not created: the test cannot run" );
    }

    /** Return true if the board track and its three sections are created. */
    bool IsValid() const
    {
        return Track && SectionA && SectionB && SectionC;
    }

private:
    /**
     * Add to the board track a section playing a new shot.
     *
     * Like the shots inserted in a board by the editor, the playback range of the shot has the duration of its section.
     */
    UMovieSceneCinematicBoardSection* AddShot( FTestSequences& Sequences, int32 StartFrame, int32 DurationInFrames )
    {
        UShotSequence* Shot = Sequences.CreateShot();
        Shot->GetMovieScene()->SetPlaybackRange( FrameToTick( 0 ), FramesToTicks( DurationInFrames ) );

        return Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, Shot, StartFrame, DurationInFrames ) );
    }

public:
    /** The board. */
    UBoardSequence* Board = nullptr;

    /** The board track of the board, or null if it is not created. */
    UMovieSceneCinematicBoardTrack* Track = nullptr;

    /** The section of the frames 0 to 24, or null if it is not created. */
    UMovieSceneCinematicBoardSection* SectionA = nullptr;

    /** The section of the frames 24 to 72, or null if it is not created. */
    UMovieSceneCinematicBoardSection* SectionB = nullptr;

    /** The section of the frames 72 to 96, or null if it is not created. */
    UMovieSceneCinematicBoardSection* SectionC = nullptr;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksUndoBoardTrackUndoOfAddedSequenceRestoresPushedSectionsTest, "Odyssey.Epos.Tracks.Undo.BoardTrack.UndoOfAddedSequenceRestoresPushedSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksUndoBoardTrackUndoOfAddedSequenceRestoresPushedSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FUndoBoardTrackTestBoard::GetNotCreatedMessage() );
        return false;
    }
    UShotSequence* NewShot = Sequences.CreateShot();

    // Like the insertion of a shot in a board (CinematicBoardTrackTools::InsertShot).
    // The frame 30 is in the first half of the section B (frames 24 to 72): the new section of 12 frames takes the start of B,
    // and pushes B and C by 12 frames.
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        FTestSequences::AddSection( TestBoard.Board, NewShot, 30, 12 );
    }
    TestTrue( TEXT( "The section B is pushed to the frames 36 to 84 before the undo" ), TestBoard.SectionB->GetRange() == FramesToRange( 36, 84 ) );

    TestTrue( TEXT( "The addition of the sequence is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The board track holds its 3 first sections only, once the addition of a fourth one is undone" ), TestBoard.Track->GetAllSections().Num(), 3 );
    TestTrue( TEXT( "The section B, pushed by the added section, is back over the frames 24 to 72" ), TestBoard.SectionB->GetRange() == FramesToRange( 24, 72 ) );
    TestTrue( TEXT( "The section C, pushed by the added section, is back over the frames 72 to 96" ), TestBoard.SectionC->GetRange() == FramesToRange( 72, 96 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksUndoBoardTrackRedoOfAddedSequenceInsertsItAgainTest, "Odyssey.Epos.Tracks.Undo.BoardTrack.RedoOfAddedSequenceInsertsItAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksUndoBoardTrackRedoOfAddedSequenceInsertsItAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FUndoBoardTrackTestBoard::GetNotCreatedMessage() );
        return false;
    }
    UShotSequence* NewShot = Sequences.CreateShot();

    // Like the insertion of a shot in a board (CinematicBoardTrackTools::InsertShot).
    // The frame 30 is in the first half of the section B (frames 24 to 72): the new section of 12 frames takes the start of B,
    // and pushes B and C by 12 frames.
    const UMovieSceneSubSection* NewSection = nullptr;
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        NewSection = FTestSequences::AddSection( TestBoard.Board, NewShot, 30, 12 );
    }
    if( !NewSection )
    {
        AddError( TEXT( "Adding a sequence to the board track creates no section: the redo of the addition cannot be tested" ) );
        return false;
    }
    GEditor->UndoTransaction();

    TestTrue( TEXT( "The addition of the sequence is redone" ), GEditor->RedoTransaction() );

    TestEqual( TEXT( "The board track holds 4 sections again, once the addition of the fourth one is redone" ), TestBoard.Track->GetAllSections().Num(), 4 );
    TestTrue( TEXT( "The added section is over the frames 24 to 36 again" ), NewSection->GetRange() == FramesToRange( 24, 36 ) );
    TestTrue( TEXT( "The section B is pushed to the frames 36 to 84 again" ), TestBoard.SectionB->GetRange() == FramesToRange( 36, 84 ) );
    TestTrue( TEXT( "The section C is pushed to the frames 84 to 108 again" ), TestBoard.SectionC->GetRange() == FramesToRange( 84, 108 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksUndoBoardTrackUndoOfRemovedSectionRestoresFollowingSectionsTest, "Odyssey.Epos.Tracks.Undo.BoardTrack.UndoOfRemovedSectionRestoresFollowingSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksUndoBoardTrackUndoOfRemovedSectionRestoresFollowingSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FUndoBoardTrackTestBoard::GetNotCreatedMessage() );
        return false;
    }

    // Like the deletion of a section in the Sequencer (FSequencer::DeleteSections): the track is saved, then the section is removed
    // through UMovieSceneTrack. The sections B and C move back by the 24 frames of the removed section A.
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        UMovieSceneTrack* BaseTrack = TestBoard.Track;
        BaseTrack->Modify();
        BaseTrack->RemoveSection( *TestBoard.SectionA );
    }
    TestTrue( TEXT( "The section B takes the frames 0 to 48 before the undo" ), TestBoard.SectionB->GetRange() == FramesToRange( 0, 48 ) );

    TestTrue( TEXT( "The removal of the section is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The removed section A is in the board track again" ), TestBoard.Track->HasSection( *TestBoard.SectionA ) );
    TestTrue( TEXT( "The section B, moved to the place of the removed section, is back over the frames 24 to 72" ), TestBoard.SectionB->GetRange() == FramesToRange( 24, 72 ) );
    TestTrue( TEXT( "The section C, moved with the section B, is back over the frames 72 to 96" ), TestBoard.SectionC->GetRange() == FramesToRange( 72, 96 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksUndoBoardTrackUndoOfMovedSectionRestoresSwappedSectionsTest, "Odyssey.Epos.Tracks.Undo.BoardTrack.UndoOfMovedSectionRestoresSwappedSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksUndoBoardTrackUndoOfMovedSectionRestoresSwappedSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FUndoBoardTrackTestBoard::GetNotCreatedMessage() );
        return false;
    }

    // Like the drag of a section in the Sequencer (FMoveKeysAndSections): the section is moved, the track is told at each step of the drag,
    // then the track is saved and told of the final step.
    // The section A is dragged by 40 frames, to the frames 40 to 64: its end is in the second half of the section B (frames 24 to 72),
    // so B takes the place of A (frames 0 to 48), and A is dropped after B (frames 48 to 72).
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        UMovieSceneTrack* BaseTrack = TestBoard.Track;
        TestBoard.SectionA->MoveSection( FrameToTick( 40 ) );
        BaseTrack->OnSectionMoved( *TestBoard.SectionA, FMovieSceneSectionMovedParams( EPropertyChangeType::Interactive ) );
        BaseTrack->Modify();
        BaseTrack->OnSectionMoved( *TestBoard.SectionA, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );
    }
    TestTrue( TEXT( "The section A is dropped over the frames 48 to 72 before the undo" ), TestBoard.SectionA->GetRange() == FramesToRange( 48, 72 ) );

    TestTrue( TEXT( "The move of the section is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The moved section A is back over the frames 0 to 24" ), TestBoard.SectionA->GetRange() == FramesToRange( 0, 24 ) );
    TestTrue( TEXT( "The section B, which took the place of the moved section, is back over the frames 24 to 72" ), TestBoard.SectionB->GetRange() == FramesToRange( 24, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksUndoBoardTrackUndoOfResizedSectionRestoresFollowingSectionsTest, "Odyssey.Epos.Tracks.Undo.BoardTrack.UndoOfResizedSectionRestoresFollowingSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksUndoBoardTrackUndoOfResizedSectionRestoresFollowingSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FUndoBoardTrackTestBoard::GetNotCreatedMessage() );
        return false;
    }

    // Like the resize of a section when its take is switched (BoardSequenceTools, "Switch Take"): the end of the section is moved,
    // then the track is told of the final step.
    // The end of the section A goes from the frame 24 to the frame 36: the sections B and C are pushed by 12 frames.
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        UMovieSceneTrack* BaseTrack = TestBoard.Track;
        TestBoard.SectionA->StartResizing();
        TestBoard.SectionA->ResizeTrailingEdge( FrameToTick( 36 ) );
        TestBoard.SectionA->Resizing();
        BaseTrack->OnSectionMoved( *TestBoard.SectionA, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );
    }
    TestTrue( TEXT( "The section C is pushed to the frames 84 to 108 before the undo" ), TestBoard.SectionC->GetRange() == FramesToRange( 84, 108 ) );

    TestTrue( TEXT( "The resize of the section is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The resized section A is back over the frames 0 to 24" ), TestBoard.SectionA->GetRange() == FramesToRange( 0, 24 ) );
    TestTrue( TEXT( "The section B, pushed by the resized section, is back over the frames 24 to 72" ), TestBoard.SectionB->GetRange() == FramesToRange( 24, 72 ) );
    TestTrue( TEXT( "The section C, pushed by the resized section, is back over the frames 72 to 96" ), TestBoard.SectionC->GetRange() == FramesToRange( 72, 96 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksUndoBoardSectionUndoOfRenameRestoresDisplayNameTest, "Odyssey.Epos.Tracks.Undo.BoardSection.UndoOfRenameRestoresDisplayName", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksUndoBoardSectionUndoOfRenameRestoresDisplayNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTransactions Transactions;
    FUndoBoardTrackTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FUndoBoardTrackTestBoard::GetNotCreatedMessage() );
        return false;
    }
    TestBoard.SectionA->SetBoardDisplayName( TEXT( "Opening" ) );

    // Like the name typed over the thumbnail of a board section (FCinematicBoardSection, "Set Board Name")
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        TestBoard.SectionA->SetBoardDisplayName( TEXT( "Ending" ) );
    }
    TestTrue( TEXT( "The board section is named Ending before the undo" ), TestBoard.SectionA->GetBoardDisplayName() == TEXT( "Ending" ) );

    TestTrue( TEXT( "The renaming of the board section is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The board section renamed from Opening to Ending is named Opening again" ), TestBoard.SectionA->GetBoardDisplayName() == TEXT( "Opening" ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
