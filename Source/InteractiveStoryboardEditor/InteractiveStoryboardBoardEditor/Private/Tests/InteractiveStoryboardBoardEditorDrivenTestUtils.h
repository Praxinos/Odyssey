// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/InputBindingManager.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/MetaData/DriverIdMetaData.h"
#include "GraphEditor.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "SGraphNode.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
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

/** Time given to the editor to draw its widgets, in seconds: a widget is only found under the mouse once it is drawn. */
inline constexpr float DrawDelay = 1.f;

/**
 * The test boards (see FTestBoards) in a board editor opened on the
 * root board, shared by the steps of a test which lets the editor
 * draw between two steps.
 *
 * The panel A is named Intro: the board it plays has the name of the
 * root board, and the path of the Graph tab must tell them apart.
 */
struct FDrivenTestEditor
{
    /** Create the boards and open the board editor, in front of the other tabs. */
    bool Open()
    {
        Boards.Create();
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );

        Toolkit = OpenTestBoardEditor( Boards.Root );
        if( !Toolkit )
            return false;

        Toolkit->FocusWindow();
        return true;
    }

    /** Close the board editor and destroy the boards. */
    void Close()
    {
        Toolkit = nullptr;
        Boards.Destroy();
        ResetTestTransactions();
    }

    /** Boards of the test. */
    FTestBoards Boards;

    /** Board editor opened on the root board, or null. */
    FInteractiveStoryboardBoardEditorToolkit* Toolkit = nullptr;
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

/**
 * Return the first widget of a widget tree with an id, or null.
 *
 * The widgets created by the board editor have ids, declared by the
 * class creating them in its struct FSlateDriverId (see
 * SLATEDRIVER_IDS_BEGIN()): they are found by their id. The widgets
 * created by the engine have none: they are found by their type and
 * their content, in the widget with an id holding them.
 */
inline TSharedPtr<SWidget>
FindWidgetById( const TSharedRef<SWidget>& Root, FName Id )
{
    return FindWidget( Root, [Id]( const TSharedRef<SWidget>& Widget )
    {
        const TArray<TSharedRef<FDriverIdMetaData>> WidgetIds = Widget->GetAllMetaData<FDriverIdMetaData>();
        return WidgetIds.ContainsByPredicate( [Id]( const TSharedRef<FDriverIdMetaData>& WidgetId ) { return WidgetId->Id == Id; } );
    } );
}

/**
 * Return the first button of a widget tree with a type name, like
 * SButton, showing a text, or null.
 */
inline TSharedPtr<SWidget>
FindButtonWithText( const TSharedRef<SWidget>& Root, FName ButtonTypeName, const FString& ButtonText )
{
    return FindWidget( Root, [ButtonTypeName, &ButtonText]( const TSharedRef<SWidget>& Widget )
    {
        if( Widget->GetType() != ButtonTypeName )
            return false;

        return FindWidget( Widget, [&ButtonText]( const TSharedRef<SWidget>& ButtonContent )
        {
            return ButtonContent->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( ButtonContent )->GetText().ToString() == ButtonText;
        } ).IsValid();
    } );
}

/** Return the content of the Graph tab of a board editor, or null if the tab is not opened. */
inline TSharedPtr<SWidget>
FindGraphTabContent( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<FTabManager> TabManager = Toolkit.GetTabManager();
    const TSharedPtr<SDockTab> GraphTab = TabManager.IsValid() ? TabManager->FindExistingLiveTab( FInteractiveStoryboardBoardEditorToolkit::GraphTabId ) : nullptr;

    return GraphTab.IsValid() ? TSharedPtr<SWidget>( GraphTab->GetContent() ) : nullptr;
}

/**
 * Return the button of a board of the path of the Graph tab, or null.
 *
 * The button of a board is the button showing its name as a text;
 * the buttons between two boards show an image.
 */
