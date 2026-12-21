// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "Delegates/IDelegateInstance.h"
#include "ISequencer.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the tools of the board track which create no asset (Private/Tools/EposSequenceTools_Board.cpp):
// the search and the creation of the board track of the focused sequence, the step from a focused shot to the next or the previous one,
// and the clone of a section which plays no sequence (refused before anything is created).
//
// The tools inserting or cloning a section create assets: they are tested in Assets/EposTracksEditorAssets_ToolsBoard_Tests.cpp.
// BoardSequenceTools::UpdateViewRange (in EposSequenceTools.cpp) is tested in Core/EposTracksEditorCore_ToolsCommon_Tests.cpp.
// The undo of the creation of the board track is tested in Undo/EposTracksEditorUndo_ToolsBoard_Tests.cpp.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded each time a section is added to a board track (the test boards are transient, never found as parents).
//
// Not tested either:
// - ShotSequenceTools::FindNextOrPreviousShot on its own (sections stored out of the order of their times, sections starting at the same time,
//   a search before the first section): it is private, only the steps between three sections in a row are tested here;
// - a step from a shot opened as the root sequence: nothing observable changes.

// Every range below is given in displayed frames: 1 displayed frame = 1000 ticks, 24 displayed frames = 1 second.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A transient test board whose board track holds three shots in a row:
 * A over the frames 0 to 24, B over the frames 24 to 72, C over the frames 72 to 96.
 *
 * Like the shots inserted in a board by the editor, each shot has a playback range of the duration of its section, starting at 0.
 */
struct FToolsBoardCoreThreeShotsBoard
{
    explicit FToolsBoardCoreThreeShotsBoard( FTestSequences& Sequences )
    {
        Board = Sequences.CreateBoard();

        ShotA = Sequences.CreateShot();
        ShotA->Resize( FramesToTicks( 24 ) );
        SectionA = FTestSequences::AddSection( Board, ShotA, 0, 24 );

        ShotB = Sequences.CreateShot();
        ShotB->Resize( FramesToTicks( 48 ) );
        SectionB = FTestSequences::AddSection( Board, ShotB, 24, 48 );

        ShotC = Sequences.CreateShot();
        ShotC->Resize( FramesToTicks( 24 ) );
        SectionC = FTestSequences::AddSection( Board, ShotC, 72, 24 );
    }

    /** Return the message of the error raised when the board of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The three sections of the test board are created" );
    }

    /** Return true if the three sections of the board are created. */
    bool IsValid() const
    {
        return SectionA && SectionB && SectionC;
    }

    /** The board holding the three shots. */
    UBoardSequence* Board = nullptr;

    /** The shot played over the frames 0 to 24 of the board. */
    UShotSequence* ShotA = nullptr;

    /** The shot played over the frames 24 to 72 of the board. */
    UShotSequence* ShotB = nullptr;

    /** The shot played over the frames 72 to 96 of the board. */
    UShotSequence* ShotC = nullptr;

    /** The section playing the shot A. */
    UMovieSceneSubSection* SectionA = nullptr;

    /** The section playing the shot B. */
    UMovieSceneSubSection* SectionB = nullptr;

    /** The section playing the shot C. */
    UMovieSceneSubSection* SectionC = nullptr;
};

/** Create a transient test board without any board track. */
static UBoardSequence*
CreateToolsBoardCoreBoardWithoutTrack( FTestSequences& Sequences )
{
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneCinematicBoardTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );
    if( BoardTrack )
    {
        Board->GetMovieScene()->RemoveTrack( *BoardTrack );
    }

    return Board;
}

/** Create a transient test board of 48 frames with an empty board track, to be played by a section of another board. */
static UBoardSequence*
CreateToolsBoardCoreInnerBoard( FTestSequences& Sequences )
{
    UBoardSequence* Board = Sequences.CreateBoard();
    Board->Resize( FramesToTicks( 48 ) );

    return Board;
}

