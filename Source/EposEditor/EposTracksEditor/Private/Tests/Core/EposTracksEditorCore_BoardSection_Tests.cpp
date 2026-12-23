// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "LevelSequence.h"
#include "Math/Range.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "UObject/Package.h"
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
// - EPOS-BUG-024, EPOS-BUG-025, EPOS-BUG-026: the whole edit of SectionRange as a property (PreEditChange / PostEditChangeProperty);
// - EPOS-BUG-026 also: the end of a section, and so its duration, after its leading edge is dragged (only its start is asserted);
// - EPOS-BUG-031: GuessStartMoving when the sections of the track are not in time order, or when the other sections leave several holes;
// - EPOS-BUG-033: the visibility of the keys area of a locked section;
// - EPOS-BUG-037: the take added on load to a section playing something else than a real UShotSequence.
//
// Not tested either, as the result is not specified: the resize of a locked section or next to a locked section,
// and the upper limit of the leading edge (see the report of this file).

// Every range below is given in ticks: 1 displayed frame = 1000 ticks.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A board whose track holds consecutive sections of 24 frames, each one playing its own shot of 24 frames.
 *
 * With 3 shots, the sections are [0,24), [24,48) and [48,72) in displayed frames.
 * The sections are arranged on one row, whatever the settings of the user.
 */
struct FBoardSectionTestBoard
{
    explicit FBoardSectionTestBoard( int32 ShotCount )
        : ArrangeSectionsSetting( EArrangeSections::OnOneRow )
    {
        Board = Sequences.CreateBoard();
        for( int32 ShotIndex = 0; ShotIndex < ShotCount; ShotIndex++ )
        {
            UShotSequence* Shot = Sequences.CreateShot();
            Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 24 ) );
            Shots.Add( Shot );

            Sections.Add( Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, Shot, ShotIndex * 24, 24 ) ) );
        }
    }

    FBoardSectionTestBoard( const FBoardSectionTestBoard& ) = delete;
    FBoardSectionTestBoard& operator=( const FBoardSectionTestBoard& ) = delete;

    /** Return true if every section of the board is created. */
    bool IsValid() const
    {
        return !Sections.Contains( nullptr );
    }

    /** Return the board track, seen as the engine sees it. */
    UMovieSceneTrack* GetTrack() const
    {
        return FTestSequences::GetBoardTrack( Board );
    }

    /** The way to arrange the sections during the test. */
    FTestArrangeSectionsSetting ArrangeSectionsSetting;

    /** The owner of the board and of its shots. */
    FTestSequences Sequences;

    /** The board holding the sections. */
    UBoardSequence* Board = nullptr;

    /** The shots played by the sections, in time order. */
    TArray<UShotSequence*> Shots;

    /** The sections of the board, in time order. */
    TArray<UMovieSceneCinematicBoardSection*> Sections;
};

/** Message of the tests whose board is not created. */
static const TCHAR*
GetBoardSectionTestBoardNotCreatedMessage()
{
    return TEXT( "The sections of the board of the test are created" );
}

/**
 * Add a board section playing a sequence to a test board.
 *
 * @param Board             The board receiving the section.
 * @param Sequence          The sequence the new section plays.
 * @param StartFrame        The first displayed frame of the new section.
 * @param DurationInFrames  The duration of the new section, in displayed frames.
 * @return                  The new section, or null if it is not created.
 */
static UMovieSceneCinematicBoardSection*
AddBoardSectionTestSection( UBoardSequence* Board, UMovieSceneSequence* Sequence, int32 StartFrame, int32 DurationInFrames )
{
    return Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, Sequence, StartFrame, DurationInFrames ) );
}

/**
 * Create a level sequence: a sequence which is not an Epos sequence.
 *
 * @param Name  The name of the new sequence, or NAME_None for a unique one.
 * @return      The new sequence, transient.
 */
static ULevelSequence*
CreateBoardSectionTestLevelSequence( FName Name )
{
    ULevelSequence* LevelSequence = NewObject<ULevelSequence>( GetTransientPackage(), Name, RF_Transient );
    LevelSequence->Initialize();

    return LevelSequence;
}

/**
 * Drag the trailing edge of a board section to a frame, then tell its track, like one step of a resize in the Sequencer does.
 *
 * @param Section   The section to resize.
 * @param NewFrame  The displayed frame asked for the end of the section.
 * @param MoveType  Interactive during the drag, ValueSet for its last step.
 * @return          The answer of the track.
 */
