// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "ISequencer.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "MovieSceneSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the takes of a section of a board (Private/Tools/EposSequenceTools_Take.cpp): BoardSequenceTools::SwitchTake,
// and the refusals of BoardSequenceTools::CreateTake which create no asset.
// The takes created by BoardSequenceTools::CreateTake are assets: see Tests/Assets/EposTracksEditorAssets_ToolsTake_Tests.cpp.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-146: a section which is not a board section given to SwitchTake or to CreateTake;
// - EPOS-BUG-236: the take switched in a locked section;
// - EPOS-BUG-193: a Sequencer opened on a board whose shot holds a timeline section without animation (the shots of these tests hold no track).
// Not tested either:
// - the refusal of both tools while an animation of the shot is opened in an editor: telling the editor that an asset is opened
//   (UAssetEditorSubsystem::NotifyAssetOpened) changes the list of the recent assets of the user;
// - the camera piloted again after the take is switched: it needs a camera in both takes, and under a board the spawn register
//   of the tests is not the one of the Epos sequence editor;
// - a section without sequence given to CreateTake: a Sequencer opened on a board holding such a section is not verified without a window;
// - the board resized once the take is switched: it comes from the same call as the following section moved
//   (UMovieSceneCinematicBoardTrack::OnSectionMoved), which one test covers here; the resize itself is tested with the board sequence.

// Every range below is given in displayed frames: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A transient test board whose board track holds two shots in a row:
 * the first shot over the frames 0 to 48, the following shot over the frames 48 to 72.
 *
 * The section of the first shot has a second take: a shot of 24 frames, which the section does not play.
 * Like the shots inserted in a board by the editor, the playback range of each shot has the duration of its section;
 * the shots hold no track.
 */