inline TSharedPtr<SButton>
FindCrumbButton( FInteractiveStoryboardBoardEditorToolkit& Toolkit, const FString& CrumbText )
{
    const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( Toolkit );
    const TSharedPtr<SWidget> Breadcrumb = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::Breadcrumb ) : nullptr;
    if( !Breadcrumb.IsValid() )
        return nullptr;

    // The buttons of the path are created by the engine
    return StaticCastSharedPtr<SButton>( FindWidget( Breadcrumb.ToSharedRef(), [&CrumbText]( const TSharedRef<SWidget>& Widget )
    {
        if( Widget->GetType() != FName( TEXT( "SButton" ) ) )
            return false;

        FChildren* Children = Widget->GetChildren();
        if( !Children || Children->Num() != 1 || Children->GetChildAt( 0 )->GetType() != FName( TEXT( "STextBlock" ) ) )
            return false;

        return StaticCastSharedRef<STextBlock>( Children->GetChildAt( 0 ) )->GetText().ToString() == CrumbText;
    } ) );
}

/**
 * Return the widget of a node in the graph editor shown by the Graph
 * tab of a board editor, or null.
 *
 * @param NodeId    Id of the widget of the node (see SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node()).
 */
inline TSharedPtr<SGraphNode>
FindNodeWidget( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId )
{
    const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( Toolkit );
    if( !GraphTabContent.IsValid() )
        return nullptr;

    // Only the widgets of the nodes of the graph of a board have this id
    return StaticCastSharedPtr<SGraphNode>( FindWidgetById( GraphTabContent.ToSharedRef(), NodeId ) );
}

/**
 * Return the graph editor shown by the Graph tab of a board editor:
 * the graph editor of the focused board, or null.
 */
inline TSharedPtr<SGraphEditor>
FindFocusedGraphEditor( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( Toolkit );
    const TSharedPtr<SWidget> GraphEditorBox = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::GraphEditorBox ) : nullptr;
    if( !GraphEditorBox.IsValid() )
        return nullptr;

    // The graph editor is created by the engine
    return StaticCastSharedPtr<SGraphEditor>( FindWidgetOfType( GraphEditorBox.ToSharedRef(), TEXT( "SGraphEditor" ) ) );
}

/** Return the content of the Board tab of a board editor, or null if the tab is not opened. */
inline TSharedPtr<SWidget>
FindBoardTabContent( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<FTabManager> TabManager = Toolkit.GetTabManager();
    const TSharedPtr<SDockTab> BoardTab = TabManager.IsValid() ? TabManager->FindExistingLiveTab( FInteractiveStoryboardBoardEditorToolkit::BoardTabId ) : nullptr;

    return BoardTab.IsValid() ? TSharedPtr<SWidget>( BoardTab->GetContent() ) : nullptr;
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

    // A node of a graph out of the visible part of the graph, or a row scrolled out of a list, cannot be clicked
    for( int32 WidgetIndex = 0; WidgetIndex < WidgetPath.Widgets.Num() - 1; ++WidgetIndex )
    {
        if( !WidgetPath.Widgets[WidgetIndex].Geometry.IsUnderLocation( FVector2f( OutPoint ) ) )
            return false;
    }

    return true;
}

/**
 * Give an empty place of the panel of a graph, on the screen: under
 * its nodes, which the graph editor shows in the middle of the panel
 * when it is opened.
 *
 * @param GraphPanel    Panel of the graph (SGraphPanel), created by the engine.
 * @param OutPoint      Point on the screen, with whole coordinates.
 * @return              False if the panel is not shown, or if a node is at this place.
 */
inline bool
GetEmptyPointOfGraphPanel( const TSharedRef<SWidget>& GraphPanel, FVector2D& OutPoint )
{
    if( !GetWidgetPointOnScreen( GraphPanel, FVector2f( 0.5f, 0.85f ), OutPoint ) )
        return false;

    // The place is empty if the panel itself is the widget under it
    TArray<TSharedRef<SWindow>> Windows;
    FSlateApplication::Get().GetAllVisibleWindowsOrdered( Windows );
    const FWidgetPath PathUnderPoint = FSlateApplication::Get().LocateWindowUnderMouse( OutPoint, Windows, /* bIgnoreEnabledStatus */ true );

    return PathUnderPoint.IsValid() && PathUnderPoint.GetLastWidget() == GraphPanel;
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
 * The cursor of a previous gesture stays where it was left, and the
 * editor may have opened a tool tip there since. In an editor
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

/** Click with the left button of the mouse at a point of the screen, like the user does: move there, press, release. */
inline void
SimulateClick( const FVector2D& Point )
{
    PrepareMouseGesture();

    // A button only accepts the click of a mouse it saw coming over it
    SimulateMouseMove( Point, Point, /* bIsLeftButtonDown */ false );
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

    FSlateApplication::Get().SetCursorPos( Point );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, EKeys::Invalid, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEventWith( Point, Point, Button, Button, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, Button, ModifierKeys ) );
}

