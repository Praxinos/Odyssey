// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "LevelSequence.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/FrameTime.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Tracks/MovieSceneSubTrack.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposMovieSceneSequence.h"
#include "EposSequenceHelpers.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-017: GetIntermediateTime and the GetNotesRecursive of a player, when the hierarchy of the player is not compiled or does not know the sequence id.
// - EPOS-BUG-018: the inactive sections and the inactive board sections, for the GetNotesRecursive which takes no player.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Add a note track to a test board or to a test shot. */
static UMovieSceneNoteTrack*
AddSequenceHelpersTestNoteTrack( UMovieSceneSequence* Sequence )
{
    return Sequence->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
}

/**
 * Add a section holding a new note to a note track.
 *
 * Two sections of a same row must not overlap: the track would move one of them to another row.
 *
 * @param Track             The note track receiving the section.
 * @param Text              The text of the new note.
 * @param StartFrame        The first displayed frame of the new section.
 * @param DurationInFrames  The duration of the new section, in displayed frames.
 * @param RowIndex          The row of the new section.
 * @return                  The new section.
 */
static UMovieSceneNoteSection*
AddSequenceHelpersTestNote( UMovieSceneNoteTrack* Track, const TCHAR* Text, int32 StartFrame, int32 DurationInFrames, int32 RowIndex = 0 )
{
    UStoryNote* Note = NewObject<UStoryNote>();
    Note->Text = Text;

    return Cast<UMovieSceneNoteSection>( Track->AddNewNoteOnRow( Note, FrameToTick( StartFrame ), FramesToTicks( DurationInFrames ), RowIndex ) );
}

/** Create a test shot playing the displayed frames [0, DurationInFrames). */
static UShotSequence*
CreateSequenceHelpersTestShot( FTestSequences& Sequences, int32 DurationInFrames )
{
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, DurationInFrames ) );

    return Shot;
}

/** Make a Sequencer compile the hierarchy of its sequences, after a change of them. */
static void
CompileSequenceHelpersTestHierarchy( ISequencer& Sequencer )
{
    Sequencer.NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
    Sequencer.ForceEvaluate();
}

/** Return the id a player gives to a sequence played by a section, or the invalid id if the player does not know the sequence. */
static FMovieSceneSequenceID
FindSequenceHelpersTestSequenceId( IMovieScenePlayer& Player, const UMovieSceneSequence* Sequence )
{
    const FMovieSceneSequenceHierarchy* Hierarchy = Player.GetEvaluationTemplate().GetHierarchy();
    if( !Hierarchy )
    {
        return MovieSceneSequenceID::Invalid;
    }

    const TMap<FMovieSceneSequenceID, FMovieSceneSubSequenceData>& AllSubSequenceData = Hierarchy->AllSubSequenceData();
    for( const TPair<FMovieSceneSequenceID, FMovieSceneSubSequenceData>& Pair : AllSubSequenceData )
    {
        if( Pair.Value.GetSequence() == Sequence )
        {
            return Pair.Key;
        }
    }

    return MovieSceneSequenceID::Invalid;
}

/**
 * A board playing two shots of 24 frames one after the other.
 *
 * The section of the first shot is on the frames [0, 24) of the board, the section of the second shot on the frames [24, 48).
 * Both shots play from their frame 0: the frame 30 of the board is the frame 6 of the second shot.
 */
struct FSequenceHelpersTestTwoShotsBoard
{
    FSequenceHelpersTestTwoShotsBoard()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        Board = Sequences.CreateBoard();
        FirstShot = CreateSequenceHelpersTestShot( Sequences, 24 );
        SecondShot = CreateSequenceHelpersTestShot( Sequences, 24 );
        FirstSection = FTestSequences::AddSection( Board, FirstShot, 0, 24 );
        SecondSection = FTestSequences::AddSection( Board, SecondShot, 24, 24 );
    }

    FSequenceHelpersTestTwoShotsBoard( const FSequenceHelpersTestTwoShotsBoard& ) = delete;
    FSequenceHelpersTestTwoShotsBoard& operator=( const FSequenceHelpersTestTwoShotsBoard& ) = delete;

    /** The way the board tracks arrange their sections during the test. */
    FTestArrangeSectionsSetting ArrangeSections;

    /** The owner of the sequences of the test. */
    FTestSequences Sequences;

    /** The board playing the two shots. */
    UBoardSequence* Board = nullptr;

    /** The shot played on the frames [0, 24) of the board. */
    UShotSequence* FirstShot = nullptr;

    /** The shot played on the frames [24, 48) of the board. */
    UShotSequence* SecondShot = nullptr;

    /** The section of the board playing the first shot. */
    UMovieSceneSubSection* FirstSection = nullptr;

    /** The section of the board playing the second shot. */
    UMovieSceneSubSection* SecondSection = nullptr;
};

