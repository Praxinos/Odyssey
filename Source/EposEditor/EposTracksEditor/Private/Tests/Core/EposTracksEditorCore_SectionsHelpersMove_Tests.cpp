// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieSceneSection.h"

#include "Helpers/SectionsHelpersMove.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-025: FixPostMoveSections with a moved section whose size differs from the size of the last gap (fatal check).
// - EPOS-BUG-024, EPOS-BUG-034: they belong to the move flow of the board track, which is not in this file.
// Not tested either, as the wanted result is not defined (reported with this file):
// - a reference frame which is in no section (a section dragged beyond the last section, or before frame 0);
// - a section locked while its neighbour is dragged.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Create the consecutive sections of a board, then give each of them its range, whatever the ranges the board track computed.
 *
 * The sections are real board sections of a transient board, each playing its own shot. The rows of the sections depend on
 * the settings of the user, the ranges do not.
 *
 * @param Sequences  The owner of the board and of the shots.
 * @param Ranges     The range of each section, in ticks.
 * @return           The sections, in the order of the ranges.
 */
static TArray<UMovieSceneSection*>
CreateSectionsHelpersMoveTestSections( FTestSequences& Sequences, const TArray<TRange<FFrameNumber>>& Ranges )
{
    UBoardSequence* Board = Sequences.CreateBoard();

    TArray<UMovieSceneSection*> Sections;
    for( int32 Index = 0; Index < Ranges.Num(); ++Index )
    {
        Sections.Add( FTestSequences::AddSection( Board, Sequences.CreateShot(), 0, 1 ) );
    }

    // Once every section is added: adding a section moves the other ones.
    for( int32 Index = 0; Index < Ranges.Num(); ++Index )
    {
        Sections[Index]->SetRange( Ranges[Index] );
    }

    return Sections;
}

/**
 * Create 4 consecutive sections to drag the second one forward, in displayed frames: [0, 10) [10, 20) [20, 26) [26, 34).
 *
 * The middle of the third section is the frame 23, the middle of the fourth one is the frame 30.
 */
static TArray<UMovieSceneSection*>
CreateSectionsHelpersMoveForwardSections( FTestSequences& Sequences )
{
    return CreateSectionsHelpersMoveTestSections( Sequences, { FramesToRange( 0, 10 ), FramesToRange( 10, 20 ), FramesToRange( 20, 26 ), FramesToRange( 26, 34 ) } );
}

/**
 * Create 4 consecutive sections to drag the third one backward, in displayed frames: [0, 8) [8, 14) [14, 24) [24, 34).
 *
 * The middle of the first section is the frame 4, the middle of the second one is the frame 11.
 */
static TArray<UMovieSceneSection*>
CreateSectionsHelpersMoveBackwardSections( FTestSequences& Sequences )
{
    return CreateSectionsHelpersMoveTestSections( Sequences, { FramesToRange( 0, 8 ), FramesToRange( 8, 14 ), FramesToRange( 14, 24 ), FramesToRange( 24, 34 ) } );
}

/**
 * Play the first step of the drag of a section, like the board track does: the section leaves its range, then the other sections are fixed.
 *
 * @param Sections      The sections, in the order of their start before the drag. Sorted again by the step.
 * @param MovedSection  The dragged section.
 * @param OriginRange   The range of the dragged section before the drag: the gap it leaves.
 * @param DraggedRange  The range of the dragged section after this step.
 * @return              The gap left for the dragged section after this step.
 */
