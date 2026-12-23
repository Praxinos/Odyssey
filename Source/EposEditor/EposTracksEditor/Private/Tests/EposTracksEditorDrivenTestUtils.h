// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/MetaData/DriverIdMetaData.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "ISequencer.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "MVVM/Extensions/IOutlinerExtension.h"
#include "MVVM/ViewModelPtr.h"
#include "MVVM/ViewModels/SequencerEditorViewModel.h"
#include "MVVM/ViewModels/TrackModel.h"
#include "MVVM/Views/SOutlinerView.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Templates/UniquePtr.h"
#include "ViewRangeInterpolation.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/ITableRow.h"

#include "CinematicBoardTrack/CinematicBoardSection.h"
#include "NoteTrack/NoteSection.h"
#include "NoteTrack/NoteTrackEditor.h"
#include "Tests/EposTracksEditorAssetTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Return true if the interface can be driven: the widgets are only
 * drawn, and so only found under the mouse, by an editor which
 * renders (run with -RenderOffScreen, not with -nullrhi).
 */
inline bool
CanDriveInterface()
{
    return FApp::CanEverRender() && FSlateApplication::IsInitialized();
}

/** Return the message of a driven test which does nothing, because the interface cannot be driven (see CanDriveInterface()). */
inline const TCHAR*
GetCannotDriveInterfaceMessage()
{
    return TEXT( "SKIPPED: the interface is only driven in an editor which renders (-RenderOffScreen)" );
}

/**
 * Tell that a driven test is skipped, if the interface cannot be driven (see CanDriveInterface()).
 *
 * The skip is a warning of the test, starting with SKIPPED: a run without rendering (-nullrhi) must not read as a run of the driven tests.
 *
 * @param Test  Test to skip.
 * @return      True if the test is skipped: it must return true without doing anything.
 */
inline bool
SkipIfCannotDriveInterface( FAutomationTestBase& Test )
{
    if( CanDriveInterface() )
        return false;

    Test.AddWarning( GetCannotDriveInterfaceMessage() );

    return true;
}

/** Time given to the editor to draw its widgets, in seconds: a widget is only found under the mouse once it is drawn. */
inline constexpr float DrawDelay = 1.f;

/** Time given to the editor after a gesture whose effect comes on a next tick, in seconds: an opened menu, an edition in place which starts. */
inline constexpr float GestureDelay = 0.3f;

/** Time given to the editor between two moves of a drag, in seconds (see AddDragSteps()). */
inline constexpr float DragMoveDelay = 0.1f;

/**
 * The real widget of a Sequencer opened on a test sequence, shown in
 * a window of its own, shared by the steps of a driven test which
 * lets the editor draw between two steps.
 *
 * The toolkit of the Epos sequence editor is in a module above this
 * one: the Sequencer is the one of FTestSpawningSequencer (same track
 * editors, same customizations, settings of its own never saved),
 * and its widget (ISequencer::GetSequencerWidget()) is the content of
 * a window of a fixed size, without the tabs and the tool bar of the
 * Epos sequence editor.
 *
 * How to use it:
 * - create it with MakeShared, and give it to each latent step of the test;
 * - create the sequences of the test with Sequences, add their tracks and their sections, then call Open() on the root sequence;
 * - let the editor draw (first latent step after DrawDelay) before finding a widget;
 * - call Close() in the last latent step. The destructor closes too: nothing is left behind by a test whose steps stop early.
 *
 * Like with FTestSpawningSequencer, a test must not call the setters
 * of the Sequencer or of its settings, which save the configuration
 * file.
 */
struct FDrivenTestSequencer
{
    FDrivenTestSequencer() = default;

    ~FDrivenTestSequencer()
    {
        Close();
    }

    FDrivenTestSequencer( const FDrivenTestSequencer& ) = delete;
    FDrivenTestSequencer& operator=( const FDrivenTestSequencer& ) = delete;

