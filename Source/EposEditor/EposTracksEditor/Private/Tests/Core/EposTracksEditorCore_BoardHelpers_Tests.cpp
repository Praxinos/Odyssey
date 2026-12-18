// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneTimeHelpers.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Variants/MovieSceneTimeWarpVariant.h"

#include "Board/BoardHelpers.h"
#include "Board/BoardSequence.h"
#include "EposMovieSceneSequence.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent, a board asset without movie scene, a section of a board track which is not a sub-section;
// - EPOS-BUG-013: a board holding itself, a sequence played by several boards or by several sections of one board;
// - EPOS-BUG-014: the duration of a sequence whose sections are not stored in the order of their times.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Give a duration and a camera cut covering it to a test shot.
 *
 * @param Shot              The shot receiving the camera cut track and its section.
 * @param DurationInFrames  The duration of the shot and of its camera cut, in displayed frames.
 * @return                  The section of the camera cut, or null if it is not created.
 */
static UMovieSceneSection*
AddBoardHelpersTestCameraCut( UShotSequence* Shot, int32 DurationInFrames )
{
    Shot->Resize( FramesToTicks( DurationInFrames ) );

    UMovieSceneSingleCameraCutTrack* CameraCutTrack = Cast<UMovieSceneSingleCameraCutTrack>( Shot->GetMovieScene()->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() ) );
    if( !CameraCutTrack )
    {
        return nullptr;
    }

    // The new camera cut starts at the given time and ends with the shot
    CameraCutTrack->AddNewSingleCameraCut( FMovieSceneObjectBindingID(), FrameToTick( 0 ) );

    const UMovieSceneTrack* Track = CameraCutTrack;
    const TArray<UMovieSceneSection*>& CameraCutSections = Track->GetAllSections();

    return CameraCutSections.Num() == 1 ? CameraCutSections[0] : nullptr;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersFindParentsGoesFromRootToSequenceTest, "Odyssey.Epos.Sequence.BoardHelpers.FindParentsGoesFromRootToSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersFindParentsGoesFromRootToSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    FTestSequences::AddSection( RootBoard, InnerBoard, 0, 48 );
    FTestSequences::AddSection( InnerBoard, Shot, 0, 48 );

    const TArray<UEposMovieSceneSequence*> Hierarchy = BoardHelpers::FindParents( Shot );

    if( TestEqual( TEXT( "The hierarchy of a shot in a board in a board holds 3 sequences" ), Hierarchy.Num(), 3 ) )
    {
        TestTrue( TEXT( "The hierarchy starts with the root board" ), Hierarchy[0] == RootBoard );
        TestTrue( TEXT( "The hierarchy goes on with the board holding the shot" ), Hierarchy[1] == InnerBoard );
        TestTrue( TEXT( "The hierarchy ends with the shot" ), Hierarchy[2] == Shot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersFindParentsOfSequenceWithoutParentTest, "Odyssey.Epos.Sequence.BoardHelpers.FindParentsOfSequenceWithoutParentIsTheSequenceAlone", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersFindParentsOfSequenceWithoutParentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );

    const TArray<UEposMovieSceneSequence*> Hierarchy = BoardHelpers::FindParents( Board );

    if( TestEqual( TEXT( "The hierarchy of a board no board plays holds 1 sequence" ), Hierarchy.Num(), 1 ) )
    {
        TestTrue( TEXT( "The hierarchy holds the board itself" ), Hierarchy[0] == Board );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersFindParentsMatchesTheBoardPlayingTheSequenceTest, "Odyssey.Epos.Sequence.BoardHelpers.FindParentsMatchesTheBoardPlayingTheSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersFindParentsMatchesTheBoardPlayingTheSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* FirstBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* SecondBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* FirstShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    UShotSequence* SecondShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    FTestSequences::AddSection( FirstBoard, FirstShot, 0, 48 );
    FTestSequences::AddSection( SecondBoard, SecondShot, 0, 48 );

    // Both shots are asked: whatever the order of the boards in the asset registry, a search stopping at the first board fails for one of them
    const TArray<UEposMovieSceneSequence*> FirstHierarchy = BoardHelpers::FindParents( FirstShot );
    const TArray<UEposMovieSceneSequence*> SecondHierarchy = BoardHelpers::FindParents( SecondShot );

    if( TestEqual( TEXT( "The hierarchy of the shot of the first board holds 2 sequences" ), FirstHierarchy.Num(), 2 ) )
    {
        TestTrue( TEXT( "The parent of the shot of the first board is the first board" ), FirstHierarchy[0] == FirstBoard );
    }
    if( TestEqual( TEXT( "The hierarchy of the shot of the second board holds 2 sequences" ), SecondHierarchy.Num(), 2 ) )
    {
        TestTrue( TEXT( "The parent of the shot of the second board is the second board" ), SecondHierarchy[0] == SecondBoard );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersFindParentSectionReturnsTheSectionPlayingTheChildTest, "Odyssey.Epos.Sequence.BoardHelpers.FindParentSectionOfSequenceReturnsTheSectionPlayingTheChild", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersFindParentSectionReturnsTheSectionPlayingTheChildTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* FirstShot = Sequences.CreateShot();
    UShotSequence* SecondShot = Sequences.CreateShot();
    FTestSequences::AddSection( Board, FirstShot, 0, 48 );
    const UMovieSceneSubSection* SecondSection = FTestSequences::AddSection( Board, SecondShot, 48, 24 );
    if( !TestNotNull( TEXT( "The section of the second shot is created" ), SecondSection ) )
    {
        return false;
    }

    const UMovieSceneSubSection* FoundSection = BoardHelpers::FindParentSectionOfSequence( Board, SecondShot );

    TestTrue( TEXT( "The section found for the second shot of the board is the section playing it" ), FoundSection == SecondSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersFindParentSectionIsNullWhenNoSectionPlaysTheChildTest, "Odyssey.Epos.Sequence.BoardHelpers.FindParentSectionOfSequenceIsNullWhenNoSectionPlaysTheChild", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersFindParentSectionIsNullWhenNoSectionPlaysTheChildTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* PlayedShot = Sequences.CreateShot();
    UShotSequence* OtherShot = Sequences.CreateShot();
    FTestSequences::AddSection( Board, PlayedShot, 0, 48 );

    TestNull( TEXT( "No section is found for a shot the board does not play" ), BoardHelpers::FindParentSectionOfSequence( Board, OtherShot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersFindParentSectionIsNullWithoutBoardTrackTest, "Odyssey.Epos.Sequence.BoardHelpers.FindParentSectionOfSequenceIsNullWithoutBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersFindParentSectionIsNullWithoutBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* ShotAsParent = Sequences.CreateShot();
    UShotSequence* Shot = Sequences.CreateShot();

    TestNull( TEXT( "No section is found in a sequence which has no board track" ), BoardHelpers::FindParentSectionOfSequence( ShotAsParent, Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersFindParentSectionSkipsSectionsWithoutSequenceTest, "Odyssey.Epos.Sequence.BoardHelpers.FindParentSectionOfSequenceSkipsSectionsWithoutSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersFindParentSectionSkipsSectionsWithoutSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    FTestSequences::AddSection( Board, nullptr, 0, 24 );
    const UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 24, 24 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return false;
    }

    const UMovieSceneSubSection* FoundSection = BoardHelpers::FindParentSectionOfSequence( Board, Shot );

    TestTrue( TEXT( "The section playing the shot is found after a section which plays no sequence" ), FoundSection == ShotSection );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeChildGivesTheSectionDurationToTheChildTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeChildSequenceGivesTheSectionDurationToTheChild", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeChildGivesTheSectionDurationToTheChildTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* FirstShot = Sequences.CreateShot();
    UShotSequence* SecondShot = Sequences.CreateShot();
    SecondShot->Resize( FramesToTicks( 10 ) );
    FTestSequences::AddSection( Board, FirstShot, 0, 48 );
    // The section of the second shot covers the frames [48, 72) of the board
    UMovieSceneSubSection* SecondSection = FTestSequences::AddSection( Board, SecondShot, 48, 24 );
    if( !TestNotNull( TEXT( "The section of the second shot is created" ), SecondSection ) )
    {
        return false;
    }

    BoardHelpers::ResizeChildSequence( SecondSection );

    const TRange<FFrameNumber> ShotRange = SecondShot->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The shot of a section starting at frame 48 of the board still starts at its own frame 0" ), UE::MovieScene::DiscreteInclusiveLower( ShotRange ).Value, 0 );
    TestEqual( TEXT( "The shot of 10 frames played by a section of 24 frames lasts 24 frames" ), UE::MovieScene::DiscreteExclusiveUpper( ShotRange ).Value, FramesToTicks( 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeChildConvertsTheDurationToInnerTimeTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeChildSequenceConvertsTheDurationToInnerTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeChildConvertsTheDurationToInnerTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 10 ) );
    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, Shot, 0, 24 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), Section ) )
    {
        return false;
    }
    // The shot is played twice faster: 1 frame of the board shows 2 frames of the shot
    Section->Parameters.TimeScale = 2.0;

    BoardHelpers::ResizeChildSequence( Section );

    const TRange<FFrameNumber> ShotRange = Shot->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The shot played twice faster by a section of 24 frames lasts 48 frames" ), UE::MovieScene::DiscreteExclusiveUpper( ShotRange ).Value, FramesToTicks( 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentGivesTheSectionsSpanToTheBoardTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyGivesTheSectionsSpanToTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentGivesTheSectionsSpanToTheBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* FirstShot = Sequences.CreateShot();
    UShotSequence* SecondShot = Sequences.CreateShot();
    // The sections cover the frames [0, 48) and [48, 72) of the board
    FTestSequences::AddSection( Board, FirstShot, 0, 48 );
    FTestSequences::AddSection( Board, SecondShot, 48, 24 );
    Board->Resize( FramesToTicks( 10 ) );

    BoardHelpers::ResizeParentSequenceRecursively( Board );

    const TRange<FFrameNumber> BoardRange = Board->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The board of 10 frames holding sections of 48 and 24 frames lasts 72 frames" ), UE::MovieScene::DiscreteExclusiveUpper( BoardRange ).Value, FramesToTicks( 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentGivesTheCameraCutDurationToTheShotTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyGivesTheCameraCutDurationToTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentGivesTheCameraCutDurationToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* CameraCutSection = AddBoardHelpersTestCameraCut( Shot, 48 );
    if( !TestNotNull( TEXT( "The camera cut of the shot is created" ), CameraCutSection ) )
    {
        return false;
    }
    CameraCutSection->SetRange( FramesToRange( 0, 24 ) );

    BoardHelpers::ResizeParentSequenceRecursively( Shot );

    const TRange<FFrameNumber> ShotRange = Shot->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The shot of 48 frames whose camera cut is shortened to 24 frames lasts 24 frames" ), UE::MovieScene::DiscreteExclusiveUpper( ShotRange ).Value, FramesToTicks( 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentGivesTheChildBoardDurationToTheParentSectionTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyGivesTheChildBoardDurationToTheParentSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentGivesTheChildBoardDurationToTheParentSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    UShotSequence* PrecedingShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    // The inner board gets its 48 frames before the root board plays it
    FTestSequences::AddSection( InnerBoard, Shot, 0, 48 );
    // The root board plays a shot on its frames [0, 24), then the inner board on its frames [24, 48): the first section of a board track is always put back at frame 0, the second one is not
    FTestSequences::AddSection( RootBoard, PrecedingShot, 0, 24 );
    const UMovieSceneSubSection* InnerBoardSection = FTestSequences::AddSection( RootBoard, InnerBoard, 24, 24 );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerBoardSection ) )
    {
        return false;
    }

    BoardHelpers::ResizeParentSequenceRecursively( InnerBoard );

    TestEqual( TEXT( "The section of the inner board starting at frame 24 keeps its start" ), InnerBoardSection->GetInclusiveStartFrame().Value, FramesToTicks( 24 ) );
    TestEqual( TEXT( "The section of 24 frames starting at frame 24 and playing an inner board of 48 frames ends at frame 72" ), InnerBoardSection->GetExclusiveEndFrame().Value, FramesToTicks( 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentGivesTheCameraCutDurationToTheParentSectionTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyGivesTheCameraCutDurationToTheParentSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentGivesTheCameraCutDurationToTheParentSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    // The shot gets its camera cut of 48 frames before the board plays it in a section of 24 frames
    if( !TestNotNull( TEXT( "The camera cut of the shot is created" ), AddBoardHelpersTestCameraCut( Shot, 48 ) ) )
    {
        return false;
    }
    const UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 24 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return false;
    }

    BoardHelpers::ResizeParentSequenceRecursively( Shot );

    TestEqual( TEXT( "The section of 24 frames playing a shot whose camera cut lasts 48 frames ends at frame 48" ), ShotSection->GetExclusiveEndFrame().Value, FramesToTicks( 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentConvertsTheChildDurationToOuterTimeTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyConvertsTheChildDurationToOuterTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentConvertsTheChildDurationToOuterTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    FTestSequences::AddSection( InnerBoard, Shot, 0, 48 );
    UMovieSceneSubSection* InnerBoardSection = FTestSequences::AddSection( RootBoard, InnerBoard, 0, 12 );
    if( !TestNotNull( TEXT( "The section of the inner board is created" ), InnerBoardSection ) )
    {
        return false;
    }
    // The inner board is played twice faster: its 48 frames are shown in 24 frames of the root board
    InnerBoardSection->Parameters.TimeScale = 2.0;

    BoardHelpers::ResizeParentSequenceRecursively( InnerBoard );

    TestEqual( TEXT( "The section of 12 frames playing twice faster an inner board of 48 frames ends at frame 24" ), InnerBoardSection->GetExclusiveEndFrame().Value, FramesToTicks( 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentMovesTheFollowingSectionsOfTheParentTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyMovesTheFollowingSectionsOfTheParent", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentMovesTheFollowingSectionsOfTheParentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* InnerShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    UShotSequence* FollowingShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    FTestSequences::AddSection( InnerBoard, InnerShot, 0, 48 );
    // The root board plays the inner board of 48 frames on its frames [0, 24), then a shot on its frames [24, 48)
    FTestSequences::AddSection( RootBoard, InnerBoard, 0, 24 );
    const UMovieSceneSubSection* FollowingSection = FTestSequences::AddSection( RootBoard, FollowingShot, 24, 24 );
    if( !TestNotNull( TEXT( "The section following the one of the inner board is created" ), FollowingSection ) )
    {
        return false;
    }

    BoardHelpers::ResizeParentSequenceRecursively( InnerBoard );

    TestEqual( TEXT( "The section following the one of the inner board, now ending at frame 48, starts at frame 48" ), FollowingSection->GetInclusiveStartFrame().Value, FramesToTicks( 48 ) );
    TestEqual( TEXT( "The section following the one of the inner board keeps its 24 frames and ends at frame 72" ), FollowingSection->GetExclusiveEndFrame().Value, FramesToTicks( 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentResizesTheParentBoardTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyResizesTheParentBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentResizesTheParentBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    // The root board lasts the 24 frames of its only section, which plays an inner board of 48 frames
    FTestSequences::AddSection( InnerBoard, Shot, 0, 48 );
    FTestSequences::AddSection( RootBoard, InnerBoard, 0, 24 );

    BoardHelpers::ResizeParentSequenceRecursively( InnerBoard );

    const TRange<FFrameNumber> RootRange = RootBoard->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The root board starts at frame 0" ), UE::MovieScene::DiscreteInclusiveLower( RootRange ).Value, 0 );
    TestEqual( TEXT( "The root board of 24 frames whose only section now lasts 48 frames lasts 48 frames" ), UE::MovieScene::DiscreteExclusiveUpper( RootRange ).Value, FramesToTicks( 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposBoardHelpersResizeParentReachesTheRootBoardTest, "Odyssey.Epos.Sequence.BoardHelpers.ResizeParentSequenceRecursivelyReachesTheRootBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposBoardHelpersResizeParentReachesTheRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* MiddleBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    // Built from the inner board to the root board, each level in a section shorter than the level it plays: 48, then 24, then 12 frames
    FTestSequences::AddSection( InnerBoard, Shot, 0, 48 );
    FTestSequences::AddSection( MiddleBoard, InnerBoard, 0, 24 );
    const UMovieSceneSubSection* MiddleBoardSection = FTestSequences::AddSection( RootBoard, MiddleBoard, 0, 12 );
    if( !TestNotNull( TEXT( "The section of the middle board is created" ), MiddleBoardSection ) )
    {
        return false;
    }

    BoardHelpers::ResizeParentSequenceRecursively( InnerBoard );

    TestEqual( TEXT( "The section of the root board, two levels above the inner board of 48 frames, ends at frame 48" ), MiddleBoardSection->GetExclusiveEndFrame().Value, FramesToTicks( 48 ) );
    TestEqual( TEXT( "The root board, two levels above the inner board of 48 frames, lasts 48 frames" ), UE::MovieScene::DiscreteExclusiveUpper( RootBoard->GetMovieScene()->GetPlaybackRange() ).Value, FramesToTicks( 48 ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
