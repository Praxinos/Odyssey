// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "a change at the lowest level reaches the root board", for its undo: in a storyboard of three levels
// (root board > board > shot), the user resizes the section of a shot, then undoes it, and the levels above and below come back.
//
// Modules crossed: EposTracks (board section and board track), EposMovieScene (the functions SectionResized / SectionAddedOrRemoved
// of the Epos sequences, called by the track), EposSequence (boards, shots, BoardHelpers: the resize of each level) and the transactions of the editor.
//
// Links guarded:
// - resize: what the chain changes in the other assets (the shot played by the resized section, below, and the root board, two levels above)
//   is saved in the transaction opened by the user's gesture on the section of the shot, so one undo gives the whole storyboard back.
// The undo of a removed section is not tested here: the root board gets its length back through the same record as for the resize
// (UBoardSequence::Resize called by BoardHelpers::ResizeParentSequenceRecursively), and the removal itself is asserted by the Core file.
//
// Tests of the kind Undo: they undo the transaction of the gesture. The sequences are in-memory assets declared to the asset registry,
// like in Tests/Core/EposSequenceEditorCore_IntegrationResizePropagation_Tests.cpp: nothing is written on disk.

#include "Editor.h"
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

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tests/EposSequenceEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-013: a sequence played by several boards, whose resize reaches only the first parent found;
// - EPOS-BUG-024, EPOS-BUG-025: a section resized or moved by the edition of its range in the details panel;
// - EPOS-BUG-026, EPOS-BUG-235: a section resized by its start;
// - EPOS-BUG-219, EPOS-BUG-227, EPOS-BUG-236: a locked section on the path of the resize;
// - EPOS-BUG-233: the undo of a section removed by a caller which does not save the board track first;
// - EPOS-BUG-288, EPOS-BUG-289: the undo of the creation and of the switch of a take.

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
 * Every shot lasts 24 frames and holds nothing. The board tracks arrange their sections on one row.
 * It is built from the shots to the root board, outside any transaction: a board is complete before a section plays it.
 * It is the storyboard of Tests/Core/EposSequenceEditorCore_IntegrationResizePropagation_Tests.cpp without the take: keep the two alike.
 *
 * How to use it: FTestSequences Sequences; FTestIntegrationResizePropagationUndoStoryboard Storyboard( Sequences ); FTestTransactions Transactions;
 * if( !Storyboard.IsBuilt() ) { AddError( ...GetNotBuiltMessage() ); return true; }
 *
 * Limits: no Sequencer is opened; the search of a parent loads the boards of the host project (EPOS-BUG-012).
 */
struct FTestIntegrationResizePropagationUndoStoryboard
{
    explicit FTestIntegrationResizePropagationUndoStoryboard( FTestSequences& Sequences )
    {
        Root = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        FirstShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        SecondShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        SideShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );

        FirstShotSection = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, FirstShot, 0, 24 ) );
        SecondShotSection = FTestSequences::AddSection( Board, SecondShot, 24, 24 );
        BoardSection = FTestSequences::AddSection( Root, Board, 0, 48 );
        SideShotSection = FTestSequences::AddSection( Root, SideShot, 48, 24 );
    }

    FTestIntegrationResizePropagationUndoStoryboard( const FTestIntegrationResizePropagationUndoStoryboard& ) = delete;
    FTestIntegrationResizePropagationUndoStoryboard& operator=( const FTestIntegrationResizePropagationUndoStoryboard& ) = delete;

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
            && GetRootPlaybackRange() == FramesToRange( 0, 72 );
    }

    /** Return the playback range of the root board. */
    TRange<FFrameNumber> GetRootPlaybackRange() const
    {
        return Root->GetMovieScene()->GetPlaybackRange();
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
 * the resize starts, one step of the drag moves the end and tells the saved track, then the release of the mouse tells the saved track a last time.
 * It opens no transaction and does not save the section: the test does both, like the Sequencer at the start of the drag.
 * It is the gesture of Tests/Core/EposSequenceEditorCore_IntegrationResizePropagation_Tests.cpp: keep the two alike.
 *
 * @param Section       The section to resize.
 * @param NewEndFrame   The displayed frame asked for the end of the section.
 */
static void
DragIntegrationResizePropagationUndoSectionEnd( UMovieSceneCinematicBoardSection& Section, int32 NewEndFrame )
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

/** Return the message of the error raised when the resize of the shot did not reach the root board: the undo would have nothing to give back. */
static const TCHAR*
GetIntegrationResizePropagationUndoNotResizedMessage()
{
    return TEXT( "The root board does not play the frames [0, 84) once the first shot of its board is lengthened by 12 frames: the test cannot check the undo" );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Resize
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationResizePropagationUndoUndoOfShotResizeGivesItsLengthBackToTheRootBoardTest, "Odyssey.Epos.Integration.ResizePropagation.Undo.UndoOfShotResizeGivesItsLengthBackToTheRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationResizePropagationUndoUndoOfShotResizeGivesItsLengthBackToTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestIntegrationResizePropagationUndoStoryboard Storyboard( Sequences );
    FTestTransactions Transactions;
    if( !Storyboard.IsBuilt() )
    {
        AddError( FTestIntegrationResizePropagationUndoStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The first shot goes from 24 to 36 frames: its board from 48 to 60 frames, and the root board from 72 to 84
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        Storyboard.FirstShotSection->Modify();
        DragIntegrationResizePropagationUndoSectionEnd( *Storyboard.FirstShotSection, 36 );
    }
    if( Storyboard.GetRootPlaybackRange() != FramesToRange( 0, 84 ) )
    {
        AddError( GetIntegrationResizePropagationUndoNotResizedMessage() );
        return true;
    }

    const bool bIsUndone = GEditor->UndoTransaction();

    TestTrue( TEXT( "The resize of the section of the shot is undone" ), bIsUndone );
    TestTrue( TEXT( "The root board, lengthened to 84 frames by the resize of a shot of the board it plays, plays the frames [0, 72) again once the resize is undone" ), Storyboard.GetRootPlaybackRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationResizePropagationUndoUndoOfShotResizeGivesItsLengthBackToTheShotTest, "Odyssey.Epos.Integration.ResizePropagation.Undo.UndoOfShotResizeGivesItsLengthBackToTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationResizePropagationUndoUndoOfShotResizeGivesItsLengthBackToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestIntegrationResizePropagationUndoStoryboard Storyboard( Sequences );
    FTestTransactions Transactions;
    if( !Storyboard.IsBuilt() )
    {
        AddError( FTestIntegrationResizePropagationUndoStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The section of the first shot goes from 24 to 36 frames: the shot it plays, another asset than the board owning the section, follows it
    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        Storyboard.FirstShotSection->Modify();
        DragIntegrationResizePropagationUndoSectionEnd( *Storyboard.FirstShotSection, 36 );
    }
    if( Storyboard.FirstShot->GetMovieScene()->GetPlaybackRange() != FramesToRange( 0, 36 ) )
    {
        AddError( TEXT( "The first shot does not play the frames [0, 36) once its section is lengthened by 12 frames: the test cannot check the undo" ) );
        return true;
    }

    const bool bIsUndone = GEditor->UndoTransaction();

    TestTrue( TEXT( "The resize of the section of the shot is undone" ), bIsUndone );
    TestTrue( TEXT( "The shot lengthened to 36 frames by the resize of its section plays the frames [0, 24) again once the resize is undone" ), Storyboard.FirstShot->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 24 ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
