// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the nodes of the graph of the board editor with the
// mouse, like the user does: the drag of one or several nodes, the
// double click on a node, the selection (click, click with the
// Control key, click in an empty place, marquee), the Straighten
// Connections key, and the view each visited board keeps.
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "CoreMinimal.h"
#include "EdGraph/EdGraphNode.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "GraphEditor.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "SGraphNode.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SWidget.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorDrivenTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * Time left to a notification of the board editor to go away, in
 * seconds: a notification is shown in its own window, in front of a
 * corner of the editor, where it would take the clicks of the next
 * test. The board editor shows its notifications 4 seconds, and they
 * fade out after.
 */
inline constexpr float GraphNodesNotificationDelay = 6.f;

/** What a step of a test of the nodes of the graph tells to the next step. */
struct FGraphNodesDrivenProgress
{
    /**
     * True if the previous step did its gesture: a step which did not
     * find its widget must not be followed by gestures sent to an
     * editor which is not in the expected state.
     */
    bool bIsPreviousStepDone = false;
};

/**
 * Give the point of the title of a node of the focused graph, on the
 * screen: where the user clicks on a node or grabs it, away from its
 * pins.
 *
 * @param NodeId    Id of the widget of the node (see SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node()).
 * @param OutPoint  Point on the screen.
 * @return          False if the node has no widget, or if its widget is not shown.
 */
inline bool
GetGraphNodesTitlePoint( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId, FVector2D& OutPoint )
{
    const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( Toolkit, NodeId );

    return NodeWidget.IsValid() && GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), OutPoint );
}

/**
 * Give a point of an empty place of the focused graph, on the screen:
 * on the left of a node of the column of the panels, at the height of
 * its title.
 *
 * The nodes of the test boards were never placed: they are in three
 * columns, 400 apart, and a node is far less wide. The place between
 * the column of the input values and the column of the panels is
 * empty, and the wires going through it are lower, at the height of
 * the pins.
 *
 * @param PanelNodeId   Id of the widget of the node of a panel never placed.
 * @param OutPoint      Point on the screen.
 * @return              False if the node has no widget, or if its widget is not shown.
 */
inline bool
GetGraphNodesEmptyPoint( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName PanelNodeId, FVector2D& OutPoint )
{
    const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( Toolkit, PanelNodeId );
    FVector2D NodeLeftPoint;
    if( !NodeWidget.IsValid() || !GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.f, 0.12f ), NodeLeftPoint ) )
        return false;

    OutPoint = NodeLeftPoint + FVector2D( -40., 0. );
    return true;
}

/** Return the keys of the nodes selected in a graph editor of a board, in no given order. */
inline TArray<FInteractiveStoryboardBoardEditorNodeKey>
GetGraphNodesKeysSelectedInGraphEditor( const SGraphEditor& VisitedGraphEditor )
{
    TArray<FInteractiveStoryboardBoardEditorNodeKey> SelectedKeys;
    for( const UObject* SelectedNode : VisitedGraphEditor.GetSelectedNodes() )
    {
        if( const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( SelectedNode ) )
        {
            SelectedKeys.Add( BoardNode->GetKey() );
        }
    }

    return SelectedKeys;
}

/**
 * Return true if keys of nodes are the expected ones, whatever their
 * order: the graph editor gives the nodes selected together (marquee,
 * click with the Control key) in an order which is not the one of
 * the gesture.
 *
 * @param ExpectedKeys  Expected keys, all different.
 */
