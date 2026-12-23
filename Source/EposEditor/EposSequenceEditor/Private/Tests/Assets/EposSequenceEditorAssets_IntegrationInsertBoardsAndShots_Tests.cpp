// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "insert boards and shots": in an opened storyboard which already plays boards and shots, the user (or a script)
// inserts a board or a shot in one of its boards with the scripting library.
//
// Modules crossed: EposSequenceEditor (Board customization giving the Sequencer to the library, library, factories of the boards and shots),
// EposTracksEditor (tools inserting the sequences), EposNamingConvention (folder, index and formatter of the new assets), EposTracks (board track
// placing the section and telling its board) and EposSequence (search of the parents in the asset registry, resize of the boards, displayed name).
//
// Links guarded:
// - numbering: the naming convention reads the sequences of the WHOLE storyboard in the hierarchy compiled by the Sequencer, whatever the focused board
//   is; the formatter shows the index in the section;
// - folder: a board which plays nothing yet gets its first asset next to the other sequences of the storyboard, found in the same hierarchy
//   (the board of this test is outside the private folder of the storyboard, so that the folder of a storyboard playing nothing is not the answer);
// - resize: the board track tells its board, which finds its parent among the assets created by the tools and makes it push its next sections
//   and last longer, up to the storyboard; these changes are saved with the storyboard.
//
// Tests of the kind Assets: the storyboard is created by the asset tools, and every inserted sequence is an asset created through the naming convention
// next to it. They are created in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted
// at the end of each test.

#include "Containers/UnrealString.h"
#include "ISequencer.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSequence.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-013: a sequence played by several boards, whose resize reaches only one of them;
// - EPOS-BUG-014, EPOS-BUG-196: a board whose sections are not stored in the order of their times, or do not start at the frame 0;
// - EPOS-BUG-029: an insertion without duration in an empty board which has no playback range;
// - EPOS-BUG-043, EPOS-BUG-262: an insertion while the focused sequence is a shot;
// - EPOS-BUG-046: the hierarchy read for the shots (the Sequencer gives the same one by both ways);
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-065: an insertion whose end frame is before its start frame;
// - EPOS-BUG-147: an insertion in a read-only board;
// - EPOS-BUG-219: a locked section after the inserted one;
// - EPOS-BUG-252: the index of the storyboard itself, never counted (the storyboard of the tests has no index);
// - EPOS-BUG-260: a new sequence whose tick resolution is not the one of its board (every sequence here has 24000 ticks per second).
// Not tested either:
// - the undo of an insertion: it is in the scenario "cross module undo" (Tests/Undo/EposSequenceEditorUndo_IntegrationCrossModuleUndo_Tests.cpp);
// - the insertions of the menus of the board sections: they are lambdas of the menu builder (SCinematicBoardSectionThumbnails.cpp);
// - the thumbnails of the inserted sections: nothing is rendered (the tests run with -nullrhi).

// Every frame below is a displayed frame: 1 displayed frame = 1000 ticks.
//
// The storyboard built by default by the fixture, before each insertion of a test (see FTestIntegrationStoryboard::BuildHierarchy):
//
//   Storyboard:  [0, 48) first board "tb_007"                      [48, 96) second board "tb_012"
//   First board:  [0, 24) "ts_00008_003"   [24, 48) "ts_00014_003"
//   Second board: [0, 24) "ts_00020_003"   [24, 48) "ts_00026_003"
//
// Naming convention settings of the fixture: boards "tb_{board-index}" from 7 by steps of 5 on 3 digits;
// shots "ts_{shot-index}_{take-index}" from 8 by steps of 6 on 5 digits, take 3 on 3 digits.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Create the storyboard of a test, open it in a Sequencer, fill it with 2 boards of 2 shots of 24 frames, and focus one of its boards.
 *
 * @param Storyboard    The storyboard fixture of the test.
 * @param BoardIndex    The index of the board to focus: the insertions of the library are then done in it.
 * @return              Whether the storyboard is built and the board is the focused sequence.
 */
static bool
BuildIntegrationInsertBoardsAndShotsStoryboard( FTestIntegrationStoryboard& Storyboard, int32 BoardIndex )
{
    return Storyboard.CreateRoot() && Storyboard.OpenInSequencer() && Storyboard.BuildHierarchy() && Storyboard.FocusBoard( BoardIndex );
}

