// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the row of the board track in the outliner of the
// Sequencer, like the user does with the mouse: its 'Shot/Board'
// button and the menu of this button, its lock button.
//
// Unlike the other tests of the Epos tracks editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Widgets/SWidget.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/CinematicBoardTrackEditor.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorDrivenTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Return the lock button of the row of the board track of a board in the outliner of a driven Sequencer, or null. */
static TSharedPtr<SWidget>
FindBoardOutlinerLockButton( const FDrivenTestSequencer& Driven, const UBoardSequence& Board )
{
    const TSharedPtr<SWidget> BoardTrackRow = FindOutlinerRowOfTrack( *Driven.GetSequencer(), *FTestSequences::GetBoardTrack( &Board ) );

    return BoardTrackRow.IsValid() ? FindWidgetById( BoardTrackRow.ToSharedRef(), FCinematicBoardTrackEditor::FSlateDriverId::LockButton ) : nullptr;
}

/** Return the number of widgets with an id in the window of a driven Sequencer, shown or not. */
static int32
CountBoardOutlinerWidgetsById( const FDrivenTestSequencer& Driven, FName Id )
{
    int32 WidgetCount = 0;
    if( Driven.Window.IsValid() )
    {
        FindWidget( Driven.Window.ToSharedRef(), [&WidgetCount, Id]( const TSharedRef<SWidget>& Widget )
        {
            if( HasWidgetId( Widget, Id ) )
            {
                ++WidgetCount;
            }

            // Every widget is visited
            return false;
        } );
    }

    return WidgetCount;
}

/**
 * Click with the right button of the mouse on the row of the board
 * track of a board in the outliner of a driven Sequencer: the context
 * menu of the row is opened on a next tick.
 *
 * @param Test  Test doing the click: it fails if the row is not found, or not shown.
 * @return      True if the click is done.
 */