static EMovieSceneSectionMovedResult
DragBoardSectionTestTrailingEdge( UMovieSceneCinematicBoardSection* Section, int32 NewFrame, EPropertyChangeType::Type MoveType )
{
    Section->StartResizing();
    Section->Resizing();
    Section->ResizeTrailingEdge( FrameToTick( NewFrame ) );

    UMovieSceneTrack* Track = Section->GetTypedOuter<UMovieSceneTrack>();

    return Track->OnSectionMoved( *Section, FMovieSceneSectionMovedParams( MoveType ) );
}

/**
 * Drag the leading edge of a board section to a frame, then tell its track, like one step of a resize in the Sequencer does.
 *
 * @param Section   The section to resize.
 * @param NewFrame  The displayed frame asked for the start of the section.
 * @param MoveType  Interactive during the drag, ValueSet for its last step.
 * @return          The answer of the track.
 */
static EMovieSceneSectionMovedResult
DragBoardSectionTestLeadingEdge( UMovieSceneCinematicBoardSection* Section, int32 NewFrame, EPropertyChangeType::Type MoveType )
{
    Section->StartResizing();
    Section->Resizing();
    Section->ResizeLeadingEdge( FrameToTick( NewFrame ) );

    UMovieSceneTrack* Track = Section->GetTypedOuter<UMovieSceneTrack>();

    return Track->OnSectionMoved( *Section, FMovieSceneSectionMovedParams( MoveType ) );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Takes

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionAddTakeStoresNewSequenceTest, "Odyssey.Epos.Tracks.BoardSection.AddTakeStoresNewSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionAddTakeStoresNewSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    UShotSequence* OtherShot = TestBoard.Sequences.CreateShot();

    Section->AddTake( FBoardSectionTake( OtherShot ) );

    const TArray<FBoardSectionTake> Takes = Section->GetTakes();
    if( TestEqual( TEXT( "A section created for a shot holds 2 takes after another shot is added as a take" ), Takes.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first take stays the shot the section was created for" ), Takes[0].GetSequence() == TestBoard.Shots[0] );
        TestTrue( TEXT( "The new take comes last" ), Takes[1].GetSequence() == OtherShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionAddTakeIgnoresTakeWithoutSequenceTest, "Odyssey.Epos.Tracks.BoardSection.AddTakeIgnoresTakeWithoutSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionAddTakeIgnoresTakeWithoutSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    Section->AddTake( FBoardSectionTake() );

    TestEqual( TEXT( "A take without sequence is not added to the single take of the section" ), Section->GetTakes().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionAddTakeIgnoresSequenceAlreadyStoredTest, "Odyssey.Epos.Tracks.BoardSection.AddTakeIgnoresSequenceAlreadyStored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionAddTakeIgnoresSequenceAlreadyStoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    Section->AddTake( FBoardSectionTake( TestBoard.Shots[0] ) );

    TestEqual( TEXT( "The shot which is already the single take of the section is not added a second time" ), Section->GetTakes().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionFindTakeReturnsTakeOfSequenceTest, "Odyssey.Epos.Tracks.BoardSection.FindTakeReturnsTakeOfSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionFindTakeReturnsTakeOfSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    UShotSequence* OtherShot = TestBoard.Sequences.CreateShot();
    Section->AddTake( FBoardSectionTake( OtherShot ) );

    const UMovieSceneSequence* SearchedSequence = OtherShot;
    const FBoardSectionTake* FoundTake = Section->FindTake( SearchedSequence );

    if( TestNotNull( TEXT( "The take of a shot added as the second take is found from the shot" ), FoundTake ) )
    {
        TestTrue( TEXT( "The take found is the one of the searched shot, not the first take" ), FoundTake->GetSequence() == OtherShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionFindTakeReturnsNothingForUnknownSequenceTest, "Odyssey.Epos.Tracks.BoardSection.FindTakeReturnsNothingForUnknownSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionFindTakeReturnsNothingForUnknownSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    UShotSequence* UnknownShot = TestBoard.Sequences.CreateShot();

    const UMovieSceneSequence* SearchedSequence = UnknownShot;
    const FBoardSectionTake* FoundTake = Section->FindTake( SearchedSequence );

    TestNull( TEXT( "No take is found for a shot which was never added as a take" ), FoundTake );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionFindTakeFindsTakeOfSameSequenceTest, "Odyssey.Epos.Tracks.BoardSection.FindTakeFindsTakeOfSameSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionFindTakeFindsTakeOfSameSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    UShotSequence* OtherShot = TestBoard.Sequences.CreateShot();
    Section->AddTake( FBoardSectionTake( OtherShot ) );

    const FBoardSectionTake SearchedTake( OtherShot );
    const FBoardSectionTake* FoundTake = Section->FindTake( SearchedTake );

    if( TestNotNull( TEXT( "The take stored for a shot is found from another take made of the same shot" ), FoundTake ) )
    {
        TestTrue( TEXT( "The take found is the one of the searched shot, not the first take" ), FoundTake->GetSequence() == OtherShot );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionPostLoadRemovesTakesOfInvalidSequencesTest, "Odyssey.Epos.Tracks.BoardSection.PostLoadRemovesTakesOfInvalidSequences", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionPostLoadRemovesTakesOfInvalidSequencesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    UShotSequence* DestroyedShot = TestBoard.Sequences.CreateShot();
    Section->AddTake( FBoardSectionTake( DestroyedShot ) );
    DestroyedShot->MarkAsGarbage();

    Section->PostLoad();

    const TArray<FBoardSectionTake> Takes = Section->GetTakes();
    if( TestEqual( TEXT( "Of the 2 takes of the section, the one whose shot is destroyed is removed on load" ), Takes.Num(), 1 ) )
    {
        TestTrue( TEXT( "The take left is the one of the shot still valid" ), Takes[0].GetSequence() == TestBoard.Shots[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionPostLoadAddsShotOfSectionWithoutTakeTest, "Odyssey.Epos.Tracks.BoardSection.PostLoadAddsShotOfSectionWithoutTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionPostLoadAddsShotOfSectionWithoutTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // A section saved before the takes existed: it plays a shot and stores no take
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneTrack* Track = FTestSequences::GetBoardTrack( Board );
    UMovieSceneCinematicBoardSection* Section = Cast<UMovieSceneCinematicBoardSection>( Track->CreateNewSection() );
    if( !TestNotNull( TEXT( "The board track creates a board section" ), Section ) )
        return true;
    Section->SetSequence( Shot );

    Section->PostLoad();

    const TArray<FBoardSectionTake> Takes = Section->GetTakes();
    if( TestEqual( TEXT( "A section playing a shot and storing no take gets 1 take on load" ), Takes.Num(), 1 ) )
    {
        TestTrue( TEXT( "The take added on load is the shot the section plays" ), Takes[0].GetSequence() == Shot );
    }

    return true;
}

//---
// Display name

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionDisplayNameFallsBackToSequenceNameTest, "Odyssey.Epos.Tracks.BoardSection.DisplayNameFallsBackToSequenceName", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionDisplayNameFallsBackToSequenceNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // A level sequence is displayed with its object name: the expected name does not depend on the naming convention of the user
    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    ULevelSequence* LevelSequence = CreateBoardSectionTestLevelSequence( TEXT( "BoardSectionTestSequenceName" ) );
    UMovieSceneCinematicBoardSection* Section = AddBoardSectionTestSection( Board, LevelSequence, 0, 24 );
    if( !TestNotNull( GetBoardSectionTestBoardNotCreatedMessage(), Section ) )
        return true;

    TestEqual( TEXT( "A section which was never named is displayed with the name of the sequence it plays" ), Section->GetBoardDisplayName(), FString( TEXT( "BoardSectionTestSequenceName" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionDisplayNameIsNameGivenToSectionTest, "Odyssey.Epos.Tracks.BoardSection.DisplayNameIsNameGivenToSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionDisplayNameIsNameGivenToSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    Section->SetBoardDisplayName( FString( TEXT( "Opening" ) ) );

    TestEqual( TEXT( "A named section is displayed with its own name instead of the name of its sequence" ), Section->GetBoardDisplayName(), FString( TEXT( "Opening" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLockedSectionKeepsDisplayNameTest, "Odyssey.Epos.Tracks.BoardSection.LockedSectionKeepsDisplayName", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLockedSectionKeepsDisplayNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    Section->SetBoardDisplayName( FString( TEXT( "Opening" ) ) );
    Section->SetIsLocked( true );

    Section->SetBoardDisplayName( FString( TEXT( "Ending" ) ) );

    TestEqual( TEXT( "A locked section keeps the name it had before it was locked" ), Section->GetBoardDisplayName(), FString( TEXT( "Opening" ) ) );

    return true;
}

//---
// Visibility of the keys area of the animations

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionKeysAreaIsVisibleByDefaultTest, "Odyssey.Epos.Tracks.BoardSection.KeysAreaIsVisibleByDefault", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionKeysAreaIsVisibleByDefaultTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    const UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    TestTrue( TEXT( "The keys area of an animation the section never heard of is visible" ), Section->IsAnimationKeysAreaVisible( FGuid::NewGuid() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionToggleHidesVisibleKeysAreaTest, "Odyssey.Epos.Tracks.BoardSection.ToggleHidesVisibleKeysArea", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionToggleHidesVisibleKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    const FGuid AnimationBinding = FGuid::NewGuid();

    Section->ToggleAnimationKeysAreaVisibility( AnimationBinding );

    TestFalse( TEXT( "The keys area of an animation, visible by default, is hidden once toggled" ), Section->IsAnimationKeysAreaVisible( AnimationBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionToggleShowsHiddenKeysAreaTest, "Odyssey.Epos.Tracks.BoardSection.ToggleShowsHiddenKeysArea", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionToggleShowsHiddenKeysAreaTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    const FGuid AnimationBinding = FGuid::NewGuid();
    Section->SetAnimationKeysAreaVisibility( AnimationBinding, false );

    Section->ToggleAnimationKeysAreaVisibility( AnimationBinding );

    TestTrue( TEXT( "The hidden keys area of an animation is visible once toggled" ), Section->IsAnimationKeysAreaVisible( AnimationBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionKeysAreaVisibilityIsPerAnimationTest, "Odyssey.Epos.Tracks.BoardSection.KeysAreaVisibilityIsPerAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionKeysAreaVisibilityIsPerAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    const FGuid HiddenAnimationBinding = FGuid::NewGuid();
    const FGuid OtherAnimationBinding = FGuid::NewGuid();

    Section->SetAnimationKeysAreaVisibility( HiddenAnimationBinding, false );

    TestTrue( TEXT( "Hiding the keys area of an animation leaves the keys area of another animation visible" ), Section->IsAnimationKeysAreaVisible( OtherAnimationBinding ) );

    return true;
}

//---
// State of a resize

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeStartsWithFirstStepTest, "Odyssey.Epos.Tracks.BoardSection.ResizeStartsWithFirstStep", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeStartsWithFirstStepTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    Section->StartResizing();
    TestFalse( TEXT( "A section whose resize is started but which received no step yet is not resizing" ), Section->IsResizing() );

    Section->Resizing();
    TestTrue( TEXT( "A section is resizing from the first step of a started resize" ), Section->IsResizing() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeStepWithoutStartIsIgnoredTest, "Odyssey.Epos.Tracks.BoardSection.ResizeStepWithoutStartIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeStepWithoutStartIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    Section->Resizing();

    TestFalse( TEXT( "A resize step on a section whose resize was never started does not make it resizing" ), Section->IsResizing() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionStopResizingClearsResizeStateTest, "Odyssey.Epos.Tracks.BoardSection.StopResizingClearsResizeState", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionStopResizingClearsResizeStateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    Section->StartResizing();
    Section->Resizing();
    Section->ResizeTrailingEdge( FrameToTick( 36 ) );
    if( !TestTrue( TEXT( "The section is resizing by its trailing edge before the stop" ), Section->IsResizingTrailing() ) )
        return true;

    Section->StopResizing();

    TestFalse( TEXT( "A section is no more resizing once its resize is stopped" ), Section->IsResizing() );
    TestFalse( TEXT( "A section whose trailing edge was resized is no more resizing by its trailing edge once its resize is stopped" ), Section->IsResizingTrailing() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionStartResizingForgetsEdgeOfPreviousResizeTest, "Odyssey.Epos.Tracks.BoardSection.StartResizingForgetsEdgeOfPreviousResize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionStartResizingForgetsEdgeOfPreviousResizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // A first resize which is never stopped
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    Section->StartResizing();
    Section->Resizing();
    Section->ResizeTrailingEdge( FrameToTick( 36 ) );
    if( !TestTrue( TEXT( "The first resize is a resize of the trailing edge" ), Section->IsResizingTrailing() ) )
        return true;

    Section->StartResizing();

    TestFalse( TEXT( "A new resize does not start as a resize of the trailing edge because the previous one was" ), Section->IsResizingTrailing() );

    return true;
}

//---
// Resize of the trailing edge

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeTrailingEdgeMovesEndToFrameTest, "Odyssey.Epos.Tracks.BoardSection.ResizeTrailingEdgeMovesEndToFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeTrailingEdgeMovesEndToFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section: frames [24,48)
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->StartResizing();
    Section->Resizing();

    Section->ResizeTrailingEdge( FrameToTick( 60 ) );

    TestEqual( TEXT( "The section still starts at frame 24 after its trailing edge is dragged" ), Section->GetInclusiveStartFrame().Value, 24000 );
    TestEqual( TEXT( "The section ends at frame 60, where its trailing edge is dragged" ), Section->GetExclusiveEndFrame().Value, 60000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeTrailingEdgeIsReportedAsTrailingTest, "Odyssey.Epos.Tracks.BoardSection.ResizeTrailingEdgeIsReportedAsTrailing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeTrailingEdgeIsReportedAsTrailingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->StartResizing();
    Section->Resizing();

    Section->ResizeTrailingEdge( FrameToTick( 60 ) );

    TestTrue( TEXT( "A section whose trailing edge is dragged is resizing by its trailing edge" ), Section->IsResizingTrailing() );
    TestFalse( TEXT( "A section whose trailing edge is dragged is not resizing by its leading edge" ), Section->IsResizingLeading() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeTrailingEdgeKeepsOneDisplayedFrameTest, "Odyssey.Epos.Tracks.BoardSection.ResizeTrailingEdgeKeepsOneDisplayedFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeTrailingEdgeKeepsOneDisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section: frames [24,48)
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->StartResizing();
    Section->Resizing();

    Section->ResizeTrailingEdge( FrameToTick( 10 ) );

    TestEqual( TEXT( "A trailing edge dragged before the start of its section stops 1 displayed frame (1000 ticks) after the start, at frame 25" ), Section->GetExclusiveEndFrame().Value, 25000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionTrailingEdgeIsFixedWhenSequenceIsNotResizableTest, "Odyssey.Epos.Tracks.BoardSection.TrailingEdgeIsFixedWhenSequenceIsNotResizable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionTrailingEdgeIsFixedWhenSequenceIsNotResizableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // A board holding a section is not resizable
    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard();
    UBoardSequence* InnerBoard = Sequences.CreateBoard();
    FTestSequences::AddSection( InnerBoard, Sequences.CreateShot(), 0, 24 );
    UMovieSceneCinematicBoardSection* Section = AddBoardSectionTestSection( RootBoard, InnerBoard, 0, 24 );
    if( !TestNotNull( GetBoardSectionTestBoardNotCreatedMessage(), Section ) )
        return true;

    Section->StartResizing();
    Section->Resizing();
    Section->ResizeTrailingEdge( FrameToTick( 48 ) );

    TestFalse( TEXT( "A section playing a board which holds a section does not resize by its trailing edge" ), Section->IsResizingTrailing() );
    TestEqual( TEXT( "A section playing a board which holds a section still ends at frame 24 after its trailing edge is dragged" ), Section->GetExclusiveEndFrame().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionTrailingEdgeMovesWhenSequenceIsNotEposTest, "Odyssey.Epos.Tracks.BoardSection.TrailingEdgeMovesWhenSequenceIsNotEpos", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionTrailingEdgeMovesWhenSequenceIsNotEposTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    ULevelSequence* LevelSequence = CreateBoardSectionTestLevelSequence( NAME_None );
    UMovieSceneCinematicBoardSection* Section = AddBoardSectionTestSection( Board, LevelSequence, 0, 24 );
    if( !TestNotNull( GetBoardSectionTestBoardNotCreatedMessage(), Section ) )
        return true;

    Section->StartResizing();
    Section->Resizing();
    Section->ResizeTrailingEdge( FrameToTick( 48 ) );

    TestEqual( TEXT( "A section playing a level sequence, which cannot tell if it is resizable, ends at frame 48 where its trailing edge is dragged" ), Section->GetExclusiveEndFrame().Value, 48000 );

    return true;
}

//---
// Resize of the leading edge

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeLeadingEdgeMovesStartToFrameTest, "Odyssey.Epos.Tracks.BoardSection.ResizeLeadingEdgeMovesStartToFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeLeadingEdgeMovesStartToFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section: frames [24,48). Its leading edge is the limit with the previous section
    // The end of the section after the drag is not asserted: EPOS-BUG-026
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->StartResizing();
    Section->Resizing();

    Section->ResizeLeadingEdge( FrameToTick( 36 ) );

    TestEqual( TEXT( "The section starts at frame 36, where its leading edge is dragged" ), Section->GetInclusiveStartFrame().Value, 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeLeadingEdgeIsReportedAsLeadingTest, "Odyssey.Epos.Tracks.BoardSection.ResizeLeadingEdgeIsReportedAsLeading", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeLeadingEdgeIsReportedAsLeadingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->StartResizing();
    Section->Resizing();

    Section->ResizeLeadingEdge( FrameToTick( 36 ) );

    TestTrue( TEXT( "A section whose leading edge is dragged is resizing by its leading edge" ), Section->IsResizingLeading() );
    TestFalse( TEXT( "A section whose leading edge is dragged is not resizing by its trailing edge" ), Section->IsResizingTrailing() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionResizeLeadingEdgeLeavesOneDisplayedFrameToPreviousSectionTest, "Odyssey.Epos.Tracks.BoardSection.ResizeLeadingEdgeLeavesOneDisplayedFrameToPreviousSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionResizeLeadingEdgeLeavesOneDisplayedFrameToPreviousSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section: frames [24,48), after a section starting at frame 0
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->StartResizing();
    Section->Resizing();

    Section->ResizeLeadingEdge( FrameToTick( 0 ) );

    TestEqual( TEXT( "A leading edge dragged to the start of the previous section stops 1 displayed frame (1000 ticks) after that start, at frame 1" ), Section->GetInclusiveStartFrame().Value, 1000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLeadingEdgeOfFirstSectionIsFixedTest, "Odyssey.Epos.Tracks.BoardSection.LeadingEdgeOfFirstSectionIsFixed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLeadingEdgeOfFirstSectionIsFixedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    Section->StartResizing();
    Section->Resizing();

    Section->ResizeLeadingEdge( FrameToTick( 6 ) );

    TestFalse( TEXT( "The first section of a board, which has no previous section to resize, does not resize by its leading edge" ), Section->IsResizingLeading() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLeadingEdgeIsFixedWhenPreviousSequenceIsNotResizableTest, "Odyssey.Epos.Tracks.BoardSection.LeadingEdgeIsFixedWhenPreviousSequenceIsNotResizable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLeadingEdgeIsFixedWhenPreviousSequenceIsNotResizableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // A board holding a section is not resizable: the section playing it comes first, then the section of a shot
    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard();
    UBoardSequence* InnerBoard = Sequences.CreateBoard();
    FTestSequences::AddSection( InnerBoard, Sequences.CreateShot(), 0, 24 );
    FTestSequences::AddSection( RootBoard, InnerBoard, 0, 24 );
    UMovieSceneCinematicBoardSection* Section = AddBoardSectionTestSection( RootBoard, Sequences.CreateShot(), 24, 24 );
    if( !TestNotNull( GetBoardSectionTestBoardNotCreatedMessage(), Section ) )
        return true;

    Section->StartResizing();
    Section->Resizing();
    Section->ResizeLeadingEdge( FrameToTick( 36 ) );

    TestFalse( TEXT( "A section which follows a section playing a board which holds a section does not resize by its leading edge" ), Section->IsResizingLeading() );
    TestEqual( TEXT( "A section which follows a section playing a board which holds a section still starts at frame 24 after its leading edge is dragged" ), Section->GetInclusiveStartFrame().Value, 24000 );

    return true;
}

//---
// Resize told to the track

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionTrailingResizeShiftsFollowingSectionTest, "Odyssey.Epos.Tracks.BoardSection.TrailingResizeShiftsFollowingSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionTrailingResizeShiftsFollowingSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section goes from [24,48) to [24,60)
    DragBoardSectionTestTrailingEdge( TestBoard.Sections[1], 60, EPropertyChangeType::Interactive );

    const UMovieSceneCinematicBoardSection* FollowingSection = TestBoard.Sections[2];
    TestEqual( TEXT( "The section [48,72) following a section whose end goes from frame 48 to 60 starts at frame 60" ), FollowingSection->GetInclusiveStartFrame().Value, 60000 );
    TestEqual( TEXT( "The section [48,72) following a section whose end goes from frame 48 to 60 ends at frame 84" ), FollowingSection->GetExclusiveEndFrame().Value, 84000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLeadingResizeMovesEndOfPreviousSectionTest, "Odyssey.Epos.Tracks.BoardSection.LeadingResizeMovesEndOfPreviousSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLeadingResizeMovesEndOfPreviousSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section goes from [24,48) to [36,60)
    DragBoardSectionTestLeadingEdge( TestBoard.Sections[1], 36, EPropertyChangeType::Interactive );

    const UMovieSceneCinematicBoardSection* PreviousSection = TestBoard.Sections[0];
    TestEqual( TEXT( "The section [0,24) preceding a section whose start goes from frame 24 to 36 still starts at frame 0" ), PreviousSection->GetInclusiveStartFrame().Value, 0 );
    TestEqual( TEXT( "The section [0,24) preceding a section whose start goes from frame 24 to 36 ends at frame 36" ), PreviousSection->GetExclusiveEndFrame().Value, 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionInteractiveResizeStepReportsNoSectionChangeTest, "Odyssey.Epos.Tracks.BoardSection.InteractiveResizeStepReportsNoSectionChange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionInteractiveResizeStepReportsNoSectionChangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    const EMovieSceneSectionMovedResult Result = DragBoardSectionTestTrailingEdge( TestBoard.Sections[1], 60, EPropertyChangeType::Interactive );

    TestTrue( TEXT( "The track asks for no refresh of the sections during an interactive step of a resize" ), Result == EMovieSceneSectionMovedResult::None );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionInteractiveResizeStepKeepsSequenceDurationTest, "Odyssey.Epos.Tracks.BoardSection.InteractiveResizeStepKeepsSequenceDuration", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionInteractiveResizeStepKeepsSequenceDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section goes from [24,48) to [24,60)
    DragBoardSectionTestTrailingEdge( TestBoard.Sections[1], 60, EPropertyChangeType::Interactive );

    const TRange<FFrameNumber> ShotPlaybackRange = TestBoard.Shots[1]->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The shot of 24 frames played by a section still lasts 24 frames during an interactive step of the resize of the section" ), ShotPlaybackRange.GetUpperBoundValue().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLastResizeStepReportsSectionsChangedTest, "Odyssey.Epos.Tracks.BoardSection.LastResizeStepReportsSectionsChanged", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLastResizeStepReportsSectionsChangedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    const EMovieSceneSectionMovedResult Result = DragBoardSectionTestTrailingEdge( TestBoard.Sections[1], 60, EPropertyChangeType::ValueSet );

    TestTrue( TEXT( "The track asks for a refresh of the sections at the last step of a resize" ), Result == EMovieSceneSectionMovedResult::SectionsChanged );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLastResizeStepStopsResizeTest, "Odyssey.Epos.Tracks.BoardSection.LastResizeStepStopsResize", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLastResizeStepStopsResizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];

    DragBoardSectionTestTrailingEdge( Section, 60, EPropertyChangeType::ValueSet );

    TestFalse( TEXT( "A section is no more resizing after the last step of its resize is told to its track" ), Section->IsResizing() );
    TestFalse( TEXT( "A section is no more resizing by its trailing edge after the last step of its resize is told to its track" ), Section->IsResizingTrailing() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLastTrailingResizeStepResizesSequenceOfSectionTest, "Odyssey.Epos.Tracks.BoardSection.LastTrailingResizeStepResizesSequenceOfSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLastTrailingResizeStepResizesSequenceOfSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section goes from [24,48) to [24,60): 36 frames
    DragBoardSectionTestTrailingEdge( TestBoard.Sections[1], 60, EPropertyChangeType::ValueSet );

    const TRange<FFrameNumber> ShotPlaybackRange = TestBoard.Shots[1]->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The shot played by a section resized to 36 frames by its trailing edge still starts at frame 0" ), ShotPlaybackRange.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "The shot played by a section resized to 36 frames by its trailing edge lasts 36 frames" ), ShotPlaybackRange.GetUpperBoundValue().Value, 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionLastLeadingResizeStepResizesSequenceOfPreviousSectionTest, "Odyssey.Epos.Tracks.BoardSection.LastLeadingResizeStepResizesSequenceOfPreviousSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionLastLeadingResizeStepResizesSequenceOfPreviousSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The start of the middle section goes from frame 24 to 36: the previous section goes from [0,24) to [0,36)
    // The duration of the shot played by the dragged section is not asserted: EPOS-BUG-026
    DragBoardSectionTestLeadingEdge( TestBoard.Sections[1], 36, EPropertyChangeType::ValueSet );

    const TRange<FFrameNumber> PreviousShotPlaybackRange = TestBoard.Shots[0]->GetMovieScene()->GetPlaybackRange();
    TestEqual( TEXT( "The shot played by the section preceding a section whose leading edge is dragged 12 frames later lasts 36 frames" ), PreviousShotPlaybackRange.GetUpperBoundValue().Value, 36000 );

    return true;
}

//---
// State of a move

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionMoveStartsWithFirstStepTest, "Odyssey.Epos.Tracks.BoardSection.MoveStartsWithFirstStep", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionMoveStartsWithFirstStepTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    Section->StartMoving();
    TestFalse( TEXT( "A section whose move is started but which received no step yet is not moving" ), Section->IsMoving() );

    Section->Moving();
    TestTrue( TEXT( "A section is moving from the first step of a started move" ), Section->IsMoving() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionMoveStepWithoutStartIsIgnoredTest, "Odyssey.Epos.Tracks.BoardSection.MoveStepWithoutStartIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionMoveStepWithoutStartIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];

    Section->Moving();

    TestFalse( TEXT( "A move step on a section whose move was never started does not make it moving" ), Section->IsMoving() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionStopMovingEndsMoveTest, "Odyssey.Epos.Tracks.BoardSection.StopMovingEndsMove", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionStopMovingEndsMoveTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    Section->StartMoving();
    Section->Moving();

    Section->StopMoving();

    TestFalse( TEXT( "A section is no more moving once its move is stopped" ), Section->IsMoving() );

    return true;
}

//---
// Place a moved section comes from

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionGuessStartMovingOfOnlySectionGivesItsSizeFromZeroTest, "Odyssey.Epos.Tracks.BoardSection.GuessStartMovingOfOnlySectionGivesItsSizeFromZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionGuessStartMovingOfOnlySectionGivesItsSizeFromZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 1 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The only section, already dragged by the Sequencer from [0,24) to [10,34)
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    Section->MoveSection( FrameToTick( 10 ) );

    TRange<FFrameNumber> OriginRange = TRange<FFrameNumber>::Empty();
    const bool bIsStarted = Section->GuessStartMoving( OriginRange );

    TestTrue( TEXT( "The move of the only section of a board, not moving yet, is started" ), bIsStarted );
    TestEqual( TEXT( "The place the only section of a board comes from starts at frame 0" ), OriginRange.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "The place the only section of a board comes from has the 24 frames of the section" ), OriginRange.GetUpperBoundValue().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionGuessStartMovingOfMiddleSectionGivesHoleItLeftTest, "Odyssey.Epos.Tracks.BoardSection.GuessStartMovingOfMiddleSectionGivesHoleItLeft", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionGuessStartMovingOfMiddleSectionGivesHoleItLeftTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The middle section, already dragged by the Sequencer from [24,48) to [30,54): the other sections are [0,24) and [48,72)
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->MoveSection( FrameToTick( 6 ) );

    TRange<FFrameNumber> OriginRange = TRange<FFrameNumber>::Empty();
    const bool bIsStarted = Section->GuessStartMoving( OriginRange );

    TestTrue( TEXT( "The move of the middle section of a board, not moving yet, is started" ), bIsStarted );
    TestEqual( TEXT( "The place the middle section comes from starts at frame 24, where the previous section ends" ), OriginRange.GetLowerBoundValue().Value, 24000 );
    TestEqual( TEXT( "The place the middle section comes from ends at frame 48, where the next section starts" ), OriginRange.GetUpperBoundValue().Value, 48000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionGuessStartMovingOfFirstSectionGivesSpaceBeforeOthersTest, "Odyssey.Epos.Tracks.BoardSection.GuessStartMovingOfFirstSectionGivesSpaceBeforeOthers", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionGuessStartMovingOfFirstSectionGivesSpaceBeforeOthersTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The first section, already dragged by the Sequencer from [0,24) to [6,30): the other sections are [24,48) and [48,72)
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[0];
    Section->MoveSection( FrameToTick( 6 ) );

    TRange<FFrameNumber> OriginRange = TRange<FFrameNumber>::Empty();
    const bool bIsStarted = Section->GuessStartMoving( OriginRange );

    TestTrue( TEXT( "The move of the first section of a board, not moving yet, is started" ), bIsStarted );
    TestEqual( TEXT( "The place the first section comes from starts at frame 0" ), OriginRange.GetLowerBoundValue().Value, 0 );
    TestEqual( TEXT( "The place the first section comes from ends at frame 24, where the first of the other sections starts" ), OriginRange.GetUpperBoundValue().Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionGuessStartMovingOfLastSectionGivesSpaceAfterOthersTest, "Odyssey.Epos.Tracks.BoardSection.GuessStartMovingOfLastSectionGivesSpaceAfterOthers", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionGuessStartMovingOfLastSectionGivesSpaceAfterOthersTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    // The last section, already dragged by the Sequencer from [48,72) to [42,66): the other sections are [0,24) and [24,48)
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[2];
    Section->MoveSection( FrameToTick( -6 ) );

    TRange<FFrameNumber> OriginRange = TRange<FFrameNumber>::Empty();
    const bool bIsStarted = Section->GuessStartMoving( OriginRange );

    TestTrue( TEXT( "The move of the last section of a board, not moving yet, is started" ), bIsStarted );
    TestEqual( TEXT( "The place the last section comes from starts at frame 48, where the last of the other sections ends" ), OriginRange.GetLowerBoundValue().Value, 48000 );
    TestEqual( TEXT( "The place the last section comes from has the 24 frames of the section and ends at frame 72" ), OriginRange.GetUpperBoundValue().Value, 72000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksBoardSectionGuessStartMovingIsRefusedWhileMovingTest, "Odyssey.Epos.Tracks.BoardSection.GuessStartMovingIsRefusedWhileMoving", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksBoardSectionGuessStartMovingIsRefusedWhileMovingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardSectionTestBoard TestBoard( 3 );
    if( !TestTrue( GetBoardSectionTestBoardNotCreatedMessage(), TestBoard.IsValid() ) )
        return true;

    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    Section->StartMoving();
    Section->Moving();

    TRange<FFrameNumber> OriginRange = TRange<FFrameNumber>::Empty();
    const bool bIsStarted = Section->GuessStartMoving( OriginRange );

    TestFalse( TEXT( "The move of a section which is already moving is not started again" ), bIsStarted );
    TestTrue( TEXT( "The place a section comes from is not given again while the section is moving" ), OriginRange.IsEmpty() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
