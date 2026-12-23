// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Optional.h"
#include "MovieSceneSection.h"
#include "Sections/MovieSceneSubSection.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Helpers/SectionsHelpersShift.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-029: an empty track with no duration.
// - EPOS-BUG-030: a start time before the first section (reachable only when the first section does not start at frame 0).
// - EPOS-BUG-031: the search of the gap in an array of sections which is not in time order.
// Not tested either, as the expected result is not decided: the shift of a locked section.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A test board whose board track holds sections with given ranges.
 *
 * The sections are added through the board track, then each one receives its range directly:
 * the ranges do not depend on the place the board track chooses for a new section.
 */
struct FSectionsHelpersShiftTestBoard
{
    FSectionsHelpersShiftTestBoard()
        : Board( Sequences.CreateBoard() )
    {
        // The rows of the sections must not depend on the settings of the user.
        FTestSequences::GetBoardTrack( Board )->SetArrangeSections( EArrangeSections::OnOneRow );
    }

    FSectionsHelpersShiftTestBoard( const FSectionsHelpersShiftTestBoard& ) = delete;
    FSectionsHelpersShiftTestBoard& operator=( const FSectionsHelpersShiftTestBoard& ) = delete;

    /**
     * Add to the board track one section per range, each one playing its own shot.
     *
     * @param Ranges  The ranges of the new sections, in ticks. They are stored in Sections in the same order.
     */
    void AddSections( const TArray<TRange<FFrameNumber>>& Ranges )
    {
        TArray<UMovieSceneSubSection*> NewSections;
        for( int32 RangeIndex = 0; RangeIndex < Ranges.Num(); ++RangeIndex )
        {
            NewSections.Add( FTestSequences::AddSection( Board, Sequences.CreateShot(), 0, 1 ) );
        }

        // Only once every section is added: adding a section moves the other ones.
        for( int32 RangeIndex = 0; RangeIndex < Ranges.Num(); ++RangeIndex )
        {
            UMovieSceneSubSection* NewSection = NewSections[RangeIndex];
            NewSection->SetRange( Ranges[RangeIndex] );
            Sections.Add( NewSection );
        }
    }

    /** The sequences of the test: destroyed with this object. */
    FTestSequences Sequences;

    /** The board owning the board track. */
    UBoardSequence* Board;

    /** The sections added to the board track, in the order of the ranges given to AddSections. */
    TArray<UMovieSceneSection*> Sections;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoEmptyTrackGivesRangeFromZeroTest, "Odyssey.Epos.Tracks.ShiftInfo.EmptyTrackGivesRangeFromZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoEmptyTrackGivesRangeFromZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 7 ), TOptional<int32>( FramesToTicks( 12 ) ) );