    /**
     * Open a Sequencer on a sequence, and show its widget in a new window.
     *
     * @param RootSequence  The board or the shot the Sequencer plays, created with Sequences.
     * @return              False if the Sequencer has no widget.
     */
    bool Open( UMovieSceneSequence* RootSequence )
    {
        ResetTestTransactions();

        TestSequencer = MakeUnique<FTestSpawningSequencer>( RootSequence );
        if( !TestSequencer->Sequencer.IsValid() )
            return false;

        // The gestures move the cursor, and the window takes the keyboard: both are given back by Close()
        const FVector2D CursorPoint = FSlateApplication::Get().GetCursorPos();
        CursorPointBeforeOpen = CursorPoint;
        FocusedWidgetBeforeOpen = FSlateApplication::Get().GetKeyboardFocusedWidget();

        Window = SNew( SWindow )
            .Title( FText::FromString( TEXT( "Driven tests of the Epos tracks editor" ) ) )
            .AutoCenter( EAutoCenter::None )
            .ScreenPosition( FVector2D( 100., 100. ) )
            .ClientSize( FVector2D( 1600., 900. ) )
            .SizingRule( ESizingRule::FixedSize )
            .SupportsMaximize( false )
            .SupportsMinimize( false )
            [
                TestSequencer->Sequencer->GetSequencerWidget()
            ];
        FSlateApplication::Get().AddWindow( Window.ToSharedRef() );

        return true;
    }

    /**
     * Close the menus, the window and the Sequencer, and forget the
     * transactions of the gestures of the test.
     *
     * The cursor goes back where it was before Open(), and the
     * keyboard to the widget which had it, if it still exists.
     */
    void Close()
    {
        if( FSlateApplication::IsInitialized() )
        {
            FSlateApplication::Get().DismissAllMenus();
            FSlateApplication::Get().CloseToolTip();
        }

        if( Window.IsValid() )
        {
            // The widget of the Sequencer is released by the window before the Sequencer is closed
            FSlateApplication::Get().ClearKeyboardFocus( EFocusCause::SetDirectly );
            Window->SetContent( SNullWidget::NullWidget );
            Window->RequestDestroyWindow();
            Window.Reset();
        }

        if( CursorPointBeforeOpen.IsSet() )
        {
            FSlateApplication::Get().SetCursorPos( CursorPointBeforeOpen.GetValue() );
            CursorPointBeforeOpen.Reset();

            const TSharedPtr<SWidget> FocusedWidget = FocusedWidgetBeforeOpen.Pin();
            if( FocusedWidget.IsValid() )
            {
                FSlateApplication::Get().SetKeyboardFocus( FocusedWidget, EFocusCause::SetDirectly );
            }
            FocusedWidgetBeforeOpen.Reset();
        }

        TestSequencer.Reset();

        // The transactions opened by the gestures hold the objects of the test
        ResetTestTransactions();
    }

    /** Return the Sequencer, or null once closed. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.IsValid() ? TestSequencer->Sequencer.Get() : nullptr;
    }

    /**
     * Show a range of displayed frames of the focused sequence in the
     * track area, at once: a section is only clicked when it is in
     * the shown range.
     */
    void ShowFrames( int32 StartFrame, int32 EndFrame )
    {
        const double StartTime = TestDisplayRate.AsSeconds( FFrameTime( FFrameNumber( StartFrame ) ) );
        const double EndTime = TestDisplayRate.AsSeconds( FFrameTime( FFrameNumber( EndFrame ) ) );
        TestSequencer->Sequencer->SetViewRange( TRange<double>( StartTime, EndTime ), EViewRangeInterpolation::Immediate );
    }

    /** Sequences of the test: destroyed after the Sequencer is closed. */
    FTestSequences Sequences;

    /** The Sequencer, null until Open() and once closed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;

    /** The window showing the widget of the Sequencer, null until Open() and once closed. */
    TSharedPtr<SWindow> Window;

    /** Where the cursor was when Open() was called: set from Open() to Close(), which puts the cursor back there. */
    TOptional<FVector2D> CursorPointBeforeOpen;