/**
 * Double click with the left button of the mouse at a point of the
 * screen, like the user does: move there, press, release, press
 * again, release.
 */
inline void
SimulateDoubleClick( const FVector2D& Point )
{
    PrepareMouseGesture();

    SimulateMouseMove( Point, Point, /* bIsLeftButtonDown */ false );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ true, EKeys::LeftMouseButton ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
    // The second press of a double click is told to the editor as a double click
    FSlateApplication::Get().ProcessMouseButtonDoubleClickEvent( nullptr, MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ true, EKeys::LeftMouseButton ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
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
 * Return the first widget accepted by a predicate in the visible
 * windows of the editor, menus included, or null.
 */
inline TSharedPtr<SWidget>
FindWidgetInWindows( TFunctionRef<bool( const TSharedRef<SWidget>& )> Predicate )
{
    TArray<TSharedRef<SWindow>> Windows;
    FSlateApplication::Get().GetAllVisibleWindowsOrdered( Windows );
    for( const TSharedRef<SWindow>& Window : Windows )
    {
        const TSharedPtr<SWidget> Found = FindWidget( Window, Predicate );
        if( Found.IsValid() )
            return Found;
    }

    return nullptr;
}

/** Return the first text block showing a text in the visible windows of the editor, menus included, or null. */
inline TSharedPtr<SWidget>
FindTextInWindows( const FString& Text )
{
    return FindWidgetInWindows( [&Text]( const TSharedRef<SWidget>& Widget )
    {
        return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString() == Text;
    } );
}

/**
 * Drag with the left button of the mouse from a point of the screen
 * to another, like the user does: move there, press, move in several
 * steps, release.
 */
inline void
SimulateDrag( const FVector2D& From, const FVector2D& To, int32 StepCount = 8 )
{
    PrepareMouseGesture();

    SimulateMouseMove( From, From, /* bIsLeftButtonDown */ false );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEvent( From, From, /* bIsLeftButtonDown */ true, EKeys::LeftMouseButton ) );

    // Each move tells where the mouse comes from: the widgets measure the distance of the drag from it
    FVector2D PreviousPoint = From;
    for( int32 Step = 1; Step <= StepCount; ++Step )
    {
        const FVector2D ExactPoint = FMath::Lerp( From, To, static_cast<double>( Step ) / StepCount );
        const FVector2D Point( FMath::RoundToInt32( ExactPoint.X ), FMath::RoundToInt32( ExactPoint.Y ) );
        SimulateMouseMove( Point, PreviousPoint, /* bIsLeftButtonDown */ true );
        PreviousPoint = Point;
    }

    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEvent( PreviousPoint, PreviousPoint, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
}

/** What happened in the dialog of the Save As command (see ExecuteSaveAsCommand()). */
struct FSaveAsDialogResult
{
    /** Number of times the dialog let the test work. 0 if no dialog was opened. */
    int32 TickCount = 0;

    /** True if the dialog asking for the name of the new asset was found. */
    bool bIsDialogFound = false;

    /** True if the name of the new asset was typed in the dialog. */
    bool bIsNameSet = false;

    /** True if the Save button of the dialog was clicked. */
    bool bIsConfirmed = false;

    /** True if the dialog had to be closed by force: it was not the expected dialog, or it refused the name. */
    bool bIsClosedByForce = false;
};

/**
 * Execute the Save As command of a board editor, like its menu entry
 * does, and answer its dialog: type the name of the new asset, in the
 * folder of the saved asset, and click on Save.
 *
 * The dialog is modal: it runs inside the command, and nothing else
 * of the editor does until it is closed. The test answers from the
 * event the dialog broadcasts at each of its ticks. A dialog which
 * cannot be answered is closed after a number of ticks, so the test
 * never waits forever.
 *
 * The editor of the automation tests runs unattended, and then
 * refuses to save: once the dialog is answered, the asset is saved
 * like a script does, without asking anything.
 *
 * When the save succeeds, the board editor is closed, and another is
 * opened on the new asset: the toolkit must not be used anymore.
 *
 * @param CurrentName   Name of the saved asset: the name the dialog proposes.
 * @param NewName       Name of the new asset, to type.
 * @return              False if the command is not found or cannot be executed.
 */
inline bool
ExecuteSaveAsCommand( FInteractiveStoryboardBoardEditorToolkit& Toolkit, const FString& CurrentName, const FString& NewName, FSaveAsDialogResult& OutResult )
{
    const TSharedPtr<FUICommandInfo> SaveAsCommand = FInputBindingManager::Get().FindCommandInContext( TEXT( "AssetEditor" ), TEXT( "SaveAssetAs" ) );
    if( !SaveAsCommand.IsValid() )
        return false;

    // The toolkit is closed by the command: its commands are kept until the command returns
    const TSharedRef<FUICommandList> Commands = Toolkit.GetToolkitCommands();

    // A modal dialog is cancelled while a script is running
    TGuardValue<bool> UnattendedScriptGuard( GIsRunningUnattendedScript, false );

    const int32 FirstAnswerTick = 3;
    const int32 LastTick = 600;
    FSaveAsDialogResult& Result = OutResult;
    const FDelegateHandle ModalTickHandle = FSlateApplication::Get().GetOnModalLoopTickEvent().AddLambda( [&Result, &CurrentName, &NewName, FirstAnswerTick, LastTick]( float DeltaTime )
    {
        ++Result.TickCount;
        const TSharedPtr<SWindow> DialogWindow = FSlateApplication::Get().GetActiveModalWindow();
        if( !DialogWindow.IsValid() )
            return;

        // A dialog still there after its Save button was clicked refused the name; a dialog never answered is not the expected one
        if( Result.bIsConfirmed || Result.TickCount >= LastTick )
        {

            Result.bIsClosedByForce = true;
            DialogWindow->RequestDestroyWindow();
            return;
        }

        if( Result.TickCount < FirstAnswerTick )
            return;

        const TSharedRef<SWidget> DialogContent = DialogWindow->GetContent();
        if( DialogContent->GetType() != FName( TEXT( "SAssetDialog" ) ) )
            return;
        Result.bIsDialogFound = true;

        // The text box of the name is the one showing the proposed name
        const TSharedPtr<SWidget> NameBox = FindWidget( DialogContent, [&CurrentName, &NewName]( const TSharedRef<SWidget>& Widget )
        {
            if( Widget->GetType() != FName( TEXT( "SEditableTextBox" ) ) )
                return false;

            const FString Text = StaticCastSharedRef<SEditableTextBox>( Widget )->GetText().ToString();
            return Text == CurrentName || Text == NewName;
        } );
        // The dialog has several buttons of the kind of its Save button
        const TSharedPtr<SWidget> SaveButton = FindButtonWithText( DialogContent, TEXT( "SPrimaryButton" ), TEXT( "Save" ) );
        if( !NameBox.IsValid() || !SaveButton.IsValid() )
            return;

        StaticCastSharedPtr<SEditableTextBox>( NameBox )->SetText( FText::FromString( NewName ) );
        Result.bIsNameSet = true;

        // The button is disabled while the dialog refuses the name
        if( !SaveButton->IsEnabled() )
            return;

        // From now on, the save done by the command once its dialog is closed is done like a script does
        GIsRunningUnattendedScript = true;
        Result.bIsConfirmed = true;
        StaticCastSharedPtr<SButton>( SaveButton )->SimulateClick();
    } );

    const bool bIsExecuted = Commands->TryExecuteAction( SaveAsCommand.ToSharedRef() );

    FSlateApplication::Get().GetOnModalLoopTickEvent().Remove( ModalTickHandle );

    return bIsExecuted;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
