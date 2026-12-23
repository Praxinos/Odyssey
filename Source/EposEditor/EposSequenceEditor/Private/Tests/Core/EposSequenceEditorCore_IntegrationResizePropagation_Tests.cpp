// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "a change at the lowest level reaches the root board": in a storyboard of three levels (root board > board > shot),
// the user resizes or removes the section of a shot, or switches its take, and the two levels above follow.
//
// Modules crossed: EposTracks (board section and board track: state of a resize, helpers of the sections), EposMovieScene (the functions
// SectionResized / SectionAddedOrRemoved of the Epos sequences, called by the track), EposSequence (boards, shots, BoardHelpers: the parent
// found in the asset registry, the resize of each level) and EposTracksEditor (the tool switching a take).
//
// Links guarded:
// - resize: the last step of a resize told to the board track reaches the sequence owning the track, which resizes its parent section,
//   moves the sections following it, and resizes the root board;
// - removal: the section removed from the board track reaches the same chain;
// - take: the tool switching a take resizes the section like a drag does, down to the root board.
//
// Tests of the kind Core: the sequences are in-memory assets declared to the asset registry, which is enough for a board to be found
// as the parent of the sequences it plays. The undo of the resize is in Tests/Undo/EposSequenceEditorUndo_IntegrationResizePropagation_Tests.cpp.
// The same chain started by the insertion of a shot, on the assets the tools create and on their files, belongs to the scenario of the insertions.

#include "ISequencer.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "UObject/UnrealType.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-013: a sequence played by several boards, whose resize reaches only the first parent found;
// - EPOS-BUG-014, EPOS-BUG-196: the length of a board whose sections are not stored in the order of the time, or do not start at the frame 0;
// - EPOS-BUG-024, EPOS-BUG-025: a section resized or moved by the edition of its range in the details panel;
// - EPOS-BUG-026, EPOS-BUG-235: a section resized by its start (the drag moves the whole section, the edition of the range does not);
// - EPOS-BUG-031, EPOS-BUG-220, EPOS-BUG-221, EPOS-BUG-224: a section moved among the other ones;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-202: a shot without board track nor camera cut track given first to the resize of the parents (here the chain starts from a board);
// - EPOS-BUG-203: a section playing its sequence from a start offset;
// - EPOS-BUG-219, EPOS-BUG-227, EPOS-BUG-236: a locked section on the path of the resize;
// - EPOS-BUG-289, EPOS-BUG-351: the take switched to the one already played, or in a section which does not belong to the focused board.
// Not tested either:
// - a section moved among the sections of its board: the track never tells the sequence (no call of SectionResized), and the length of the board
//   does not change, so nothing goes up to the levels above; the new order in the board is tested with the board track;
// - the last section removed from a board: the board and its section in the root board keep their length (BoardHelpers.cpp:152-156 and 165-185
//   resize nothing for a track without section); whether it is wanted is not decided;
// - the way the board tracks arrange their sections (on one row, on two rows): the chain never reads the row of a section, the sections
//   of these tests are on one row.

// Every frame below is a displayed frame of the sequences: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * A storyboard of three levels, made of in-memory assets declared to the asset registry (FTestSequences):
 *
 *   Root:    [0, 48) Board                          [48, 72) SideShot
 *   Board:   [0, 24) FirstShot    [24, 48) SecondShot
 *
 * Every shot lasts 24 frames and holds nothing. The section of FirstShot has a second take, TakeShot, of 12 frames, which it does not play.
 * The board tracks arrange their sections on one row. It is built from the shots to the root board: a board is complete before a section plays it.
 *
 * How to use it: FTestSequences Sequences; FTestIntegrationResizePropagationCoreStoryboard Storyboard( Sequences );
 * if( !Storyboard.IsBuilt() ) { AddError( ...GetNotBuiltMessage() ); return true; }
 *
 * The storyboard of Tests/Undo/EposSequenceEditorUndo_IntegrationResizePropagation_Tests.cpp is this one without the take: keep the two alike.
 *
 * Limits: no Sequencer is opened (a test needing one opens FTestSpawningSequencer on Root); the search of a parent loads the boards
 * of the host project (EPOS-BUG-012).
 */