    /** The widget which had the keyboard when Open() was called, if any: Close() gives the keyboard back to it. */
    TWeakPtr<SWidget> FocusedWidgetBeforeOpen;
};

/**
 * A driven Sequencer for the gestures which create an asset through
 * the naming convention (a note, a shot, a board, a take): the
 * sequences are real assets of the folder of the assets of the tests
 * (see FTestStoryboardSandbox), so the created asset lands in this
 * folder, and is deleted with it.
 *
 * How to use it:
 * - create it with MakeShared, and give it to each latent step of the test;
 * - create the sequences with Storyboard, then call Driven.Open() on the root sequence;
 * - call Driven.Close() in the last latent step. The folder is deleted when the last step is destroyed, after the Sequencer is closed.
 */
struct FDrivenTestStoryboard
{
    /** Known settings of the naming convention, which names the created assets: the ones of the user are restored at the end. */
    FTestNamingConventionSettings NamingSettings;

    /** Sequences of the test, as assets of the folder of the assets of the tests: destroyed after the Sequencer is closed. */
    FTestStoryboardSandbox Storyboard;

    /** The Sequencer and its window: closed first. */
    FDrivenTestSequencer Driven;
};

/**
 * What the steps of a driven test tell each other: a step which did
 * not do its gesture stops the next ones, which must not send keys
 * or clicks to another widget.
 */
struct FDrivenTestSteps
{
    /** True once the gesture of the previous step is done: its widget was found, and shown. */
    bool bIsGestureDone = false;

    /** Point of the screen a step gives to the next ones: where a drag starts, then where the mouse is during the drag (see AddDragSteps()). */
    FVector2D MousePoint = FVector2D::ZeroVector;

    /** Distance of a drag, on the screen, a step gives to the steps of the drag (see AddDragSteps()). */
    FVector2D DragOffset = FVector2D::ZeroVector;
};

/** Return the first widget of a widget tree, the root included, accepted by a predicate, or null. */
inline TSharedPtr<SWidget>
FindWidget( const TSharedRef<SWidget>& Root, TFunctionRef<bool( const TSharedRef<SWidget>& )> Predicate )
{
    if( Predicate( Root ) )
        return Root;

    FChildren* Children = Root->GetAllChildren();
    for( int32 ChildIndex = 0; Children && ChildIndex < Children->Num(); ++ChildIndex )
    {
        const TSharedPtr<SWidget> Found = FindWidget( Children->GetChildAt( ChildIndex ), Predicate );
        if( Found.IsValid() )
            return Found;
    }

    return nullptr;
}

/** Return the first widget of a widget tree with a type name, like SButton, or null. */
inline TSharedPtr<SWidget>
FindWidgetOfType( const TSharedRef<SWidget>& Root, FName TypeName )
{
    return FindWidget( Root, [TypeName]( const TSharedRef<SWidget>& Widget ) { return Widget->GetType() == TypeName; } );
}

/** Return true if a widget has an id (see FindWidgetById()). */
inline bool
HasWidgetId( const TSharedRef<SWidget>& Widget, FName Id )
{
    const TArray<TSharedRef<FDriverIdMetaData>> WidgetIds = Widget->GetAllMetaData<FDriverIdMetaData>();

    return WidgetIds.ContainsByPredicate( [Id]( const TSharedRef<FDriverIdMetaData>& WidgetId ) { return WidgetId->Id == Id; } );
}

/**
 * Return the first widget of a widget tree with an id, or null.
 *
 * The widgets created by the Epos tracks editor have ids, declared
 * by the class creating them in its struct FSlateDriverId (see
 * SLATEDRIVER_IDS_BEGIN()): they are found by their id. The widgets
 * created by the engine have none: they are found by their type and
 * their content, in the widget with an id holding them.
 */
inline TSharedPtr<SWidget>
FindWidgetById( const TSharedRef<SWidget>& Root, FName Id )
{
    return FindWidget( Root, [Id]( const TSharedRef<SWidget>& Widget ) { return HasWidgetId( Widget, Id ); } );
}