static bool
RightClickOnBoardOutlinerRow( FAutomationTestBase& Test, const FDrivenTestSequencer& Driven, const UBoardSequence& Board )
{
    const TSharedPtr<SWidget> BoardTrackRow = FindOutlinerRowOfTrack( *Driven.GetSequencer(), *FTestSequences::GetBoardTrack( &Board ) );
    // The left of the row, on its label: away from its buttons
    FVector2D RowPoint;
    if( !Test.TestTrue( TEXT( "The row of the board track is found" ), BoardTrackRow.IsValid() ) || !Test.TestTrue( TEXT( "The row of the board track is shown" ), GetWidgetPointOnScreen( BoardTrackRow.ToSharedRef(), FVector2f( 0.2f, 0.5f ), RowPoint ) ) )
        return false;

    SimulateClickWith( RowPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );

    return true;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardOutlinerAddButtonMenuListsNewShotThenNewBoardTest, "Odyssey.Epos.TracksEditor.Driven.BoardOutliner.AddButtonMenuListsNewShotThenNewBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardOutlinerAddButtonMenuListsNewShotThenNewBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        const TSharedPtr<SWidget> AddButton = FindSequencerWidgetById( *Driven, FCinematicBoardTrackEditor::FSlateDriverId::AddButton );
        Steps->bIsGestureDone = ClickOnWidget( *this, AddButton, TEXT( "The 'Shot/Board' button of the board track" ) );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The labels of the commands NewSectionWithShotAtCurrentFrame and NewSectionWithBoardAtCurrentFrame, in this order
            const TArray<FString> MenuTexts = GetMenuTexts();
            if( TestEqual( TEXT( "The menu of the 'Shot/Board' button has two entries" ), MenuTexts.Num(), 2 ) )
            {
                TestEqual( TEXT( "The first entry of the menu of the 'Shot/Board' button creates a shot" ), MenuTexts[0], FString( TEXT( "New Shot" ) ) );
                TestEqual( TEXT( "The second entry of the menu of the 'Shot/Board' button creates a board" ), MenuTexts[1], FString( TEXT( "New Board" ) ) );
            }
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardOutlinerClickOnLockButtonLocksTheViewportToTheBoardsTest, "Odyssey.Epos.TracksEditor.Driven.BoardOutliner.ClickOnLockButtonLocksTheViewportToTheBoards", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardOutlinerClickOnLockButtonLocksTheViewportToTheBoardsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    // A board without section: the lock changes no viewport of the editor
    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    Driven->GetSequencer()->SetPerspectiveViewportCameraCutEnabled( false );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Board]()
    {
        if( ClickOnWidget( *this, FindBoardOutlinerLockButton( *Driven, *Board ), TEXT( "The lock button of the board track" ) ) )
        {
            TestTrue( TEXT( "The Sequencer cuts the perspective viewports to its cameras once the lock button of the board track is clicked" ), Driven->GetSequencer()->IsPerspectiveViewportCameraCutEnabled() );
        }

        Driven->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardOutlinerClickOnLockButtonOfLockedViewportUnlocksTheViewportTest, "Odyssey.Epos.TracksEditor.Driven.BoardOutliner.ClickOnLockButtonOfLockedViewportUnlocksTheViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardOutlinerClickOnLockButtonOfLockedViewportUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    // A board without section: the lock changes no viewport of the editor
    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    Driven->GetSequencer()->SetPerspectiveViewportCameraCutEnabled( true );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Board]()
    {
        // The button reads the state of the Sequencer: checked, a click unchecks it
        if( ClickOnWidget( *this, FindBoardOutlinerLockButton( *Driven, *Board ), TEXT( "The lock button of the board track" ) ) )
        {
            TestFalse( TEXT( "The Sequencer does not cut the perspective viewports to its cameras anymore once the lock button of the board track of a locked viewport is clicked" ), Driven->GetSequencer()->IsPerspectiveViewportCameraCutEnabled() );
        }

        Driven->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardOutlinerLockButtonIsNotRepeatedOnTheRowsOfATwoRowBoardTrackTest, "Odyssey.Epos.TracksEditor.Driven.BoardOutliner.LockButtonIsNotRepeatedOnTheRowsOfATwoRowBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardOutlinerLockButtonIsNotRepeatedOnTheRowsOfATwoRowBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const FTestArrangeSectionsSetting ArrangeSections( EArrangeSections::OnTwoRowsShifted );
    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    UShotSequence* FirstShot = Driven->Sequences.CreateShot();
    FirstShot->Resize( FramesToTicks( 48 ) );
    UShotSequence* SecondShot = Driven->Sequences.CreateShot();
    SecondShot->Resize( FramesToTicks( 48 ) );
    // On two shifted rows, the first section is on the row 0 and the second one on the row 1
    const UMovieSceneSubSection* FirstSection = FTestSequences::AddSection( Board, FirstShot, 0, 48 );
    const UMovieSceneSubSection* SecondSection = FTestSequences::AddSection( Board, SecondShot, 48, 48 );
    if( !TestNotNull( TEXT( "The section of the first shot is created" ), FirstSection ) || !TestNotNull( TEXT( "The section of the second shot is created" ), SecondSection ) || !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven]()
    {
        // The outliner shows the row of the track and, under it, one row for each of its two rows of sections: each of the three has a 'Shot/Board' button
        if( TestEqual( TEXT( "The outliner of a board track on two rows has the 'Shot/Board' buttons of the track and of its two rows" ), CountBoardOutlinerWidgetsById( *Driven, FCinematicBoardTrackEditor::FSlateDriverId::AddButton ), 3 ) )
        {
            TestEqual( TEXT( "The outliner of a board track on two rows has the lock button of the track only" ), CountBoardOutlinerWidgetsById( *Driven, FCinematicBoardTrackEditor::FSlateDriverId::LockButton ), 1 );
        }

        Driven->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardOutlinerArrangeSectionsSubMenuListsItsThreeCommandsTest, "Odyssey.Epos.TracksEditor.Driven.BoardOutliner.ArrangeSectionsSubMenuListsItsThreeCommands", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardOutlinerArrangeSectionsSubMenuListsItsThreeCommandsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Board]()
    {
        Steps->bIsGestureDone = RightClickOnBoardOutlinerRow( *this, *Driven, *Board );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Arrange Sections" ) );
        }
    }, GestureDelay ) );

    // The sub-menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The labels of the commands ArrangeShotsManually, ArrangeShotsOnOneRow and ArrangeShotsOnTwoRows, in this order: the sub-menu is the last opened menu, so its texts are the last ones
            const TArray<FString> MenuTexts = GetMenuTexts();
            const int32 FirstCommandIndex = MenuTexts.IndexOfByKey( FString( TEXT( "Arrange Shots Manually" ) ) );
            if( TestTrue( TEXT( "The sub-menu 'Arrange Sections' has the entry arranging the shots manually" ), FirstCommandIndex != INDEX_NONE ) && TestEqual( TEXT( "The sub-menu 'Arrange Sections' has three entries" ), MenuTexts.Num() - FirstCommandIndex, 3 ) )
            {
                TestEqual( TEXT( "The second entry of the sub-menu 'Arrange Sections' arranges the shots on one row" ), MenuTexts[FirstCommandIndex + 1], FString( TEXT( "Arrange Shots On One Row" ) ) );
                TestEqual( TEXT( "The third entry of the sub-menu 'Arrange Sections' arranges the shots on two rows" ), MenuTexts[FirstCommandIndex + 2], FString( TEXT( "Arrange Shots On Two Rows" ) ) );
            }
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenBoardOutlinerClickOnArrangeOnTwoRowsEntryArrangesTheBoardTrackOnTwoRowsTest, "Odyssey.Epos.TracksEditor.Driven.BoardOutliner.ClickOnArrangeOnTwoRowsEntryArrangesTheBoardTrackOnTwoRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenBoardOutlinerClickOnArrangeOnTwoRowsEntryArrangesTheBoardTrackOnTwoRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    // Set on the track itself: a new board track is arranged on two shifted rows unless the settings say otherwise
    FTestSequences::GetBoardTrack( Board )->SetArrangeSections( EArrangeSections::Manually );
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), Driven->Open( Board ) ) )
    {
        Driven->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Board]()
    {
        Steps->bIsGestureDone = RightClickOnBoardOutlinerRow( *this, *Driven, *Board );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Arrange Sections" ) );
        }
    }, GestureDelay ) );

    // The sub-menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Arrange Shots On Two Rows" ) );
        }
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps, Board]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "A board track arranged manually is arranged on two shifted rows once the entry 'Arrange Shots On Two Rows' of the context menu of its row is clicked" ), FTestSequences::GetBoardTrack( Board )->GetArrangeSections() == EArrangeSections::OnTwoRowsShifted );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