struct FTestIntegrationResizePropagationCoreStoryboard
{
    explicit FTestIntegrationResizePropagationCoreStoryboard( FTestSequences& Sequences )
    {
        Root = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        FirstShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        SecondShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        SideShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        TakeShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 12 );

        FirstShotSection = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, FirstShot, 0, 24 ) );
        SecondShotSection = FTestSequences::AddSection( Board, SecondShot, 24, 24 );
        BoardSection = FTestSequences::AddSection( Root, Board, 0, 48 );
        SideShotSection = FTestSequences::AddSection( Root, SideShot, 48, 24 );

        if( FirstShotSection )
        {
            FirstShotSection->AddTake( FBoardSectionTake( TakeShot ) );
        }
    }

    FTestIntegrationResizePropagationCoreStoryboard( const FTestIntegrationResizePropagationCoreStoryboard& ) = delete;
    FTestIntegrationResizePropagationCoreStoryboard& operator=( const FTestIntegrationResizePropagationCoreStoryboard& ) = delete;

    /** Return the message of the error raised when the storyboard of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The storyboard of three levels is not built as described (a section is missing, or the root board does not play the frames [0, 72)): the test cannot run" );
    }

    /** Return whether every section is created and the root board has the layout described above. */
    bool IsBuilt() const
    {
        if( !FirstShotSection || !SecondShotSection || !BoardSection || !SideShotSection )
        {
            return false;
        }

        return BoardSection->GetTrueRange() == FramesToRange( 0, 48 )
            && SideShotSection->GetTrueRange() == FramesToRange( 48, 72 )
            && Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 72 );
    }

    /** The root board. */
    UBoardSequence* Root = nullptr;

    /** The board played by the root board over its frames [0, 48). */
    UBoardSequence* Board = nullptr;

    /** The shot played by the board over its frames [0, 24). */
    UShotSequence* FirstShot = nullptr;

    /** The shot played by the board over its frames [24, 48). */
    UShotSequence* SecondShot = nullptr;

    /** The shot played by the root board over its frames [48, 72). */
    UShotSequence* SideShot = nullptr;

    /** The shot of 12 frames which is the second take of the section of FirstShot. */
    UShotSequence* TakeShot = nullptr;

    /** The section of the board playing FirstShot, or null if it is not created. */
    UMovieSceneCinematicBoardSection* FirstShotSection = nullptr;

    /** The section of the board playing SecondShot, or null if it is not created. */
    UMovieSceneSubSection* SecondShotSection = nullptr;

    /** The section of the root board playing the board, or null if it is not created. */
    UMovieSceneSubSection* BoardSection = nullptr;

    /** The section of the root board playing SideShot, or null if it is not created. */
    UMovieSceneSubSection* SideShotSection = nullptr;
};

/**
 * Resize a board section by its end, like the drag of its right edge in the Sequencer does (FResizeSection with the section of the board track editor):
 * the resize starts, one step of the drag moves the end and tells the track, then the release of the mouse tells the track a last time.
 * The Undo file has the same gesture: keep the two alike.
 *
 * @param Section       The section to resize.
 * @param NewEndFrame   The displayed frame asked for the end of the section.
 */