/** Return the first widget with an id in the window of a driven Sequencer (see FindWidgetById()), or null. */
inline TSharedPtr<SWidget>
FindSequencerWidgetById( const FDrivenTestSequencer& Driven, FName Id )
{
    return Driven.Window.IsValid() ? FindWidgetById( Driven.Window.ToSharedRef(), Id ) : nullptr;
}

/** Return the content of a section of a board track in the track area of a driven Sequencer (SCinematicBoardSectionContent), or null. */
inline TSharedPtr<SWidget>
FindBoardSectionContent( const FDrivenTestSequencer& Driven, const UMovieSceneSection& Section )
{
    return FindSequencerWidgetById( Driven, FCinematicBoardSection::FSlateDriverId::Content( TEXT( "Section" ), Section.GetFName() ) );
}

/** Return the content of a section of a note track in the track area of a driven Sequencer (SNoteSectionContent), or null. */
inline TSharedPtr<SWidget>
FindNoteSectionContent( const FDrivenTestSequencer& Driven, const UMovieSceneSection& Section )
{
    return FindSequencerWidgetById( Driven, FNoteSection::FSlateDriverId::Content( TEXT( "Section" ), Section.GetFName() ) );
}

/** Return the 'Note' button of the row of a note track in the outliner of a driven Sequencer, or null. */
inline TSharedPtr<SWidget>
FindNoteTrackAddButton( const FDrivenTestSequencer& Driven, const UMovieSceneTrack& NoteTrack )
{
    return FindSequencerWidgetById( Driven, FNoteTrackEditor::FSlateDriverId::AddButton( TEXT( "Track" ), NoteTrack.GetFName() ) );
}

/**
 * Return the row of a track of the focused sequence in the outliner
 * of a Sequencer, or null if the track has no row yet, or a row
 * scrolled out of the outliner.
 *
 * The rows are created by the engine: the row of a track is the row
 * of the model the Sequencer gave to the track.
 */
inline TSharedPtr<SWidget>
FindOutlinerRowOfTrack( const ISequencer& Sequencer, const UMovieSceneTrack& Track )
{
    using namespace UE::Sequencer;

    const TSharedPtr<SOutlinerView> OutlinerView = Sequencer.GetOutlinerViewWidget();
    const TSharedPtr<FSequencerEditorViewModel> EditorViewModel = Sequencer.GetViewModel();
    const FViewModelPtr RootModel = EditorViewModel.IsValid() ? EditorViewModel->GetRootModel() : FViewModelPtr();
    if( !OutlinerView.IsValid() || !RootModel )
        return nullptr;

    for( const TViewModelPtr<FTrackModel>& TrackModel : RootModel->GetDescendantsOfType<FTrackModel>() )
    {
        if( TrackModel->GetTrack() != &Track )
            continue;

        const TViewModelPtr<IOutlinerExtension> OutlinerItem = TrackModel.ImplicitCast();
        const TSharedPtr<ITableRow> Row = OutlinerView->WidgetFromItem( TWeakViewModelPtr<IOutlinerExtension>( OutlinerItem ) );

        return Row.IsValid() ? TSharedPtr<SWidget>( Row->AsWidget() ) : nullptr;
    }

    return nullptr;
}

/**
 * Give a point of a widget, on the screen.
 *
 * @param Coordinates   Point in the widget: (0,0) is its top left corner, (1,1) its bottom right corner.
 * @param OutPoint      Point on the screen, with whole coordinates.
 * @return              False if the widget is not shown: not in a window, hidden, not laid out yet, or with this point outside a widget holding it (scrolled or clipped out of view).
 */