struct FCoreToolsTakeTestBoard
{
    explicit FCoreToolsTakeTestBoard( FTestSequences& Sequences )
    {
        Board = Sequences.CreateBoard();
        FirstShot = CreateShot( Sequences, 48 );
        TakeShot = CreateShot( Sequences, 24 );
        Section = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, FirstShot, 0, 48 ) );
        FollowingSection = FTestSequences::AddSection( Board, CreateShot( Sequences, 24 ), 48, 24 );
        if( Section )
        {
            Section->AddTake( FBoardSectionTake( TakeShot ) );
        }
    }

    /** Return the message of the error raised when the board of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "One of the two sections of the test board is not created: the test cannot run" );
    }

    /** Create a transient shot without any track, whose playback range has a duration given in displayed frames. */
    static UShotSequence* CreateShot( FTestSequences& Sequences, int32 DurationInFrames )
    {
        UShotSequence* Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( DurationInFrames ) );

        return Shot;
    }

    /** Return true if the two sections of the board are created. */
    bool IsValid() const
    {
        return Section && FollowingSection;
    }

    /** The board. */
    UBoardSequence* Board = nullptr;

    /** The shot of 48 frames the first section plays: its first take. */
    UShotSequence* FirstShot = nullptr;

    /** The shot of 24 frames which is the second take of the first section. */
    UShotSequence* TakeShot = nullptr;

    /** The first section, over the frames 0 to 48, or null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;

    /** The section following the first one, over the frames 48 to 72, or null if it is not created. */
    UMovieSceneSubSection* FollowingSection = nullptr;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeSwitchTakeMakesTheSectionPlayTheTakeTest, "Odyssey.Epos.TracksEditor.ToolsTake.SwitchTakeMakesTheSectionPlayTheSequenceOfTheTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeSwitchTakeMakesTheSectionPlayTheTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FCoreToolsTakeTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FCoreToolsTakeTestBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, TestBoard.Section->FindTake( TestBoard.TakeShot ) );

    TestTrue( TEXT( "The section plays the shot of the second take once the take is switched" ), TestBoard.Section->GetSequence() == TestBoard.TakeShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeSwitchTakeReturnsThePreviousTakeTest, "Odyssey.Epos.TracksEditor.ToolsTake.SwitchTakeReturnsTheTakePlayedBefore", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeSwitchTakeReturnsThePreviousTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FCoreToolsTakeTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FCoreToolsTakeTestBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    const FBoardSectionTake* PreviousTake = BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, TestBoard.Section->FindTake( TestBoard.TakeShot ) );

    if( TestNotNull( TEXT( "A take is returned once the take is switched" ), PreviousTake ) )
    {
        TestTrue( TEXT( "The returned take is the one of the shot the section played before" ), PreviousTake->GetSequence() == TestBoard.FirstShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeSwitchTakeResizesTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsTake.SwitchTakeGivesTheDurationOfTheTakeToTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeSwitchTakeResizesTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FCoreToolsTakeTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FCoreToolsTakeTestBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    // The section starts at the frame 0, and the shot of the second take lasts 24 frames
    BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, TestBoard.Section->FindTake( TestBoard.TakeShot ) );

    TestTrue( TEXT( "The section of 48 frames is over the frames 0 to 24 once it plays the take of 24 frames" ), TestBoard.Section->GetRange() == FramesToRange( 0, 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeSwitchTakeMovesTheFollowingSectionTest, "Odyssey.Epos.TracksEditor.ToolsTake.SwitchTakeKeepsTheFollowingSectionAgainstTheResizedSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeSwitchTakeMovesTheFollowingSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FCoreToolsTakeTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FCoreToolsTakeTestBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    // The end of the first section goes from the frame 48 to the frame 24: the following section, of 24 frames, is pulled by 24 frames
    BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, TestBoard.Section->FindTake( TestBoard.TakeShot ) );

    TestTrue( TEXT( "The following section is over the frames 24 to 48 once the section before it lasts 24 frames" ), TestBoard.FollowingSection->GetRange() == FramesToRange( 24, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeSwitchTakeRefusesNoTakeTest, "Odyssey.Epos.TracksEditor.ToolsTake.SwitchTakeWithoutTakeChangesNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeSwitchTakeRefusesNoTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FCoreToolsTakeTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FCoreToolsTakeTestBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    const FBoardSectionTake* PreviousTake = BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, nullptr );

    TestNull( TEXT( "No take is returned when no take is given" ), PreviousTake );
    TestTrue( TEXT( "The section still plays its first shot when no take is given" ), TestBoard.Section->GetSequence() == TestBoard.FirstShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeSwitchTakeRefusesTakeWithoutSequenceTest, "Odyssey.Epos.TracksEditor.ToolsTake.SwitchTakeToTakeWithoutSequenceChangesNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeSwitchTakeRefusesTakeWithoutSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FCoreToolsTakeTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FCoreToolsTakeTestBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    const FBoardSectionTake TakeWithoutSequence;

    const FBoardSectionTake* PreviousTake = BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, &TakeWithoutSequence );

    TestNull( TEXT( "No take is returned when the given take has no sequence" ), PreviousTake );
    TestTrue( TEXT( "The section still plays its first shot when the given take has no sequence" ), TestBoard.Section->GetSequence() == TestBoard.FirstShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeSwitchTakeRefusesTakeOfAnotherSectionTest, "Odyssey.Epos.TracksEditor.ToolsTake.SwitchTakeToTakeTheSectionDoesNotHoldChangesNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeSwitchTakeRefusesTakeOfAnotherSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FCoreToolsTakeTestBoard TestBoard( Sequences );
    if( !TestBoard.IsValid() )
    {
        AddError( FCoreToolsTakeTestBoard::GetNotCreatedMessage() );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );

    // A take of a shot of 12 frames which was never added to the takes of the section
    const FBoardSectionTake UnknownTake( FCoreToolsTakeTestBoard::CreateShot( Sequences, 12 ) );

    const FBoardSectionTake* PreviousTake = BoardSequenceTools::SwitchTake( TestSequencer.Sequencer.Get(), *TestBoard.Section, &UnknownTake );

    TestNull( TEXT( "No take is returned when the given take is not one of the takes of the section" ), PreviousTake );
    TestTrue( TEXT( "The section still plays its first shot when the given take is not one of its takes" ), TestBoard.Section->GetSequence() == TestBoard.FirstShot );
    TestTrue( TEXT( "The section is still over the frames 0 to 48 when the given take is not one of its takes" ), TestBoard.Section->GetRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsTakeCreateTakeRefusesSectionPlayingBoardTest, "Odyssey.Epos.TracksEditor.ToolsTake.CreateTakeOfSectionPlayingBoardCreatesNoTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsTakeCreateTakeRefusesSectionPlayingBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard();
    UBoardSequence* NestedBoard = Sequences.CreateBoard();
    FTestSequences::AddSection( NestedBoard, FCoreToolsTakeTestBoard::CreateShot( Sequences, 24 ), 0, 24 );
    UMovieSceneCinematicBoardSection* NestedBoardSection = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( RootBoard, NestedBoard, 0, 24 ) );
    if( !NestedBoardSection )
    {
        AddError( TEXT( "The section playing the nested board is not created: the test cannot run" ) );
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( RootBoard );
    const int32 TakeCountBefore = NestedBoardSection->GetTakes().Num();

    const FBoardSectionTake* Take = BoardSequenceTools::CreateTake( TestSequencer.Sequencer.Get(), *NestedBoardSection );

    TestNull( TEXT( "No take is returned for a section playing a board" ), Take );
    TestEqual( TEXT( "The section playing a board gets no more take" ), NestedBoardSection->GetTakes().Num() - TakeCountBefore, 0 );
    TestTrue( TEXT( "The section still plays the nested board" ), NestedBoardSection->GetSequence() == NestedBoard );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
