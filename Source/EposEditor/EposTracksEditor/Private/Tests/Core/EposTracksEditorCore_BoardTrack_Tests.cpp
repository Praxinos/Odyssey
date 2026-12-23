// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SubclassOf.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-029: the first sequence added to an empty track without a duration;
// - EPOS-BUG-030: a sequence added before a first section which does not start at 0;
// - EPOS-BUG-031: a sequence added inside a gap between two sections, and a move started on a track holding a gap or whose sections are not sorted;
// - EPOS-BUG-034: a move which never receives its release;
// - EPOS-BUG-024, EPOS-BUG-025, EPOS-BUG-026: the moves and resizes made by editing the range of a section as a property;
// - EPOS-BUG-012, EPOS-BUG-013, EPOS-BUG-014: the search of the parent boards made when a section is added or removed (the boards below are not assets, so they have no parent).
//
// Not tested either:
// - the place given to a sequence added at a negative start or after the last section (with or without a duration): it is decided by SectionsHelpersShift::GetShiftInfo and tested with it (Odyssey.Epos.Tracks.ShiftInfo);
// - the resize branch of OnSectionMoved: it is started by the functions of the section (covered with the section), and resizes the sequence of the section;
// - the locked sections, as the result is not specified (EPOS-BUG-219, EPOS-BUG-221, EPOS-BUG-227);
// - the segment blenders of the track, which have no caller reachable from a test.

// Every expected range below is given in ticks: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** The three sections of a board track test, in the order of their times. */
struct FBoardTrackTestSections
{
    /** The section on the displayed frames [0, 24). */
    UMovieSceneSubSection* A = nullptr;

    /** The section on the displayed frames [24, 72). */
    UMovieSceneSubSection* B = nullptr;

    /** The section on the displayed frames [72, 84). */
    UMovieSceneSubSection* C = nullptr;
};

/**
 * Create a transient board whose board track arranges its sections in a known way.
 *
 * @param Sequences        The owner of the sequences of the test.
 * @param ArrangeSections  The way the board track arranges its sections, whatever the settings of the user.
 * @return                 The new board.
 */
static UBoardSequence*
CreateBoardTrackTestBoard( FTestSequences& Sequences, EArrangeSections ArrangeSections )
{
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSequences::GetBoardTrack( Board )->SetArrangeSections( ArrangeSections );

    return Board;
}

/**
 * Add a section playing a new shot to the board track of a test board.
 *
 * @param Sequences         The owner of the sequences of the test.
 * @param Board             The board receiving the section.
 * @param StartFrame        The displayed frame asked for the start of the new section.
 * @param DurationInFrames  The duration asked for the new section, in displayed frames.
 * @return                  The new section.
 */
static UMovieSceneSubSection*
AddBoardTrackTestSection( FTestSequences& Sequences, UBoardSequence* Board, int32 StartFrame, int32 DurationInFrames )
{
    return FTestSequences::AddSection( Board, Sequences.CreateShot(), StartFrame, DurationInFrames );
}

/**
 * Add three consecutive sections to the empty board track of a test board: A on the frames [0, 24), B on [24, 72) and C on [72, 84).
 *
 * @param Sequences  The owner of the sequences of the test.
 * @param Board      The board receiving the sections.
 * @return           The new sections.
 */
static FBoardTrackTestSections
AddBoardTrackTestSections( FTestSequences& Sequences, UBoardSequence* Board )
{
    FBoardTrackTestSections Sections;
    Sections.A = AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    Sections.B = AddBoardTrackTestSection( Sequences, Board, 24, 48 );
    Sections.C = AddBoardTrackTestSection( Sequences, Board, 72, 12 );

    return Sections;
}

/**
 * Drag a section of a board track like the Sequencer does: the section is moved, the track is told of the move during the drag, then of the release.
 *
 * @param Track          The track owning the section, as the Sequencer sees it.
 * @param Section        The section to drag.
 * @param DeltaInFrames  The move of the section, in displayed frames.
 * @return               The answer of the track to the release.
 */