inline bool
GetWidgetPointOnScreen( const TSharedRef<SWidget>& Widget, const FVector2f& Coordinates, FVector2D& OutPoint )
{
    // A widget which lets the mouse through, like the text of a button, is shown too
    FWidgetPath WidgetPath;
    if( !FSlateApplication::Get().FindPathToWidget( Widget, WidgetPath, EVisibility::All ) )
        return false;

    const FGeometry& Geometry = WidgetPath.Widgets.Last().Geometry;
    if( Geometry.GetLocalSize().X < 1.f || Geometry.GetLocalSize().Y < 1.f )
        return false;

    const FVector2f Point = Geometry.GetAbsolutePositionAtCoordinates( Coordinates );
    OutPoint = FVector2D( FMath::RoundToInt32( Point.X ), FMath::RoundToInt32( Point.Y ) );

    // A section out of the shown range of the track area, or a row scrolled out of the outliner, cannot be clicked
    for( int32 WidgetIndex = 0; WidgetIndex < WidgetPath.Widgets.Num() - 1; ++WidgetIndex )
    {
        if( !WidgetPath.Widgets[WidgetIndex].Geometry.IsUnderLocation( FVector2f( OutPoint ) ) )
            return false;
    }

    return true;
}

/** Give the center of a widget, on the screen (see GetWidgetPointOnScreen()). */
inline bool
GetWidgetCenterOnScreen( const TSharedRef<SWidget>& Widget, FVector2D& OutPoint )
{
    return GetWidgetPointOnScreen( Widget, FVector2f( 0.5f, 0.5f ), OutPoint );
}

/** Return the state of the keyboard with the given modifier keys down: the left ones. */
inline FModifierKeysState
MakeModifierKeys( bool bIsControlDown, bool bIsShiftDown, bool bIsAltDown )
{
    return FModifierKeysState( /* Shift */ bIsShiftDown, false, /* Control */ bIsControlDown, false, /* Alt */ bIsAltDown, false, /* Command */ false, false, /* CapsLock */ false );
}

/** Return the state of the keyboard with no modifier key down. */
inline FModifierKeysState
MakeNoModifierKeys()
{
    return MakeModifierKeys( /* bIsControlDown */ false, /* bIsShiftDown */ false, /* bIsAltDown */ false );
}

/**
 * Create the event of the mouse at a point of the screen.
 *
 * @param PressedButton     Button down during the event, or an invalid key for no button.
 * @param ChangedButton     Button pressed or released by the event, or an invalid key for a move.
 */
inline FPointerEvent
MakeMouseEventWith( const FVector2D& Point, const FVector2D& PreviousPoint, const FKey& PressedButton, const FKey& ChangedButton, const FModifierKeysState& ModifierKeys )
{
    TSet<FKey> PressedButtons;
    if( PressedButton.IsValid() )
    {
        PressedButtons.Add( PressedButton );
    }

    return FPointerEvent( FSlateApplication::Get().GetUserIndexForMouse(), FSlateApplicationBase::CursorPointerIndex, Point, PreviousPoint, PressedButtons, ChangedButton, 0.f, ModifierKeys );
}

/** Create the event of the mouse at a point of the screen, without modifier key, the left button being the only button used. */
inline FPointerEvent
MakeMouseEvent( const FVector2D& Point, const FVector2D& PreviousPoint, bool bIsLeftButtonDown, const FKey& ChangedButton )
{
    return MakeMouseEventWith( Point, PreviousPoint, bIsLeftButtonDown ? EKeys::LeftMouseButton : EKeys::Invalid, ChangedButton, MakeNoModifierKeys() );
}

/**
 * Get the editor ready for a gesture of the mouse.
 *
 * Until the Sequencer of the test is closed, the cursor of a previous
 * gesture stays where it was left, and the editor may have opened a
 * tool tip there since. In an editor
 * without screen, this tool tip takes the clicks done over it: a
 * user would have moved the mouse away, which closes it.
 */
inline void
PrepareMouseGesture()
{
    FSlateApplication::Get().CloseToolTip();
}

/**
 * Move the mouse to a point of the screen, like the user does.
 *
 * The cursor is moved too: the editor reads its position between two
 * events, to know the widget under the mouse.
 */
inline void
SimulateMouseMove( const FVector2D& Point, const FVector2D& PreviousPoint, bool bIsLeftButtonDown )
{
    FSlateApplication::Get().SetCursorPos( Point );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEvent( Point, PreviousPoint, bIsLeftButtonDown, EKeys::Invalid ) );
}