static TRange<FFrameNumber>
DragSectionsHelpersMoveTestSection( TArray<UMovieSceneSection*>& Sections, UMovieSceneSection* MovedSection, const TRange<FFrameNumber>& OriginRange, const TRange<FFrameNumber>& DraggedRange )
{
    MovedSection->SetRange( DraggedRange );

    TRange<FFrameNumber> LastGap = OriginRange;
    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, OriginRange, LastGap, MovedSection );
    SectionsHelpersMove::FixMoveSections( Sections, &LastGap, MovedSection, MoveInfo );

    return LastGap;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetOrderedSectionsSectionsAreSortedByStartTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetOrderedSections.SectionsAreSortedByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetOrderedSectionsSectionsAreSortedByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveTestSections( Sequences, { FramesToRange( 20, 30 ), FramesToRange( 0, 10 ), FramesToRange( 10, 20 ) } );

    const TArray<UMovieSceneSection*> OrderedSections = SectionsHelpersMove::GetOrderedSections( Sections );

    if( TestEqual( TEXT( "The ordered sections of 3 sections are 3 sections" ), OrderedSections.Num(), 3 ) )
    {
        TestTrue( TEXT( "The first ordered section is the one starting at the frame 0" ), OrderedSections[0] == Sections[1] );
        TestTrue( TEXT( "The second ordered section is the one starting at the frame 10" ), OrderedSections[1] == Sections[2] );
        TestTrue( TEXT( "The third ordered section is the one starting at the frame 20" ), OrderedSections[2] == Sections[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetMoveInfoForwardMoveRefersToSectionEndTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetMoveInfo.ForwardMoveRefersToSectionEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetMoveInfoForwardMoveRefersToSectionEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* MovedSection = Sections[1];
    MovedSection->SetRange( FramesToRange( 13, 23 ) );

    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 10, 20 ), FramesToRange( 10, 20 ), MovedSection );

    TestTrue( TEXT( "A section which starts after its previous start moves forward" ), MoveInfo.mForward );
    TestFalse( TEXT( "A section which starts after its previous start does not move backward" ), MoveInfo.mBackward );
    TestEqual( TEXT( "The reference frame of a section moving forward is its end" ), MoveInfo.mReferenceFrame.Value, FramesToTicks( 23 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetMoveInfoBackwardMoveRefersToSectionStartTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetMoveInfo.BackwardMoveRefersToSectionStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetMoveInfoBackwardMoveRefersToSectionStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveBackwardSections( Sequences );
    UMovieSceneSection* MovedSection = Sections[2];
    MovedSection->SetRange( FramesToRange( 11, 21 ) );

    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 14, 24 ), FramesToRange( 14, 24 ), MovedSection );

    TestFalse( TEXT( "A section which starts before its previous start does not move forward" ), MoveInfo.mForward );
    TestTrue( TEXT( "A section which starts before its previous start moves backward" ), MoveInfo.mBackward );
    TestEqual( TEXT( "The reference frame of a section moving backward is its start" ), MoveInfo.mReferenceFrame.Value, FramesToTicks( 11 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetMoveInfoUnmovedSectionGivesNoSectionToFixTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetMoveInfo.UnmovedSectionGivesNoSectionToFix", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetMoveInfoUnmovedSectionGivesNoSectionToFixTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );

    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 10, 20 ), FramesToRange( 10, 20 ), Sections[1] );

    TestFalse( TEXT( "A section which starts at its previous start does not move forward" ), MoveInfo.mForward );
    TestFalse( TEXT( "A section which starts at its previous start does not move backward" ), MoveInfo.mBackward );
    TestEqual( TEXT( "A section which did not move gives no section before the gap" ), MoveInfo.mSectionsBeforeGap.Num(), 0 );
    TestEqual( TEXT( "A section which did not move gives no section after the gap" ), MoveInfo.mSectionsAfterGap.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetMoveInfoGapIsTheLastGapTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetMoveInfo.GapIsTheLastGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetMoveInfoGapIsTheLastGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The state in the middle of a drag: the second section already went after the third one, and the gap followed.
    FTestSequences Sequences;
    const TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveTestSections( Sequences, { FramesToRange( 0, 10 ), FramesToRange( 10, 16 ), FramesToRange( 15, 25 ), FramesToRange( 26, 34 ) } );

    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 14, 24 ), FramesToRange( 16, 26 ), Sections[2] );

    TestTrue( TEXT( "The gap of the move is the last gap, not the previous range of the moved section" ), MoveInfo.mInitialGap == FramesToRange( 16, 26 ) );
    TestEqual( TEXT( "The middle of the gap [16, 26) is the frame 21" ), MoveInfo.mInitialGapMiddle.Value, FramesToTicks( 21 ) );
    TestEqual( TEXT( "The size of the gap [16, 26) is 10 frames" ), MoveInfo.mInitialGapSize.Value, FramesToTicks( 10 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetMoveInfoSectionsBeforeGapGoFromNearestToFarthestTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetMoveInfo.SectionsBeforeGapGoFromNearestToFarthest", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetMoveInfoSectionsBeforeGapGoFromNearestToFarthestTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveBackwardSections( Sequences );
    UMovieSceneSection* MovedSection = Sections[2];
    MovedSection->SetRange( FramesToRange( 11, 21 ) );

    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 14, 24 ), FramesToRange( 14, 24 ), MovedSection );

    if( TestEqual( TEXT( "2 sections have their middle before the middle of the gap [14, 24)" ), MoveInfo.mSectionsBeforeGap.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first section before the gap is the one just before the gap" ), MoveInfo.mSectionsBeforeGap[0] == Sections[1] );
        TestTrue( TEXT( "The second section before the gap is the farthest one from the gap" ), MoveInfo.mSectionsBeforeGap[1] == Sections[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetMoveInfoSectionsAfterGapGoFromNearestToFarthestTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetMoveInfo.SectionsAfterGapGoFromNearestToFarthest", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetMoveInfoSectionsAfterGapGoFromNearestToFarthestTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* MovedSection = Sections[1];
    MovedSection->SetRange( FramesToRange( 13, 23 ) );

    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 10, 20 ), FramesToRange( 10, 20 ), MovedSection );

    if( TestEqual( TEXT( "2 sections have their middle after the middle of the gap [10, 20)" ), MoveInfo.mSectionsAfterGap.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first section after the gap is the one just after the gap" ), MoveInfo.mSectionsAfterGap[0] == Sections[2] );
        TestTrue( TEXT( "The second section after the gap is the farthest one from the gap" ), MoveInfo.mSectionsAfterGap[1] == Sections[3] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveGetMoveInfoMovedSectionIsLeftOutTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.GetMoveInfo.MovedSectionIsLeftOut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveGetMoveInfoMovedSectionIsLeftOutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;

    // Moved backward to [11, 21): its middle, the frame 16, is before the middle of the gap [14, 24), the frame 19.
    const TArray<UMovieSceneSection*> BackwardSections = CreateSectionsHelpersMoveBackwardSections( Sequences );
    UMovieSceneSection* SectionMovedBackward = BackwardSections[2];
    SectionMovedBackward->SetRange( FramesToRange( 11, 21 ) );

    const FMoveResult BackwardMoveInfo = SectionsHelpersMove::GetMoveInfo( BackwardSections, FramesToRange( 14, 24 ), FramesToRange( 14, 24 ), SectionMovedBackward );

    TestFalse( TEXT( "The moved section, whose middle is before the middle of the gap, is not one of the sections before the gap" ), BackwardMoveInfo.mSectionsBeforeGap.Contains( SectionMovedBackward ) );

    // Moved forward to [13, 23): its middle, the frame 18, is after the middle of the gap [10, 20), the frame 15.
    const TArray<UMovieSceneSection*> ForwardSections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* SectionMovedForward = ForwardSections[1];
    SectionMovedForward->SetRange( FramesToRange( 13, 23 ) );

    const FMoveResult ForwardMoveInfo = SectionsHelpersMove::GetMoveInfo( ForwardSections, FramesToRange( 10, 20 ), FramesToRange( 10, 20 ), SectionMovedForward );

    TestFalse( TEXT( "The moved section, whose middle is after the middle of the gap, is not one of the sections after the gap" ), ForwardMoveInfo.mSectionsAfterGap.Contains( SectionMovedForward ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsForwardPastMiddleOfNextSectionSwapsItWithGapTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.ForwardPastMiddleOfNextSectionSwapsItWithGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsForwardPastMiddleOfNextSectionSwapsItWithGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* NextSection = Sections[2];
    UMovieSceneSection* LastSection = Sections[3];

    // The end of the dragged section, the frame 24, is in the second half [23, 26) of the next section.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[1], FramesToRange( 10, 20 ), FramesToRange( 14, 24 ) );

    TestTrue( TEXT( "The section [20, 26) whose middle is passed goes at the start of the gap [10, 20)" ), NextSection->GetRange() == FramesToRange( 10, 16 ) );
    TestTrue( TEXT( "The gap of 10 frames goes just after the section which took its place" ), LastGap == FramesToRange( 16, 26 ) );
    TestTrue( TEXT( "The section after the passed one does not move" ), LastSection->GetRange() == FramesToRange( 26, 34 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsForwardBeforeMiddleOfNextSectionMovesNothingTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.ForwardBeforeMiddleOfNextSectionMovesNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsForwardBeforeMiddleOfNextSectionMovesNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* NextSection = Sections[2];

    // The end of the dragged section, the frame 22, is in the first half [20, 23) of the next section.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[1], FramesToRange( 10, 20 ), FramesToRange( 12, 22 ) );

    TestTrue( TEXT( "The section [20, 26) whose middle is not reached does not move" ), NextSection->GetRange() == FramesToRange( 20, 26 ) );
    TestTrue( TEXT( "The gap does not move when no section moves" ), LastGap == FramesToRange( 10, 20 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsForwardPastMiddleOfSecondSectionMovesBothSectionsTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.ForwardPastMiddleOfSecondSectionMovesBothSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsForwardPastMiddleOfSecondSectionMovesBothSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* NextSection = Sections[2];
    UMovieSceneSection* LastSection = Sections[3];

    // The end of the dragged section, the frame 32, is in the second half [30, 34) of the second section after the gap.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[1], FramesToRange( 10, 20 ), FramesToRange( 22, 32 ) );

    TestTrue( TEXT( "The first section [20, 26) after the gap goes back of the 10 frames of the gap" ), NextSection->GetRange() == FramesToRange( 10, 16 ) );
    TestTrue( TEXT( "The second section [26, 34) after the gap, whose middle is passed, goes back of the 10 frames of the gap" ), LastSection->GetRange() == FramesToRange( 16, 24 ) );
    TestTrue( TEXT( "The gap of 10 frames goes just after the 2 sections which moved" ), LastGap == FramesToRange( 24, 34 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsForwardBeforeMiddleOfSecondSectionMovesOnlyFirstSectionTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.ForwardBeforeMiddleOfSecondSectionMovesOnlyFirstSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsForwardBeforeMiddleOfSecondSectionMovesOnlyFirstSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* NextSection = Sections[2];
    UMovieSceneSection* LastSection = Sections[3];

    // The end of the dragged section, the frame 28, is in the first half [26, 30) of the second section after the gap.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[1], FramesToRange( 10, 20 ), FramesToRange( 18, 28 ) );

    TestTrue( TEXT( "The first section [20, 26) after the gap, entirely passed, goes back of the 10 frames of the gap" ), NextSection->GetRange() == FramesToRange( 10, 16 ) );
    TestTrue( TEXT( "The second section [26, 34) after the gap, whose middle is not reached, does not move" ), LastSection->GetRange() == FramesToRange( 26, 34 ) );
    TestTrue( TEXT( "The gap of 10 frames goes just after the only section which moved" ), LastGap == FramesToRange( 16, 26 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardPastMiddleOfPreviousSectionSwapsItWithGapTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.BackwardPastMiddleOfPreviousSectionSwapsItWithGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardPastMiddleOfPreviousSectionSwapsItWithGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveBackwardSections( Sequences );
    UMovieSceneSection* FirstSection = Sections[0];
    UMovieSceneSection* PreviousSection = Sections[1];

    // The start of the dragged section, the frame 10, is in the first half [8, 11) of the previous section.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[2], FramesToRange( 14, 24 ), FramesToRange( 10, 20 ) );

    TestTrue( TEXT( "The section [8, 14) whose middle is passed goes at the end of the gap [14, 24)" ), PreviousSection->GetRange() == FramesToRange( 18, 24 ) );
    TestTrue( TEXT( "The gap of 10 frames goes just before the section which took its place" ), LastGap == FramesToRange( 8, 18 ) );
    TestTrue( TEXT( "The section before the passed one does not move" ), FirstSection->GetRange() == FramesToRange( 0, 8 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardBeforeMiddleOfPreviousSectionMovesNothingTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.BackwardBeforeMiddleOfPreviousSectionMovesNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardBeforeMiddleOfPreviousSectionMovesNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveBackwardSections( Sequences );
    UMovieSceneSection* PreviousSection = Sections[1];

    // The start of the dragged section, the frame 12, is in the second half [11, 14) of the previous section.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[2], FramesToRange( 14, 24 ), FramesToRange( 12, 22 ) );

    TestTrue( TEXT( "The section [8, 14) whose middle is not reached does not move" ), PreviousSection->GetRange() == FramesToRange( 8, 14 ) );
    TestTrue( TEXT( "The gap does not move when no section moves" ), LastGap == FramesToRange( 14, 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardPastMiddleOfSecondSectionMovesBothSectionsTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.BackwardPastMiddleOfSecondSectionMovesBothSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardPastMiddleOfSecondSectionMovesBothSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveBackwardSections( Sequences );
    UMovieSceneSection* FirstSection = Sections[0];
    UMovieSceneSection* PreviousSection = Sections[1];

    // The start of the dragged section, the frame 2, is in the first half [0, 4) of the second section before the gap.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[2], FramesToRange( 14, 24 ), FramesToRange( 2, 12 ) );

    TestTrue( TEXT( "The first section [8, 14) before the gap goes forward of the 10 frames of the gap" ), PreviousSection->GetRange() == FramesToRange( 18, 24 ) );
    TestTrue( TEXT( "The second section [0, 8) before the gap, whose middle is passed, goes forward of the 10 frames of the gap" ), FirstSection->GetRange() == FramesToRange( 10, 18 ) );
    TestTrue( TEXT( "The gap of 10 frames goes just before the 2 sections which moved" ), LastGap == FramesToRange( 0, 10 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardBeforeMiddleOfSecondSectionMovesOnlyFirstSectionTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.BackwardBeforeMiddleOfSecondSectionMovesOnlyFirstSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsBackwardBeforeMiddleOfSecondSectionMovesOnlyFirstSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveBackwardSections( Sequences );
    UMovieSceneSection* FirstSection = Sections[0];
    UMovieSceneSection* PreviousSection = Sections[1];

    // The start of the dragged section, the frame 6, is in the second half [4, 8) of the second section before the gap.
    const TRange<FFrameNumber> LastGap = DragSectionsHelpersMoveTestSection( Sections, Sections[2], FramesToRange( 14, 24 ), FramesToRange( 6, 16 ) );

    TestTrue( TEXT( "The first section [8, 14) before the gap, entirely passed, goes forward of the 10 frames of the gap" ), PreviousSection->GetRange() == FramesToRange( 18, 24 ) );
    TestTrue( TEXT( "The second section [0, 8) before the gap, whose middle is not reached, does not move" ), FirstSection->GetRange() == FramesToRange( 0, 8 ) );
    TestTrue( TEXT( "The gap of 10 frames goes just before the only section which moved" ), LastGap == FramesToRange( 8, 18 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsMovedSectionKeepsItsRangeTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.MovedSectionKeepsItsRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsMovedSectionKeepsItsRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* MovedSection = Sections[1];

    // The next section goes in the gap: see ForwardPastMiddleOfNextSectionSwapsItWithGap.
    DragSectionsHelpersMoveTestSection( Sections, MovedSection, FramesToRange( 10, 20 ), FramesToRange( 14, 24 ) );

    TestTrue( TEXT( "The dragged section stays where the drag put it while the other sections are fixed" ), MovedSection->GetRange() == FramesToRange( 14, 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixMoveSectionsSectionsAreSortedByStartTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixMoveSections.SectionsAreSortedByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixMoveSectionsSectionsAreSortedByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveForwardSections( Sequences );
    UMovieSceneSection* FirstSection = Sections[0];
    UMovieSceneSection* MovedSection = Sections[1];
    UMovieSceneSection* NextSection = Sections[2];
    UMovieSceneSection* LastSection = Sections[3];

    // The next section goes to [10, 16), before the dragged one: see ForwardPastMiddleOfNextSectionSwapsItWithGap.
    DragSectionsHelpersMoveTestSection( Sections, MovedSection, FramesToRange( 10, 20 ), FramesToRange( 14, 24 ) );

    if( TestEqual( TEXT( "The 4 sections are still in the array" ), Sections.Num(), 4 ) )
    {
        TestTrue( TEXT( "The section starting at the frame 0 is the first one" ), Sections[0] == FirstSection );
        TestTrue( TEXT( "The section which went to the frame 10 is the second one" ), Sections[1] == NextSection );
        TestTrue( TEXT( "The dragged section, starting at the frame 14, is the third one" ), Sections[2] == MovedSection );
        TestTrue( TEXT( "The section starting at the frame 26 is the fourth one" ), Sections[3] == LastSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixPostMoveSectionsMovedSectionTakesLastGapTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixPostMoveSections.MovedSectionTakesLastGap", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixPostMoveSectionsMovedSectionTakesLastGapTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The state at the end of a drag: the dragged section of 10 frames is released at [5, 15), the gap left for it is [16, 26).
    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveTestSections( Sequences, { FramesToRange( 0, 10 ), FramesToRange( 5, 15 ), FramesToRange( 10, 16 ), FramesToRange( 26, 34 ) } );
    UMovieSceneSection* MovedSection = Sections[1];
    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 10, 20 ), FramesToRange( 16, 26 ), MovedSection );

    SectionsHelpersMove::FixPostMoveSections( Sections, FramesToRange( 16, 26 ), MovedSection, MoveInfo );

    TestTrue( TEXT( "The released section takes the range of the last gap" ), MovedSection->GetRange() == FramesToRange( 16, 26 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSectionsHelpersMoveFixPostMoveSectionsSectionsAreSortedByStartTest, "Odyssey.Epos.Tracks.SectionsHelpersMove.FixPostMoveSections.SectionsAreSortedByStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSectionsHelpersMoveFixPostMoveSectionsSectionsAreSortedByStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The state at the end of a drag: the dragged section of 10 frames is released at [5, 15), the gap left for it is [16, 26).
    FTestSequences Sequences;
    TArray<UMovieSceneSection*> Sections = CreateSectionsHelpersMoveTestSections( Sequences, { FramesToRange( 0, 10 ), FramesToRange( 5, 15 ), FramesToRange( 10, 16 ), FramesToRange( 26, 34 ) } );
    UMovieSceneSection* FirstSection = Sections[0];
    UMovieSceneSection* MovedSection = Sections[1];
    UMovieSceneSection* PassedSection = Sections[2];
    UMovieSceneSection* LastSection = Sections[3];
    const FMoveResult MoveInfo = SectionsHelpersMove::GetMoveInfo( Sections, FramesToRange( 10, 20 ), FramesToRange( 16, 26 ), MovedSection );

    SectionsHelpersMove::FixPostMoveSections( Sections, FramesToRange( 16, 26 ), MovedSection, MoveInfo );

    if( TestEqual( TEXT( "The 4 sections are still in the array" ), Sections.Num(), 4 ) )
    {
        TestTrue( TEXT( "The section starting at the frame 0 is the first one" ), Sections[0] == FirstSection );
        TestTrue( TEXT( "The section starting at the frame 10 is the second one" ), Sections[1] == PassedSection );
        TestTrue( TEXT( "The released section, which went to the frame 16, is the third one" ), Sections[2] == MovedSection );
        TestTrue( TEXT( "The section starting at the frame 26 is the fourth one" ), Sections[3] == LastSection );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