/**
 * A root board playing a shot of 24 frames, then a board of two shots.
 *
 * The section of the inner board is on the frames [24, 72) of the root board: the frame 54 of the root board is the frame 30 of the inner board,
 * so the frame 6 of the second shot of the inner board.
 */
struct FSequenceHelpersTestNestedBoards
{
    FSequenceHelpersTestNestedBoards()
    {
        RootBoard = Inner.Sequences.CreateBoard();
        LeadingShot = CreateSequenceHelpersTestShot( Inner.Sequences, 24 );
        FTestSequences::AddSection( RootBoard, LeadingShot, 0, 24 );
        FTestSequences::AddSection( RootBoard, Inner.Board, 24, 48 );
    }

    FSequenceHelpersTestNestedBoards( const FSequenceHelpersTestNestedBoards& ) = delete;
    FSequenceHelpersTestNestedBoards& operator=( const FSequenceHelpersTestNestedBoards& ) = delete;

    /** The inner board and its two shots. */
    FSequenceHelpersTestTwoShotsBoard Inner;

    /** The board playing the leading shot, then the inner board. */
    UBoardSequence* RootBoard = nullptr;

    /** The shot played on the frames [0, 24) of the root board. */
    UShotSequence* LeadingShot = nullptr;
};

/**
 * A level sequence playing a board of two shots, kept alive until destruction.
 *
 * The level sequence is not an Epos sequence: the board is the topmost Epos sequence.
 */
struct FSequenceHelpersTestLevelSequenceRoot
{
    FSequenceHelpersTestLevelSequenceRoot()
        : LevelSequence( NewObject<ULevelSequence>( GetTransientPackage(), NAME_None, RF_Transient ) )
    {
        LevelSequence->Initialize();

        UMovieSceneSubTrack* SubTrack = LevelSequence->GetMovieScene()->AddTrack<UMovieSceneSubTrack>();
        SubTrack->AddSequence( Inner.Board, FFrameNumber( 0 ), FramesToTicks( 48 ) );
    }

    FSequenceHelpersTestLevelSequenceRoot( const FSequenceHelpersTestLevelSequenceRoot& ) = delete;
    FSequenceHelpersTestLevelSequenceRoot& operator=( const FSequenceHelpersTestLevelSequenceRoot& ) = delete;

    /** The board played by the level sequence, and its two shots. */
    FSequenceHelpersTestTwoShotsBoard Inner;