/**
 * Bring the mouse to a point of the screen, without any button down,
 * modifier keys being down or not, like the user does before a
 * click: the mouse comes from the left of the point.
 *
 * The track area of the Sequencer only looks for what is under the
 * mouse (a section, one of its edges, a key) when the mouse really
 * moved: a move event without distance leaves a click or a drag
 * without target.
 */
inline void
SimulateMouseArrivalWith( const FVector2D& Point, const FModifierKeysState& ModifierKeys )
{
    const FVector2D PreviousPoint = Point - FVector2D( 2., 0. );

    FSlateApplication::Get().SetCursorPos( PreviousPoint );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEventWith( PreviousPoint, PreviousPoint, EKeys::Invalid, EKeys::Invalid, ModifierKeys ) );
    FSlateApplication::Get().SetCursorPos( Point );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEventWith( Point, PreviousPoint, EKeys::Invalid, EKeys::Invalid, ModifierKeys ) );
}

/** Bring the mouse to a point of the screen, without any button down nor modifier key (see SimulateMouseArrivalWith()). */
inline void
SimulateMouseArrival( const FVector2D& Point )
{
    SimulateMouseArrivalWith( Point, MakeNoModifierKeys() );
}

/**
 * Move the mouse over a point of the screen, without any button
 * down, like the user does before a click: the widgets shown only
 * under the mouse, like the tool bar of a section, are shown on the
 * next tick.
 */
inline void
SimulateHover( const FVector2D& Point )
{
    PrepareMouseGesture();

    SimulateMouseArrival( Point );
}

/** Click with the left button of the mouse at a point of the screen, like the user does: move there, press, release. */
inline void
SimulateClick( const FVector2D& Point )
{
    PrepareMouseGesture();

    // A button only accepts the click of a mouse it saw coming over it
    SimulateMouseArrival( Point );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ true, EKeys::LeftMouseButton ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
}

/**
 * Click with a button of the mouse at a point of the screen, like the
 * user does, modifier keys being down or not: move there, press,
 * release.
 */
inline void
SimulateClickWith( const FVector2D& Point, const FKey& Button, const FModifierKeysState& ModifierKeys )
{
    PrepareMouseGesture();

    SimulateMouseArrivalWith( Point, ModifierKeys );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEventWith( Point, Point, Button, Button, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, Button, ModifierKeys ) );
}

/**
 * Double click with the left button of the mouse at a point of the
 * screen, like the user does, modifier keys being down or not: move
 * there, press, release, press again, release.
 */
inline void
SimulateDoubleClickWith( const FVector2D& Point, const FModifierKeysState& ModifierKeys )
{
    PrepareMouseGesture();

    SimulateMouseArrivalWith( Point, ModifierKeys );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEventWith( Point, Point, EKeys::LeftMouseButton, EKeys::LeftMouseButton, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, EKeys::LeftMouseButton, ModifierKeys ) );
    // The second press of a double click is told to the editor as a double click
    FSlateApplication::Get().ProcessMouseButtonDoubleClickEvent( nullptr, MakeMouseEventWith( Point, Point, EKeys::LeftMouseButton, EKeys::LeftMouseButton, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, EKeys::LeftMouseButton, ModifierKeys ) );
}

/** Double click with the left button of the mouse at a point of the screen, without modifier key (see SimulateDoubleClickWith()). */
inline void
SimulateDoubleClick( const FVector2D& Point )
{
    SimulateDoubleClickWith( Point, MakeNoModifierKeys() );
}

/**
 * Add to a test the latent steps of a drag with the left button of
 * the mouse, like the user does: come to the start point, press,
 * move in several steps, release.
 *
 * The track area of the Sequencer only follows a drag whose moves
 * come on different ticks: each move is a latent step. The steps do
 * nothing if the step before them did not do its gesture.
 *
 * The widgets are only found once drawn: the start point and the
 * distance of the drag are given by a previous step of the test.
 *
 * @param Test      Test doing the drag.
 * @param Steps     State shared by the steps of the test: a previous step sets MousePoint to the start point of the drag, DragOffset to its distance, and bIsGestureDone to true. After the drag, MousePoint is the point where the button was released.
 * @param MoveCount Number of moves of the drag.
 */