inline bool
HasGraphNodesSameKeys( const TArray<FInteractiveStoryboardBoardEditorNodeKey>& Keys, const TArray<FInteractiveStoryboardBoardEditorNodeKey>& ExpectedKeys )
{
    if( Keys.Num() != ExpectedKeys.Num() )
        return false;

    for( const FInteractiveStoryboardBoardEditorNodeKey& ExpectedKey : ExpectedKeys )
    {
        if( !Keys.Contains( ExpectedKey ) )
            return false;
    }

    return true;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesDragNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.DraggedNodeIsMovedInOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesDragNodeTest::RunTest( const FString& Parameters )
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
        // The panel A was never placed: its node is the first of the column of the panels, at (400, 0), on the grid of the graph
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        FVector2D GrabPoint;
        // In the title of the node, away from its pins
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), GrabPoint ) ) )
        {
            TestFalse( TEXT( "The panel has no stored position before the drag" ), Editor->Boards.A->GetEditorNodePosition().IsSet() );
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            // The graph is shown without zoom, and the move is a multiple of its grid
            SimulateDrag( GrabPoint, GrabPoint + FVector2D( 128., 64. ) );

            TestTrue( TEXT( "The position of the dragged node is stored in its panel" ), Editor->Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 528, 64 ) ) );
            TestEqual( TEXT( "The drag is one transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount + 1 );
            TestEqual( TEXT( "The transaction is the one of the graph editor" ), GetLastTestTransactionName(), FString( TEXT( "Move Node" ) ) );

            TestTrue( TEXT( "The drag is undone" ), GEditor->UndoTransaction() );
            const UEdGraphNode* NodeOfA = Editor->Toolkit->GetFocusedGraph()->FindPanelNode( Editor->Boards.A );
            TestTrue( TEXT( "The node is back at its first place after one undo" ), NodeOfA && NodeOfA->NodePosX == 400 && NodeOfA->NodePosY == 0 );

            TestFalse( TEXT( "No position is stored for the node of the panel after the undo, like before the drag" ), Editor->Boards.A->GetEditorNodePosition().IsSet() );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesDragSelectedNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.DraggedSelectedNodesAreAllMovedInOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesDragSelectedNodesTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphNodesDrivenProgress> Progress = MakeShared<FGraphNodesDrivenProgress>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        FVector2D PointOfA;
        if( TestTrue( TEXT( "The node of the panel A is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PointOfA ) ) )
        {
            SimulateClick( PointOfA );
            Progress->bIsPreviousStepDone = true;
        }
    }, DrawDelay ) );

    // The graph editor reads the wire under the mouse when it is drawn: the click with the Control key is done once
    // the graph is drawn with the mouse over the title of a node, away from the wires, as this click on a wire unlinks it
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        // The panels were never placed: their nodes are the first ones of the column of the panels, at (400, 0) and (400, 160)
        FVector2D PointOfA;
        FVector2D PointOfB;
        if( Progress->bIsPreviousStepDone
            && TestTrue( TEXT( "The node of the panel A is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PointOfA ) )
            && TestTrue( TEXT( "The node of the panel B is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ), PointOfB ) ) )
        {
            SimulateClickWith( PointOfB, EKeys::LeftMouseButton, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );
            TestTrue( TEXT( "The two panels are selected before the drag" ), HasGraphNodesSameKeys( Editor->Toolkit->GetViewModel()->GetSelectedNodes(), { PanelKey( Editor->Boards.A ), PanelKey( Editor->Boards.B ) } ) );
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            // The graph is shown without zoom, and the move is a multiple of its grid
            SimulateDrag( PointOfA, PointOfA + FVector2D( 128., 64. ) );

            TestTrue( TEXT( "The position of the dragged node is stored in its panel" ), Editor->Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 528, 64 ) ) );
            TestTrue( TEXT( "The position of the other selected node, moved with the dragged node, is stored in its panel" ), Editor->Boards.B->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 528, 224 ) ) );
            TestEqual( TEXT( "The drag of the two nodes is one transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount + 1 );
            TestEqual( TEXT( "The transaction is the one of the graph editor for several nodes" ), GetLastTestTransactionName(), FString( TEXT( "Move Nodes" ) ) );

            TestTrue( TEXT( "The drag is undone" ), GEditor->UndoTransaction() );
            const UEdGraphNode* NodeOfA = Editor->Toolkit->GetFocusedGraph()->FindPanelNode( Editor->Boards.A );
            const UEdGraphNode* NodeOfB = Editor->Toolkit->GetFocusedGraph()->FindPanelNode( Editor->Boards.B );
            TestTrue( TEXT( "The dragged node is back at its first place after one undo" ), NodeOfA && NodeOfA->NodePosX == 400 && NodeOfA->NodePosY == 0 );
            TestTrue( TEXT( "The other node is back at its first place after the same undo" ), NodeOfB && NodeOfB->NodePosX == 400 && NodeOfB->NodePosY == 160 );
            TestFalse( TEXT( "No position is stored for the dragged node after the undo, like before the drag" ), Editor->Boards.A->GetEditorNodePosition().IsSet() );
            TestFalse( TEXT( "No position is stored for the other node after the undo, like before the drag" ), Editor->Boards.B->GetEditorNodePosition().IsSet() );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesDoubleClickOnBoardPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.DoubleClickOnNodeOfBoardPanelEntersItsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesDoubleClickOnBoardPanelTest::RunTest( const FString& Parameters )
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

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            SimulateDoubleClick( NodePoint );

            TestTrue( TEXT( "A double click on the node of a board panel focuses the board it plays" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesDoubleClickOnValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.DoubleClickOnNodeOfValueKeepsFocus", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesDoubleClickOnValueTest::RunTest( const FString& Parameters )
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

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the input value is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ), NodePoint ) ) )
        {
            TestTrue( TEXT( "No node is selected before the double click" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

            SimulateDoubleClick( NodePoint );

            TestTrue( TEXT( "The double click reaches the node of the value: it is the selected node" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ) } );
            TestTrue( TEXT( "The root board is still focused after a double click on the node of a value" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Root );
            TestEqual( TEXT( "No board is entered by a double click on the node of a value" ), Editor->Toolkit->GetViewModel()->GetFocusDepth(), 0 );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesDoubleClickOnCyclePanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.DoubleClickOnNodeOfPanelMakingCycleIsRefusedWithReason", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesDoubleClickOnCyclePanelTest::RunTest( const FString& Parameters )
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

    // Sub plays the root board: entering this panel from Sub, entered from the root board, would enter the root board from itself
    UInteractiveStoryboardBoardPanel* BackToRoot = NewObject<UInteractiveStoryboardBoardPanel>( Editor->Boards.Sub );
    BackToRoot->SetBoard( Editor->Boards.Root );
    Editor->Boards.Sub->AddPanel( BackToRoot );
    const FGuid BackToRootId = BackToRoot->GetId();

    TestTrue( TEXT( "The board played by the panel A is entered" ), Editor->Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Editor->Boards.A ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, BackToRootId]()
    {
        // The two test boards have the same name
        const FString Reason = TEXT( "The board TestBoard is already entered: a board cannot be entered from itself" );

        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel playing the root board is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), BackToRootId ), NodePoint ) ) )
        {
            TestFalse( TEXT( "No notification tells the reason before the double click" ), FindTextInWindows( Reason ).IsValid() );

            SimulateDoubleClick( NodePoint );

            TestTrue( TEXT( "The board Sub is still focused after a double click on a panel playing a board already entered" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
            TestEqual( TEXT( "No other board is entered" ), Editor->Toolkit->GetViewModel()->GetFocusDepth(), 1 );
        }
    }, DrawDelay ) );

    // The window of the notification is shown on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this]()
    {
        TestTrue( TEXT( "A notification tells why the board of the panel is not entered" ), FindTextInWindows( TEXT( "The board TestBoard is already entered: a board cannot be entered from itself" ) ).IsValid() );
    }, DrawDelay ) );

    // The notification is left the time to go away: it would be in front of a corner of the editor of the next test
    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        Editor->Close();
    }, GraphNodesNotificationDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesClickSelectsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.ClickOnNodeSelectsIt", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesClickSelectsTest::RunTest( const FString& Parameters )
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

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the output value is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ), NodePoint ) ) )
        {
            TestTrue( TEXT( "No node is selected before the click" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

            SimulateClick( NodePoint );

            TestTrue( TEXT( "A click on a node of the graph makes it the only selected node of the editor" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "End" ) ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesControlClickTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.ControlClickOnNodeAddsItToSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesControlClickTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphNodesDrivenProgress> Progress = MakeShared<FGraphNodesDrivenProgress>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        FVector2D PointOfA;
        if( TestTrue( TEXT( "The node of the panel A is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PointOfA ) ) )
        {
            SimulateClick( PointOfA );
            Progress->bIsPreviousStepDone = true;
        }
    }, DrawDelay ) );

    // The graph editor reads the wire under the mouse when it is drawn: the click with the Control key is done once
    // the graph is drawn with the mouse over the title of a node, away from the wires, as this click on a wire unlinks it
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        FVector2D PointOfEnd;
        if( Progress->bIsPreviousStepDone && TestTrue( TEXT( "The node of the output value is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ), PointOfEnd ) ) )
        {
            TestTrue( TEXT( "The clicked panel is the only selected node before the click with the Control key" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Editor->Boards.A ) } );

            SimulateClickWith( PointOfEnd, EKeys::LeftMouseButton, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );

            TestTrue( TEXT( "A click with the Control key down on another node adds it to the selected nodes of the editor" ), HasGraphNodesSameKeys( Editor->Toolkit->GetViewModel()->GetSelectedNodes(), { PanelKey( Editor->Boards.A ), OutputKey( TEXT( "End" ) ) } ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesClickOnEmptyPlaceTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.ClickOnEmptyPlaceOfGraphClearsSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesClickOnEmptyPlaceTest::RunTest( const FString& Parameters )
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

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const FName NodeIdOfA = SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() );
        FVector2D PointOfA;
        FVector2D EmptyPoint;
        if( TestTrue( TEXT( "The node of the panel A is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, NodeIdOfA, PointOfA ) )
            && TestTrue( TEXT( "The graph has an empty place on the left of the node of the panel A" ), GetGraphNodesEmptyPoint( *Editor->Toolkit, NodeIdOfA, EmptyPoint ) ) )
        {
            SimulateClick( PointOfA );
            TestTrue( TEXT( "The clicked panel is selected before the click in the empty place" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Editor->Boards.A ) } );

            SimulateClick( EmptyPoint );

            TestTrue( TEXT( "A click in an empty place of the graph leaves no selected node in the editor" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesMarqueeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.MarqueeDraggedOverNodesSelectsThem", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesMarqueeTest::RunTest( const FString& Parameters )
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

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // The node of the panel B is under the node of the panel A, in the column of the panels: a marquee from the left
        // of the title of A to the middle of B goes over these two nodes only, the nodes of the values being in other columns
        const TSharedPtr<SGraphNode> NodeWidgetOfB = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
        FVector2D EmptyPoint;
        FVector2D CenterOfB;
        if( TestTrue( TEXT( "The graph has an empty place on the left of the node of the panel A" ), GetGraphNodesEmptyPoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), EmptyPoint ) )
            && TestTrue( TEXT( "The node of the panel B has a widget" ), NodeWidgetOfB.IsValid() )
            && TestTrue( TEXT( "The node of the panel B is shown" ), GetWidgetPointOnScreen( NodeWidgetOfB.ToSharedRef(), FVector2f( 0.5f, 0.5f ), CenterOfB ) ) )
        {
            TestTrue( TEXT( "No node is selected before the marquee" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

            SimulateDrag( EmptyPoint, CenterOfB );

            TestTrue( TEXT( "A marquee dragged from an empty place over two nodes makes them the selected nodes of the editor" ), HasGraphNodesSameKeys( Editor->Toolkit->GetViewModel()->GetSelectedNodes(), { PanelKey( Editor->Boards.A ), PanelKey( Editor->Boards.B ) } ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesSelectedFromBoardTabTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.NodeSelectedFromBoardTabIsSelectedInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesSelectedFromBoardTabTest::RunTest( const FString& Parameters )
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

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // The node is selected outside the graph, by its row in the list of the Board tab: the graph gets it from the view-model
        const TSharedPtr<SWidget> BoardTabContent = FindBoardTabContent( *Editor->Toolkit );
        const TSharedPtr<SWidget> Row = BoardTabContent.IsValid() ? FindWidgetById( BoardTabContent.ToSharedRef(), SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Output" ), TEXT( "End" ) ) ) : nullptr;
        const TSharedPtr<SGraphEditor> RootGraphEditor = FindFocusedGraphEditor( *Editor->Toolkit );
        FVector2D RowPoint;
        if( TestTrue( TEXT( "The Graph tab shows a graph editor" ), RootGraphEditor.IsValid() )
            && TestTrue( TEXT( "The list of the Board tab has a row for the output value" ), Row.IsValid() )
            && TestTrue( TEXT( "The row is shown" ), GetWidgetPointOnScreen( Row.ToSharedRef(), FVector2f( 0.5f, 0.5f ), RowPoint ) ) )
        {
            TestTrue( TEXT( "No node is selected in the graph before the click" ), RootGraphEditor->GetSelectedNodes().IsEmpty() );

            SimulateClick( RowPoint );

            TestTrue( TEXT( "The node selected in the editor from the Board tab is the only node selected in the graph" ), GetGraphNodesKeysSelectedInGraphEditor( *RootGraphEditor ) == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "End" ) ) } );
            TestEqual( TEXT( "The graph has no other selected object" ), RootGraphEditor->GetSelectedNodes().Num(), 1 );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesStraightenKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.StraightenKeyAlignsSelectedLinkedNodesInOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesStraightenKeyTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphNodesDrivenProgress> Progress = MakeShared<FGraphNodesDrivenProgress>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        FVector2D PointOfA;
        if( TestTrue( TEXT( "The node of the panel A is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PointOfA ) ) )
        {
            SimulateClick( PointOfA );
            Progress->bIsPreviousStepDone = true;
        }
    }, DrawDelay ) );

    // The graph editor reads the wire under the mouse when it is drawn: the click with the Control key is done once
    // the graph is drawn with the mouse over the title of a node, away from the wires, as this click on a wire unlinks it
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        FVector2D PointOfB;
        if( Progress->bIsPreviousStepDone && TestTrue( TEXT( "The node of the panel B is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ), PointOfB ) ) )
        {
            // The click also gives the keyboard to the graph
            SimulateClickWith( PointOfB, EKeys::LeftMouseButton, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );
            TestTrue( TEXT( "The two panels are selected before the key" ), HasGraphNodesSameKeys( Editor->Toolkit->GetViewModel()->GetSelectedNodes(), { PanelKey( Editor->Boards.A ), PanelKey( Editor->Boards.B ) } ) );
            TestTrue( TEXT( "The panels have no stored position before the key" ), !Editor->Boards.A->GetEditorNodePosition().IsSet() && !Editor->Boards.B->GetEditorNodePosition().IsSet() );
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            // The Straighten Connections command of the graph editor
            SimulateKey( EKeys::Q );

            // The panels were never placed: their nodes are at (400, 0) and (400, 160). The output OutA of A is linked
            // to the input In of B, and these two pins are at the same height in their nodes: the wire is straight when
            // the two nodes are at the same height. The graph editor moves one of the two nodes, the other one staying
            // where it is, and computes the new height from the widgets, with a rounding error of at most 1 when the
            // node A is the one going down.
            const TOptional<FIntPoint> PositionOfA = Editor->Boards.A->GetEditorNodePosition();
            const TOptional<FIntPoint> PositionOfB = Editor->Boards.B->GetEditorNodePosition();
            const bool bIsBMovedUp = PositionOfB == TOptional<FIntPoint>( FIntPoint( 400, 0 ) ) && !PositionOfA.IsSet();
            const bool bIsAMovedDown = PositionOfA.IsSet() && PositionOfA.GetValue().X == 400 && FMath::Abs( PositionOfA.GetValue().Y - 160 ) <= 1 && !PositionOfB.IsSet();
            TestTrue( TEXT( "The Q key moves one of the two selected linked nodes to the height of the other, and its new position is stored in its panel" ), bIsBMovedUp || bIsAMovedDown );
            TestEqual( TEXT( "The move is one transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount + 1 );
            TestEqual( TEXT( "The transaction is the one of the command of the graph editor" ), GetLastTestTransactionName(), FString( TEXT( "Straighten Connection(s)" ) ) );

            TestTrue( TEXT( "The move is undone" ), GEditor->UndoTransaction() );
            TestTrue( TEXT( "No position is stored for the panels after one undo, like before the key" ), !Editor->Boards.A->GetEditorNodePosition().IsSet() && !Editor->Boards.B->GetEditorNodePosition().IsSet() );
            const UEdGraphNode* NodeOfA = Editor->Toolkit->GetFocusedGraph()->FindPanelNode( Editor->Boards.A );
            const UEdGraphNode* NodeOfB = Editor->Toolkit->GetFocusedGraph()->FindPanelNode( Editor->Boards.B );
            TestTrue( TEXT( "The two nodes are back at their first places after the undo" ), NodeOfA && NodeOfA->NodePosX == 400 && NodeOfA->NodePosY == 0 && NodeOfB && NodeOfB->NodePosX == 400 && NodeOfB->NodePosY == 160 );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesRootBoardViewTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.RootBoardKeepsItsViewWhenLeftAndFocusedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesRootBoardViewTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphNodesDrivenProgress> Progress = MakeShared<FGraphNodesDrivenProgress>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        // The view of the graph of the root board is moved once the graph editor has shown its graph the first time:
        // it then chooses a view by itself. The nodes stay in view, the node of the panel A being at (400, 0)
        const TSharedPtr<SGraphEditor> RootGraphEditor = FindFocusedGraphEditor( *Editor->Toolkit );
        if( TestTrue( TEXT( "The Graph tab shows the graph editor of the root board" ), RootGraphEditor.IsValid() ) )
        {
            RootGraphEditor->SetViewLocation( FVector2f( -64.f, -48.f ), 1.f );
            Progress->bIsPreviousStepDone = true;
        }
    }, DrawDelay ) );

    // The nodes are under the mouse at their new places once the graph is drawn again
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        const bool bIsPreviousStepDone = Progress->bIsPreviousStepDone;
        Progress->bIsPreviousStepDone = false;

        FVector2D PointOfA;
        if( bIsPreviousStepDone && TestTrue( TEXT( "The node of the panel A is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PointOfA ) ) )
        {
            SimulateDoubleClick( PointOfA );
            Progress->bIsPreviousStepDone = TestTrue( TEXT( "The board played by the panel A is entered by the double click on its node" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
        }
    }, DrawDelay ) );

    // The path of the Graph tab has its new buttons once drawn
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        const bool bIsPreviousStepDone = Progress->bIsPreviousStepDone;
        Progress->bIsPreviousStepDone = false;

        const TSharedPtr<SButton> RootCrumbButton = bIsPreviousStepDone ? FindCrumbButton( *Editor->Toolkit, TEXT( "TestBoard" ) ) : nullptr;
        FVector2D ButtonCenter;
        if( bIsPreviousStepDone
            && TestTrue( TEXT( "The path of the Graph tab has a button for the root board" ), RootCrumbButton.IsValid() )
            && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( RootCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            SimulateClick( ButtonCenter );
            Progress->bIsPreviousStepDone = TestTrue( TEXT( "The root board is focused again by the click on its button in the path" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Root );
        }
    }, DrawDelay ) );

    // The view is read once the graph of the root board is drawn again: the graph editor must not choose another view then
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        const TSharedPtr<SGraphEditor> RootGraphEditor = Progress->bIsPreviousStepDone ? FindFocusedGraphEditor( *Editor->Toolkit ) : nullptr;
        if( Progress->bIsPreviousStepDone && TestTrue( TEXT( "The Graph tab shows the graph editor of the root board again" ), RootGraphEditor.IsValid() ) )
        {
            FVector2f ViewLocation( 0.f, 0.f );
            float ZoomAmount = 0.f;
            RootGraphEditor->GetViewLocation( ViewLocation, ZoomAmount );

            TestTrue( TEXT( "The graph of the root board is shown where it was before the board of the panel was entered" ), ViewLocation.Equals( FVector2f( -64.f, -48.f ), 0.01f ) );
            TestEqual( TEXT( "The graph of the root board is shown with the zoom it had before the board of the panel was entered" ), ZoomAmount, 1.f );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphNodesSubBoardViewTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphNodes.SubBoardKeepsItsViewWhenLeftAndEnteredAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphNodesSubBoardViewTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphNodesDrivenProgress> Progress = MakeShared<FGraphNodesDrivenProgress>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        FVector2D PointOfA;
        if( TestTrue( TEXT( "The node of the panel A is shown" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PointOfA ) ) )
        {
            SimulateDoubleClick( PointOfA );
            Progress->bIsPreviousStepDone = TestTrue( TEXT( "The board played by the panel A is entered by the double click on its node" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
        }
    }, DrawDelay ) );

    // The view of the graph of the board Sub is moved once the graph editor has shown its graph the first time: it then
    // chooses a view by itself. The path of the Graph tab has its new buttons once drawn
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        const bool bIsPreviousStepDone = Progress->bIsPreviousStepDone;
        Progress->bIsPreviousStepDone = false;

        const TSharedPtr<SGraphEditor> SubGraphEditor = bIsPreviousStepDone ? FindFocusedGraphEditor( *Editor->Toolkit ) : nullptr;
        const TSharedPtr<SButton> RootCrumbButton = bIsPreviousStepDone ? FindCrumbButton( *Editor->Toolkit, TEXT( "TestBoard" ) ) : nullptr;
        FVector2D ButtonCenter;
        if( bIsPreviousStepDone
            && TestTrue( TEXT( "The Graph tab shows the graph editor of the board Sub" ), SubGraphEditor.IsValid() )
            && TestTrue( TEXT( "The path of the Graph tab has a button for the root board" ), RootCrumbButton.IsValid() )
            && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( RootCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            SubGraphEditor->SetViewLocation( FVector2f( -48.f, -32.f ), 1.f );

            SimulateClick( ButtonCenter );
            Progress->bIsPreviousStepDone = TestTrue( TEXT( "The root board is focused again by the click on its button in the path" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Root );
        }
    }, DrawDelay ) );

    // The nodes of the root board are under the mouse once its graph is drawn again
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        const bool bIsPreviousStepDone = Progress->bIsPreviousStepDone;
        Progress->bIsPreviousStepDone = false;

        FVector2D PointOfA;
        if( bIsPreviousStepDone && TestTrue( TEXT( "The node of the panel A is shown again" ), GetGraphNodesTitlePoint( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PointOfA ) ) )
        {
            SimulateDoubleClick( PointOfA );
            Progress->bIsPreviousStepDone = TestTrue( TEXT( "The board played by the panel A is entered again by the double click on its node" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
        }
    }, DrawDelay ) );

    // The view is read once the graph of the board Sub is drawn again: the graph editor must not choose another view then
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Progress]()
    {
        const TSharedPtr<SGraphEditor> SubGraphEditor = Progress->bIsPreviousStepDone ? FindFocusedGraphEditor( *Editor->Toolkit ) : nullptr;
        if( Progress->bIsPreviousStepDone && TestTrue( TEXT( "The Graph tab shows the graph editor of the board Sub again" ), SubGraphEditor.IsValid() ) )
        {
            FVector2f ViewLocation( 0.f, 0.f );
            float ZoomAmount = 0.f;
            SubGraphEditor->GetViewLocation( ViewLocation, ZoomAmount );

            TestTrue( TEXT( "The graph of the board Sub is shown where it was before the board was left" ), ViewLocation.Equals( FVector2f( -48.f, -32.f ), 0.01f ) );
            TestEqual( TEXT( "The graph of the board Sub is shown with the zoom it had before the board was left" ), ZoomAmount, 1.f );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
