// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"

#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Helpers/SectionsHelpersResize.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md, EPOS-BUG-032):
// FixupConsecutiveSections when the previous section is not a board section.
//
// Not tested either, as the result is not specified: locked sections (EPOS-BUG-227), and sections with an open bound.

// Every range below is given in ticks: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Create a board section owned by a board track, without adding it to the track.
 *
 * The helpers under test only read the array of sections they receive: the track is only the owner of the sections.
 *
 * @param Track       The board track owning the new section.
 * @param StartFrame  The first displayed frame of the new section.
 * @param EndFrame    The displayed frame following the last one of the new section.
 * @return            The new section.
 */
static UMovieSceneSection*
CreateResizeTestSection( UMovieSceneTrack* Track, int32 StartFrame, int32 EndFrame )
{
    UMovieSceneSection* Section = Track->CreateNewSection();
    Section->SetRange( FramesToRange( StartFrame, EndFrame ) );

    return Section;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeLeadingMovesStartToRequestedFrameTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Leading.MovesStartToRequestedFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeLeadingMovesStartToRequestedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );

    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeLeading( { FirstSection, SecondSection }, SecondSection, FFrameNumber( 14000 ), 1000 );

    TestEqual( TEXT( "A start requested between the start of the previous section and the end of the section is kept" ), Range.GetLowerBoundValue().Value, 14000 );
    TestEqual( TEXT( "The end of a section resized by its start does not change" ), Range.GetUpperBoundValue().Value, 20000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeLeadingKeepsThresholdBeforeEndTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Leading.KeepsThresholdBeforeEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeLeadingKeepsThresholdBeforeEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );

    // The requested start (25000) is after the end of the section (20000): the start stops 2000 ticks before the end.
    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeLeading( { FirstSection, SecondSection }, SecondSection, FFrameNumber( 25000 ), 2000 );

    TestEqual( TEXT( "A start requested after the end of the section stops at the end minus the threshold" ), Range.GetLowerBoundValue().Value, 18000 );
    TestEqual( TEXT( "The end of a section whose start is limited does not change" ), Range.GetUpperBoundValue().Value, 20000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeLeadingKeepsThresholdAfterPreviousStartTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Leading.KeepsThresholdAfterPreviousStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeLeadingKeepsThresholdAfterPreviousStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );
    UMovieSceneSection* ThirdSection = CreateResizeTestSection( Track, 20, 30 );

    // The requested start (5000) is before the start of the previous section (10000): the start stops 2000 ticks after it.
    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeLeading( { FirstSection, SecondSection, ThirdSection }, ThirdSection, FFrameNumber( 5000 ), 2000 );

    TestEqual( TEXT( "A start requested before the start of the previous section stops at that start plus the threshold" ), Range.GetLowerBoundValue().Value, 12000 );
    TestEqual( TEXT( "The end of a section whose start is limited by the previous section does not change" ), Range.GetUpperBoundValue().Value, 30000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeLeadingOfFirstSectionStartsAtZeroTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Leading.FirstSectionStartsAtZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeLeadingOfFirstSectionStartsAtZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 5, 15 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 15, 25 );

    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeLeading( { FirstSection, SecondSection }, FirstSection, FFrameNumber( 8000 ), 1000 );

    TestEqual( TEXT( "The start of the first section of the array is always 0, whatever the requested start" ), Range.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "The end of the first section resized by its start does not change" ), Range.GetUpperBoundValue().Value, 15000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeLeadingOfUnknownSectionKeepsItsRangeTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Leading.UnknownSectionKeepsItsRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeLeadingOfUnknownSectionKeepsItsRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* UnknownSection = CreateResizeTestSection( Track, 10, 20 );

    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeLeading( { FirstSection }, UnknownSection, FFrameNumber( 14000 ), 1000 );

    TestEqual( TEXT( "The start of a section which is not in the array is not moved to the requested start" ), Range.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "The end of a section which is not in the array does not change" ), Range.GetUpperBoundValue().Value, 20000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeTrailingMovesEndToRequestedFrameTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Trailing.MovesEndToRequestedFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeTrailingMovesEndToRequestedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );

    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeTrailing( { FirstSection, SecondSection }, SecondSection, FFrameNumber( 16000 ), 1000 );

    TestEqual( TEXT( "The start of a section resized by its end does not change" ), Range.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "An end requested after the start of the section plus the threshold is kept" ), Range.GetUpperBoundValue().Value, 16000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeTrailingGoesPastNextSectionTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Trailing.GoesPastNextSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeTrailingGoesPastNextSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );

    // The requested end (35000) is after the end of the next section (20000): the next sections are pushed later, so the end is not limited.
    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeTrailing( { FirstSection, SecondSection }, FirstSection, FFrameNumber( 35000 ), 1000 );

    TestEqual( TEXT( "The start of a section whose end goes past the next section does not change" ), Range.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "An end requested after the end of the next section is kept" ), Range.GetUpperBoundValue().Value, 35000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeTrailingKeepsThresholdAfterStartTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Trailing.KeepsThresholdAfterStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeTrailingKeepsThresholdAfterStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );

    // The requested end (5000) is before the start of the section (10000): the end stops 2000 ticks after the start.
    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeTrailing( { FirstSection, SecondSection }, SecondSection, FFrameNumber( 5000 ), 2000 );

    TestEqual( TEXT( "The start of a section whose end is limited does not change" ), Range.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "An end requested before the start of the section stops at the start plus the threshold" ), Range.GetUpperBoundValue().Value, 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeTrailingOfUnknownSectionKeepsItsRangeTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Trailing.UnknownSectionKeepsItsRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeTrailingOfUnknownSectionKeepsItsRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* UnknownSection = CreateResizeTestSection( Track, 10, 20 );

    const TRange<FFrameNumber> Range = SectionsHelpersResize::GetValidRangeTrailing( { FirstSection }, UnknownSection, FFrameNumber( 14000 ), 1000 );

    TestEqual( TEXT( "The start of a section which is not in the array does not change" ), Range.GetLowerBoundValue().Value, 10000 );
    TestEqual( TEXT( "The end of a section which is not in the array is not moved to the requested end" ), Range.GetUpperBoundValue().Value, 20000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeFixupEndsPreviousSectionAtSectionStartTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Fixup.EndsPreviousSectionAtSectionStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeFixupEndsPreviousSectionAtSectionStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    // The second section started at the end of the first one (10000) and was moved 2000 ticks later.
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 12, 22 );

    SectionsHelpersResize::FixupConsecutiveSections( { FirstSection, SecondSection }, SecondSection );

    TestEqual( TEXT( "The start of the previous section does not change" ), FirstSection->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The previous section ends where the section now starts" ), FirstSection->GetExclusiveEndFrame().Value, 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeFixupPushesFollowingSectionsTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Fixup.PushesFollowingSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeFixupPushesFollowingSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    // The second section ended at the start of the third one (20000) and now ends 5000 ticks later.
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 25 );
    UMovieSceneSection* ThirdSection = CreateResizeTestSection( Track, 20, 30 );
    UMovieSceneSection* FourthSection = CreateResizeTestSection( Track, 30, 40 );

    SectionsHelpersResize::FixupConsecutiveSections( { FirstSection, SecondSection, ThirdSection, FourthSection }, SecondSection );

    TestEqual( TEXT( "The next section starts where the longer section now ends" ), ThirdSection->GetInclusiveStartFrame().Value, 25000 );
    TestEqual( TEXT( "The next section keeps its duration when it is pushed" ), ThirdSection->GetExclusiveEndFrame().Value, 35000 );
    TestEqual( TEXT( "The section after the next one is pushed by the same number of ticks" ), FourthSection->GetInclusiveStartFrame().Value, 35000 );
    TestEqual( TEXT( "The section after the next one keeps its duration when it is pushed" ), FourthSection->GetExclusiveEndFrame().Value, 45000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeFixupPullsFollowingSectionsTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Fixup.PullsFollowingSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeFixupPullsFollowingSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    // The second section ended at the start of the third one (20000) and now ends 5000 ticks earlier.
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 15 );
    UMovieSceneSection* ThirdSection = CreateResizeTestSection( Track, 20, 30 );
    UMovieSceneSection* FourthSection = CreateResizeTestSection( Track, 30, 40 );

    SectionsHelpersResize::FixupConsecutiveSections( { FirstSection, SecondSection, ThirdSection, FourthSection }, SecondSection );

    TestEqual( TEXT( "The next section starts where the shorter section now ends" ), ThirdSection->GetInclusiveStartFrame().Value, 15000 );
    TestEqual( TEXT( "The next section keeps its duration when it is pulled" ), ThirdSection->GetExclusiveEndFrame().Value, 25000 );
    TestEqual( TEXT( "The section after the next one is pulled by the same number of ticks" ), FourthSection->GetInclusiveStartFrame().Value, 25000 );
    TestEqual( TEXT( "The section after the next one keeps its duration when it is pulled" ), FourthSection->GetExclusiveEndFrame().Value, 35000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeFixupFindsNeighboursInUnsortedArrayTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Fixup.FindsNeighboursInUnsortedArray", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeFixupFindsNeighboursInUnsortedArrayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    // The second section ended at the start of the third one (20000) and now ends 5000 ticks later.
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 25 );
    UMovieSceneSection* ThirdSection = CreateResizeTestSection( Track, 20, 30 );
    UMovieSceneSection* FourthSection = CreateResizeTestSection( Track, 30, 40 );

    // The array is given from the last section to the first one: the neighbours are the ones in time, not the ones in the array.
    SectionsHelpersResize::FixupConsecutiveSections( { FourthSection, ThirdSection, SecondSection, FirstSection }, SecondSection );

    TestEqual( TEXT( "The section starting before the resized one is not moved, although it follows it in the array" ), FirstSection->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section starting after the resized one is pushed, although it precedes it in the array" ), ThirdSection->GetInclusiveStartFrame().Value, 25000 );
    TestEqual( TEXT( "The last section in time is pushed, although it is the first of the array" ), FourthSection->GetInclusiveStartFrame().Value, 35000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeFixupReturnsPreviousSectionTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Fixup.ReturnsPreviousSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeFixupReturnsPreviousSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );
    UMovieSceneSection* ThirdSection = CreateResizeTestSection( Track, 20, 30 );

    const UMovieSceneSection* PreviousSection = SectionsHelpersResize::FixupConsecutiveSections( { FirstSection, SecondSection, ThirdSection }, ThirdSection );

    TestTrue( TEXT( "The section returned is the one which ends where the given section starts" ), PreviousSection == SecondSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeFixupReturnsNullForFirstSectionTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Fixup.ReturnsNullForFirstSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeFixupReturnsNullForFirstSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* SecondSection = CreateResizeTestSection( Track, 10, 20 );

    const UMovieSceneSection* PreviousSection = SectionsHelpersResize::FixupConsecutiveSections( { FirstSection, SecondSection }, FirstSection );

    TestNull( TEXT( "No section is returned for the first section in time, which has no previous section" ), PreviousSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersResizeFixupIgnoresUnknownSectionTest, "Odyssey.Epos.Tracks.SectionsHelpersResize.Fixup.IgnoresUnknownSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersResizeFixupIgnoresUnknownSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Sequences.CreateBoard() );
    UMovieSceneSection* FirstSection = CreateResizeTestSection( Track, 0, 10 );
    UMovieSceneSection* ThirdSection = CreateResizeTestSection( Track, 20, 30 );
    // This section lies between the two others, with another start than the end of the first one and another end than the start of the third one.
    UMovieSceneSection* UnknownSection = CreateResizeTestSection( Track, 12, 25 );

    const UMovieSceneSection* PreviousSection = SectionsHelpersResize::FixupConsecutiveSections( { FirstSection, ThirdSection }, UnknownSection );

    TestNull( TEXT( "No section is returned for a section which is not in the array" ), PreviousSection );
    TestEqual( TEXT( "The section of the array before the unknown section keeps its end" ), FirstSection->GetExclusiveEndFrame().Value, 10000 );
    TestEqual( TEXT( "The section of the array after the unknown section keeps its start" ), ThirdSection->GetInclusiveStartFrame().Value, 20000 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