inline void
AddDragSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, int32 MoveCount = 8 )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        PrepareMouseGesture();

        SimulateMouseArrival( Steps->MousePoint );
        FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEvent( Steps->MousePoint, Steps->MousePoint, /* bIsLeftButtonDown */ true, EKeys::LeftMouseButton ) );
    }, GestureDelay ) );

    for( int32 MoveIndex = 0; MoveIndex < MoveCount; ++MoveIndex )
    {
        Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps, MoveCount]()
        {
            if( !Steps->bIsGestureDone )
                return;

            // Each move tells where the mouse comes from: the widgets measure the distance of the drag from it
            const FVector2D Point = Steps->MousePoint + Steps->DragOffset / MoveCount;
            SimulateMouseMove( Point, Steps->MousePoint, /* bIsLeftButtonDown */ true );
            Steps->MousePoint = Point;
        }, DragMoveDelay ) );
    }

    Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEvent( Steps->MousePoint, Steps->MousePoint, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
    }, DragMoveDelay ) );
}

/**
 * Press then release a key of the keyboard, modifier keys being down
 * or not, like the user does: the key goes to the widget with the
 * keyboard focus.
 */
inline void
SimulateKeyWith( const FKey& Key, const FModifierKeysState& ModifierKeys )
{
    const FKeyEvent KeyEvent( Key, ModifierKeys, FSlateApplication::Get().GetUserIndexForKeyboard(), /* bIsRepeat */ false, 0, 0 );
    FSlateApplication::Get().ProcessKeyDownEvent( KeyEvent );
    FSlateApplication::Get().ProcessKeyUpEvent( KeyEvent );
}

/** Press then release a key of the keyboard, like the user does: the key goes to the widget with the keyboard focus. */
inline void
SimulateKey( const FKey& Key )
{
    SimulateKeyWith( Key, MakeNoModifierKeys() );
}

/** Type a text on the keyboard, character by character, like the user does: the characters go to the widget with the keyboard focus. */
inline void
SimulateTyping( const FString& Text )
{
    for( const TCHAR Character : Text )
    {
        FSlateApplication::Get().ProcessKeyCharEvent( FCharacterEvent( Character, MakeNoModifierKeys(), FSlateApplication::Get().GetUserIndexForKeyboard(), /* bIsRepeat */ false ) );
    }
}

/**
 * Click with the left button of the mouse on the center of a widget.
 *
 * @param Test          Test doing the click: it fails if the widget is not found, or not shown.
 * @param Widget        Widget to click, or null if it was not found.
 * @param WidgetName    What the widget is, for the messages of the test: "The lock button of the board track".
 * @return              True if the click is done.
 */
inline bool
ClickOnWidget( FAutomationTestBase& Test, const TSharedPtr<SWidget>& Widget, const TCHAR* WidgetName )
{
    FVector2D WidgetCenter;
    if( !Test.TestTrue( FString::Printf( TEXT( "%s is found" ), WidgetName ), Widget.IsValid() ) || !Test.TestTrue( FString::Printf( TEXT( "%s is shown" ), WidgetName ), GetWidgetCenterOnScreen( Widget.ToSharedRef(), WidgetCenter ) ) )
        return false;

    SimulateClick( WidgetCenter );

    return true;
}

/**
 * Double click with the left button of the mouse on the center of a widget.
 *
 * @param Test          Test doing the double click: it fails if the widget is not found, or not shown.
 * @param Widget        Widget to double click, or null if it was not found.
 * @param WidgetName    What the widget is, for the messages of the test: "The title of the section".
 * @return              True if the double click is done.
 */