static EMovieSceneSectionMovedResult
DragBoardTrackTestSection( UMovieSceneTrack* Track, UMovieSceneSection* Section, int32 DeltaInFrames )
{
    Section->MoveSection( FFrameNumber( FramesToTicks( DeltaInFrames ) ) );
    Track->OnSectionMoved( *Section, FMovieSceneSectionMovedParams( EPropertyChangeType::Interactive ) );

    return Track->OnSectionMoved( *Section, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceFirstSectionStartsAtZeroTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.FirstSectionStartsAtZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceFirstSectionStartsAtZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );

    // The start asked is the frame 50, on an empty track.
    const UMovieSceneSubSection* Section = AddBoardTrackTestSection( Sequences, Board, 50, 24 );

    TestEqual( TEXT( "The first section of a board track starts at 0, whatever the start asked" ), Section->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The first section of a board track has the duration asked" ), Section->GetExclusiveEndFrame().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceInFirstHalfOfSectionTakesItsPlaceTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.InFirstHalfOfSectionTakesItsPlace", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceInFirstHalfOfSectionTakesItsPlaceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    AddBoardTrackTestSections( Sequences, Board );

    // The frame 30 is in the first half of B, which is on the frames [24, 72).
    const UMovieSceneSubSection* NewSection = AddBoardTrackTestSection( Sequences, Board, 30, 10 );

    TestEqual( TEXT( "A section added in the first half of a section starts where that section started" ), NewSection->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "A section added in the first half of a section has the duration asked" ), NewSection->GetExclusiveEndFrame().Value, 34000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceInFirstHalfOfSectionPushesSectionsFromItTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.InFirstHalfOfSectionPushesSectionsFromIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceInFirstHalfOfSectionPushesSectionsFromItTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // 10 frames are added in the first half of B.
    AddBoardTrackTestSection( Sequences, Board, 30, 10 );

    TestEqual( TEXT( "The section before the place of the new section keeps its start" ), Sections.A->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section before the place of the new section keeps its end" ), Sections.A->GetExclusiveEndFrame().Value, 24000 );
    TestEqual( TEXT( "The section whose place is taken starts after the new section" ), Sections.B->GetInclusiveStartFrame().Value, 34000 );
    TestEqual( TEXT( "The section whose place is taken keeps its duration" ), Sections.B->GetExclusiveEndFrame().Value, 82000 );
    TestEqual( TEXT( "The section following the one whose place is taken is pushed by the duration of the new section" ), Sections.C->GetInclusiveStartFrame().Value, 82000 );
    TestEqual( TEXT( "The section following the one whose place is taken keeps its duration" ), Sections.C->GetExclusiveEndFrame().Value, 94000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceInSecondHalfOfSectionGoesAfterItTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.InSecondHalfOfSectionGoesAfterIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceInSecondHalfOfSectionGoesAfterItTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    AddBoardTrackTestSections( Sequences, Board );

    // The frame 60 is in the second half of B, which is on the frames [24, 72).
    const UMovieSceneSubSection* NewSection = AddBoardTrackTestSection( Sequences, Board, 60, 10 );

    TestEqual( TEXT( "A section added in the second half of a section starts where that section ends" ), NewSection->GetInclusiveStartFrame().Value, 72000 );
    TestEqual( TEXT( "A section added in the second half of a section has the duration asked" ), NewSection->GetExclusiveEndFrame().Value, 82000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceInSecondHalfOfSectionPushesFollowingSectionsTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.InSecondHalfOfSectionPushesFollowingSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceInSecondHalfOfSectionPushesFollowingSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // 10 frames are added in the second half of B.
    AddBoardTrackTestSection( Sequences, Board, 60, 10 );

    TestEqual( TEXT( "The section under the start asked keeps its start" ), Sections.B->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "The section under the start asked keeps its end" ), Sections.B->GetExclusiveEndFrame().Value, 72000 );
    TestEqual( TEXT( "The section following the new section is pushed by the duration of the new section" ), Sections.C->GetInclusiveStartFrame().Value, 82000 );
    TestEqual( TEXT( "The section following the new section keeps its duration" ), Sections.C->GetExclusiveEndFrame().Value, 94000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceWithoutDurationTakesDurationOfSectionUnderStartTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.WithoutDurationTakesDurationOfSectionUnderStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceWithoutDurationTakesDurationOfSectionUnderStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    AddBoardTrackTestSection( Sequences, Board, 24, 48 );

    // The frame 30 is in the first half of the second section, which lasts 48 frames. No duration is given.
    const UMovieSceneSubSection* NewSection = AddBoardTrackTestSection( Sequences, Board, 30, 0 );

    TestEqual( TEXT( "A section added without duration in the first half of a section starts where that section started" ), NewSection->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "A section added without duration lasts as long as the section under the start asked" ), NewSection->GetExclusiveEndFrame().Value, 72000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceKeepsSectionsSortedByStartTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.KeepsSectionsSortedByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceKeepsSectionsSortedByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // The new section takes the place of B: the times give the order A, new section, B, C.
    const UMovieSceneSubSection* NewSection = AddBoardTrackTestSection( Sequences, Board, 30, 10 );

    const TArray<UMovieSceneSection*>& AllSections = FTestSequences::GetBoardTrack( Board )->GetAllSections();
    if( TestEqual( TEXT( "The track holds the 3 first sections and the new one" ), AllSections.Num(), 4 ) )
    {
        TestTrue( TEXT( "The section before the new section stays the first of the track" ), AllSections[0] == Sections.A );
        TestTrue( TEXT( "The new section is stored at the place of its start" ), AllSections[1] == NewSection );
        TestTrue( TEXT( "The section whose place is taken is stored after the new section" ), AllSections[2] == Sections.B );
        TestTrue( TEXT( "The last section stays the last of the track" ), AllSections[3] == Sections.C );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceRegistersSequenceAsFirstTakeTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.RegistersSequenceAsFirstTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceRegistersSequenceAsFirstTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    UShotSequence* Shot = Sequences.CreateShot();

    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, Shot, 0, 24 );

    const UMovieSceneCinematicBoardSection* BoardSection = Cast<UMovieSceneCinematicBoardSection>( Section );
    if( TestNotNull( TEXT( "The section added to a board track is a board section" ), BoardSection ) )
    {
        const TArray<FBoardSectionTake> Takes = BoardSection->GetTakes();
        if( TestEqual( TEXT( "A new board section has one take" ), Takes.Num(), 1 ) )
        {
            TestTrue( TEXT( "The take of a new board section is the sequence it plays" ), Takes[0].GetSequence() == Shot );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceArrangesRowsTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.ArrangesRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceArrangesRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnTwoRowsShifted );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // The new section takes the place of B: the times give the order A, new section, B, C, so the rows 0, 1, 0, 1.
    const UMovieSceneSubSection* NewSection = AddBoardTrackTestSection( Sequences, Board, 30, 10 );

    TestEqual( TEXT( "The first section stays on the first row" ), Sections.A->GetRowIndex(), 0 );
    TestEqual( TEXT( "The new section, second in time, is on the second row" ), NewSection->GetRowIndex(), 1 );
    TestEqual( TEXT( "The section whose place is taken, now third in time, goes to the first row" ), Sections.B->GetRowIndex(), 0 );
    TestEqual( TEXT( "The last section, now fourth in time, goes to the second row" ), Sections.C->GetRowIndex(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceResizesPlaybackRangeOfBoardTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequence.ResizesPlaybackRangeOfBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceResizesPlaybackRangeOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );

    AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    AddBoardTrackTestSection( Sequences, Board, 24, 48 );

    const TRange<FFrameNumber> PlaybackRange = Board->GetMovieScene()->GetPlaybackRange();
    if( TestTrue( TEXT( "The playback range of a board with sections has a start" ), PlaybackRange.HasLowerBound() ) )
    {
        TestEqual( TEXT( "The playback range of the board starts with its first section" ), PlaybackRange.GetLowerBoundValue().Value, 0 );
    }
    if( TestTrue( TEXT( "The playback range of a board with sections has an end" ), PlaybackRange.HasUpperBound() ) )
    {
        TestEqual( TEXT( "The playback range of the board ends with its last section" ), PlaybackRange.GetUpperBoundValue().Value, 72000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSequenceOnRowKeepsRowWhenArrangedManuallyTest, "Odyssey.Epos.Tracks.BoardTrack.AddSequenceOnRow.KeepsRowWhenArrangedManually", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSequenceOnRowKeepsRowWhenArrangedManuallyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::Manually );
    AddBoardTrackTestSection( Sequences, Board, 0, 24 );

    const UMovieSceneSubSection* NewSection = FTestSequences::GetBoardTrack( Board )->AddSequenceOnRow( Sequences.CreateShot(), FrameToTick( 24 ), FramesToTicks( 48 ), 3 );

    TestEqual( TEXT( "A section added on a row stays on it when the sections are arranged manually" ), NewSection->GetRowIndex(), 3 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackAddSectionIgnoresSectionOfAnotherClassTest, "Odyssey.Epos.Tracks.BoardTrack.AddSection.IgnoresSectionOfAnotherClass", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackAddSectionIgnoresSectionOfAnotherClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );
    UMovieSceneSubSection* SubSection = NewObject<UMovieSceneSubSection>( Track, NAME_None, RF_Transactional );

    Track->AddSection( *SubSection );

    TestEqual( TEXT( "A sub section which is not a board section is not stored by a board track" ), Track->GetAllSections().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackSupportsTypeOnlyBoardSectionsTest, "Odyssey.Epos.Tracks.BoardTrack.SupportsType.OnlyBoardSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackSupportsTypeOnlyBoardSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );

    TestTrue( TEXT( "A board track supports the board sections" ), Track->SupportsType( UMovieSceneCinematicBoardSection::StaticClass() ) );
    TestFalse( TEXT( "A board track does not support the sub sections which are not board sections" ), Track->SupportsType( UMovieSceneSubSection::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackCreateNewSectionCreatesBoardSectionTest, "Odyssey.Epos.Tracks.BoardTrack.CreateNewSection.CreatesBoardSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackCreateNewSectionCreatesBoardSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );

    const UMovieSceneSection* Section = Track->CreateNewSection();

    if( TestNotNull( TEXT( "A board track creates a section" ), Section ) )
    {
        TestTrue( TEXT( "The section created by a board track is a board section" ), Section->IsA<UMovieSceneCinematicBoardSection>() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackRemoveSectionClosesGapLeftBySectionTest, "Odyssey.Epos.Tracks.BoardTrack.RemoveSection.ClosesGapLeftBySection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackRemoveSectionClosesGapLeftBySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // B, on the frames [24, 72), is between A and C.
    Track->RemoveSection( *Sections.B );

    TestEqual( TEXT( "The section before the removed one keeps its start" ), Sections.A->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section before the removed one keeps its end" ), Sections.A->GetExclusiveEndFrame().Value, 24000 );
    TestEqual( TEXT( "The section after the removed one starts where the previous section ends" ), Sections.C->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "The section after the removed one keeps its duration" ), Sections.C->GetExclusiveEndFrame().Value, 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackRemoveSectionFirstSectionBringsNextOneToZeroTest, "Odyssey.Epos.Tracks.BoardTrack.RemoveSection.FirstSectionBringsNextOneToZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackRemoveSectionFirstSectionBringsNextOneToZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    Track->RemoveSection( *Sections.A );

    TestEqual( TEXT( "The section following the removed first section starts at 0" ), Sections.B->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section following the removed first section keeps its duration" ), Sections.B->GetExclusiveEndFrame().Value, 48000 );
    TestEqual( TEXT( "The last section starts where the new first section ends" ), Sections.C->GetInclusiveStartFrame().Value, 48000 );
    TestEqual( TEXT( "The last section keeps its duration" ), Sections.C->GetExclusiveEndFrame().Value, 60000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackRemoveSectionArrangesRowsTest, "Odyssey.Epos.Tracks.BoardTrack.RemoveSection.ArrangesRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackRemoveSectionArrangesRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnTwoRowsShifted );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // A, B and C are on the rows 0, 1 and 0: without B, C is the second section in time.
    Track->RemoveSection( *Sections.B );

    TestEqual( TEXT( "The first section stays on the first row" ), Sections.A->GetRowIndex(), 0 );
    TestEqual( TEXT( "The section which becomes the second in time goes to the second row" ), Sections.C->GetRowIndex(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackRemoveSectionResizesPlaybackRangeOfBoardTest, "Odyssey.Epos.Tracks.BoardTrack.RemoveSection.ResizesPlaybackRangeOfBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackRemoveSectionResizesPlaybackRangeOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // The 3 sections last 84 frames: without the 48 frames of B, 36 frames stay.
    Track->RemoveSection( *Sections.B );

    const TRange<FFrameNumber> PlaybackRange = Board->GetMovieScene()->GetPlaybackRange();
    if( TestTrue( TEXT( "The playback range of a board with sections has an end" ), PlaybackRange.HasUpperBound() ) )
    {
        TestEqual( TEXT( "The playback range of the board ends with its last section, once the gap is closed" ), PlaybackRange.GetUpperBoundValue().Value, 36000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackRemoveSectionOnlySectionLeavesEmptyTrackTest, "Odyssey.Epos.Tracks.BoardTrack.RemoveSection.OnlySectionLeavesEmptyTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackRemoveSectionOnlySectionLeavesEmptyTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnTwoRowsShifted );
    UMovieSceneSubSection* Section = AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    Track->RemoveSection( *Section );

    TestEqual( TEXT( "A board track whose only section is removed holds no section" ), Track->GetAllSections().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackRemoveSectionAtClosesGapLeftBySectionTest, "Odyssey.Epos.Tracks.BoardTrack.RemoveSectionAt.ClosesGapLeftBySection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackRemoveSectionAtClosesGapLeftBySectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // The section of index 1 is B, on the frames [24, 72), between A and C.
    Track->RemoveSectionAt( 1 );

    const TArray<UMovieSceneSection*>& AllSections = Track->GetAllSections();
    if( TestEqual( TEXT( "The track holds the 2 sections which are not removed" ), AllSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The section before the removed index stays in the track" ), AllSections[0] == Sections.A );
        TestTrue( TEXT( "The section after the removed index stays in the track" ), AllSections[1] == Sections.C );
    }
    TestEqual( TEXT( "The section after the removed index starts where the previous section ends" ), Sections.C->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "The section after the removed index keeps its duration" ), Sections.C->GetExclusiveEndFrame().Value, 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackRemoveSectionAtResizesPlaybackRangeOfBoardTest, "Odyssey.Epos.Tracks.BoardTrack.RemoveSectionAt.ResizesPlaybackRangeOfBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackRemoveSectionAtResizesPlaybackRangeOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // The 3 sections last 84 frames: without the 24 frames of A, of index 0, 60 frames stay.
    Track->RemoveSectionAt( 0 );

    const TRange<FFrameNumber> PlaybackRange = Board->GetMovieScene()->GetPlaybackRange();
    if( TestTrue( TEXT( "The playback range of a board with sections has an end" ), PlaybackRange.HasUpperBound() ) )
    {
        TestEqual( TEXT( "The playback range of the board ends with its last section, once the sections are brought back to 0" ), PlaybackRange.GetUpperBoundValue().Value, 60000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackSortSectionsOrdersSectionsByStartTest, "Odyssey.Epos.Tracks.BoardTrack.SortSections.OrdersSectionsByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackSortSectionsOrdersSectionsByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::Manually );
    UMovieSceneSubSection* FirstSection = AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    const UMovieSceneSubSection* SecondSection = AddBoardTrackTestSection( Sequences, Board, 24, 48 );
    UMovieSceneCinematicBoardTrack* Track = FTestSequences::GetBoardTrack( Board );

    // The first section goes to the frames [100, 124), after the second one: the track still stores it first.
    FirstSection->MoveSection( FFrameNumber( 100000 ) );

    Track->SortSections();

    const TArray<UMovieSceneSection*>& AllSections = Track->GetAllSections();
    if( TestEqual( TEXT( "Sorting the sections of a track keeps all of them" ), AllSections.Num(), 2 ) )
    {
        TestTrue( TEXT( "The section with the lowest start is stored first" ), AllSections[0] == SecondSection );
        TestTrue( TEXT( "The section with the highest start is stored last" ), AllSections[1] == FirstSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackOrganizeSectionsMakesSectionsConsecutiveFromZeroTest, "Odyssey.Epos.Tracks.BoardTrack.OrganizeSections.MakesSectionsConsecutiveFromZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackOrganizeSectionsMakesSectionsConsecutiveFromZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::Manually );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // A goes to the frames [5, 29), B to [20, 68), over the end of A, and C to [102, 114), far after the end of B.
    Sections.A->MoveSection( FFrameNumber( 5000 ) );
    Sections.B->MoveSection( FFrameNumber( -4000 ) );
    Sections.C->MoveSection( FFrameNumber( 30000 ) );

    FTestSequences::GetBoardTrack( Board )->OrganizeSections();

    TestEqual( TEXT( "The first section is brought back to 0" ), Sections.A->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The first section keeps its duration" ), Sections.A->GetExclusiveEndFrame().Value, 24000 );
    TestEqual( TEXT( "A section which overlaps the previous one is moved to the end of the previous one" ), Sections.B->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "A section which overlapped the previous one keeps its duration" ), Sections.B->GetExclusiveEndFrame().Value, 72000 );
    TestEqual( TEXT( "A section which is after a gap is moved to the end of the previous one" ), Sections.C->GetInclusiveStartFrame().Value, 72000 );
    TestEqual( TEXT( "A section which was after a gap keeps its duration" ), Sections.C->GetExclusiveEndFrame().Value, 84000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackOrganizeSectionsFollowsOrderOfStorageTest, "Odyssey.Epos.Tracks.BoardTrack.OrganizeSections.FollowsOrderOfStorage", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackOrganizeSectionsFollowsOrderOfStorageTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::Manually );
    UMovieSceneSubSection* FirstSection = AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    const UMovieSceneSubSection* SecondSection = AddBoardTrackTestSection( Sequences, Board, 24, 48 );

    // The first section goes to the frames [100, 124), after the second one: the track still stores it first.
    FirstSection->MoveSection( FFrameNumber( 100000 ) );

    FTestSequences::GetBoardTrack( Board )->OrganizeSections();

    TestEqual( TEXT( "The section stored first is brought back to 0, even if it was the last in time" ), FirstSection->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section stored first keeps its duration" ), FirstSection->GetExclusiveEndFrame().Value, 24000 );
    TestEqual( TEXT( "The section stored second starts where the section stored first ends" ), SecondSection->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "The section stored second keeps its duration" ), SecondSection->GetExclusiveEndFrame().Value, 72000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackArrangeSectionsOnOneRowPutsEverySectionOnFirstRowTest, "Odyssey.Epos.Tracks.BoardTrack.ArrangeSections.OnOneRowPutsEverySectionOnFirstRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackArrangeSectionsOnOneRowPutsEverySectionOnFirstRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    Sections.A->SetRowIndex( 3 );
    Sections.B->SetRowIndex( 1 );
    Sections.C->SetRowIndex( 2 );

    FTestSequences::GetBoardTrack( Board )->ArrangeSections();

    TestEqual( TEXT( "The first section of a track arranged on one row is on the first row" ), Sections.A->GetRowIndex(), 0 );
    TestEqual( TEXT( "The second section of a track arranged on one row is on the first row" ), Sections.B->GetRowIndex(), 0 );
    TestEqual( TEXT( "The third section of a track arranged on one row is on the first row" ), Sections.C->GetRowIndex(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackArrangeSectionsOnTwoRowsShiftedAlternatesRowsTest, "Odyssey.Epos.Tracks.BoardTrack.ArrangeSections.OnTwoRowsShiftedAlternatesRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackArrangeSectionsOnTwoRowsShiftedAlternatesRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnTwoRowsShifted );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    Sections.A->SetRowIndex( 0 );
    Sections.B->SetRowIndex( 4 );
    Sections.C->SetRowIndex( 3 );

    FTestSequences::GetBoardTrack( Board )->ArrangeSections();

    TestEqual( TEXT( "The first section keeps its row, the first one" ), Sections.A->GetRowIndex(), 0 );
    TestEqual( TEXT( "The second section goes to the other row of the two" ), Sections.B->GetRowIndex(), 1 );
    TestEqual( TEXT( "The third section goes back to the row of the first section" ), Sections.C->GetRowIndex(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackArrangeSectionsOnTwoRowsShiftedStartsFromRowOfFirstSectionTest, "Odyssey.Epos.Tracks.BoardTrack.ArrangeSections.OnTwoRowsShiftedStartsFromRowOfFirstSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackArrangeSectionsOnTwoRowsShiftedStartsFromRowOfFirstSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnTwoRowsShifted );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    Sections.A->SetRowIndex( 1 );

    FTestSequences::GetBoardTrack( Board )->ArrangeSections();

    TestEqual( TEXT( "The first section keeps its row, the second one" ), Sections.A->GetRowIndex(), 1 );
    TestEqual( TEXT( "The second section goes to the other row of the two, the first one" ), Sections.B->GetRowIndex(), 0 );
    TestEqual( TEXT( "The third section goes back to the row of the first section" ), Sections.C->GetRowIndex(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackArrangeSectionsOnTwoRowsShiftedFollowsOrderOfTimesTest, "Odyssey.Epos.Tracks.BoardTrack.ArrangeSections.OnTwoRowsShiftedFollowsOrderOfTimes", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackArrangeSectionsOnTwoRowsShiftedFollowsOrderOfTimesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::Manually );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    Sections.A->SetRowIndex( 0 );
    Sections.B->SetRowIndex( 0 );
    Sections.C->SetRowIndex( 0 );

    // A goes to the frames [100, 124), after C: the track still stores A first, but the times give the order B, C, A.
    Sections.A->MoveSection( FFrameNumber( 100000 ) );

    FTestSequences::GetBoardTrack( Board )->SetArrangeSections( EArrangeSections::OnTwoRowsShifted );

    TestEqual( TEXT( "The first section in time keeps its row, the first one" ), Sections.B->GetRowIndex(), 0 );
    TestEqual( TEXT( "The second section in time goes to the other row of the two" ), Sections.C->GetRowIndex(), 1 );
    TestEqual( TEXT( "The third section in time goes back to the row of the first section in time, even if it is stored first" ), Sections.A->GetRowIndex(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackArrangeSectionsManuallyKeepsRowsTest, "Odyssey.Epos.Tracks.BoardTrack.ArrangeSections.ManuallyKeepsRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackArrangeSectionsManuallyKeepsRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::Manually );
    UMovieSceneSubSection* FirstSection = AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    UMovieSceneSubSection* SecondSection = AddBoardTrackTestSection( Sequences, Board, 24, 48 );
    FirstSection->SetRowIndex( 2 );
    SecondSection->SetRowIndex( 5 );

    FTestSequences::GetBoardTrack( Board )->ArrangeSections();

    TestEqual( TEXT( "The first section of a track arranged manually keeps the row it was given" ), FirstSection->GetRowIndex(), 2 );
    TestEqual( TEXT( "The second section of a track arranged manually keeps the row it was given" ), SecondSection->GetRowIndex(), 5 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackSetArrangeSectionsAppliesNewModeAtOnceTest, "Odyssey.Epos.Tracks.BoardTrack.SetArrangeSections.AppliesNewModeAtOnce", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackSetArrangeSectionsAppliesNewModeAtOnceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::Manually );
    UMovieSceneSubSection* FirstSection = AddBoardTrackTestSection( Sequences, Board, 0, 24 );
    UMovieSceneSubSection* SecondSection = AddBoardTrackTestSection( Sequences, Board, 24, 48 );
    FirstSection->SetRowIndex( 2 );
    SecondSection->SetRowIndex( 5 );

    FTestSequences::GetBoardTrack( Board )->SetArrangeSections( EArrangeSections::OnOneRow );

    TestEqual( TEXT( "The first section goes to the first row as soon as the track arranges its sections on one row" ), FirstSection->GetRowIndex(), 0 );
    TestEqual( TEXT( "The second section goes to the first row as soon as the track arranges its sections on one row" ), SecondSection->GetRowIndex(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackSettingsNewTrackTakesArrangeModeOfSettingsTest, "Odyssey.Epos.Tracks.BoardTrack.Settings.NewTrackTakesArrangeModeOfSettings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackSettingsNewTrackTakesArrangeModeOfSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The mode of the settings is not the one the constructor of the track gives (on two rows shifted).
    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;

    UMovieSceneCinematicBoardTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );

    TestTrue( TEXT( "A new board track arranges its sections the way the settings of the tracks say" ), Track->GetArrangeSections() == EArrangeSections::OnOneRow );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveForwardPastMiddleOfNextSectionSwapsThemTest, "Odyssey.Epos.Tracks.BoardTrack.Move.ForwardPastMiddleOfNextSectionSwapsThem", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveForwardPastMiddleOfNextSectionSwapsThemTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // A is dragged to the frames [30, 54): its end is after the middle of B (frame 48), and before C.
    DragBoardTrackTestSection( FTestSequences::GetBoardTrack( Board ), Sections.A, 30 );

    TestEqual( TEXT( "The section whose middle is passed takes the place left at 0" ), Sections.B->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section whose middle is passed keeps its duration" ), Sections.B->GetExclusiveEndFrame().Value, 48000 );
    TestEqual( TEXT( "The moved section is released right after the section it passed" ), Sections.A->GetInclusiveStartFrame().Value, 48000 );
    TestEqual( TEXT( "The moved section keeps its duration" ), Sections.A->GetExclusiveEndFrame().Value, 72000 );
    TestEqual( TEXT( "The section which is not reached keeps its start" ), Sections.C->GetInclusiveStartFrame().Value, 72000 );
    TestEqual( TEXT( "The section which is not reached keeps its end" ), Sections.C->GetExclusiveEndFrame().Value, 84000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveBackwardPastMiddleOfPreviousSectionSwapsThemTest, "Odyssey.Epos.Tracks.BoardTrack.Move.BackwardPastMiddleOfPreviousSectionSwapsThem", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveBackwardPastMiddleOfPreviousSectionSwapsThemTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // C is dragged to the frames [32, 44): its start is before the middle of B (frame 48), and after A.
    DragBoardTrackTestSection( FTestSequences::GetBoardTrack( Board ), Sections.C, -40 );

    TestEqual( TEXT( "The section which is not reached keeps its start" ), Sections.A->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section which is not reached keeps its end" ), Sections.A->GetExclusiveEndFrame().Value, 24000 );
    TestEqual( TEXT( "The moved section is released right before the section it passed" ), Sections.C->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "The moved section keeps its duration" ), Sections.C->GetExclusiveEndFrame().Value, 36000 );
    TestEqual( TEXT( "The section whose middle is passed starts after the moved section" ), Sections.B->GetInclusiveStartFrame().Value, 36000 );
    TestEqual( TEXT( "The section whose middle is passed ends where the moved section ended" ), Sections.B->GetExclusiveEndFrame().Value, 84000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveReleaseBeforeMiddleOfNextSectionPutsSectionBackTest, "Odyssey.Epos.Tracks.BoardTrack.Move.ReleaseBeforeMiddleOfNextSectionPutsSectionBack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveReleaseBeforeMiddleOfNextSectionPutsSectionBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    // A is dragged to the frames [10, 34): its end is before the middle of B (frame 48).
    DragBoardTrackTestSection( FTestSequences::GetBoardTrack( Board ), Sections.A, 10 );

    TestEqual( TEXT( "A section released before the middle of the next section goes back to its start" ), Sections.A->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "A section released before the middle of the next section keeps its duration" ), Sections.A->GetExclusiveEndFrame().Value, 24000 );
    TestEqual( TEXT( "The section whose middle is not passed keeps its start" ), Sections.B->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "The section whose middle is not passed keeps its end" ), Sections.B->GetExclusiveEndFrame().Value, 72000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveOnlySectionGoesBackToZeroTest, "Odyssey.Epos.Tracks.BoardTrack.Move.OnlySectionGoesBackToZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveOnlySectionGoesBackToZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    UMovieSceneSubSection* Section = AddBoardTrackTestSection( Sequences, Board, 0, 24 );

    DragBoardTrackTestSection( FTestSequences::GetBoardTrack( Board ), Section, 30 );

    TestEqual( TEXT( "The only section of a board track goes back to 0 when it is released" ), Section->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The only section of a board track keeps its duration when it is released" ), Section->GetExclusiveEndFrame().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveReleaseReportsChangedSectionsTest, "Odyssey.Epos.Tracks.BoardTrack.Move.ReleaseReportsChangedSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveReleaseReportsChangedSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );

    const EMovieSceneSectionMovedResult Result = DragBoardTrackTestSection( FTestSequences::GetBoardTrack( Board ), Sections.A, 30 );

    TestTrue( TEXT( "The release of a moved section tells the Sequencer that the sections of the track changed" ), Result == EMovieSceneSectionMovedResult::SectionsChanged );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveDragKeepsOrderOfStorageUntilReleaseTest, "Odyssey.Epos.Tracks.BoardTrack.Move.DragKeepsOrderOfStorageUntilRelease", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveDragKeepsOrderOfStorageUntilReleaseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // A is dragged after the middle of B: B already took the place at 0, so A is not the first section in time any more.
    Sections.A->MoveSection( FFrameNumber( 30000 ) );
    Track->OnSectionMoved( *Sections.A, FMovieSceneSectionMovedParams( EPropertyChangeType::Interactive ) );

    const TArray<UMovieSceneSection*>& AllSections = Track->GetAllSections();
    if( TestEqual( TEXT( "The track holds its 3 sections during the drag" ), AllSections.Num(), 3 ) )
    {
        TestTrue( TEXT( "The dragged section stays stored first until it is released" ), AllSections[0] == Sections.A );
        TestTrue( TEXT( "The section passed by the dragged one stays stored second until the release" ), AllSections[1] == Sections.B );
    }

    // The drag is finished, so the track keeps nothing about it.
    Track->OnSectionMoved( *Sections.A, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveReleaseSortsSectionsByStartTest, "Odyssey.Epos.Tracks.BoardTrack.Move.ReleaseSortsSectionsByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveReleaseSortsSectionsByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // A is released after B: the times give the order B, A, C.
    DragBoardTrackTestSection( Track, Sections.A, 30 );

    const TArray<UMovieSceneSection*>& AllSections = Track->GetAllSections();
    if( TestEqual( TEXT( "The track holds its 3 sections after the release" ), AllSections.Num(), 3 ) )
    {
        TestTrue( TEXT( "The section which took the place at 0 is stored first" ), AllSections[0] == Sections.B );
        TestTrue( TEXT( "The moved section is stored at the place of its new start" ), AllSections[1] == Sections.A );
        TestTrue( TEXT( "The section which is not reached stays stored last" ), AllSections[2] == Sections.C );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveReleaseRestoresOverlapPriorityTest, "Odyssey.Epos.Tracks.BoardTrack.Move.ReleaseRestoresOverlapPriority", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveReleaseRestoresOverlapPriorityTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    Sections.A->SetOverlapPriority( 7 );

    // The track raises the priority of the section during the drag, to show it over the other ones.
    DragBoardTrackTestSection( FTestSequences::GetBoardTrack( Board ), Sections.A, 30 );

    TestEqual( TEXT( "A released section gets back the overlap priority it had before the drag" ), Sections.A->GetOverlapPriority(), 7 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardTrackMoveReleaseArrangesRowsTest, "Odyssey.Epos.Tracks.BoardTrack.Move.ReleaseArrangesRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardTrackMoveReleaseArrangesRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = CreateBoardTrackTestBoard( Sequences, EArrangeSections::OnOneRow );
    const FBoardTrackTestSections Sections = AddBoardTrackTestSections( Sequences, Board );
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );

    // A is dragged in time, and to the third row.
    Sections.A->MoveSection( FFrameNumber( 30000 ) );
    Sections.A->SetRowIndex( 2 );
    Track->OnSectionMoved( *Sections.A, FMovieSceneSectionMovedParams( EPropertyChangeType::Interactive ) );
    Track->OnSectionMoved( *Sections.A, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );

    TestEqual( TEXT( "A section released on another row goes back to the first row when the track arranges its sections on one row" ), Sections.A->GetRowIndex(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