/** Return the number of board tracks of a sequence. */
static int32
CountToolsBoardCoreBoardTracks( const UMovieSceneSequence* Sequence )
{
    int32 BoardTrackCount = 0;
    const TArray<UMovieSceneTrack*>& Tracks = Sequence->GetMovieScene()->GetTracks();
    for( const UMovieSceneTrack* Track : Tracks )
    {
        if( Track && Track->IsA<UMovieSceneCinematicBoardTrack>() )
        {
            ++BoardTrackCount;
        }
    }

    return BoardTrackCount;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindTrackReturnsTheTrackOfTheFocusedBoardTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindCinematicBoardTrackReturnsTheBoardTrackOfTheFocusedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindTrackReturnsTheTrackOfTheFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard();
    UBoardSequence* InnerBoard = CreateToolsBoardCoreInnerBoard( Sequences );
    UMovieSceneSubSection* InnerSection = FTestSequences::AddSection( RootBoard, InnerBoard, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( RootBoard );
    if( !TestTrue( TEXT( "The inner board is the focused sequence once its section is focused" ), TestSequencer.Focus( *InnerSection ) ) )
    {
        return false;
    }

    const UMovieSceneCinematicBoardTrack* FoundTrack = BoardSequenceTools::FindCinematicBoardTrack( TestSequencer.Sequencer.Get() );

    TestTrue( TEXT( "The board track found while the inner board is focused is the one of the inner board" ), FoundTrack == FTestSequences::GetBoardTrack( InnerBoard ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindTrackIsNullWithoutBoardTrackTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindCinematicBoardTrackIsNullWithoutBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindTrackIsNullWithoutBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateToolsBoardCoreBoardWithoutTrack( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    TestNull( TEXT( "No board track is found in a board which has none" ), BoardSequenceTools::FindCinematicBoardTrack( TestSequencer.Sequencer.Get() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindTrackIsNullWhenReadOnlyTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindCinematicBoardTrackIsNullWhenTheBoardIsReadOnly", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindTrackIsNullWhenReadOnlyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    Board->GetMovieScene()->SetReadOnly( true );

    TestNull( TEXT( "The board track of a read-only board is not found" ), BoardSequenceTools::FindCinematicBoardTrack( TestSequencer.Sequencer.Get() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindOrCreateTrackReturnsTheExistingTrackTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindOrCreateCinematicBoardTrackReturnsTheExistingBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindOrCreateTrackReturnsTheExistingTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    const UMovieSceneCinematicBoardTrack* ExistingTrack = FTestSequences::GetBoardTrack( Board );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    const UMovieSceneCinematicBoardTrack* FoundTrack = BoardSequenceTools::FindOrCreateCinematicBoardTrack( TestSequencer.Sequencer.Get() );

    TestTrue( TEXT( "The board track returned for a board which has one is its board track" ), FoundTrack == ExistingTrack );
    TestEqual( TEXT( "A board which had 1 board track still has 1 board track" ), CountToolsBoardCoreBoardTracks( Board ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindOrCreateTrackAddsATrackTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindOrCreateCinematicBoardTrackAddsABoardTrackToABoardWithoutOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindOrCreateTrackAddsATrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateToolsBoardCoreBoardWithoutTrack( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    const UMovieSceneCinematicBoardTrack* CreatedTrack = BoardSequenceTools::FindOrCreateCinematicBoardTrack( TestSequencer.Sequencer.Get() );

    if( TestNotNull( TEXT( "A board track is returned for a board which had none" ), CreatedTrack ) )
    {
        TestTrue( TEXT( "The returned board track is the board track of the board" ), CreatedTrack == FTestSequences::GetBoardTrack( Board ) );
    }
    TestEqual( TEXT( "A board which had no board track has 1 board track" ), CountToolsBoardCoreBoardTracks( Board ), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindOrCreateTrackAddsNoTrackWhenReadOnlyTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindOrCreateCinematicBoardTrackAddsNoTrackWhenTheBoardIsReadOnly", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindOrCreateTrackAddsNoTrackWhenReadOnlyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateToolsBoardCoreBoardWithoutTrack( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    Board->GetMovieScene()->SetReadOnly( true );

    const UMovieSceneCinematicBoardTrack* CreatedTrack = BoardSequenceTools::FindOrCreateCinematicBoardTrack( TestSequencer.Sequencer.Get() );

    TestNull( TEXT( "No board track is returned for a read-only board which has none" ), CreatedTrack );
    TestEqual( TEXT( "A read-only board which had no board track still has none" ), CountToolsBoardCoreBoardTracks( Board ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindOrCreateTrackNotifiesTheSequencerTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindOrCreateCinematicBoardTrackNotifiesTheSequencerOfTheAddedTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindOrCreateTrackNotifiesTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateToolsBoardCoreBoardWithoutTrack( Sequences );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );
    TArray<EMovieSceneDataChangeType> Notifications;
    const FDelegateHandle NotificationHandle = TestSequencer.Sequencer->OnMovieSceneDataChanged().AddLambda( [&Notifications]( EMovieSceneDataChangeType DataChangeType ) { Notifications.Add( DataChangeType ); } );

    BoardSequenceTools::FindOrCreateCinematicBoardTrack( TestSequencer.Sequencer.Get() );

    TestSequencer.Sequencer->OnMovieSceneDataChanged().Remove( NotificationHandle );
    TestTrue( TEXT( "The Sequencer is told that an item is added to the structure of the board when its board track is created" ), Notifications.Contains( EMovieSceneDataChangeType::MovieSceneStructureItemAdded ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardStepToNextShotFocusesTheNextShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.StepToNextShotFocusesTheShotOfTheNextSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardStepToNextShotFocusesTheNextShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !TestTrue( TEXT( "The shot B is the focused sequence once its section is focused" ), TestSequencer.Focus( *TestBoard.SectionB ) ) )
    {
        return false;
    }

    ShotSequenceTools::StepToNextShot( TestSequencer.Sequencer.Get() );

    TestTrue( TEXT( "The shot C, played after the shot B, is the focused sequence after a step to the next shot from the shot B" ), TestSequencer.Sequencer->GetFocusedMovieSceneSequence() == TestBoard.ShotC );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardStepToNextShotMovesTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.StepToNextShotMovesTheTimeToTheStartOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardStepToNextShotMovesTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !TestTrue( TEXT( "The shot B is the focused sequence once its section is focused" ), TestSequencer.Focus( *TestBoard.SectionB ) ) )
    {
        return false;
    }
    // The time is at the frame 10 of the shot B before the step
    TestSequencer.GoToFrame( 10 );

    ShotSequenceTools::StepToNextShot( TestSequencer.Sequencer.Get() );

    const FFrameTime LocalTime = TestSequencer.Sequencer->GetLocalTime().Time;
    TestEqual( TEXT( "The time is at the tick 0 of the shot C, the start of its playback range, after a step to the next shot from the shot B" ), LocalTime.FrameNumber.Value, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardStepToNextShotStaysOnTheLastShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.StepToNextShotStaysOnTheLastShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardStepToNextShotStaysOnTheLastShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !TestTrue( TEXT( "The shot C is the focused sequence once its section is focused" ), TestSequencer.Focus( *TestBoard.SectionC ) ) )
    {
        return false;
    }

    ShotSequenceTools::StepToNextShot( TestSequencer.Sequencer.Get() );

    TestTrue( TEXT( "The shot C, the last one of the board, is still the focused sequence after a step to the next shot" ), TestSequencer.Sequencer->GetFocusedMovieSceneSequence() == TestBoard.ShotC );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardStepToNextShotDoesNothingOnABoardTest, "Odyssey.Epos.TracksEditor.ToolsBoard.StepToNextShotDoesNothingWhenTheFocusedSequenceIsABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardStepToNextShotDoesNothingOnABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard();
    UBoardSequence* FirstInnerBoard = CreateToolsBoardCoreInnerBoard( Sequences );
    UBoardSequence* SecondInnerBoard = CreateToolsBoardCoreInnerBoard( Sequences );
    UMovieSceneSubSection* FirstInnerSection = FTestSequences::AddSection( RootBoard, FirstInnerBoard, 0, 48 );
    const UMovieSceneSubSection* SecondInnerSection = FTestSequences::AddSection( RootBoard, SecondInnerBoard, 48, 48 );
    if( !TestNotNull( TEXT( "The section of the first inner board is created" ), FirstInnerSection ) || !TestNotNull( TEXT( "The section of the second inner board is created" ), SecondInnerSection ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( RootBoard );
    if( !TestTrue( TEXT( "The first inner board is the focused sequence once its section is focused" ), TestSequencer.Focus( *FirstInnerSection ) ) )
    {
        return false;
    }

    ShotSequenceTools::StepToNextShot( TestSequencer.Sequencer.Get() );

    TestTrue( TEXT( "The first inner board is still the focused sequence after a step to the next shot, although a section follows its section" ), TestSequencer.Sequencer->GetFocusedMovieSceneSequence() == FirstInnerBoard );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardStepToPreviousShotFocusesThePreviousShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.StepToPreviousShotFocusesTheShotOfThePreviousSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardStepToPreviousShotFocusesThePreviousShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !TestTrue( TEXT( "The shot B is the focused sequence once its section is focused" ), TestSequencer.Focus( *TestBoard.SectionB ) ) )
    {
        return false;
    }

    ShotSequenceTools::StepToPreviousShot( TestSequencer.Sequencer.Get() );

    TestTrue( TEXT( "The shot A, played before the shot B, is the focused sequence after a step to the previous shot from the shot B" ), TestSequencer.Sequencer->GetFocusedMovieSceneSequence() == TestBoard.ShotA );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardStepToPreviousShotMovesTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.StepToPreviousShotMovesTheTimeToTheStartOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardStepToPreviousShotMovesTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !TestTrue( TEXT( "The shot B is the focused sequence once its section is focused" ), TestSequencer.Focus( *TestBoard.SectionB ) ) )
    {
        return false;
    }
    // The time is at the frame 10 of the shot B before the step
    TestSequencer.GoToFrame( 10 );

    ShotSequenceTools::StepToPreviousShot( TestSequencer.Sequencer.Get() );

    const FFrameTime LocalTime = TestSequencer.Sequencer->GetLocalTime().Time;
    TestEqual( TEXT( "The time is at the tick 0 of the shot A, the start of its playback range, after a step to the previous shot from the shot B" ), LocalTime.FrameNumber.Value, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardStepToPreviousShotStaysOnTheFirstShotTest, "Odyssey.Epos.TracksEditor.ToolsBoard.StepToPreviousShotStaysOnTheFirstShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardStepToPreviousShotStaysOnTheFirstShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( TestBoard.Board );
    if( !TestTrue( TEXT( "The shot A is the focused sequence once its section is focused" ), TestSequencer.Focus( *TestBoard.SectionA ) ) )
    {
        return false;
    }

    ShotSequenceTools::StepToPreviousShot( TestSequencer.Sequencer.Get() );

    TestTrue( TEXT( "The shot A, the first one of the board, is still the focused sequence after a step to the previous shot" ), TestSequencer.Sequencer->GetFocusedMovieSceneSequence() == TestBoard.ShotA );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardCloneSectionWithoutSequenceIsNullTest, "Odyssey.Epos.TracksEditor.ToolsBoard.CloneSectionOfASectionWithoutSequenceReturnsNoSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardCloneSectionWithoutSequenceIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    // The section without sequence is in a board the Sequencer does not play: the tool gives up before it looks for the section in the Sequencer
    UBoardSequence* OtherBoard = Sequences.CreateBoard();
    UMovieSceneCinematicBoardSection* SectionWithoutSequence = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( OtherBoard, nullptr, 0, 24 ) );
    if( !TestNotNull( TEXT( "The section without sequence is created" ), SectionWithoutSequence ) )
    {
        return false;
    }
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    const UMovieSceneSubSection* ClonedSection = CinematicBoardTrackTools::CloneSection( TestSequencer.Sequencer.Get(), SectionWithoutSequence, FrameToTick( 0 ), false );

    // The sections are read through the base class of the tracks
    const UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );
    TestNull( TEXT( "No section is returned by the clone of a section which plays no sequence" ), ClonedSection );
    TestEqual( TEXT( "The focused board, which had no section, still has none" ), BoardTrack ? BoardTrack->GetAllSections().Num() : 0, 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
