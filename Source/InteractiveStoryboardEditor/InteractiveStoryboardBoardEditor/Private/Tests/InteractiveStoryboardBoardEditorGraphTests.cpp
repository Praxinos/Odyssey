// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorTestUtils.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** The test boards (see FTestBoards), with the graph of the root board. */
struct FTestBoardGraph
{
    /** Create the boards and the graph of the root board. */
    void Create()
    {
        Boards.Create();
        Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *Boards.Root );
    }

    /** Destroy the graph and the boards. */
    void Destroy()
    {
        if( Graph )
        {
            Graph->MarkAsGarbage();
            Graph = nullptr;
        }
        Boards.Destroy();
    }

    /** Return the output pin of a source of links of the root board, or null. */
    UEdGraphPin* SourcePin( const FInteractiveStoryboardEndpoint& Source ) const
    {
        return Graph->FindEndpointPin( Source, /* bIsSource */ true );
    }

    /** Return the input pin of a target of links of the root board, or null. */
    UEdGraphPin* TargetPin( const FInteractiveStoryboardEndpoint& Target ) const
    {
        return Graph->FindEndpointPin( Target, /* bIsSource */ false );
    }

    /** Return true if the output pin of a source is connected to the input pin of a target, on both sides. */
    bool AreConnected( const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target ) const
    {
        const UEdGraphPin* Output = SourcePin( Source );
        const UEdGraphPin* Input = TargetPin( Target );
        return Output && Input && Output->LinkedTo.Contains( Input ) && Input->LinkedTo.Contains( Output );
    }

    FTestBoards Boards;
    UInteractiveStoryboardBoardGraph* Graph = nullptr;
};

/** Return the names of the pins of a node in a direction, in their order. */
static TArray<FName>
GetPinNames( const UEdGraphNode* Node, EEdGraphPinDirection Direction )
{
    TArray<FName> PinNames;
    if( Node )
    {
        for( const UEdGraphPin* Pin : Node->Pins )
        {
            if( Pin->Direction == Direction )
            {
                PinNames.Add( Pin->PinName );
            }
        }
    }

    return PinNames;
}