static void
DragIntegrationResizePropagationCoreSectionEnd( UMovieSceneCinematicBoardSection& Section, int32 NewEndFrame )
{
    UMovieSceneTrack* Track = Section.GetTypedOuter<UMovieSceneTrack>();

    Section.StartResizing();

    Section.Resizing();
    Section.ResizeTrailingEdge( FrameToTick( NewEndFrame ) );
    Track->Modify();
    Track->OnSectionMoved( Section, FMovieSceneSectionMovedParams( EPropertyChangeType::Interactive ) );

    Track->Modify();
    Track->OnSectionMoved( Section, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Resize
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationResizePropagationLengthenedShotLengthensTheRootBoardTest, "Odyssey.Epos.Integration.ResizePropagation.LengthenedShotLengthensTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationResizePropagationLengthenedShotLengthensTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestIntegrationResizePropagationCoreStoryboard Storyboard( Sequences );
    if( !Storyboard.IsBuilt() )
    {
        AddError( FTestIntegrationResizePropagationCoreStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The first shot goes from 24 to 36 frames: its board from 48 to 60 frames, and the root board, which plays 24 frames after the board, from 72 to 84
    DragIntegrationResizePropagationCoreSectionEnd( *Storyboard.FirstShotSection, 36 );

    const TRange<FFrameNumber> RootPlaybackRange = Storyboard.Root->GetMovieScene()->GetPlaybackRange();
    TestTrue( TEXT( "The root board of 72 frames plays the frames [0, 84) once a shot of the board it plays is lengthened by 12 frames" ), RootPlaybackRange == FramesToRange( 0, 84 ) );

    return true;
}

//---
// Removal
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationResizePropagationRemovedShotShortensTheRootBoardTest, "Odyssey.Epos.Integration.ResizePropagation.RemovedShotShortensTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationResizePropagationRemovedShotShortensTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestIntegrationResizePropagationCoreStoryboard Storyboard( Sequences );
    if( !Storyboard.IsBuilt() )
    {
        AddError( FTestIntegrationResizePropagationCoreStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // Like the deletion of a section in the Sequencer (FSequencer::DeleteSections): the track is saved, then the section is removed through UMovieSceneTrack.
    // Without the 24 frames of the first shot, the board lasts 24 frames, and the root board, which plays 24 frames after the board, 48
    UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Storyboard.Board );
    BoardTrack->Modify();
    BoardTrack->RemoveSection( *Storyboard.FirstShotSection );

    const TRange<FFrameNumber> RootPlaybackRange = Storyboard.Root->GetMovieScene()->GetPlaybackRange();
    TestTrue( TEXT( "The root board of 72 frames plays the frames [0, 48) once a shot of 24 frames is removed from the board it plays" ), RootPlaybackRange == FramesToRange( 0, 48 ) );

    return true;
}

//---
// Take
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationResizePropagationSwitchedTakeGivesItsLengthToTheRootBoardTest, "Odyssey.Epos.Integration.ResizePropagation.SwitchedTakeGivesItsLengthToTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationResizePropagationSwitchedTakeGivesItsLengthToTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestIntegrationResizePropagationCoreStoryboard Storyboard( Sequences );
    if( !Storyboard.IsBuilt() )
    {
        AddError( FTestIntegrationResizePropagationCoreStoryboard::GetNotBuiltMessage() );
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    // The tools of the takes work on a section of the focused board
    if( !TestSequencer.Focus( *Storyboard.BoardSection ) )
    {
        AddError( TEXT( "The board played by the root board is not the focused sequence once its section is focused: the test cannot run" ) );
        return true;
    }

    // The section of the first shot, of 24 frames, plays its second take, of 12 frames: the board goes from 48 to 36 frames,
    // and the root board, which plays 24 frames after the board, from 72 to 60
    BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *Storyboard.FirstShotSection, Storyboard.FirstShotSection->FindTake( Storyboard.TakeShot ) );

    const TRange<FFrameNumber> RootPlaybackRange = Storyboard.Root->GetMovieScene()->GetPlaybackRange();
    TestTrue( TEXT( "The root board of 72 frames plays the frames [0, 60) once a shot of 24 frames of the board it plays is switched to a take of 12 frames" ), RootPlaybackRange == FramesToRange( 0, 60 ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
