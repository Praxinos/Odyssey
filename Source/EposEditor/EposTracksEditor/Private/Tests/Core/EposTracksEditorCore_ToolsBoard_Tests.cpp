// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "Containers/Array.h"
#include "Delegates/IDelegateInstance.h"
#include "ISequencer.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the tools of the board track which create no asset (Private/Tools/EposSequenceTools_Board.cpp):
// the search and the creation of the board track of the focused sequence, the step from a focused shot to the next or the previous one,
// the search of the section following or preceding a time of a board (ShotSequenceTools::FindNextOrPreviousShot, private: reached through
// ShotSequenceTools::FTest), and the clone of a section which plays no sequence (refused before anything is created).
//
// The tools inserting or cloning a section create assets: they are tested in Assets/EposTracksEditorAssets_ToolsBoard_Tests.cpp.
// BoardSequenceTools::UpdateViewRange (in EposSequenceTools.cpp) is tested in Core/EposTracksEditorCore_ToolsCommon_Tests.cpp.
// The undo of the creation of the board track is tested in Undo/EposTracksEditorUndo_ToolsBoard_Tests.cpp.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded each time a section is added to a board track (the test boards are transient, never found as parents).
//
// Not tested either:
// - ShotSequenceTools::FindNextOrPreviousShot with sections starting at the same time: only one of them is kept by the search,
//   and which one is not a behavior to keep;
// - ShotSequenceTools::FindNextOrPreviousShot with a section which has no start: it is ignored, whether it should be is not decided;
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

/**
 * Give to a section of a test board the range [StartFrame, EndFrame), in displayed frames.
 *
 * Unlike the addition of a section to the board track, it neither sorts nor shifts the sections of the track.
 *
 * @return  Whether the section has the asked range.
 */