inline bool
DoubleClickOnWidget( FAutomationTestBase& Test, const TSharedPtr<SWidget>& Widget, const TCHAR* WidgetName )
{
    FVector2D WidgetCenter;
    if( !Test.TestTrue( FString::Printf( TEXT( "%s is found" ), WidgetName ), Widget.IsValid() ) || !Test.TestTrue( FString::Printf( TEXT( "%s is shown" ), WidgetName ), GetWidgetCenterOnScreen( Widget.ToSharedRef(), WidgetCenter ) ) )
        return false;

    SimulateDoubleClick( WidgetCenter );

    return true;
}

/** Return the windows of the opened menus, a context menu and the menu of a button included, the first opened first. */
inline TArray<TSharedRef<SWindow>>
GetMenuWindows()
{
    TArray<TSharedRef<SWindow>> Windows;
    FSlateApplication::Get().GetAllVisibleWindowsOrdered( Windows );

    // The type of a window, not the name of its class
    return Windows.FilterByPredicate( []( const TSharedRef<SWindow>& Window ) { return Window->GetType() == EWindowType::Menu; } );
}

/**
 * Return the first widget accepted by a predicate in the opened
 * menus, or null.
 *
 * Only the windows of the menus are searched: the label of an entry
 * may be shown elsewhere in the editor.
 */
inline TSharedPtr<SWidget>
FindWidgetInMenus( TFunctionRef<bool( const TSharedRef<SWidget>& )> Predicate )
{
    const TArray<TSharedRef<SWindow>> MenuWindows = GetMenuWindows();
    for( const TSharedRef<SWindow>& MenuWindow : MenuWindows )
    {
        const TSharedPtr<SWidget> Found = FindWidget( MenuWindow, Predicate );
        if( Found.IsValid() )
            return Found;
    }

    return nullptr;
}

/** Return the first widget with an id in the opened menus (see FindWidgetById()), or null. */
inline TSharedPtr<SWidget>
FindWidgetInMenusById( FName Id )
{
    return FindWidgetInMenus( [Id]( const TSharedRef<SWidget>& Widget ) { return HasWidgetId( Widget, Id ); } );
}

/**
 * Return the texts shown by the opened menus, from the top of the
 * first opened menu: the labels of their entries and the titles of
 * their sections.
 *
 * A menu holds texts which are not drawn, with the label of its
 * entries: only the shown texts are returned. The empty texts are
 * left out.
 */
inline TArray<FString>
GetMenuTexts()
{
    TArray<FString> Texts;
    FindWidgetInMenus( [&Texts]( const TSharedRef<SWidget>& Widget )
    {
        if( Widget->GetType() != FName( TEXT( "STextBlock" ) ) )
            return false;

        const FString Text = StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString();
        FVector2D TextCenter;
        if( !Text.IsEmpty() && GetWidgetCenterOnScreen( Widget, TextCenter ) )
        {
            Texts.Add( Text );
        }

        // Every text is visited
        return false;
    } );

    return Texts;
}

/** Return the shown text of an entry of the opened menus, or null. */
inline TSharedPtr<SWidget>
FindMenuEntry( const FString& EntryText )
{
    return FindWidgetInMenus( [&EntryText]( const TSharedRef<SWidget>& Widget )
    {
        FVector2D TextCenter;

        return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString() == EntryText && GetWidgetCenterOnScreen( Widget, TextCenter );
    } );
}

/**
 * Click on an entry of the opened menus, found by its label.
 *
 * @param Test  Test doing the click: it fails if no opened menu shows the entry.
 * @return      True if the click is done.
 */
inline bool
ClickOnMenuEntry( FAutomationTestBase& Test, const FString& EntryText )
{
    const TSharedPtr<SWidget> Entry = FindMenuEntry( EntryText );
    FVector2D EntryCenter;
    if( !Test.TestTrue( FString::Printf( TEXT( "An opened menu shows the entry '%s'" ), *EntryText ), Entry.IsValid() && GetWidgetCenterOnScreen( Entry.ToSharedRef(), EntryCenter ) ) )
        return false;

    SimulateClick( EntryCenter );

    return true;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