    TestEqual( TEXT( "The first section of a track starts at frame 0, whatever the start time asked" ), Result.mNewRange.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "The first section of a track ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartInFirstHalfOfSectionGivesSectionStartTest, "Odyssey.Epos.Tracks.ShiftInfo.StartInFirstHalfOfSectionGivesSectionStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartInFirstHalfOfSectionGivesSectionStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 2 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestEqual( TEXT( "A section asked in the first half of the section [0, 10) starts where this section starts" ), Result.mNewRange.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "A section asked in the first half of the section [0, 10) ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 5000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartInSecondHalfOfSectionGivesSectionEndTest, "Odyssey.Epos.Tracks.ShiftInfo.StartInSecondHalfOfSectionGivesSectionEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartInSecondHalfOfSectionGivesSectionEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 7 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestEqual( TEXT( "A section asked in the second half of the section [0, 10) starts where this section ends" ), Result.mNewRange.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "A section asked in the second half of the section [0, 10) ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 15000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartAtMiddleOfSectionGivesSectionEndTest, "Odyssey.Epos.Tracks.ShiftInfo.StartAtMiddleOfSectionGivesSectionEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartAtMiddleOfSectionGivesSectionEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 5 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestEqual( TEXT( "A section asked at the middle frame of the section [0, 10) starts where this section ends" ), Result.mNewRange.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "A section asked at the middle frame of the section [0, 10) ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 15000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartInsideSectionFillsNoGapTest, "Odyssey.Epos.Tracks.ShiftInfo.StartInsideSectionFillsNoGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartInsideSectionFillsNoGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 2 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestFalse( TEXT( "A section asked inside another section fills no gap: the following sections are pushed by its whole size" ), Result.mFillGap );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoUnsetDurationInsideSectionUsesSectionSizeTest, "Odyssey.Epos.Tracks.ShiftInfo.UnsetDurationInsideSectionUsesSectionSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoUnsetDurationInsideSectionUsesSectionSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 7 ), TOptional<int32>() );

    TestEqual( TEXT( "A section asked in the second half of the section [0, 10) starts where this section ends" ), Result.mNewRange.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "A section asked with no duration inside the section [0, 10) lasts 10 frames, like this section" ), Result.mNewRange.GetUpperBoundValue().Value, 20000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoNegativeStartIsClampedToZeroTest, "Odyssey.Epos.Tracks.ShiftInfo.NegativeStartIsClampedToZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoNegativeStartIsClampedToZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( -5 ), TOptional<int32>( FramesToTicks( 4 ) ) );

    TestEqual( TEXT( "A section asked at a negative frame starts at frame 0, like one asked at frame 0 inside the section [0, 10)" ), Result.mNewRange.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "A section asked at a negative frame ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 4000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartAfterLastSectionAppendsTest, "Odyssey.Epos.Tracks.ShiftInfo.StartAfterLastSectionAppends", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartAfterLastSectionAppendsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 40 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestEqual( TEXT( "A section asked after the last section [10, 30) starts where this section ends, not at the frame asked" ), Result.mNewRange.GetLowerBoundValue().Value, 30000 );
    TestEqual( TEXT( "A section asked after the last section ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 35000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartAtEndOfLastSectionAppendsTest, "Odyssey.Epos.Tracks.ShiftInfo.StartAtEndOfLastSectionAppends", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartAtEndOfLastSectionAppendsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 30 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestEqual( TEXT( "A section asked at the first frame after the last section [10, 30) starts at this frame" ), Result.mNewRange.GetLowerBoundValue().Value, 30000 );
    TestEqual( TEXT( "A section asked at the first frame after the last section ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 35000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoUnsetDurationAfterLastSectionUsesLastSectionSizeTest, "Odyssey.Epos.Tracks.ShiftInfo.UnsetDurationAfterLastSectionUsesLastSectionSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoUnsetDurationAfterLastSectionUsesLastSectionSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 40 ), TOptional<int32>() );

    TestEqual( TEXT( "A section asked after the last section [10, 30) starts where this section ends" ), Result.mNewRange.GetLowerBoundValue().Value, 30000 );
    TestEqual( TEXT( "A section asked with no duration after the last section [10, 30) lasts 20 frames, like this section" ), Result.mNewRange.GetUpperBoundValue().Value, 50000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartInsideGapGivesGapStartTest, "Odyssey.Epos.Tracks.ShiftInfo.StartInsideGapGivesGapStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartInsideGapGivesGapStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 25, 40 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 14 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestEqual( TEXT( "A section asked inside the gap [10, 25) between two sections starts where the gap starts, not at the frame asked" ), Result.mNewRange.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "A section asked inside the gap between two sections ends after the duration asked" ), Result.mNewRange.GetUpperBoundValue().Value, 15000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoStartInsideGapStoresGapTest, "Odyssey.Epos.Tracks.ShiftInfo.StartInsideGapStoresGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoStartInsideGapStoresGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 25, 40 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 14 ), TOptional<int32>( FramesToTicks( 5 ) ) );

    TestTrue( TEXT( "A section asked inside the gap between two sections fills a gap" ), Result.mFillGap );
    TestEqual( TEXT( "The gap filled starts where the section [0, 10) before it ends" ), Result.mGap.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "The gap filled ends where the section [25, 40) after it starts" ), Result.mGap.GetUpperBoundValue().Value, 25000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftInfoUnsetDurationInsideGapUsesPreviousSectionSizeTest, "Odyssey.Epos.Tracks.ShiftInfo.UnsetDurationInsideGapUsesPreviousSectionSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftInfoUnsetDurationInsideGapUsesPreviousSectionSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 25, 40 ) } );

    const FShiftResult Result = SectionsHelpersShift::GetShiftInfo( TestBoard.Sections, TestBoard.Board, FrameToTick( 14 ), TOptional<int32>() );

    TestEqual( TEXT( "A section asked inside the gap [10, 25) between two sections starts where the gap starts" ), Result.mNewRange.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "A section asked with no duration inside a gap lasts 10 frames, like the section [0, 10) before the gap" ), Result.mNewRange.GetUpperBoundValue().Value, 20000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftFollowingSectionsFollowingSectionsMoveByNewSectionSizeTest, "Odyssey.Epos.Tracks.ShiftFollowingSections.FollowingSectionsMoveByNewSectionSize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftFollowingSectionsFollowingSectionsMoveByNewSectionSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The last section is the new one: it takes the place of the section [10, 30).
    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ), FramesToRange( 30, 40 ), FramesToRange( 10, 15 ) } );
    FShiftResult ShiftResult;
    ShiftResult.mNewRange = FramesToRange( 10, 15 );
    ShiftResult.mFillGap = false;

    SectionsHelpersShift::ShiftFollowingSections( TestBoard.Sections, TestBoard.Sections[3], ShiftResult );

    TestEqual( TEXT( "The section starting on the same frame as the new section of 5 frames starts 5 frames later" ), TestBoard.Sections[1]->GetInclusiveStartFrame().Value, 15000 );
    TestEqual( TEXT( "The section starting on the same frame as the new section of 5 frames ends 5 frames later" ), TestBoard.Sections[1]->GetExclusiveEndFrame().Value, 35000 );
    TestEqual( TEXT( "The section starting after the new section of 5 frames starts 5 frames later" ), TestBoard.Sections[2]->GetInclusiveStartFrame().Value, 35000 );
    TestEqual( TEXT( "The section starting after the new section of 5 frames ends 5 frames later" ), TestBoard.Sections[2]->GetExclusiveEndFrame().Value, 45000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftFollowingSectionsPrecedingSectionsStayTest, "Odyssey.Epos.Tracks.ShiftFollowingSections.PrecedingSectionsStay", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftFollowingSectionsPrecedingSectionsStayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The last section is the new one: it takes the place of the section [10, 30).
    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ), FramesToRange( 30, 40 ), FramesToRange( 10, 15 ) } );
    FShiftResult ShiftResult;
    ShiftResult.mNewRange = FramesToRange( 10, 15 );
    ShiftResult.mFillGap = false;

    SectionsHelpersShift::ShiftFollowingSections( TestBoard.Sections, TestBoard.Sections[3], ShiftResult );

    TestEqual( TEXT( "The section starting before the new section keeps its start" ), TestBoard.Sections[0]->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section starting before the new section keeps its end" ), TestBoard.Sections[0]->GetExclusiveEndFrame().Value, 10000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftFollowingSectionsNewSectionStaysTest, "Odyssey.Epos.Tracks.ShiftFollowingSections.NewSectionStays", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftFollowingSectionsNewSectionStaysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The last section is the new one: it takes the place of the section [10, 30).
    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 10, 30 ), FramesToRange( 30, 40 ), FramesToRange( 10, 15 ) } );
    FShiftResult ShiftResult;
    ShiftResult.mNewRange = FramesToRange( 10, 15 );
    ShiftResult.mFillGap = false;

    SectionsHelpersShift::ShiftFollowingSections( TestBoard.Sections, TestBoard.Sections[3], ShiftResult );

    TestEqual( TEXT( "The new section keeps its start" ), TestBoard.Sections[3]->GetInclusiveStartFrame().Value, 10000 );
    TestEqual( TEXT( "The new section keeps its end" ), TestBoard.Sections[3]->GetExclusiveEndFrame().Value, 15000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftFollowingSectionsGapSmallerThanNewSectionShiftsByDifferenceTest, "Odyssey.Epos.Tracks.ShiftFollowingSections.GapSmallerThanNewSectionShiftsByDifference", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftFollowingSectionsGapSmallerThanNewSectionShiftsByDifferenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The last section is the new one: its 15 frames fill the gap [10, 20) of 10 frames.
    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 20, 40 ), FramesToRange( 10, 25 ) } );
    FShiftResult ShiftResult;
    ShiftResult.mNewRange = FramesToRange( 10, 25 );
    ShiftResult.mFillGap = true;
    ShiftResult.mGap = FramesToRange( 10, 20 );

    SectionsHelpersShift::ShiftFollowingSections( TestBoard.Sections, TestBoard.Sections[2], ShiftResult );

    TestEqual( TEXT( "The section after a gap of 10 frames filled by a new section of 15 frames starts 5 frames later" ), TestBoard.Sections[1]->GetInclusiveStartFrame().Value, 25000 );
    TestEqual( TEXT( "The section after a gap of 10 frames filled by a new section of 15 frames ends 5 frames later" ), TestBoard.Sections[1]->GetExclusiveEndFrame().Value, 45000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksShiftFollowingSectionsGapLargerThanNewSectionLeavesFollowingSectionsTest, "Odyssey.Epos.Tracks.ShiftFollowingSections.GapLargerThanNewSectionLeavesFollowingSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksShiftFollowingSectionsGapLargerThanNewSectionLeavesFollowingSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The last section is the new one: its 5 frames go in the gap [10, 25) of 15 frames.
    FSectionsHelpersShiftTestBoard TestBoard;
    TestBoard.AddSections( { FramesToRange( 0, 10 ), FramesToRange( 25, 40 ), FramesToRange( 10, 15 ) } );
    FShiftResult ShiftResult;
    ShiftResult.mNewRange = FramesToRange( 10, 15 );
    ShiftResult.mFillGap = true;
    ShiftResult.mGap = FramesToRange( 10, 25 );

    SectionsHelpersShift::ShiftFollowingSections( TestBoard.Sections, TestBoard.Sections[2], ShiftResult );

    TestEqual( TEXT( "The section after a gap of 15 frames receiving a new section of 5 frames keeps its start" ), TestBoard.Sections[1]->GetInclusiveStartFrame().Value, 25000 );
    TestEqual( TEXT( "The section after a gap of 15 frames receiving a new section of 5 frames keeps its end" ), TestBoard.Sections[1]->GetExclusiveEndFrame().Value, 40000 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