static bool
SetToolsBoardCoreSectionFrames( UMovieSceneSubSection* Section, int32 StartFrame, int32 EndFrame )
{
    const TRange<FFrameNumber> NewRange = FramesToRange( StartFrame, EndFrame );
    Section->SetRange( NewRange );

    return Section->GetRange() == NewRange;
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

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindShotIsNullWithoutBoardTrackTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindNextOrPreviousShotIsNullWithoutBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindShotIsNullWithoutBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateToolsBoardCoreBoardWithoutTrack( Sequences );
    if( FTestSequences::GetBoardTrack( Board ) )
    {
        AddError( TEXT( "The board track of the test board is not removed: the test cannot run" ) );
        return false;
    }

    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( Board, FrameToTick( 0 ), /* bNextShot */ true );

    TestNull( TEXT( "No next section is found in a board which has no board track" ), FoundSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindNextShotReturnsTheClosestSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindNextShotReturnsTheClosestSectionStartingAfterTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindNextShotReturnsTheClosestSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }

    // The frame 10 is inside the section A: the sections B (frame 24) and C (frame 72) both start after it
    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 10 ), /* bNextShot */ true );

    TestTrue( TEXT( "The next section from the frame 10 is the section B, which starts at the frame 24, not the section C which starts later" ), FoundSection == TestBoard.SectionB );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindNextShotSkipsTheSectionStartingAtTheTimeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindNextShotSkipsTheSectionStartingAtTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindNextShotSkipsTheSectionStartingAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }

    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 24 ), /* bNextShot */ true );

    TestTrue( TEXT( "The next section from the frame 24, the start of the section B, is the section C" ), FoundSection == TestBoard.SectionC );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindNextShotIsNullInTheLastSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindNextShotIsNullInsideTheLastSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindNextShotIsNullInTheLastSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }

    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 80 ), /* bNextShot */ true );

    TestNull( TEXT( "No next section is found from the frame 80, inside the section C which is the last one" ), FoundSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindPreviousShotReturnsTheSectionBeforeTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindPreviousShotReturnsTheSectionBeforeTheOneHoldingTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindPreviousShotReturnsTheSectionBeforeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }

    // The frame 80 is inside the section C: the sections A and B both start before it
    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 80 ), /* bNextShot */ false );

    TestTrue( TEXT( "The previous section from the frame 80, inside the section C, is the section B, not the section A which starts earlier" ), FoundSection == TestBoard.SectionB );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindPreviousShotFromTheStartOfASectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindPreviousShotFromTheStartOfASectionReturnsTheSectionBeforeIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindPreviousShotFromTheStartOfASectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }

    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 24 ), /* bNextShot */ false );

    TestTrue( TEXT( "The previous section from the frame 24, the start of the section B, is the section A" ), FoundSection == TestBoard.SectionA );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindPreviousShotIsNullInTheFirstSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindPreviousShotIsNullInsideTheFirstSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindPreviousShotIsNullInTheFirstSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }

    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 10 ), /* bNextShot */ false );

    TestNull( TEXT( "No previous section is found from the frame 10, inside the section A which is the first one" ), FoundSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindPreviousShotIsNullBeforeTheFirstSectionTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindPreviousShotIsNullBeforeTheFirstSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindPreviousShotIsNullBeforeTheFirstSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    // The three sections are moved 24 frames later: nothing is played over the frames 0 to 24
    const bool bSectionCMoved = SetToolsBoardCoreSectionFrames( TestBoard.SectionC, 96, 120 );
    const bool bSectionBMoved = SetToolsBoardCoreSectionFrames( TestBoard.SectionB, 48, 96 );
    const bool bSectionAMoved = SetToolsBoardCoreSectionFrames( TestBoard.SectionA, 24, 48 );
    if( !bSectionAMoved || !bSectionBMoved || !bSectionCMoved )
    {
        AddError( TEXT( "The sections of the test board are not moved 24 frames later: the test cannot run" ) );
        return false;
    }

    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 10 ), /* bNextShot */ false );

    TestNull( TEXT( "No previous section is found from the frame 10 when the first section starts at the frame 24" ), FoundSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsBoardFindPreviousShotFollowsTheTimesTest, "Odyssey.Epos.TracksEditor.ToolsBoard.FindPreviousShotFollowsTheTimesOfSectionsStoredOutOfOrder", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsBoardFindPreviousShotFollowsTheTimesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const FToolsBoardCoreThreeShotsBoard TestBoard( Sequences );
    if( !TestTrue( FToolsBoardCoreThreeShotsBoard::GetNotCreatedMessage(), TestBoard.IsValid() ) )
    {
        return false;
    }
    // The sections stay stored in the order A, B, C, but are now played in the order C, A, B, like while a section is dragged before the other ones:
    // C over the frames 0 to 24, A over the frames 24 to 48, B over the frames 48 to 72
    const bool bSectionAMoved = SetToolsBoardCoreSectionFrames( TestBoard.SectionA, 24, 48 );
    const bool bSectionBMoved = SetToolsBoardCoreSectionFrames( TestBoard.SectionB, 48, 72 );
    const bool bSectionCMoved = SetToolsBoardCoreSectionFrames( TestBoard.SectionC, 0, 24 );
    // The sections are read through the base class of the tracks
    const UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( TestBoard.Board );
    const TArray<UMovieSceneSection*>& StoredSections = BoardTrack->GetAllSections();
    if( !bSectionAMoved || !bSectionBMoved || !bSectionCMoved || StoredSections.Num() != 3 || StoredSections[0] != TestBoard.SectionA || StoredSections[1] != TestBoard.SectionB || StoredSections[2] != TestBoard.SectionC )
    {
        AddError( TEXT( "The sections of the test board are not stored in the order A, B, C with the times of the order C, A, B: the test cannot run" ) );
        return false;
    }

    // The frame 30 is inside the section A, the first one stored
    const UMovieSceneSubSection* FoundSection = ShotSequenceTools::FTest::FindNextOrPreviousShot( TestBoard.Board, FrameToTick( 30 ), /* bNextShot */ false );

    TestTrue( TEXT( "The previous section from the frame 30, inside the section A, is the section C, played before it although stored after it" ), FoundSection == TestBoard.SectionC );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
