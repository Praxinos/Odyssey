// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the links of the graph of the board editor, like the
// user does with the mouse on the pins: a wire dragged from a pin to
// another pin or to an empty place of the graph, the links of a pin
// moved with the Control key down, and a click on a pin with the Alt
// key down.
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "EdGraph/EdGraphPin.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "SGraphNode.h"
#include "SGraphPin.h"
#include "Widgets/SWidget.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardBoardTypes.h"
#include "Tests/InteractiveStoryboardBoardEditorDrivenTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** What the first steps of a test of the links did, shared by the steps of the test. */
struct FGraphLinksGesture
{
    /** True once a step did its part of the gesture: the next step only goes on then. */
    bool bIsStarted = false;

    /** Point of the screen where the mouse was pressed, when the gesture is done in two steps. */
    FVector2D GrabPoint = FVector2D::ZeroVector;

    /** Number of transactions of the editor before the gesture. */
    int32 TransactionCount = 0;
};

/**
 * Give the center, on the screen, of the pin of an end of a link in
 * the graph shown by a board editor.
 *
 * @param NodeId            Id of the widget of the node of the pin (see SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node()).
 * @param Endpoint          End of a link of the focused board.
 * @param bIsSource         True for the source of a link (an output pin), false for its target (an input pin).
 * @param PinDescription    Words naming the pin in the messages of the test.
 * @return                  False, and the test fails, if the pin has no widget or is not shown.
 */
inline bool
GraphLinksGetPinPoint( FAutomationTestBase& Test, FDrivenTestEditor& Editor, FName NodeId, const FInteractiveStoryboardEndpoint& Endpoint, bool bIsSource, const TCHAR* PinDescription, FVector2D& OutPoint )
{
    UInteractiveStoryboardBoardGraph* FocusedGraph = Editor.Toolkit ? Editor.Toolkit->GetFocusedGraph() : nullptr;
    UEdGraphPin* Pin = FocusedGraph ? FocusedGraph->FindEndpointPin( Endpoint, bIsSource ) : nullptr;
    const TSharedPtr<SGraphNode> NodeWidget = Editor.Toolkit ? FindNodeWidget( *Editor.Toolkit, NodeId ) : nullptr;
    // The widget of the pin is created by the engine
    const TSharedPtr<SGraphPin> PinWidget = NodeWidget.IsValid() && Pin ? NodeWidget->FindWidgetForPin( Pin ) : nullptr;

    return Test.TestTrue( FString::Printf( TEXT( "The pin of %s has a widget" ), PinDescription ), PinWidget.IsValid() )
        && Test.TestTrue( FString::Printf( TEXT( "The pin of %s is shown" ), PinDescription ), GetWidgetPointOnScreen( PinWidget.ToSharedRef(), FVector2f( 0.5f, 0.5f ), OutPoint ) );
}

/**
 * Give a point of the screen in an empty place of the graph shown by
 * a board editor: its nodes are on the left and at the top.
 *
 * @return  False, and the test fails, if the graph is not shown.
 */
inline bool
GraphLinksGetEmptyPoint( FAutomationTestBase& Test, FDrivenTestEditor& Editor, FVector2D& OutPoint )
{
    const TSharedPtr<SWidget> GraphTabContent = Editor.Toolkit ? FindGraphTabContent( *Editor.Toolkit ) : nullptr;
    const TSharedPtr<SWidget> GraphEditorBox = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::GraphEditorBox ) : nullptr;
    // The panel of the graph is created by the engine
    const TSharedPtr<SWidget> GraphPanel = GraphEditorBox.IsValid() ? FindWidgetOfType( GraphEditorBox.ToSharedRef(), TEXT( "SGraphPanel" ) ) : nullptr;

    return Test.TestTrue( TEXT( "The Graph tab shows a graph" ), GraphPanel.IsValid() )
        && Test.TestTrue( TEXT( "The graph is shown, with an empty place under its nodes" ), GetEmptyPointOfGraphPanel( GraphPanel.ToSharedRef(), OutPoint ) );
}