/** Return the action of the context menu of a graph with a name, or null. */
static TSharedPtr<FEdGraphSchemaAction>
FindContextAction( const UEdGraph& Graph, const TCHAR* MenuDescription )
{
    FGraphContextMenuBuilder ContextMenuBuilder( &Graph );
    Graph.GetSchema()->GetGraphContextActions( ContextMenuBuilder );

    for( int32 ActionIndex = 0; ActionIndex < ContextMenuBuilder.GetNumActions(); ActionIndex++ )
    {
        const TArray<TSharedPtr<FEdGraphSchemaAction>>& Actions = ContextMenuBuilder.GetAction( ActionIndex ).Actions;
        for( const TSharedPtr<FEdGraphSchemaAction>& Action : Actions )
        {
            if( Action.IsValid() && Action->GetMenuDescription().ToString() == MenuDescription )
                return Action;
        }
    }

    return nullptr;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.NodesFromBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphNodesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();

    TestEqual( TEXT( "The graph has a node per input value, per output value and per panel" ), Test.Graph->Nodes.Num(), 4 );

    const UEdGraphNode* StartNode = Test.Graph->FindInputValueNode( TEXT( "Start" ) );
    TestTrue( TEXT( "The node of an input value has no input pin" ), GetPinNames( StartNode, EGPD_Input ).IsEmpty() );
    TestTrue( TEXT( "The node of an input value has one output pin, named like the value" ), GetPinNames( StartNode, EGPD_Output ) == TArray<FName> { TEXT( "Start" ) } );
    if( StartNode )
    {
        TestEqual( TEXT( "The node of an input value is titled like the value" ), StartNode->GetNodeTitle( ENodeTitleType::FullTitle ).ToString(), FString( TEXT( "Start" ) ) );
    }

    const UEdGraphNode* EndNode = Test.Graph->FindOutputValueNode( TEXT( "End" ) );
    TestTrue( TEXT( "The node of an output value has one input pin, named like the value" ), GetPinNames( EndNode, EGPD_Input ) == TArray<FName> { TEXT( "End" ) } );
    TestTrue( TEXT( "The node of an output value has no output pin" ), GetPinNames( EndNode, EGPD_Output ).IsEmpty() );

    // A and B play the board Sub (inputs: In / outputs: OutA, OutB), created with the name TestBoard
    const UEdGraphNode* PanelNode = Test.Graph->FindPanelNode( Test.Boards.B );
    TestTrue( TEXT( "The node of a panel has an input pin per input value of the panel" ), GetPinNames( PanelNode, EGPD_Input ) == TArray<FName> { TEXT( "In" ) } );
    TestTrue( TEXT( "The node of a panel has an output pin per output value of the panel, in their order" ), GetPinNames( PanelNode, EGPD_Output ) == TArray<FName> { TEXT( "OutA" ), TEXT( "OutB" ) } );
    if( PanelNode )
    {
        TestEqual( TEXT( "The node of a panel is titled with the name the board displays for the panel" ), PanelNode->GetNodeTitle( ENodeTitleType::FullTitle ).ToString(), FString( TEXT( "TestBoard (2)" ) ) );
    }

    TestNull( TEXT( "An output value has no input value node" ), Test.Graph->FindInputValueNode( TEXT( "End" ) ) );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphEmptyBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.EmptyBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphEmptyBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    UInteractiveStoryboardBoard* Board = CreateTestBoard();
    UInteractiveStoryboardBoardGraph* Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *Board );

    TestEqual( TEXT( "The graph of an empty board has no node" ), Graph->Nodes.Num(), 0 );

    Graph->MarkAsGarbage();
    DestroyTestBoard( Board );
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphConnectionsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.ConnectionsFromLinks", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphConnectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;

    TestTrue( TEXT( "Board input -> panel input" ), Test.AreConnected( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
    TestTrue( TEXT( "Panel output -> panel input" ), Test.AreConnected( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    TestTrue( TEXT( "Panel output -> board output" ), Test.AreConnected( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
    TestTrue( TEXT( "Another panel output -> the same board output" ), Test.AreConnected( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

    const UEdGraphPin* EndPin = Test.TargetPin( BoardValue( TEXT( "End" ) ) );
    if( TestNotNull( TEXT( "The output value End has an input pin" ), EndPin ) )
    {
        TestEqual( TEXT( "A target has a connection per link leading to it" ), EndPin->LinkedTo.Num(), 2 );
    }

    const UEdGraphPin* UnlinkedPin = Test.SourcePin( PanelValue( Boards.B, TEXT( "OutB" ) ) );
    if( TestNotNull( TEXT( "The output OutB of B has an output pin" ), UnlinkedPin ) )
    {
        TestEqual( TEXT( "A source without link has no connection" ), UnlinkedPin->LinkedTo.Num(), 0 );
    }

    // A link to a panel which is not in the board
    Boards.Root->AddLink( PanelValue( Boards.B, TEXT( "OutB" ) ), FInteractiveStoryboardEndpoint( FGuid::NewGuid(), TEXT( "In" ) ) );
    Test.Graph->RebuildFromBoard();
    if( UnlinkedPin == Test.SourcePin( PanelValue( Boards.B, TEXT( "OutB" ) ) ) )
    {
        TestEqual( TEXT( "A link with an unknown target has no connection" ), UnlinkedPin->LinkedTo.Num(), 0 );
    }
    else
    {
        AddError( TEXT( "The pin of an unchanged panel is kept by a rebuild" ) );
    }
    TestEqual( TEXT( "A link with an unknown target is left in the board" ), Boards.Root->GetLinks().Num(), 5 );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphFollowsOperationsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.FollowsOperations", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphFollowsOperationsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    FTestBoards& Boards = Test.Boards;
    UInteractiveStoryboardBoard& Board = *Boards.Root;

    const UEdGraphNode* NodeOfB = Test.Graph->FindPanelNode( Boards.B );

    const UInteractiveStoryboardPanel* NewPanel = FInteractiveStoryboardBoardEditorOperations::AddPanel( Board, UInteractiveStoryboardBoardPanel::StaticClass(), FIntPoint( 480, 320 ) );
    const UEdGraphNode* NewPanelNode = Test.Graph->FindPanelNode( NewPanel );
    if( TestNotNull( TEXT( "A panel added to the board gets a node" ), NewPanelNode ) )
    {
        TestEqual( TEXT( "The node of the new panel is at the requested position (X)" ), NewPanelNode->NodePosX, 480 );
        TestEqual( TEXT( "The node of the new panel is at the requested position (Y)" ), NewPanelNode->NodePosY, 320 );
    }

    FInteractiveStoryboardBoardEditorOperations::AddInputValue( Board, TEXT( "Retry" ), FIntPoint( -200, 64 ) );
    const UEdGraphNode* RetryNode = Test.Graph->FindInputValueNode( TEXT( "Retry" ) );
    if( TestNotNull( TEXT( "An input value added to the board gets a node" ), RetryNode ) )
    {
        TestEqual( TEXT( "The node of the new input value is at the requested position (X)" ), RetryNode->NodePosX, -200 );
        TestEqual( TEXT( "The node of the new input value is at the requested position (Y)" ), RetryNode->NodePosY, 64 );
    }

    FInteractiveStoryboardBoardEditorOperations::Link( Board, BoardValue( TEXT( "Retry" ) ), PanelValue( Boards.B, TEXT( "In" ) ) );
    TestTrue( TEXT( "A link added to the board gets a connection" ), Test.AreConnected( BoardValue( TEXT( "Retry" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

    FInteractiveStoryboardBoardEditorOperations::RemovePanel( Board, Boards.A );
    TestNull( TEXT( "A panel removed from the board loses its node" ), Test.Graph->FindPanelNode( Boards.A ) );
    const UEdGraphPin* StartPin = Test.SourcePin( BoardValue( TEXT( "Start" ) ) );
    if( TestNotNull( TEXT( "The input value Start keeps its pin" ), StartPin ) )
    {
        TestEqual( TEXT( "The connections to a removed panel are removed" ), StartPin->LinkedTo.Num(), 0 );
    }

    FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( Board, TEXT( "End" ) );
    TestNull( TEXT( "An output value removed from the board loses its node" ), Test.Graph->FindOutputValueNode( TEXT( "End" ) ) );

    TestTrue( TEXT( "The node of an untouched panel is kept through the editions, not created again" ), Test.Graph->FindPanelNode( Boards.B ) == NodeOfB );
    TestEqual( TEXT( "The graph has a node per remaining value and panel" ), Test.Graph->Nodes.Num(), 4 );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphFollowsPropertyEditsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.FollowsPropertyEdits", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphFollowsPropertyEditsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    FTestBoards& Boards = Test.Boards;

    /** Emulate an edition of the output values of a board in the Details panel. */
    const auto EditOutputValues = []( UInteractiveStoryboardBoard& Board, const TArray<FName>& OutputValues )
    {
        FProperty* Property = FindFProperty<FProperty>( UInteractiveStoryboardBoard::StaticClass(), TEXT( "OutputValues" ) );
        if( !Property )
            return false;

        Board.PreEditChange( Property );
        Board.SetOutputValues( OutputValues );
        FPropertyChangedEvent PropertyChangedEvent( Property, EPropertyChangeType::ValueSet );
        Board.PostEditChangeProperty( PropertyChangedEvent );
        return true;
    };

    TestTrue( TEXT( "The output values of the board of the graph are edited" ), EditOutputValues( *Boards.Root, { TEXT( "End" ), TEXT( "Abort" ) } ) );
    TestNotNull( TEXT( "An output value added in the Details panel gets a node" ), Test.Graph->FindOutputValueNode( TEXT( "Abort" ) ) );

    // A and B play the board Sub: its output values are their output pins
    TestTrue( TEXT( "The output values of the board played by the panels are edited" ), EditOutputValues( *Boards.Sub, { TEXT( "OutA" ), TEXT( "OutB" ), TEXT( "OutC" ) } ) );
    TestTrue( TEXT( "The node of a board panel follows the output values of its board" ), GetPinNames( Test.Graph->FindPanelNode( Boards.B ), EGPD_Output ) == TArray<FName> { TEXT( "OutA" ), TEXT( "OutB" ), TEXT( "OutC" ) } );
    TestTrue( TEXT( "The connections are set again on the new pins" ), Test.AreConnected( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphNodePositionsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.NodePositions", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphNodePositionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    FTestBoards& Boards = Test.Boards;

    UInteractiveStoryboardBoardGraphNode_Panel* NodeOfA = Test.Graph->FindPanelNode( Boards.A );
    UInteractiveStoryboardBoardGraphNode_Panel* NodeOfB = Test.Graph->FindPanelNode( Boards.B );
    UInteractiveStoryboardBoardGraphNode_Input* StartNode = Test.Graph->FindInputValueNode( TEXT( "Start" ) );
    if( !TestNotNull( TEXT( "The panel A has a node" ), NodeOfA ) || !TestNotNull( TEXT( "The panel B has a node" ), NodeOfB ) || !TestNotNull( TEXT( "The input value Start has a node" ), StartNode ) )
    {
        Test.Destroy();
        return false;
    }

    TestFalse( TEXT( "Two nodes never placed are not on top of each other" ), NodeOfA->NodePosX == NodeOfB->NodePosX && NodeOfA->NodePosY == NodeOfB->NodePosY );
    TestFalse( TEXT( "Laying out the nodes never placed stores no position in the board" ), Boards.A->GetEditorNodePosition().IsSet() );

    // Like the widget of the node does when the user moves it
    NodeOfB->NodePosX = 77;
    NodeOfB->NodePosY = -5;
    NodeOfB->StorePosition();
    TestTrue( TEXT( "The position of a moved panel node is stored in its panel" ), Boards.B->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 77, -5 ) ) );

    StartNode->NodePosX = -640;
    StartNode->NodePosY = 96;
    StartNode->StorePosition();
    TestTrue( TEXT( "The position of a moved input value node is stored in the board" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -640, 96 ) ) );

    // A position edited outside the graph
    Boards.A->SetEditorNodePosition( FIntPoint( 200, 16 ) );
    Test.Graph->RebuildFromBoard();
    TestEqual( TEXT( "A rebuild places a node at the position stored in its panel (X)" ), NodeOfA->NodePosX, 200 );
    TestEqual( TEXT( "A rebuild places a node at the position stored in its panel (Y)" ), NodeOfA->NodePosY, 16 );
    TestEqual( TEXT( "A rebuild keeps a moved node at its position (X)" ), NodeOfB->NodePosX, 77 );
    TestEqual( TEXT( "A rebuild keeps a moved node at its position (Y)" ), NodeOfB->NodePosY, -5 );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaConnectionRulesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.ConnectionRules", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaConnectionRulesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;
    const UEdGraphSchema* Schema = Test.Graph->GetSchema();

    const UEdGraphPin* UnlinkedOutput = Test.SourcePin( PanelValue( Boards.B, TEXT( "OutB" ) ) );
    const UEdGraphPin* LinkedOutput = Test.SourcePin( PanelValue( Boards.A, TEXT( "OutA" ) ) );
    const UEdGraphPin* OtherOutput = Test.SourcePin( BoardValue( TEXT( "Start" ) ) );
    const UEdGraphPin* PanelInput = Test.TargetPin( PanelValue( Boards.B, TEXT( "In" ) ) );
    const UEdGraphPin* BoardOutput = Test.TargetPin( BoardValue( TEXT( "End" ) ) );
    if( !TestNotNull( TEXT( "B.OutB has a pin" ), UnlinkedOutput ) || !TestNotNull( TEXT( "A.OutA has a pin" ), LinkedOutput ) || !TestNotNull( TEXT( "Start has a pin" ), OtherOutput )
        || !TestNotNull( TEXT( "B.In has a pin" ), PanelInput ) || !TestNotNull( TEXT( "End has a pin" ), BoardOutput ) )
    {
        Test.Destroy();
        return false;
    }

    TestEqual( TEXT( "An output without link connects to an input" ), Schema->CanCreateConnection( UnlinkedOutput, BoardOutput ).Response, CONNECT_RESPONSE_MAKE );
    TestEqual( TEXT( "The connection can be dragged from the input" ), Schema->CanCreateConnection( BoardOutput, UnlinkedOutput ).Response, CONNECT_RESPONSE_MAKE );

    // A source has one link at most: the previous link of the output is replaced
    TestEqual( TEXT( "An output already linked replaces its link" ), Schema->CanCreateConnection( LinkedOutput, BoardOutput ).Response, CONNECT_RESPONSE_BREAK_OTHERS_A );
    TestEqual( TEXT( "An output already linked replaces its link, dragged from the input" ), Schema->CanCreateConnection( BoardOutput, LinkedOutput ).Response, CONNECT_RESPONSE_BREAK_OTHERS_B );

    // A target can be reached by several links: End is already reached twice
    TestEqual( TEXT( "An input already linked accepts another connection" ), Schema->CanCreateConnection( UnlinkedOutput, PanelInput ).Response, CONNECT_RESPONSE_MAKE );

    TestEqual( TEXT( "Two outputs do not connect" ), Schema->CanCreateConnection( UnlinkedOutput, OtherOutput ).Response, CONNECT_RESPONSE_DISALLOW );
    TestEqual( TEXT( "Two inputs do not connect" ), Schema->CanCreateConnection( PanelInput, BoardOutput ).Response, CONNECT_RESPONSE_DISALLOW );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaConnectTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.ConnectLinksBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaConnectTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;
    const UEdGraphSchema* Schema = Test.Graph->GetSchema();

    const FInteractiveStoryboardEndpoint End = BoardValue( TEXT( "End" ) );

    // B.OutB has no link
    TestTrue( TEXT( "An output is connected to an input" ), Schema->TryCreateConnection( Test.SourcePin( PanelValue( Boards.B, TEXT( "OutB" ) ) ), Test.TargetPin( End ) ) );
    TestTrue( TEXT( "The connection is a link of the board" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), End ) );
    TestTrue( TEXT( "The pins are connected" ), Test.AreConnected( PanelValue( Boards.B, TEXT( "OutB" ) ), End ) );

    // A.OutA is linked to B.In: the connection is dragged from the input
    TestTrue( TEXT( "An output already linked is connected to another input" ), Schema->TryCreateConnection( Test.TargetPin( End ), Test.SourcePin( PanelValue( Boards.A, TEXT( "OutA" ) ) ) ) );
    TestTrue( TEXT( "The new connection is a link of the board" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), End ) );
    TestFalse( TEXT( "The previous link of the output is removed from the board" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    const UEdGraphPin* RelinkedPin = Test.SourcePin( PanelValue( Boards.A, TEXT( "OutA" ) ) );
    if( TestNotNull( TEXT( "A.OutA has a pin" ), RelinkedPin ) )
    {
        TestEqual( TEXT( "The output keeps one connection" ), RelinkedPin->LinkedTo.Num(), 1 );
    }

    TestFalse( TEXT( "Two outputs are not connected" ), Schema->TryCreateConnection( Test.SourcePin( PanelValue( Boards.B, TEXT( "OutA" ) ) ), Test.SourcePin( BoardValue( TEXT( "Start" ) ) ) ) );
    TestEqual( TEXT( "A refused connection keeps the links of the board" ), Boards.Root->GetLinks().Num(), 5 );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaBreakTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.BreakUnlinksBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaBreakTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;
    const UEdGraphSchema* Schema = Test.Graph->GetSchema();

    const FInteractiveStoryboardEndpoint End = BoardValue( TEXT( "End" ) );

    // End is reached from A.OutB and from B.OutA: only one of the two connections is broken
    UEdGraphPin* EndPin = Test.TargetPin( End );
    UEdGraphPin* OutBOfA = Test.SourcePin( PanelValue( Boards.A, TEXT( "OutB" ) ) );
    if( !TestNotNull( TEXT( "End has a pin" ), EndPin ) || !TestNotNull( TEXT( "A.OutB has a pin" ), OutBOfA ) )
    {
        Test.Destroy();
        return false;
    }
    Schema->BreakSinglePinLink( EndPin, OutBOfA );
    TestFalse( TEXT( "Breaking one connection removes its link from the board" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), End ) );
    TestTrue( TEXT( "The other link to the same target is kept in the board" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), End ) );
    TestFalse( TEXT( "The broken connection is removed from the pins" ), Test.AreConnected( PanelValue( Boards.A, TEXT( "OutB" ) ), End ) );

    // B.In is reached from A.OutA
    UEdGraphPin* InOfB = Test.TargetPin( PanelValue( Boards.B, TEXT( "In" ) ) );
    if( TestNotNull( TEXT( "B.In has a pin" ), InOfB ) )
    {
        Schema->BreakPinLinks( *InOfB, /* bSendsNodeNotifcation */ true );
        TestFalse( TEXT( "Breaking the connections of an input removes the links leading to it from the board" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
        TestEqual( TEXT( "The input has no connection left" ), InOfB->LinkedTo.Num(), 0 );
    }

    // A is still the target of Start
    UEdGraphNode* NodeOfA = Test.Graph->FindPanelNode( Boards.A );
    if( TestNotNull( TEXT( "The panel A has a node" ), NodeOfA ) )
    {
        Schema->BreakNodeLinks( *NodeOfA );
        TestFalse( TEXT( "Breaking the connections of a node removes the links leading to it from the board" ), Boards.HasLink( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
    }

    TestEqual( TEXT( "Only the link between the other nodes is left in the board" ), Boards.Root->GetLinks().Num(), 1 );
    TestTrue( TEXT( "The link between the other nodes is kept" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), End ) );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaContextActionsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.ContextActionsAddNodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaContextActionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    FTestBoards& Boards = Test.Boards;

    // The location is where the user opened the context menu of the graph
    const TSharedPtr<FEdGraphSchemaAction> AddInput = FindContextAction( *Test.Graph, TEXT( "Add Input Value" ) );
    if( TestTrue( TEXT( "The context menu of the graph adds an input value" ), AddInput.IsValid() ) )
    {
        const UEdGraphNode* NewNode = AddInput->PerformAction( Test.Graph, nullptr, FVector2f( -320.f, 48.f ) );
        TestTrue( TEXT( "The board gets a new input value, with a default name" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );
        TestTrue( TEXT( "The action returns the node of the new input value" ), NewNode && NewNode == Test.Graph->FindInputValueNode( TEXT( "Input" ) ) );
        TestTrue( TEXT( "The new input value is placed where the menu was opened" ), Boards.Root->GetInputValueNodePosition( TEXT( "Input" ) ) == TOptional<FIntPoint>( FIntPoint( -320, 48 ) ) );
    }

    // Dragged from the output OutB of B, which has no link: the new output value is linked to it
    const TSharedPtr<FEdGraphSchemaAction> AddOutput = FindContextAction( *Test.Graph, TEXT( "Add Output Value" ) );
    if( TestTrue( TEXT( "The context menu of the graph adds an output value" ), AddOutput.IsValid() ) )
    {
        AddOutput->PerformAction( Test.Graph, Test.SourcePin( PanelValue( Boards.B, TEXT( "OutB" ) ) ), FVector2f( 900.f, 0.f ) );
        TestTrue( TEXT( "The board gets a new output value, with a default name" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
        TestTrue( TEXT( "The pin the user dragged from is linked to the new output value" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "Output" ) ) ) );
    }

    const TSharedPtr<FEdGraphSchemaAction> AddBoardPanel = FindContextAction( *Test.Graph, TEXT( "Add Board Panel" ) );
    if( TestTrue( TEXT( "The context menu of the graph adds a board panel" ), AddBoardPanel.IsValid() ) )
    {
        const UEdGraphNode* NewNode = AddBoardPanel->PerformAction( Test.Graph, nullptr, FVector2f( 100.f, 50.f ) );
        const UInteractiveStoryboardBoardGraphNode_Panel* NewPanelNode = Cast<UInteractiveStoryboardBoardGraphNode_Panel>( NewNode );
        const UInteractiveStoryboardPanel* NewPanel = NewPanelNode ? NewPanelNode->GetPanel() : nullptr;
        if( TestNotNull( TEXT( "The action returns the node of a new panel" ), NewPanel ) )
        {
            TestTrue( TEXT( "The new panel is a board panel" ), NewPanel->GetClass() == UInteractiveStoryboardBoardPanel::StaticClass() );
            TestTrue( TEXT( "The new panel is a panel of the board" ), Boards.Root->FindPanel( NewPanel->GetId() ) == NewPanel );
            TestTrue( TEXT( "The new panel is placed where the menu was opened" ), NewPanel->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 100, 50 ) ) );
        }
    }

    TestFalse( TEXT( "The abstract class of the panels is not in the context menu" ), FindContextAction( *Test.Graph, TEXT( "Add Interactive Storyboard Panel Panel" ) ).IsValid() );

    Test.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