/** Return the name a section of a board shows, or an empty text when the section is not a board section. */
static FString
GetIntegrationInsertBoardsAndShotsSectionName( const UMovieSceneSubSection* Section )
{
    const UMovieSceneCinematicBoardSection* BoardSection = Cast<UMovieSceneCinematicBoardSection>( Section );

    return BoardSection ? BoardSection->GetBoardDisplayName() : FString();
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Numbering
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInABoardIsNumberedAfterTheShotsOfTheWholeStoryboardTest, "Odyssey.Epos.Integration.InsertBoardsAndShots.Assets.ShotInsertedInABoardIsNumberedAfterTheShotsOfTheWholeStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInABoardIsNumberedAfterTheShotsOfTheWholeStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationInsertBoardsAndShotsStoryboard( Storyboard, 0 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // In the first board, whose own shots have the indices 8 and 14, after its last shot
    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 48, 72 );

    if( TestNotNull( TEXT( "A section is inserted in the first board of the storyboard" ), ShotSection ) )
    {
        // The highest shot index of the storyboard is 26, in the second board: the new shot gets 26 + 6, not the 14 + 6 its own board would give
        TestEqual( TEXT( "The shot inserted in the first board shows the index following the last shot of the second board" ), GetIntegrationInsertBoardsAndShotsSectionName( ShotSection ), FString( TEXT( "ts_00032_003" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationInsertBoardsAndShotsAssetsBoardInsertedInABoardIsNumberedAfterTheBoardsOfTheWholeStoryboardTest, "Odyssey.Epos.Integration.InsertBoardsAndShots.Assets.BoardInsertedInABoardIsNumberedAfterTheBoardsOfTheWholeStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationInsertBoardsAndShotsAssetsBoardInsertedInABoardIsNumberedAfterTheBoardsOfTheWholeStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationInsertBoardsAndShotsStoryboard( Storyboard, 1 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // In the second board, which plays two shots and no board, after its last shot
    const UMovieSceneSubSection* BoardSection = UBoardSequenceEditorBlueprintLibrary::InsertBoardSequence( 48, 72 );

    if( TestNotNull( TEXT( "A section is inserted in the second board of the storyboard" ), BoardSection ) )
    {
        // The boards of the storyboard, one level above, have the indices 7 and 12: the new board gets 12 + 5, not the first board index 7
        TestEqual( TEXT( "The board inserted in the second board shows the index following the one of the second board" ), GetIntegrationInsertBoardsAndShotsSectionName( BoardSection ), FString( TEXT( "tb_017" ) ) );
    }

    return true;
}

//---
// Folder
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInAnEmptyBoardIsCreatedNextToTheOtherSequencesOfTheStoryboardTest, "Odyssey.Epos.Integration.InsertBoardsAndShots.Assets.ShotInsertedInAnEmptyBoardIsCreatedNextToTheOtherSequencesOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInAnEmptyBoardIsCreatedNextToTheOtherSequencesOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The storyboard plays one board, which plays nothing and is NOT in the private folder of the storyboard but next to it:
    // the only sequence the new shot can be put next to is this board, one level above it, read in the hierarchy of the Sequencer
    UBoardSequence* Board = Storyboard.Sandbox.CreateBoard( TEXT( "EmptyBoard" ) );
    Board->Resize( FramesToTicks( 48 ) );
    UMovieSceneSubSection* BoardSection = FTestStoryboardSandbox::AddSection( Storyboard.Root, Board, 0, 48 );
    if( !BoardSection )
    {
        AddError( TEXT( "The empty board is not played by the storyboard: the test cannot run" ) );
        return true;
    }
    Storyboard.Refresh();
    ISequencer* Sequencer = Storyboard.GetSequencer();
    Sequencer->FocusSequenceInstance( *BoardSection );
    Sequencer->ForceEvaluate();
    if( Sequencer->GetFocusedMovieSceneSequence() != Board )
    {
        AddError( TEXT( "The empty board is not the focused sequence: the test cannot insert a shot in it" ) );
        return true;
    }

    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 0, 24 );

    if( TestNotNull( TEXT( "A section is inserted in the empty board" ), ShotSection ) )
    {
        // The folder of the board, not the folder 'IntegrationStoryboard_Private' given to the first asset of a storyboard which plays no sequence
        TestEqual( TEXT( "The first shot inserted in an empty board of the folder '/Automation/EposSequenceEditorTests' is an asset of the same folder" ), FTestStoryboardSandbox::GetFolderOf( ShotSection->GetSequence() ), FString( TEXT( "/Automation/EposSequenceEditorTests" ) ) );
    }

    return true;
}

//---
// Resize of the parents
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInABoardPushesTheNextBoardOfTheStoryboardTest, "Odyssey.Epos.Integration.InsertBoardsAndShots.Assets.ShotInsertedInABoardPushesTheNextBoardOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInABoardPushesTheNextBoardOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationInsertBoardsAndShotsStoryboard( Storyboard, 0 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.BoardSections.Num() != 2 || Storyboard.BoardSections[1]->GetTrueRange() != FramesToRange( 48, 96 ) )
    {
        AddError( TEXT( "The second board does not cover the frames [48, 96) of the storyboard before the insertion: the test cannot run" ) );
        return true;
    }

    // A third shot of 24 frames in the first board, which lasted 48 frames: it now lasts 72 frames
    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 48, 72 );

    if( TestNotNull( TEXT( "A section is inserted in the first board of the storyboard" ), ShotSection ) )
    {
        // The second board still lasts 48 frames, and starts where the first board now ends: no gap, no overlap
        TestTrue( TEXT( "The second board covers the frames [72, 120) of the storyboard once a shot of 24 frames is inserted in the first board" ), Storyboard.BoardSections[1]->GetTrueRange() == FramesToRange( 72, 120 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInABoardLengthensTheStoryboardTest, "Odyssey.Epos.Integration.InsertBoardsAndShots.Assets.ShotInsertedInABoardLengthensTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationInsertBoardsAndShotsAssetsShotInsertedInABoardLengthensTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !BuildIntegrationInsertBoardsAndShotsStoryboard( Storyboard, 0 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.Root->GetMovieScene()->GetPlaybackRange() != FramesToRange( 0, 96 ) )
    {
        AddError( TEXT( "The storyboard does not play the frames [0, 96) before the insertion: the test cannot run" ) );
        return true;
    }

    // A third shot of 24 frames in the first board: the shot is two levels below the storyboard
    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 48, 72 );

    if( TestNotNull( TEXT( "A section is inserted in the first board of the storyboard" ), ShotSection ) )
    {
        // 96 + 24
        TestTrue( TEXT( "The storyboard of 96 frames plays the frames [0, 120) once a shot of 24 frames is inserted in one of its boards" ), Storyboard.Root->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 120 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationInsertBoardsAndShotsAssetsBoardPushedByAnInsertedShotIsSavedWithTheStoryboardTest, "Odyssey.Epos.Integration.InsertBoardsAndShots.Assets.BoardPushedByAnInsertedShotIsSavedWithTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationInsertBoardsAndShotsAssetsBoardPushedByAnInsertedShotIsSavedWithTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;

    // The storyboard is saved before the insertion: its file holds the second board over the frames [48, 96), and no asset is modified any more
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || !Storyboard.Save() || !FTestStoryboardSandbox::IsOnDisk( Storyboard.Root ) || !Storyboard.FocusBoard( 0 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // A third shot of 24 frames in the first board: the storyboard itself, two levels above the new shot, is changed only by the resize of its boards
    const UMovieSceneSubSection* ShotSection = UBoardSequenceEditorBlueprintLibrary::InsertShotSequence( 48, 72 );
    if( !ShotSection || Storyboard.BoardSections.Num() != 2 || Storyboard.BoardSections[1]->GetTrueRange() != FramesToRange( 72, 120 ) )
    {
        AddError( TEXT( "The shot is not inserted in the first board, or the second board is not pushed to the frames [72, 120): the test cannot check what is saved" ) );
        return true;
    }

    // Saves the modified assets only, then reads the storyboard again from its files
    const bool bIsReloaded = Storyboard.Reload();

    if( TestTrue( TEXT( "The storyboard is saved, unloaded and loaded again from its files once a shot is inserted in its first board" ), bIsReloaded )
        && TestEqual( TEXT( "The storyboard loaded from its files plays its 2 boards" ), Storyboard.BoardSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The second board of the storyboard loaded from its files covers the frames [72, 120), where the inserted shot pushed it" ), Storyboard.BoardSections[1]->GetTrueRange() == FramesToRange( 72, 120 ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