/**
 * Move the mouse to a point of the screen and press its left button
 * there, modifier keys being down or not, without releasing it: the
 * first half of a drag done in two steps of a test (see
 * GraphLinksDragPressedMouseWith()).
 */
inline void
GraphLinksPressMouseWith( const FVector2D& Point, const FModifierKeysState& ModifierKeys )
{
    PrepareMouseGesture();

    FSlateApplication::Get().SetCursorPos( Point );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, EKeys::Invalid, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEventWith( Point, Point, EKeys::LeftMouseButton, EKeys::LeftMouseButton, ModifierKeys ) );
}

/**
 * Move the mouse, its left button already pressed (see
 * GraphLinksPressMouseWith()), from a point of the screen to another
 * in several steps, then release the button, modifier keys being down
 * or not: the second half of a drag done in two steps of a test.
 */
inline void
GraphLinksDragPressedMouseWith( const FVector2D& From, const FVector2D& To, const FModifierKeysState& ModifierKeys, int32 StepCount = 8 )
{
    // Each move tells where the mouse comes from, like SimulateDrag() does
    FVector2D PreviousPoint = From;
    for( int32 Step = 1; Step <= StepCount; ++Step )
    {
        const FVector2D ExactPoint = FMath::Lerp( From, To, static_cast<double>( Step ) / StepCount );
        const FVector2D Point( FMath::RoundToInt32( ExactPoint.X ), FMath::RoundToInt32( ExactPoint.Y ) );
        FSlateApplication::Get().SetCursorPos( Point );
        FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEventWith( Point, PreviousPoint, EKeys::LeftMouseButton, EKeys::Invalid, ModifierKeys ) );
        PreviousPoint = Point;
    }

    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( PreviousPoint, PreviousPoint, EKeys::Invalid, EKeys::LeftMouseButton, ModifierKeys ) );
}

/**
 * Give up a drag whose second half cannot be done: what is dragged is
 * dropped nowhere, and the left button of the mouse, pressed at a
 * point of the screen (see GraphLinksPressMouseWith()), is released.
 */
inline void
GraphLinksCancelPressedMouse( const FVector2D& Point )
{
    FSlateApplication::Get().CancelDragDrop();
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, EKeys::LeftMouseButton, MakeNoModifierKeys() ) );
}

/**
 * First half of the move of a link with the Control key down: press
 * the mouse, the key being down, on the input pin In of the panel B,
 * which ends the link coming from the output OutA of the panel A.
 *
 * The engine removes the links of the pin when the mouse is pressed,
 * and then drags a wire from their other ends. Removing the links
 * makes the graph create the widgets of its nodes again, on its next
 * tick: the wire is only dropped on a pin in a next step of the test
 * (see GraphLinksDropMovedLinkOnOutputValue()), like the user needs
 * the time to move the mouse.
 *
 * @return  False, and the test fails, if the pin is not shown: the mouse is then not pressed.
 */
inline bool
GraphLinksPressControlOnLinkedInputPin( FAutomationTestBase& Test, FDrivenTestEditor& Editor, FGraphLinksGesture& Gesture )
{
    FVector2D GrabPoint;
    if( !GraphLinksGetPinPoint( Test, Editor, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor.Boards.B->GetId() ), PanelValue( Editor.Boards.B, TEXT( "In" ) ), /* bIsSource */ false, TEXT( "the input of the panel B" ), GrabPoint ) )
        return false;

    Test.TestTrue( TEXT( "The output of the panel A is linked to the input of the panel B before the drag" ), HasTestLink( Editor.Boards.Root, PanelValue( Editor.Boards.A, TEXT( "OutA" ) ), PanelValue( Editor.Boards.B, TEXT( "In" ) ) ) );

    Gesture.TransactionCount = GEditor->Trans->GetQueueLength();
    Gesture.GrabPoint = GrabPoint;
    GraphLinksPressMouseWith( GrabPoint, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );
    Gesture.bIsStarted = true;

    return true;
}

