// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the commands of the editor of the board track (FCinematicBoardTrackEditor) which insert a new shot or a new board at the current frame.
//
// Tests of the kind Assets: the commands create a real asset (a shot or a board) through the asset tools and the naming convention,
// next to the root board; the root board is then a real asset of the sandbox folder of the module
// (Saved/Automation/Tmp/EposTracksEditorTests), so that the created assets land in it and are deleted with it.
//
// Only the wiring of the commands is tested here: which tool they call, and with which frame. The insertion itself
// (name and folder of the asset, range of the new section, sections pushed) is tested with the tools (CinematicBoardTrackTools).

#include "Containers/Array.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposTracksEditorCommands.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-029: the commands on a board track without section. The duration of the first section is then the one of the playback range
//   of the board, which the test boards do not have: the insertion would assert (the first shot of each test is inserted by the tool, with its duration);
// - EPOS-BUG-147: the creation of a sequence in a read-only board.

// Every range below is given in displayed frames: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Run a command of the Sequencer of a test at the frame 30 of its root board, which plays one shot over its frames [0,48),
 * and return the section the command inserts.
 *
 * The shot is inserted by the tool, with its duration. The frame 30 is in the second half of its section:
 * a sequence inserted at this frame is put after the shot, over the frames [48,96), and the shot stays where it is.
 * Inserted at the frame 0, where the time is once the shot is inserted, it would take the place of the shot instead, and push it.
 *
 * @param Test              The running test, which gets the errors.
 * @param Storyboard        The assets of the test, whose root board is the root of the Sequencer.
 * @param TestSequencer     The Sequencer of the test.
 * @param Command           The command to run.
 * @param OutShotSection    The section of the shot inserted before the command.
 * @return                  The section inserted by the command, or null with an error if the board track does not hold exactly one more section.
 */
static UMovieSceneSubSection*
RunBoardTrackEditorAssetsTestInsertCommand( FAutomationTestBase& Test, const FTestStoryboardSandbox& Storyboard, FTestSpawningSequencer& TestSequencer, const TSharedPtr<FUICommandInfo>& Command, UMovieSceneSubSection*& OutShotSection )
{
    OutShotSection = CinematicBoardTrackTools::InsertShot( TestSequencer.Sequencer.Get(), FrameToTick( 0 ), FramesToTicks( 48 ) );
    if( !OutShotSection )
    {
        Test.AddError( TEXT( "The first shot of the root board is not inserted: the command cannot be tested" ) );
        return nullptr;
    }

    TestSequencer.GoToFrame( 30 );

    const TSharedPtr<FUICommandList> Commands = TestSequencer.Sequencer->GetCommandBindings();
    if( !Commands.IsValid() || !Command.IsValid() || !Commands->ExecuteAction( Command.ToSharedRef() ) )
    {
        Test.AddError( TEXT( "The command is not run by the Sequencer opened on a board" ) );
        return nullptr;
    }

    const UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Storyboard.Root );
    const TArray<UMovieSceneSection*>& Sections = Track->GetAllSections();
    if( Sections.Num() != 2 )
    {
        Test.AddError( FString::Printf( TEXT( "The board track holds %d sections once the command is run, instead of 2: the shot of the test and the inserted sequence" ), Sections.Num() ) );
        return nullptr;
    }

    return Cast<UMovieSceneSubSection>( Sections[0] == OutShotSection ? Sections[1] : Sections[0] );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorAssetsBoardTrackEditorNewShotCommandInsertsAShotAtTheCurrentFrameTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.Assets.NewShotCommandInsertsAShotAtTheCurrentFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorAssetsBoardTrackEditorNewShotCommandInsertsAShotAtTheCurrentFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    UMovieSceneSubSection* ShotSection = nullptr;
    const UMovieSceneSubSection* InsertedSection = RunBoardTrackEditorAssetsTestInsertCommand( *this, Storyboard, TestSequencer, FEposTracksEditorCommands::Get().NewSectionWithShotAtCurrentFrame, ShotSection );

    if( TestNotNull( TEXT( "The command inserting a shot inserts a section playing a sequence in the board track" ), InsertedSection ) )
    {
        TestNotNull( TEXT( "The section inserted by the command inserting a shot plays a shot" ), Cast<UShotSequence>( InsertedSection->GetSequence() ) );
        TestEqual( TEXT( "The shot inserted at the frame 30, in the second half of a section over the frames 0 to 48, starts at frame 48" ), InsertedSection->GetInclusiveStartFrame().Value, FramesToTicks( 48 ) );
        TestEqual( TEXT( "The section in whose second half the shot is inserted still starts at frame 0" ), ShotSection->GetInclusiveStartFrame().Value, FramesToTicks( 0 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorAssetsBoardTrackEditorNewBoardCommandInsertsABoardAtTheCurrentFrameTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.Assets.NewBoardCommandInsertsABoardAtTheCurrentFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorAssetsBoardTrackEditorNewBoardCommandInsertsABoardAtTheCurrentFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;
    Storyboard.CreateRoot();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Storyboard.Root );

    UMovieSceneSubSection* ShotSection = nullptr;
    const UMovieSceneSubSection* InsertedSection = RunBoardTrackEditorAssetsTestInsertCommand( *this, Storyboard, TestSequencer, FEposTracksEditorCommands::Get().NewSectionWithBoardAtCurrentFrame, ShotSection );

    if( TestNotNull( TEXT( "The command inserting a board inserts a section playing a sequence in the board track" ), InsertedSection ) )
    {
        TestNotNull( TEXT( "The section inserted by the command inserting a board plays a board" ), Cast<UBoardSequence>( InsertedSection->GetSequence() ) );
        TestEqual( TEXT( "The board inserted at the frame 30, in the second half of a section over the frames 0 to 48, starts at frame 48" ), InsertedSection->GetInclusiveStartFrame().Value, FramesToTicks( 48 ) );
        TestEqual( TEXT( "The section in whose second half the board is inserted still starts at frame 0" ), ShotSection->GetInclusiveStartFrame().Value, FramesToTicks( 0 ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