    /** The level sequence playing the board. */
    TStrongObjectPtr<ULevelSequence> LevelSequence;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindSectionAtTimeReturnsSectionContainingTimeTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindSectionAtTimeReturnsSectionContainingTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindSectionAtTimeReturnsSectionContainingTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "First" ), 0, 24 );
    const UMovieSceneNoteSection* SecondSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Second" ), 24, 24 );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindSectionAtTime( NoteTrack->GetAllSections(), FrameToTick( 24 ) );

    TestTrue( TEXT( "The frame where a section ends and the next one starts belongs to the next section" ), FoundSection == SecondSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindSectionAtTimeReturnsNullInGapTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindSectionAtTimeReturnsNullInGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindSectionAtTimeReturnsNullInGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "First" ), 0, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Second" ), 20, 10 );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindSectionAtTime( NoteTrack->GetAllSections(), FrameToTick( 15 ) );

    TestNull( TEXT( "No section is found at a frame between two sections" ), FoundSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindSectionAtTimeKeepsOnlySectionsOfRowTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindSectionAtTimeKeepsOnlySectionsOfRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindSectionAtTimeKeepsOnlySectionsOfRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 0" ), 0, 24, 0 );
    const UMovieSceneNoteSection* SectionOfRow1 = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 1" ), 0, 24, 1 );
    const TArray<UMovieSceneSection*>& Sections = NoteTrack->GetAllSections();

    const UMovieSceneSection* FoundOnRow1 = EposSequenceHelpers::FindSectionAtTime( Sections, FrameToTick( 10 ), 1 );
    const UMovieSceneSection* FoundOnRow2 = EposSequenceHelpers::FindSectionAtTime( Sections, FrameToTick( 10 ), 2 );

    TestTrue( TEXT( "The section of the asked row is found, not the section of the row 0 which comes first and holds the same frame" ), FoundOnRow1 == SectionOfRow1 );
    TestNull( TEXT( "No section is found on a row without section, even when other rows hold the frame" ), FoundOnRow2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindSectionAtTimeFindsBoardSectionTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindSectionAtTimeFindsBoardSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindSectionAtTimeFindsBoardSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const FTestArrangeSectionsSetting ArrangeSections( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = CreateSequenceHelpersTestShot( Sequences, 48 );
    const UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    const UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindSectionAtTime( BoardTrack->GetAllSections(), FrameToTick( 10 ) );

    TestTrue( TEXT( "The section of a board playing a shot is found, although it has no channel to key" ), FoundSection == ShotSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindNearestSectionAtTimeReturnsSectionContainingTimeTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindNearestSectionAtTimeReturnsSectionContainingTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindNearestSectionAtTimeReturnsSectionContainingTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "First" ), 0, 10 );
    const UMovieSceneNoteSection* MiddleSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Middle" ), 20, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Last" ), 40, 10 );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindNearestSectionAtTime( NoteTrack->GetAllSections(), FrameToTick( 25 ) );

    TestTrue( TEXT( "The nearest section of a frame inside a section is this section" ), FoundSection == MiddleSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindNearestSectionAtTimeReturnsPreviousSectionInGapTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindNearestSectionAtTimeReturnsPreviousSectionInGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindNearestSectionAtTimeReturnsPreviousSectionInGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "First" ), 0, 10 );
    const UMovieSceneNoteSection* MiddleSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Middle" ), 20, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Last" ), 40, 10 );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindNearestSectionAtTime( NoteTrack->GetAllSections(), FrameToTick( 35 ) );

    TestTrue( TEXT( "The nearest section of a frame between two sections is the section ending before the frame" ), FoundSection == MiddleSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindNearestSectionAtTimeReturnsFirstSectionBeforeStartTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindNearestSectionAtTimeReturnsFirstSectionBeforeStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindNearestSectionAtTimeReturnsFirstSectionBeforeStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    // The section starting first, on the frames [10, 50), is also the one ending last: the order of the starts is not the order of the ends.
    // The two sections overlap, so they are on two rows.
    const UMovieSceneNoteSection* StartsFirstSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Starts first, ends last" ), 10, 40, 0 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Starts last, ends first" ), 20, 10, 1 );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindNearestSectionAtTime( NoteTrack->GetAllSections(), FrameToTick( 5 ) );

    TestTrue( TEXT( "The nearest section of a frame before every section is the section starting first, not the section ending first" ), FoundSection == StartsFirstSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindNearestSectionAtTimeReturnsNullWithoutSectionTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindNearestSectionAtTimeReturnsNullWithoutSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindNearestSectionAtTimeReturnsNullWithoutSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const TArray<UMovieSceneSection*> NoSection;

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindNearestSectionAtTime( NoSection, FrameToTick( 5 ) );

    TestNull( TEXT( "No section is the nearest one when there is no section" ), FoundSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindNearestSectionAtTimeKeepsOnlySectionsOfRowTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindNearestSectionAtTimeKeepsOnlySectionsOfRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindNearestSectionAtTimeKeepsOnlySectionsOfRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 0" ), 0, 10, 0 );
    const UMovieSceneNoteSection* SectionOfRow1 = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 1" ), 20, 10, 1 );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindNearestSectionAtTime( NoteTrack->GetAllSections(), FrameToTick( 5 ), 1 );

    TestTrue( TEXT( "The nearest section is searched on the asked row only, although a section of the row 0 holds the frame" ), FoundSection == SectionOfRow1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersFindNearestSectionAtTimePrefersLowestRowWhenOverlappingTest, "Odyssey.Epos.Sequence.SequenceHelpers.FindNearestSectionAtTimePrefersLowestRowWhenOverlapping", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersFindNearestSectionAtTimePrefersLowestRowWhenOverlappingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    // The section of the row 1 is added first: it comes first in the sections of the track.
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 1" ), 0, 30, 1 );
    const UMovieSceneNoteSection* SectionOfRow0 = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 0" ), 0, 30, 0 );

    const UMovieSceneSection* FoundSection = EposSequenceHelpers::FindNearestSectionAtTime( NoteTrack->GetAllSections(), FrameToTick( 5 ) );

    TestTrue( TEXT( "When two sections hold the frame, the nearest section is the one of the lowest row" ), FoundSection == SectionOfRow0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetRootEposSequenceOfRootIsPlayerRootTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetRootEposSequenceOfRootIsPlayerRoot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetRootEposSequenceOfRootIsPlayerRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    FTestBareSequencer BareSequencer( Fixture.Board );
    ISequencer& Sequencer = *BareSequencer.Sequencer;

    const UEposMovieSceneSequence* RootSequence = EposSequenceHelpers::GetRootEposSequence( Sequencer, MovieSceneSequenceID::Root );

    TestTrue( TEXT( "The root Epos sequence of the root id is the board opened in the Sequencer" ), RootSequence == Fixture.Board );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetRootEposSequenceOfNestedShotIsRootBoardTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetRootEposSequenceOfNestedShotIsRootBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetRootEposSequenceOfNestedShotIsRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestNestedBoards Fixture;
    FTestBareSequencer BareSequencer( Fixture.RootBoard );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    const FMovieSceneSequenceID ShotId = FindSequenceHelpersTestSequenceId( Sequencer, Fixture.Inner.SecondShot );
    if( !TestTrue( TEXT( "The shot of the inner board is in the hierarchy compiled by the Sequencer" ), ShotId.IsValid() ) )
    {
        return true;
    }

    FMovieSceneSequenceID RootSequenceId = MovieSceneSequenceID::Invalid;
    const UEposMovieSceneSequence* RootSequence = EposSequenceHelpers::GetRootEposSequence( Sequencer, ShotId, RootSequenceId );

    TestTrue( TEXT( "The root Epos sequence of a shot in a board in a board is the root board" ), RootSequence == Fixture.RootBoard );
    TestTrue( TEXT( "The id of the root Epos sequence is the root id when the root board is opened in the Sequencer" ), RootSequenceId == MovieSceneSequenceID::Root );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetRootEposSequenceUnderLevelSequenceIsTopmostBoardTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetRootEposSequenceUnderLevelSequenceIsTopmostBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetRootEposSequenceUnderLevelSequenceIsTopmostBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestLevelSequenceRoot Fixture;
    FTestBareSequencer BareSequencer( Fixture.LevelSequence.Get() );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    const FMovieSceneSequenceID BoardId = FindSequenceHelpersTestSequenceId( Sequencer, Fixture.Inner.Board );
    const FMovieSceneSequenceID ShotId = FindSequenceHelpersTestSequenceId( Sequencer, Fixture.Inner.SecondShot );
    if( !TestTrue( TEXT( "The board is in the hierarchy compiled by the Sequencer" ), BoardId.IsValid() ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The shot of the board is in the hierarchy compiled by the Sequencer" ), ShotId.IsValid() ) )
    {
        return true;
    }

    FMovieSceneSequenceID RootSequenceId = MovieSceneSequenceID::Invalid;
    const UEposMovieSceneSequence* RootSequence = EposSequenceHelpers::GetRootEposSequence( Sequencer, ShotId, RootSequenceId );

    TestTrue( TEXT( "The root Epos sequence of a shot in a board played by a level sequence is the board" ), RootSequence == Fixture.Inner.Board );
    TestTrue( TEXT( "The id of the root Epos sequence is the id of the board in the level sequence, not the root id" ), RootSequenceId == BoardId );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetRootEposSequenceOfLevelSequenceRootIsNullTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetRootEposSequenceOfLevelSequenceRootIsNull", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetRootEposSequenceOfLevelSequenceRootIsNullTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestLevelSequenceRoot Fixture;
    FTestBareSequencer BareSequencer( Fixture.LevelSequence.Get() );
    ISequencer& Sequencer = *BareSequencer.Sequencer;

    const UEposMovieSceneSequence* RootSequence = EposSequenceHelpers::GetRootEposSequence( Sequencer, MovieSceneSequenceID::Root );

    TestNull( TEXT( "The root id has no root Epos sequence when a level sequence is opened in the Sequencer" ), RootSequence );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetIntermediateTimeToRootKeepsGlobalTimeTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetIntermediateTimeToRootKeepsGlobalTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetIntermediateTimeToRootKeepsGlobalTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    FTestBareSequencer BareSequencer( Fixture.Board );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    const FQualifiedFrameTime GlobalTime( FFrameTime( FFrameNumber( 30 ) ), FFrameRate( 24, 1 ) );
    const FQualifiedFrameTime RootTime = EposSequenceHelpers::GetIntermediateTime( Sequencer, GlobalTime, MovieSceneSequenceID::Root );

    TestEqual( TEXT( "The time of the root sequence keeps the frame of the global time" ), RootTime.Time.GetFrame().Value, 30 );
    TestEqual( TEXT( "The time of the root sequence keeps the numerator of the rate of the global time" ), RootTime.Rate.Numerator, 24 );
    TestEqual( TEXT( "The time of the root sequence keeps the denominator of the rate of the global time" ), RootTime.Rate.Denominator, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetIntermediateTimeToShotIsInShotTimeTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetIntermediateTimeToShotIsInShotTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetIntermediateTimeToShotIsInShotTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    FTestBareSequencer BareSequencer( Fixture.Board );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    const FMovieSceneSequenceID ShotId = FindSequenceHelpersTestSequenceId( Sequencer, Fixture.SecondShot );
    if( !TestTrue( TEXT( "The second shot is in the hierarchy compiled by the Sequencer" ), ShotId.IsValid() ) )
    {
        return true;
    }

    // The frame 30 at 24 frames per second is the tick 30000 of the board. The section of the second shot starts at the tick 24000: tick 6000 of the shot.
    const FQualifiedFrameTime GlobalTime( FFrameTime( FFrameNumber( 30 ) ), FFrameRate( 24, 1 ) );
    const FQualifiedFrameTime ShotTime = EposSequenceHelpers::GetIntermediateTime( Sequencer, GlobalTime, ShotId );

    TestEqual( TEXT( "The time of the shot is the global time converted to ticks, counted from the start of the section of the shot" ), ShotTime.Time.GetFrame().Value, 6000 );
    TestEqual( TEXT( "The time of the shot has no part of tick" ), ShotTime.Time.GetSubFrame(), 0.f );
    TestEqual( TEXT( "The time of the shot is given with the numerator of the tick resolution of the shot" ), ShotTime.Rate.Numerator, 24000 );
    TestEqual( TEXT( "The time of the shot is given with the denominator of the tick resolution of the shot" ), ShotTime.Rate.Denominator, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesOrdersNotesByStartTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesOrdersNotesByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesOrdersNotesByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    // The latest section is added first: the order of the sections in the track is not their order in time.
    const UMovieSceneNoteSection* LatestSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Latest" ), 20, 10 );
    const UMovieSceneNoteSection* EarliestSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Earliest" ), 0, 10 );
    FTestBareSequencer BareSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotes( *BareSequencer.Sequencer, Board, MovieSceneSequenceID::Root );

    if( TestEqual( TEXT( "Without frame, every note section of the track is returned" ), NoteSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The note section starting first comes first" ), NoteSections[0].Get() == EarliestSection );
        TestTrue( TEXT( "The note section starting last comes last" ), NoteSections[1].Get() == LatestSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesOrdersRowsBeforeStartsTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesOrdersRowsBeforeStarts", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesOrdersRowsBeforeStartsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    const UMovieSceneNoteSection* SectionOfRow1 = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 1" ), 0, 10, 1 );
    const UMovieSceneNoteSection* SectionOfRow0 = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 0" ), 20, 10, 0 );
    FTestBareSequencer BareSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotes( *BareSequencer.Sequencer, Board, MovieSceneSequenceID::Root );

    if( TestEqual( TEXT( "Without frame, the note sections of every row are returned" ), NoteSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The note section of the row 0 comes first, although it starts last" ), NoteSections[0].Get() == SectionOfRow0 );
        TestTrue( TEXT( "The note section of the row 1 comes last, although it starts first" ), NoteSections[1].Get() == SectionOfRow1 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesOrdersTracksBySortingOrderTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesOrdersTracksBySortingOrder", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesOrdersTracksBySortingOrderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* TrackDisplayedLast = AddSequenceHelpersTestNoteTrack( Board );
    UMovieSceneNoteTrack* TrackDisplayedFirst = AddSequenceHelpersTestNoteTrack( Board );
    TrackDisplayedLast->SetSortingOrder( 2 );
    TrackDisplayedFirst->SetSortingOrder( 1 );
    const UMovieSceneNoteSection* SectionOfLastTrack = AddSequenceHelpersTestNote( TrackDisplayedLast, TEXT( "Last track" ), 0, 10 );
    const UMovieSceneNoteSection* SectionOfFirstTrack = AddSequenceHelpersTestNote( TrackDisplayedFirst, TEXT( "First track" ), 20, 10 );
    FTestBareSequencer BareSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotes( *BareSequencer.Sequencer, Board, MovieSceneSequenceID::Root );

    if( TestEqual( TEXT( "Without frame, the note sections of every note track are returned" ), NoteSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The note section of the track with the lowest sorting order comes first, although its track is added last" ), NoteSections[0].Get() == SectionOfFirstTrack );
        TestTrue( TEXT( "The note section of the track with the highest sorting order comes last" ), NoteSections[1].Get() == SectionOfLastTrack );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesAtFrameKeepsOnlyNotesContainingFrameTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesAtFrameKeepsOnlyNotesContainingFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesAtFrameKeepsOnlyNotesContainingFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "First" ), 0, 10 );
    const UMovieSceneNoteSection* SecondSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Second" ), 20, 10 );
    FTestBareSequencer BareSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotes( *BareSequencer.Sequencer, Board, MovieSceneSequenceID::Root, FrameToTick( 25 ) );

    if( TestEqual( TEXT( "With a frame, only the note sections holding the frame are returned" ), NoteSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note section returned is the one holding the frame" ), NoteSections[0].Get() == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesAtFrameSkipsInactiveSectionTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesAtFrameSkipsInactiveSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesAtFrameSkipsInactiveSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    UMovieSceneNoteSection* InactiveSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Inactive" ), 0, 10, 0 );
    const UMovieSceneNoteSection* ActiveSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Active" ), 0, 10, 1 );
    InactiveSection->SetIsActive( false );
    FTestBareSequencer BareSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotes( *BareSequencer.Sequencer, Board, MovieSceneSequenceID::Root, FrameToTick( 5 ) );

    if( TestEqual( TEXT( "With a frame, an inactive note section holding the frame is not returned" ), NoteSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note section returned is the active one" ), NoteSections[0].Get() == ActiveSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesSkipsSectionWithoutNoteTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesSkipsSectionWithoutNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesSkipsSectionWithoutNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    NoteTrack->AddNewNoteOnRow( nullptr, FrameToTick( 0 ), FramesToTicks( 10 ), 0 );
    const UMovieSceneNoteSection* SectionWithNote = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Note" ), 20, 10 );
    FTestBareSequencer BareSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotes( *BareSequencer.Sequencer, Board, MovieSceneSequenceID::Root );

    if( TestEqual( TEXT( "A note section holding no note is not returned" ), NoteSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note section returned is the one holding a note" ), NoteSections[0].Get() == SectionWithNote );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveKeepsOwnNotesContainingFrameTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveKeepsOwnNotesContainingFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveKeepsOwnNotesContainingFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    const UMovieSceneNoteSection* FirstSection = AddSequenceHelpersTestNote( NoteTrack, TEXT( "First" ), 0, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Second" ), 20, 10 );
    FTestBareSequencer BareSequencer( Board );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotesRecursive( *BareSequencer.Sequencer, Board, MovieSceneSequenceID::Root, FrameToTick( 5 ) );

    if( TestEqual( TEXT( "Only the note sections of the board holding the frame are returned" ), NoteSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note section returned is the one holding the frame" ), NoteSections[0].Get() == FirstSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveReturnsNoteOfShotUnderFrameTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveReturnsNoteOfShotUnderFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveReturnsNoteOfShotUnderFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Fixture.SecondShot );
    const UMovieSceneNoteSection* SectionOfFrames0To10 = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Frames 0 to 10 of the shot" ), 0, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Frames 10 to 20 of the shot" ), 10, 10 );
    FTestBareSequencer BareSequencer( Fixture.Board );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    // The frame 30 of the board is the frame 6 of the second shot.
    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotesRecursive( Sequencer, Fixture.Board, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    if( TestEqual( TEXT( "Only the note section of the shot holding the frame of the board converted to the time of the shot is returned" ), NoteSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note section returned is the one holding the frame 6 of the shot" ), NoteSections[0].Get() == SectionOfFrames0To10 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveIgnoresShotOutsideFrameTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveIgnoresShotOutsideFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveIgnoresShotOutsideFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Fixture.FirstShot );
    // The note section goes beyond the 24 frames played by the board: it holds the frame 30 of the first shot.
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Frames 0 to 48 of the first shot" ), 0, 48 );
    FTestBareSequencer BareSequencer( Fixture.Board );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotesRecursive( Sequencer, Fixture.Board, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    TestEqual( TEXT( "The notes of a shot are not returned at a frame of the board outside the section of the shot" ), NoteSections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursivePutsBoardNotesFirstTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursivePutsBoardNotesFirst", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursivePutsBoardNotesFirstTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    UMovieSceneNoteTrack* ShotNoteTrack = AddSequenceHelpersTestNoteTrack( Fixture.SecondShot );
    const UMovieSceneNoteSection* ShotNoteSection = AddSequenceHelpersTestNote( ShotNoteTrack, TEXT( "Shot" ), 0, 10 );
    UMovieSceneNoteTrack* BoardNoteTrack = AddSequenceHelpersTestNoteTrack( Fixture.Board );
    const UMovieSceneNoteSection* BoardNoteSection = AddSequenceHelpersTestNote( BoardNoteTrack, TEXT( "Board" ), 0, 48 );
    FTestBareSequencer BareSequencer( Fixture.Board );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotesRecursive( Sequencer, Fixture.Board, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    if( TestEqual( TEXT( "The note sections of the board and of the shot under the frame are returned" ), NoteSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The note section of the board comes first" ), NoteSections[0].Get() == BoardNoteSection );
        TestTrue( TEXT( "The note section of the shot comes after the ones of the board" ), NoteSections[1].Get() == ShotNoteSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveSkipsInactiveBoardSectionTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveSkipsInactiveBoardSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveSkipsInactiveBoardSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Fixture.SecondShot );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Shot" ), 0, 10 );
    Fixture.SecondSection->SetIsActive( false );
    FTestBareSequencer BareSequencer( Fixture.Board );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotesRecursive( Sequencer, Fixture.Board, MovieSceneSequenceID::Root, FrameToTick( 30 ) );

    TestEqual( TEXT( "The notes of a shot are not returned when the section of the board playing the shot is inactive" ), NoteSections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveDescendsThroughNestedBoardTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveDescendsThroughNestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveDescendsThroughNestedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestNestedBoards Fixture;
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Fixture.Inner.SecondShot );
    const UMovieSceneNoteSection* SectionOfFrames0To10 = AddSequenceHelpersTestNote( NoteTrack, TEXT( "Frames 0 to 10 of the shot" ), 0, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Frames 10 to 20 of the shot" ), 10, 10 );
    FTestBareSequencer BareSequencer( Fixture.RootBoard );
    ISequencer& Sequencer = *BareSequencer.Sequencer;
    CompileSequenceHelpersTestHierarchy( Sequencer );

    // The frame 54 of the root board is the frame 30 of the inner board, so the frame 6 of the second shot of the inner board.
    const TArray<TWeakObjectPtr<UMovieSceneNoteSection>> NoteSections = EposSequenceHelpers::GetNotesRecursive( Sequencer, Fixture.RootBoard, MovieSceneSequenceID::Root, FrameToTick( 54 ) );

    if( TestEqual( TEXT( "Only the note section of the shot of the inner board holding the frame converted through both boards is returned" ), NoteSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note section returned is the one holding the frame 6 of the shot" ), NoteSections[0].Get() == SectionOfFrames0To10 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveBySequenceKeepsNotesContainingFrameTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveBySequenceKeepsNotesContainingFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveBySequenceKeepsNotesContainingFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "First" ), 0, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Second" ), 20, 10 );

    const TArray<UStoryNote*> Notes = EposSequenceHelpers::GetNotesRecursive( Board, FrameToTick( 25 ) );

    if( TestEqual( TEXT( "Only the notes of the sections holding the frame are returned" ), Notes.Num(), 1 ) )
    {
        TestEqual( TEXT( "The note returned is the one of the section holding the frame" ), Notes[0]->Text, FString( TEXT( "Second" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveBySequenceSkipsSectionWithoutNoteTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveBySequenceSkipsSectionWithoutNote", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveBySequenceSkipsSectionWithoutNoteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    NoteTrack->AddNewNoteOnRow( nullptr, FrameToTick( 0 ), FramesToTicks( 48 ), 0 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Note" ), 0, 48, 1 );

    const TArray<UStoryNote*> Notes = EposSequenceHelpers::GetNotesRecursive( Board, FrameToTick( 10 ) );

    if( TestEqual( TEXT( "A note section holding the frame but no note gives no note" ), Notes.Num(), 1 ) )
    {
        TestEqual( TEXT( "The note returned is the one of the section holding a note" ), Notes[0]->Text, FString( TEXT( "Note" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveBySequenceReturnsNoteOfShotAtInnerTimeTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveBySequenceReturnsNoteOfShotAtInnerTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveBySequenceReturnsNoteOfShotAtInnerTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSequenceHelpersTestTwoShotsBoard Fixture;
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Fixture.SecondShot );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Frames 0 to 10 of the shot" ), 0, 10 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Frames 10 to 20 of the shot" ), 10, 10 );

    // The frame 30 of the board is the frame 6 of the second shot.
    const TArray<UStoryNote*> Notes = EposSequenceHelpers::GetNotesRecursive( Fixture.Board, FrameToTick( 30 ) );

    if( TestEqual( TEXT( "Only the note of the shot whose section holds the frame of the board converted to the time of the shot is returned" ), Notes.Num(), 1 ) )
    {
        TestEqual( TEXT( "The note returned is the one of the section holding the frame 6 of the shot" ), Notes[0]->Text, FString( TEXT( "Frames 0 to 10 of the shot" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveBySequenceOrdersNotesByRowTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveBySequenceOrdersNotesByRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveBySequenceOrdersNotesByRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* NoteTrack = AddSequenceHelpersTestNoteTrack( Board );
    // The section of the row 1 is added first and starts first.
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 1" ), 0, 48, 1 );
    AddSequenceHelpersTestNote( NoteTrack, TEXT( "Row 0" ), 5, 43, 0 );

    const TArray<UStoryNote*> Notes = EposSequenceHelpers::GetNotesRecursive( Board, FrameToTick( 10 ) );

    if( TestEqual( TEXT( "The notes of both rows are returned at a frame held by both sections" ), Notes.Num(), 2 ) )
    {
        TestEqual( TEXT( "The note of the row 0 comes first, although its section starts last" ), Notes[0]->Text, FString( TEXT( "Row 0" ) ) );
        TestEqual( TEXT( "The note of the row 1 comes last, although its section starts first" ), Notes[1]->Text, FString( TEXT( "Row 1" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveBySequenceOrdersTracksBySortingOrderTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveBySequenceOrdersTracksBySortingOrder", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveBySequenceOrdersTracksBySortingOrderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneNoteTrack* TrackDisplayedLast = AddSequenceHelpersTestNoteTrack( Board );
    UMovieSceneNoteTrack* TrackDisplayedFirst = AddSequenceHelpersTestNoteTrack( Board );
    TrackDisplayedLast->SetSortingOrder( 2 );
    TrackDisplayedFirst->SetSortingOrder( 1 );
    // The section of the track displayed last is on the first row and starts first.
    AddSequenceHelpersTestNote( TrackDisplayedLast, TEXT( "Last track" ), 0, 48, 0 );
    AddSequenceHelpersTestNote( TrackDisplayedFirst, TEXT( "First track" ), 5, 43, 1 );

    const TArray<UStoryNote*> Notes = EposSequenceHelpers::GetNotesRecursive( Board, FrameToTick( 10 ) );

    if( TestEqual( TEXT( "The notes of both note tracks are returned at a frame held by both sections" ), Notes.Num(), 2 ) )
    {
        TestEqual( TEXT( "The note of the track with the lowest sorting order comes first, whatever the rows and the starts of the sections" ), Notes[0]->Text, FString( TEXT( "First track" ) ) );
        TestEqual( TEXT( "The note of the track with the highest sorting order comes last" ), Notes[1]->Text, FString( TEXT( "Last track" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceHelpersGetNotesRecursiveBySequenceOrdersNotesByStartTest, "Odyssey.Epos.Sequence.SequenceHelpers.GetNotesRecursiveBySequenceOrdersNotesByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceHelpersGetNotesRecursiveBySequenceOrdersNotesByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    // Two note tracks with the same sorting order, each with a section on its row 0: only the starts of the sections differ.
    UMovieSceneNoteTrack* FirstTrack = AddSequenceHelpersTestNoteTrack( Board );
    UMovieSceneNoteTrack* SecondTrack = AddSequenceHelpersTestNoteTrack( Board );
    FirstTrack->SetSortingOrder( 1 );
    SecondTrack->SetSortingOrder( 1 );
    AddSequenceHelpersTestNote( FirstTrack, TEXT( "Starts at the frame 10" ), 10, 38 );
    AddSequenceHelpersTestNote( SecondTrack, TEXT( "Starts at the frame 0" ), 0, 48 );

    const TArray<UStoryNote*> Notes = EposSequenceHelpers::GetNotesRecursive( Board, FrameToTick( 20 ) );

    if( TestEqual( TEXT( "The notes of both note tracks are returned at a frame held by both sections" ), Notes.Num(), 2 ) )
    {
        TestEqual( TEXT( "The note of the section starting first comes first, although its track is added last" ), Notes[0]->Text, FString( TEXT( "Starts at the frame 0" ) ) );
        TestEqual( TEXT( "The note of the section starting last comes last" ), Notes[1]->Text, FString( TEXT( "Starts at the frame 10" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