/**
 * Second half of the move of a link with the Control key down (see
 * GraphLinksPressControlOnLinkedInputPin()): move the mouse to the
 * pin of the output value End of the board, and release it there.
 *
 * @return  False, and the test fails, if the link is not dragged anymore or if the pin is not shown: the drag is then given up.
 */
inline bool
GraphLinksDropMovedLinkOnOutputValue( FAutomationTestBase& Test, FDrivenTestEditor& Editor, const FGraphLinksGesture& Gesture )
{
    FVector2D DropPoint;
    if( !Test.TestTrue( TEXT( "The link of the pin pressed with the Control key down is still dragged once the graph is drawn again" ), FSlateApplication::Get().IsDragDropping() )
        || !GraphLinksGetPinPoint( Test, Editor, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ), BoardValue( TEXT( "End" ) ), /* bIsSource */ false, TEXT( "the output value of the board" ), DropPoint ) )
    {
        GraphLinksCancelPressedMouse( Gesture.GrabPoint );
        return false;
    }

    GraphLinksDragPressedMouseWith( Gesture.GrabPoint, DropPoint, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );

    return true;
}

/**
 * Drag a wire from the output OutB of the panel B, which has no link,
 * and drop it in an empty place of the graph: the graph then opens
 * its menu, on a next tick.
 *
 * @return  False, and the test fails, if the pin or the graph is not shown: nothing is dragged then.
 */
inline bool
GraphLinksDropWireInEmptyPlace( FAutomationTestBase& Test, FDrivenTestEditor& Editor )
{
    FVector2D SourcePoint;
    FVector2D EmptyPoint;
    if( !GraphLinksGetPinPoint( Test, Editor, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor.Boards.B->GetId() ), PanelValue( Editor.Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true, TEXT( "the output without link of the panel B" ), SourcePoint )
        || !GraphLinksGetEmptyPoint( Test, Editor, EmptyPoint ) )
        return false;

    SimulateDrag( SourcePoint, EmptyPoint );

    return true;
}

/**
 * Click on the entry adding an output value, in the menu opened by a
 * wire dropped in an empty place of the graph (see
 * GraphLinksDropWireInEmptyPlace()).
 *
 * @return  False, and the test fails, if the entry is not shown: the menu is then closed.
 */
