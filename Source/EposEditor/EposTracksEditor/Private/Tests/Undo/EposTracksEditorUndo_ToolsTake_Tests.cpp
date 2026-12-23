// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the take switched in a section of a board (BoardSequenceTools::SwitchTake).
//
// Unlike the Core tests of the takes, these tests undo or redo the transaction the tool opens ("Switch Take"):
// they are in the Undo folder, and their names hold Undo.

#include "Editor.h"
#include "ISequencer.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieSceneSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-146: a section which is not a board section given to SwitchTake;
// - EPOS-BUG-236: the take switched in a locked section;
// - EPOS-BUG-193 (fixed by the commit cb63ab42c, now tested in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp): a Sequencer opened on a board whose shot holds a timeline section without animation (the shots of these tests hold no track).
// Not tested either:
// - the undo of a created take (BoardSequenceTools::CreateTake): the asset of the take stays after the undo, and what the undo must give is not specified;
// - the answer of the Sequencer to the undo: it is not verified without a window, so each test closes the Sequencer before the undo
//   and reads the sections.

// Every range below is given in displayed frames: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Make the first section of a test board play its second take with the tool, in a Sequencer opened on the board, then close the Sequencer.
 *
 * The only transaction left is the one of the tool.
 */
static void
SwitchToSecondTake( const FTestTakeBoard& TestBoard )
{
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, TestBoard.Section->FindTake( TestBoard.TakeShot ) );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeUndoOfSwitchTakeRestoresTheSequenceTest, "Odyssey.Epos.TracksEditor.ToolsTake.Undo.UndoOfSwitchTakeGivesBackItsSequenceToTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeUndoOfSwitchTakeRestoresTheSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTakeBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FTestTakeBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestTransactions Transactions;
    SwitchToSecondTake( TestBoard );
    if( !TestTrue( TEXT( "The section plays the shot of the second take before the undo" ), TestBoard.Section->GetSequence() == TestBoard.TakeShot ) )
    {
        return true;
    }

    TestTrue( TEXT( "The switch of the take is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The section plays its first shot again once the switch of the take is undone" ), TestBoard.Section->GetSequence() == TestBoard.FirstShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeUndoOfSwitchTakeRestoresTheRangeTest, "Odyssey.Epos.TracksEditor.ToolsTake.Undo.UndoOfSwitchTakeGivesBackItsRangeToTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeUndoOfSwitchTakeRestoresTheRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTakeBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FTestTakeBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestTransactions Transactions;
    SwitchToSecondTake( TestBoard );
    if( !TestTrue( TEXT( "The section is over the frames 0 to 24 before the undo" ), TestBoard.Section->GetRange() == FramesToRange( 0, 24 ) ) )
    {
        return true;
    }

    TestTrue( TEXT( "The switch of the take is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The section is back over the frames 0 to 48 once the switch of the take is undone" ), TestBoard.Section->GetRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeUndoOfSwitchTakeRestoresTheFollowingSectionTest, "Odyssey.Epos.TracksEditor.ToolsTake.Undo.UndoOfSwitchTakeGivesBackItsRangeToTheFollowingSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeUndoOfSwitchTakeRestoresTheFollowingSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTakeBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FTestTakeBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestTransactions Transactions;
    SwitchToSecondTake( TestBoard );
    if( !TestTrue( TEXT( "The following section is over the frames 24 to 48 before the undo" ), TestBoard.FollowingSection->GetRange() == FramesToRange( 24, 48 ) ) )
    {
        return true;
    }

    TestTrue( TEXT( "The switch of the take is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The following section is back over the frames 48 to 72 once the switch of the take is undone" ), TestBoard.FollowingSection->GetRange() == FramesToRange( 48, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeRedoOfSwitchTakeGivesTheTakeAgainTest, "Odyssey.Epos.TracksEditor.ToolsTake.Undo.RedoOfSwitchTakeMakesTheSectionPlayTheTakeAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeRedoOfSwitchTakeGivesTheTakeAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestTakeBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FTestTakeBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestTransactions Transactions;
    SwitchToSecondTake( TestBoard );
    GEditor->UndoTransaction();
    if( !TestTrue( TEXT( "The section plays its first shot once the switch of the take is undone" ), TestBoard.Section->GetSequence() == TestBoard.FirstShot ) )
    {
        return true;
    }

    TestTrue( TEXT( "The switch of the take is redone" ), GEditor->RedoTransaction() );

    TestTrue( TEXT( "The section plays the shot of the second take again once the switch of the take is redone" ), TestBoard.Section->GetSequence() == TestBoard.TakeShot );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
