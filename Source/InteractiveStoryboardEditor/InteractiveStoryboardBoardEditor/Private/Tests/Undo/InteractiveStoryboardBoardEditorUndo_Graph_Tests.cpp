// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo in the graph of the board editor:
// its nodes, their positions and their connections.
//
// Unlike the Core tests of the board editor, these tests open
// transactions, and undo or redo them: they are in the Undo folder,
// and their names start with Undo.

#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoGraphFollowsUndoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.GraphFollowsUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoGraphFollowsUndoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        AddInputValueInTransaction( *Boards.Root );
        TestNotNull( TEXT( "The added value has a node before the undo" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );

        TestTrue( TEXT( "The addition of the value is undone" ), GEditor->UndoTransaction() );

        TestNull( TEXT( "The graph has no node anymore for the value removed by the undo" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        TestEqual( TEXT( "The graph has the four nodes of the board again" ), Toolkit->GetFocusedGraph()->Nodes.Num(), 4 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoGraphFollowsRedoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.GraphFollowsRedo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoGraphFollowsRedoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        AddInputValueInTransaction( *Boards.Root );
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The addition of the value is redone" ), GEditor->RedoTransaction() );

        TestNotNull( TEXT( "The graph has a node again for the value added by the redo" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        TestEqual( TEXT( "The graph has five nodes" ), Toolkit->GetFocusedGraph()->Nodes.Num(), 5 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoGraphConnectionsFollowUndoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.GraphConnectionsFollowUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoGraphConnectionsFollowUndoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        {
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            FInteractiveStoryboardBoardEditorOperations::Unlink( *Boards.Root, PanelValue( Boards.A, TEXT( "OutA" ) ) );
        }
        TestFalse( TEXT( "The pins are not connected before the undo" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

        TestTrue( TEXT( "The removal of the link is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The pins of the link restored by the undo are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneValueOfBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.PinsOfBoardPanelFollowUndoneValueOfItsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneValueOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UInteractiveStoryboardBoardGraph* RootGraph = Toolkit->GetFocusedGraph();
        // The board played by the panels is visited, so its editions are captured by the transactions
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->GetViewModel()->FocusDepth( 0 );
        {
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Sub, TEXT( "OutC" ), FIntPoint( 0, 0 ) );
        }
        TestNotNull( TEXT( "The panel has a pin for the new value of its board before the undo" ), RootGraph->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );

        TestTrue( TEXT( "The addition of the value is undone" ), GEditor->UndoTransaction() );

        TestNull( TEXT( "The panel has no pin anymore for the value removed from its board by the undo" ), RootGraph->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );
        TestTrue( TEXT( "The connections of the panel are kept" ), HasConnection( *RootGraph, PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesCreatedLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesLinkCreatedInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesCreatedLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The graph editor opens the transaction of a connection dragged by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            TestTrue( TEXT( "The link is created before the undo" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );

            TestTrue( TEXT( "The creation of the link is undone" ), GEditor->UndoTransaction() );

            TestFalse( TEXT( "The link is removed from the board" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestFalse( TEXT( "The pins are not connected anymore" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoCreatesLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoCreatesLinkAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoCreatesLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The graph editor opens the transaction of a connection dragged by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The creation of the link is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The link is in the board again" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The pins are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresReplacedLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinkReplacedInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresReplacedLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The source is already linked to the other panel: its link is replaced
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            TestTrue( TEXT( "The link is replaced before the undo" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) && !Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

            TestTrue( TEXT( "The replacement of the link is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The replaced link is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
            TestFalse( TEXT( "The new link is removed" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The pins of the replaced link are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresNodeLinksTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinksOfNodeBrokenInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresNodeLinksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakNodeLinks( *NodeOfA );
            TestEqual( TEXT( "The three links of the panel are removed before the undo" ), Boards.Root->GetLinks().Num(), 1 );

            TestTrue( TEXT( "The removal of the links of the node is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The link to the panel is back" ), Boards.HasLink( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
            TestTrue( TEXT( "The first link from the panel is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
            TestTrue( TEXT( "The second link from the panel is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The pins of a restored link are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresPinLinksTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinksOfPinBrokenInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresPinLinksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* PinOfEnd = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The output value of the board has a pin" ), PinOfEnd ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakPinLinks( *PinOfEnd, /* bSendsNodeNotifcation */ true );
            TestEqual( TEXT( "The two links to the value are removed before the undo" ), Boards.Root->GetLinks().Num(), 2 );

            TestTrue( TEXT( "The removal of the links of the pin is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The first link to the value is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The second link to the value is back" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestEqual( TEXT( "The board has its four links again" ), Boards.Root->GetLinks().Num(), 4 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresSingleLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinkBrokenInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresSingleLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutA" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakSinglePinLink( SourcePin, TargetPin );
            TestFalse( TEXT( "The link is removed before the undo" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

            TestTrue( TEXT( "The removal of the link is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The link is back" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestEqual( TEXT( "The board has its four links again" ), Boards.Root->GetLinks().Num(), 4 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresPanelPositionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresPositionOfMovedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresPanelPositionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( *Boards.Root, Boards.A, FIntPoint( 120, -60 ) );
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfA, FVector2f( 500.f, 300.f ) );
            }
            TestTrue( TEXT( "The new position is stored before the undo" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 500, 300 ) ) );

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The panel has its first position again" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 120, -60 ) ) );
            const UEdGraphNode* RestoredNodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
            TestTrue( TEXT( "The node of the panel is at its first position again" ), RestoredNodeOfA && RestoredNodeOfA->NodePosX == 120 && RestoredNodeOfA->NodePosY == -60 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoUnplacesPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.MovedPanelNeverPlacedIsNotPlacedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoUnplacesPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfA, FVector2f( 500.f, 300.f ) );
            }

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestFalse( TEXT( "The panel has no stored position anymore" ), Boards.A->GetEditorNodePosition().IsSet() );
            // First panel of the column of the panels
            const UEdGraphNode* RestoredNodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
            TestTrue( TEXT( "The node of the panel is back in its column" ), RestoredNodeOfA && RestoredNodeOfA->NodePosX == 400 && RestoredNodeOfA->NodePosY == 0 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresValuePositionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresPositionOfMovedValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresValuePositionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( *Boards.Root, TEXT( "Start" ), FIntPoint( -300, 20 ) );
        UEdGraphNode* NodeOfStart = Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Start" ) );
        if( TestNotNull( TEXT( "The input value has a node" ), NodeOfStart ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfStart, FVector2f( -80.f, 240.f ) );
            }
            TestTrue( TEXT( "The new position is stored before the undo" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -80, 240 ) ) );

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The value has its first position again" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -300, 20 ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoMovesPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoMovesPanelAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoMovesPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfA, FVector2f( 500.f, 300.f ) );
            }
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The move of the node is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The panel has its new position again" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 500, 300 ) ) );
            const UEdGraphNode* MovedNodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
            TestTrue( TEXT( "The node of the panel is at its new position again" ), MovedNodeOfA && MovedNodeOfA->NodePosX == 500 && MovedNodeOfA->NodePosY == 300 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoUnplacesValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.MovedOutputValueNeverPlacedIsNotPlacedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoUnplacesValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfEnd = Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "End" ) );
        if( TestNotNull( TEXT( "The output value has a node" ), NodeOfEnd ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfEnd, FVector2f( 900.f, 300.f ) );
            }
            TestTrue( TEXT( "The new position is stored before the undo" ), Boards.Root->GetOutputValueNodePosition( TEXT( "End" ) ) == TOptional<FIntPoint>( FIntPoint( 900, 300 ) ) );

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestFalse( TEXT( "The value has no stored position anymore" ), Boards.Root->GetOutputValueNodePosition( TEXT( "End" ) ).IsSet() );
            // First value of the column of the output values, the third column
            const UEdGraphNode* RestoredNodeOfEnd = Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "End" ) );
            TestTrue( TEXT( "The node of the value is back in its column" ), RestoredNodeOfEnd && RestoredNodeOfEnd->NodePosX == 800 && RestoredNodeOfEnd->NodePosY == 0 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoBreaksNodeLinksTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoBreaksLinksOfNodeAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoBreaksNodeLinksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakNodeLinks( *NodeOfA );
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The removal of the links of the node is redone" ), GEditor->RedoTransaction() );

            TestEqual( TEXT( "The three links of the panel are removed again" ), Boards.Root->GetLinks().Num(), 1 );
            TestFalse( TEXT( "The pins of a removed link are not connected anymore" ), HasConnection( *Toolkit->GetFocusedGraph(), BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoReplacesLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoReplacesLinkAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoReplacesLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The source is already linked to the other panel: its link is replaced
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The replacement of the link is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The new link is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestFalse( TEXT( "The replaced link is removed again" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
            TestTrue( TEXT( "The pins of the new link are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoPinsFollowUnvisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.PinsOfBoardPanelFollowUndoOfBoardNeverVisited", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoPinsFollowUnvisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        // Like a board edited in its own editor: the editor of the root board never focused it
        Boards.Sub->SetFlags( RF_Transactional );
        {
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Sub, TEXT( "OutC" ), FIntPoint( 0, 0 ) );
        }
        TestNotNull( TEXT( "The panel has a pin for the new value of its board before the undo" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );

        TestTrue( TEXT( "The addition of the value is undone" ), GEditor->UndoTransaction() );

        TestNull( TEXT( "The panel has no pin anymore for the value removed from its board by the undo" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesNodeAddedFromGraphTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesNodeAddedFromGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesNodeAddedFromGraphTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Input Value" ) );
        if( TestTrue( TEXT( "The context menu of the graph adds an input value" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), nullptr, FVector2f( -320.f, 48.f ) );
            TestTrue( TEXT( "The value is added before the undo" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );

            TestTrue( TEXT( "The addition from the graph is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The value is removed from the board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
            TestNull( TEXT( "The value has no node anymore" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoAddsNodeFromGraphTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoAddsNodeFromGraphAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoAddsNodeFromGraphTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Output Value" ) );
        if( TestTrue( TEXT( "The context menu of the graph adds an output value" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), nullptr, FVector2f( 880.f, 48.f ) );
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The addition from the graph is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The value is in the board again" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
            TestNotNull( TEXT( "The value has a node again" ), Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "Output" ) ) );
            TestTrue( TEXT( "The position chosen in the graph is stored again" ), Boards.Root->GetOutputValueNodePosition( TEXT( "Output" ) ) == TOptional<FIntPoint>( FIntPoint( 880, 48 ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesValueAddedFromPinTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesValueAndLinkAddedFromPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesValueAddedFromPinTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* UnlinkedPin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Output Value" ), UnlinkedPin );
        if( TestNotNull( TEXT( "The panel has an output pin without link" ), UnlinkedPin ) && TestTrue( TEXT( "Dragged from an output pin, the menu adds an output value" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), UnlinkedPin, FVector2f( 900.f, 200.f ) );
            TestTrue( TEXT( "The value is added and linked to the pin before the undo" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "Output" ) ) ) );

            TestTrue( TEXT( "The addition from the pin is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The value is removed from the board, in one step" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
            TestEqual( TEXT( "The link to the value is removed in the same step: the board has its four links" ), Boards.Root->GetLinks().Num(), 4 );
            TestEqual( TEXT( "Nothing is left to undo" ), GetTestTransactionCount(), 0 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesPanelAddedFromPinTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesPanelAndLinkAddedFromPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesPanelAddedFromPinTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* UnlinkedPin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Board Panel" ), UnlinkedPin );
        if( TestNotNull( TEXT( "The panel has an output pin without link" ), UnlinkedPin ) && TestTrue( TEXT( "Dragged from an output pin, the menu adds a board panel" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), UnlinkedPin, FVector2f( 900.f, 200.f ) );
            TestEqual( TEXT( "The panel is added before the undo" ), Boards.Root->GetPanels().Num(), 3 );

            TestTrue( TEXT( "The addition from the pin is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The panel is removed from the board, in one step" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
            TestEqual( TEXT( "Nothing is left to undo" ), GetTestTransactionCount(), 0 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneChoiceOfBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.PinsOfBoardPanelFollowUndoneChoiceOfItsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneChoiceOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UInteractiveStoryboardBoard* Other = CreateTestBoard();
        Other->SetInputValues( { TEXT( "Enter" ) } );
        {
            // Like the edition of the board of the panel in the Details tab
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            Boards.B->Modify();
            Boards.B->SetBoard( Other );
            FPropertyChangedEvent PropertyChangedEvent( nullptr );
            FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast( Boards.B, PropertyChangedEvent );
        }
        TestNull( TEXT( "The panel has no pin anymore for a value of its first board before the undo" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutA" ) ), /* bIsSource */ true ) );

        TestTrue( TEXT( "The edition of the panel is undone" ), GEditor->UndoTransaction() );

        TestNotNull( TEXT( "The panel has the pins of its first board again" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutA" ) ), /* bIsSource */ true ) );
        TestTrue( TEXT( "The pins of a link of the panel are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

        DestroyTestBoard( Other );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