inline bool
GraphLinksClickAddOutputValueEntry( FAutomationTestBase& Test )
{
    const TSharedPtr<SWidget> MenuEntry = FindTextInWindows( TEXT( "Add Output Value" ) );
    FVector2D EntryPoint;
    if( !Test.TestTrue( TEXT( "A wire dropped in an empty place of the graph opens a menu with an entry adding an output value" ), MenuEntry.IsValid() )
        || !Test.TestTrue( TEXT( "The entry is shown" ), GetWidgetPointOnScreen( MenuEntry.ToSharedRef(), FVector2f( 0.5f, 0.5f ), EntryPoint ) ) )
    {
        FSlateApplication::Get().DismissAllMenus();
        return false;
    }

    SimulateClick( EntryPoint );

    return true;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksDraggedWireTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.WireDraggedBetweenPinsLinksThemInOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksDraggedWireTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // The output OutB of the panel B has no link; the output value End of the board accepts several
        UInteractiveStoryboardBoardGraph* RootGraph = Editor->Toolkit->GetFocusedGraph();
        UEdGraphPin* SourcePin = RootGraph->FindEndpointPin( PanelValue( Editor->Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = RootGraph->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        const TSharedPtr<SGraphNode> SourceNodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
        const TSharedPtr<SGraphNode> TargetNodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ) );
        // The widgets of the pins are created by the engine
        const TSharedPtr<SGraphPin> SourcePinWidget = SourceNodeWidget.IsValid() && SourcePin ? SourceNodeWidget->FindWidgetForPin( SourcePin ) : nullptr;
        const TSharedPtr<SGraphPin> TargetPinWidget = TargetNodeWidget.IsValid() && TargetPin ? TargetNodeWidget->FindWidgetForPin( TargetPin ) : nullptr;

        FVector2D SourcePoint;
        FVector2D TargetPoint;
        if( TestTrue( TEXT( "The two pins have widgets" ), SourcePinWidget.IsValid() && TargetPinWidget.IsValid() )
            && TestTrue( TEXT( "The source pin is shown" ), GetWidgetPointOnScreen( SourcePinWidget.ToSharedRef(), FVector2f( 0.5f, 0.5f ), SourcePoint ) )
            && TestTrue( TEXT( "The target pin is shown" ), GetWidgetPointOnScreen( TargetPinWidget.ToSharedRef(), FVector2f( 0.5f, 0.5f ), TargetPoint ) ) )
        {
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            SimulateDrag( SourcePoint, TargetPoint );

            TestTrue( TEXT( "The wire dragged from a pin to another links them in the board" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestEqual( TEXT( "The wire is one transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount + 1 );

            TestTrue( TEXT( "The wire is undone" ), GEditor->UndoTransaction() );
            TestFalse( TEXT( "The link is removed by one undo" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksReplacedLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.WireDraggedFromLinkedOutputPinReplacesItsLinkInOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksReplacedLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // The output OutA of the panel A is already linked to the panel B: an output has one link at most
        FVector2D SourcePoint;
        FVector2D TargetPoint;
        if( GraphLinksGetPinPoint( *this, Editor.Get(), SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true, TEXT( "the linked output of the panel A" ), SourcePoint )
            && GraphLinksGetPinPoint( *this, Editor.Get(), SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ), BoardValue( TEXT( "End" ) ), /* bIsSource */ false, TEXT( "the output value of the board" ), TargetPoint ) )
        {
            TestTrue( TEXT( "The output of the panel A is linked to the input of the panel B before the drag" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            SimulateDrag( SourcePoint, TargetPoint );

            TestTrue( TEXT( "The wire dragged from a linked output pin to another pin links them in the board" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestFalse( TEXT( "The previous link of the output pin is removed" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            TestEqual( TEXT( "The board still has four links: the link is replaced" ), Editor->Boards.Root->GetLinks().Num(), 4 );
            TestEqual( TEXT( "The replacement of the link is one transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount + 1 );

            TestTrue( TEXT( "The wire is undone" ), GEditor->UndoTransaction() );
            TestTrue( TEXT( "The previous link is back after one undo" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            TestFalse( TEXT( "The new link is removed by the same undo" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksMovedLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.ControlDragOfLinkedInputPinMovesItsLinkToDroppedPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksMovedLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphLinksGesture> Gesture = MakeShared<FGraphLinksGesture>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        GraphLinksPressControlOnLinkedInputPin( *this, Editor.Get(), Gesture.Get() );
    }, DrawDelay ) );

    // The graph draws its nodes again once the links of the pressed pin are removed: the wire is dropped on a pin drawn again
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        if( Gesture->bIsStarted && GraphLinksDropMovedLinkOnOutputValue( *this, Editor.Get(), Gesture.Get() ) )
        {
            // The link is grabbed by its end on the input pin: its source, the output of the panel A, is kept
            TestTrue( TEXT( "The link dragged from an input pin with the Control key down leads to the pin it is dropped on" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestFalse( TEXT( "The link does not lead to the pin it is dragged from anymore" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            TestEqual( TEXT( "The board still has four links: the link is moved" ), Editor->Boards.Root->GetLinks().Num(), 4 );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksMovedLinkUndoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.ControlDragOfLinkedInputPinIsTwoUndoSteps", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksMovedLinkUndoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphLinksGesture> Gesture = MakeShared<FGraphLinksGesture>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        GraphLinksPressControlOnLinkedInputPin( *this, Editor.Get(), Gesture.Get() );
    }, DrawDelay ) );

    // The graph draws its nodes again once the links of the pressed pin are removed: the wire is dropped on a pin drawn again
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        if( Gesture->bIsStarted && GraphLinksDropMovedLinkOnOutputValue( *this, Editor.Get(), Gesture.Get() ) )
        {
            // The engine moves a link in two steps: it removes the link when the mouse is pressed, then creates the new link when it is released
            TestEqual( TEXT( "The move of a link with the Control key down is two transactions" ), GEditor->Trans->GetQueueLength(), Gesture->TransactionCount + 2 );

            TestTrue( TEXT( "The new link is undone" ), GEditor->UndoTransaction() );
            TestTrue( TEXT( "The removal of the link is undone" ), GEditor->UndoTransaction() );
            TestTrue( TEXT( "The link leads again to the pin it was dragged from after two undos" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            TestFalse( TEXT( "The link does not lead to the pin it was dropped on anymore after the two undos" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireMenuTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.WireDroppedInEmptyPlaceOpensMenuOfNodesItsPinCanBeLinkedTo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireMenuTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphLinksGesture> Gesture = MakeShared<FGraphLinksGesture>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        Gesture->bIsStarted = GraphLinksDropWireInEmptyPlace( *this, Editor.Get() );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        if( Gesture->bIsStarted )
        {
            // The wire comes from an output pin, a source of links: an output value of the board is a target, an input value is another source
            TestTrue( TEXT( "The menu of a wire dropped from an output pin has the entry adding an output value" ), FindTextInWindows( TEXT( "Add Output Value" ) ).IsValid() );
            TestFalse( TEXT( "The menu of a wire dropped from an output pin has no entry adding an input value" ), FindTextInWindows( TEXT( "Add Input Value" ) ).IsValid() );
        }

        // The menu must not stay opened for the next tests
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.EntryOfMenuOfDroppedWireAddsNodeLinkedToItsPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphLinksGesture> Gesture = MakeShared<FGraphLinksGesture>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        Gesture->bIsStarted = GraphLinksDropWireInEmptyPlace( *this, Editor.Get() );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        if( Gesture->bIsStarted && GraphLinksClickAddOutputValueEntry( *this ) )
        {
            TestTrue( TEXT( "A click on the entry adds an output value to the board" ), Editor->Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
            TestTrue( TEXT( "The pin the wire was dragged from is linked to the new value" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "Output" ) ) ) );
        }

        // The menu must not stay opened for the next tests
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireSelectionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.EntryOfMenuOfDroppedWireSelectsNewNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphLinksGesture> Gesture = MakeShared<FGraphLinksGesture>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        Gesture->bIsStarted = GraphLinksDropWireInEmptyPlace( *this, Editor.Get() );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        if( Gesture->bIsStarted )
        {
            TestTrue( TEXT( "No node is selected before the click on the entry" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

            if( GraphLinksClickAddOutputValueEntry( *this ) )
            {
                TestTrue( TEXT( "The node added by the entry is the only selected node" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "Output" ) ) } );
            }
        }

        // The menu must not stay opened for the next tests
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireUndoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.EntryOfMenuOfDroppedWireIsOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksDroppedWireUndoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphLinksGesture> Gesture = MakeShared<FGraphLinksGesture>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        // The wire dropped in an empty place changes nothing yet: the transactions are counted from here
        Gesture->TransactionCount = GEditor->Trans->GetQueueLength();
        Gesture->bIsStarted = GraphLinksDropWireInEmptyPlace( *this, Editor.Get() );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Gesture]()
    {
        if( Gesture->bIsStarted && GraphLinksClickAddOutputValueEntry( *this ) )
        {
            TestEqual( TEXT( "The wire dropped in an empty place and the node added from its menu are one transaction" ), GEditor->Trans->GetQueueLength(), Gesture->TransactionCount + 1 );
            TestEqual( TEXT( "The transaction is named after the added node" ), GetLastTestTransactionName(), FString( TEXT( "Add Output Value in TestBoard" ) ) );

            TestTrue( TEXT( "The addition from the menu is undone" ), GEditor->UndoTransaction() );
            TestTrue( TEXT( "The added value is removed from the board by one undo" ), Editor->Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
            TestEqual( TEXT( "The link to the added value is removed by the same undo: the board has its four links" ), Editor->Boards.Root->GetLinks().Num(), 4 );
        }

        // The menu must not stay opened for the next tests
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksAltClickTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.AltClickOnPinBreaksItsLinks", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksAltClickTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // The output OutA of the panel A is linked to the panel B
        UEdGraphPin* Pin = Editor->Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true );
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        // The widget of the pin is created by the engine
        const TSharedPtr<SGraphPin> PinWidget = NodeWidget.IsValid() && Pin ? NodeWidget->FindWidgetForPin( Pin ) : nullptr;
        FVector2D PinPoint;
        if( TestTrue( TEXT( "The pin has a widget" ), PinWidget.IsValid() ) && TestTrue( TEXT( "The pin is shown" ), GetWidgetPointOnScreen( PinWidget.ToSharedRef(), FVector2f( 0.5f, 0.5f ), PinPoint ) ) )
        {
            TestTrue( TEXT( "The pin is linked before the click" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );

            SimulateClickWith( PinPoint, EKeys::LeftMouseButton, MakeModifierKeys( /* bIsControlDown */ false, /* bIsShiftDown */ false, /* bIsAltDown */ true ) );

            TestFalse( TEXT( "A click on the pin with the Alt key down removes its link" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksRefusedInputsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.WireDroppedFromInputPinOnInputPinCreatesNoLink", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksRefusedInputsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // Two targets of links: the input In of the panel B, and the output value End of the board
        FVector2D SourcePoint;
        FVector2D TargetPoint;
        if( GraphLinksGetPinPoint( *this, Editor.Get(), SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ), PanelValue( Editor->Boards.B, TEXT( "In" ) ), /* bIsSource */ false, TEXT( "the input of the panel B" ), SourcePoint )
            && GraphLinksGetPinPoint( *this, Editor.Get(), SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ), BoardValue( TEXT( "End" ) ), /* bIsSource */ false, TEXT( "the output value of the board" ), TargetPoint ) )
        {
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            SimulateDrag( SourcePoint, TargetPoint );

            TestEqual( TEXT( "A wire dropped from an input pin on another input pin adds no link to the board" ), Editor->Boards.Root->GetLinks().Num(), 4 );
            TestTrue( TEXT( "The link of the pin the wire is dragged from is kept" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            TestEqual( TEXT( "The refused wire leaves no transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphLinksRefusedOutputsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphLinks.WireDroppedFromOutputPinOnOutputPinCreatesNoLink", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphLinksRefusedOutputsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // Two sources of links: the output OutB of the panel B, without link, and the output OutA of the panel A, linked to the panel B
        FVector2D SourcePoint;
        FVector2D TargetPoint;
        if( GraphLinksGetPinPoint( *this, Editor.Get(), SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ), PanelValue( Editor->Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true, TEXT( "the output without link of the panel B" ), SourcePoint )
            && GraphLinksGetPinPoint( *this, Editor.Get(), SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true, TEXT( "the linked output of the panel A" ), TargetPoint ) )
        {
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            SimulateDrag( SourcePoint, TargetPoint );

            TestEqual( TEXT( "A wire dropped from an output pin on another output pin adds no link to the board" ), Editor->Boards.Root->GetLinks().Num(), 4 );
            TestTrue( TEXT( "The link of the pin the wire is dropped on is kept" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            TestEqual( TEXT( "The refused wire leaves no transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
