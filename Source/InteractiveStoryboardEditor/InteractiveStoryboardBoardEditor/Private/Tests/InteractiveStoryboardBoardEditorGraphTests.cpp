// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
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

/**
 * Return the action of the context menu of a graph with a name, or null.
 *
 * FromPin is the pin the user dragged a connection from to open the
 * menu, or null for a menu opened in the empty space of the graph.
 */
static TSharedPtr<FEdGraphSchemaAction>
FindContextAction( const UEdGraph& Graph, const TCHAR* MenuDescription, const UEdGraphPin* FromPin = nullptr )
{
    FGraphContextMenuBuilder ContextMenuBuilder( &Graph );
    ContextMenuBuilder.FromPin = FromPin;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaUnlinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.UnlinkEditsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaUnlinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;

    const FInteractiveStoryboardEndpoint End = BoardValue( TEXT( "End" ) );

    // End is reached from A.OutB and from B.OutA: only one of the two connections is broken
    const UEdGraphPin* EndPin = Test.TargetPin( End );
    const UEdGraphPin* OutBOfA = Test.SourcePin( PanelValue( Boards.A, TEXT( "OutB" ) ) );
    if( !TestNotNull( TEXT( "End has a pin" ), EndPin ) || !TestNotNull( TEXT( "A.OutB has a pin" ), OutBOfA ) )
    {
        Test.Destroy();
        return false;
    }
    UInteractiveStoryboardBoardGraphSchema::UnlinkPins( *EndPin, *OutBOfA );
    TestFalse( TEXT( "Breaking one connection removes its link from the board" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), End ) );
    TestTrue( TEXT( "The other link to the same target is kept in the board" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), End ) );
    TestFalse( TEXT( "The broken connection is removed from the pins" ), Test.AreConnected( PanelValue( Boards.A, TEXT( "OutB" ) ), End ) );

    // Start and End are not connected to each other
    const UEdGraphPin* StartPin = Test.SourcePin( BoardValue( TEXT( "Start" ) ) );
    if( TestNotNull( TEXT( "Start has a pin" ), StartPin ) )
    {
        UInteractiveStoryboardBoardGraphSchema::UnlinkPins( *StartPin, *EndPin );
        TestEqual( TEXT( "Two pins which are not connected to each other keep their links" ), Boards.Root->GetLinks().Num(), 3 );
    }

    // B.In is reached from A.OutA
    const UEdGraphPin* InOfB = Test.TargetPin( PanelValue( Boards.B, TEXT( "In" ) ) );
    if( TestNotNull( TEXT( "B.In has a pin" ), InOfB ) )
    {
        UInteractiveStoryboardBoardGraphSchema::UnlinkPin( *InOfB );
        TestFalse( TEXT( "Breaking the connections of an input removes the links leading to it from the board" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
        TestEqual( TEXT( "The input has no connection left" ), InOfB->LinkedTo.Num(), 0 );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaUnlinkNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.UnlinkNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaUnlinkNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;

    const UEdGraphNode* NodeOfA = Test.Graph->FindPanelNode( Boards.A );
    if( !TestNotNull( TEXT( "The panel A has a node" ), NodeOfA ) )
    {
        Test.Destroy();
        return false;
    }

    // The board played by A changes without the graph being told: the pins of the node of A are out of date,
    // and are created again by the rebuild following the first removed link
    Boards.Sub->SetOutputValues( { TEXT( "OutA" ), TEXT( "OutB" ), TEXT( "OutC" ) } );

    // A is the target of Start, and the source of the links to B.In and to End
    UInteractiveStoryboardBoardGraphSchema::UnlinkNode( *NodeOfA );
    TestEqual( TEXT( "All the links from and to the node are removed from the board" ), Boards.Root->GetLinks().Num(), 1 );
    TestTrue( TEXT( "The link between the other nodes is kept" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
    TestTrue( TEXT( "The node gets the pins of its panel" ), GetPinNames( NodeOfA, EGPD_Output ) == TArray<FName> { TEXT( "OutA" ), TEXT( "OutB" ), TEXT( "OutC" ) } );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaAddNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.AddNodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaAddNodesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    FTestBoards& Boards = Test.Boards;

    // The location is where the user opened the context menu of the graph
    const UEdGraphNode* InputNode = UInteractiveStoryboardBoardGraphSchema::AddInputValueNode( *Test.Graph, nullptr, FVector2f( -320.f, 48.f ) );
    TestTrue( TEXT( "The board gets a new input value, with a default name" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );
    TestNotNull( TEXT( "The node of the new input value is returned" ), InputNode );
    TestTrue( TEXT( "The returned node is the node of the new input value" ), InputNode == Test.Graph->FindInputValueNode( TEXT( "Input" ) ) );
    TestTrue( TEXT( "The new input value is placed where the menu was opened" ), Boards.Root->GetInputValueNodePosition( TEXT( "Input" ) ) == TOptional<FIntPoint>( FIntPoint( -320, 48 ) ) );

    // Dragged from the output OutB of B, which has no link: the new output value is linked to it
    UInteractiveStoryboardBoardGraphSchema::AddOutputValueNode( *Test.Graph, Test.SourcePin( PanelValue( Boards.B, TEXT( "OutB" ) ) ), FVector2f( 900.f, 0.f ) );
    TestTrue( TEXT( "The board gets a new output value, with a default name" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
    TestTrue( TEXT( "The pin the user dragged from is linked to the new output value" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "Output" ) ) ) );

    const UEdGraphNode* PanelNode = UInteractiveStoryboardBoardGraphSchema::AddPanelNode( *Test.Graph, UInteractiveStoryboardBoardPanel::StaticClass(), nullptr, FVector2f( 100.f, 50.f ) );
    const UInteractiveStoryboardBoardGraphNode_Panel* NewPanelNode = Cast<UInteractiveStoryboardBoardGraphNode_Panel>( PanelNode );
    const UInteractiveStoryboardPanel* NewPanel = NewPanelNode ? NewPanelNode->GetPanel() : nullptr;
    if( TestNotNull( TEXT( "The node of a new panel is returned" ), NewPanel ) )
    {
        TestTrue( TEXT( "The new panel is of the requested class" ), NewPanel->GetClass() == UInteractiveStoryboardBoardPanel::StaticClass() );
        TestTrue( TEXT( "The new panel is a panel of the board" ), Boards.Root->FindPanel( NewPanel->GetId() ) == NewPanel );
        TestTrue( TEXT( "The new panel is placed where the menu was opened" ), NewPanel->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 100, 50 ) ) );
    }

    TestNull( TEXT( "No node is added for the abstract class of the panels" ), UInteractiveStoryboardBoardGraphSchema::AddPanelNode( *Test.Graph, UInteractiveStoryboardPanel::StaticClass(), nullptr, FVector2f::ZeroVector ) );
    TestEqual( TEXT( "A refused panel is not added to the board" ), Boards.Root->GetPanels().Num(), 3 );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorSchemaContextMenuTest, "Odyssey.InteractiveStoryboard.BoardEditor.Schema.ContextMenuActions", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorSchemaContextMenuTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;

    // Context menu of the graph, opened in the empty space
    TestTrue( TEXT( "The context menu of the graph adds an input value" ), FindContextAction( *Test.Graph, TEXT( "Add Input Value" ) ).IsValid() );
    TestTrue( TEXT( "The context menu of the graph adds an output value" ), FindContextAction( *Test.Graph, TEXT( "Add Output Value" ) ).IsValid() );
    TestTrue( TEXT( "The context menu of the graph adds a board panel" ), FindContextAction( *Test.Graph, TEXT( "Add Board Panel" ) ).IsValid() );
    TestTrue( TEXT( "The context menu of the graph adds a scene panel" ), FindContextAction( *Test.Graph, TEXT( "Add Scene Panel" ) ).IsValid() );
    TestFalse( TEXT( "The abstract class of the panels is not in the context menu" ), FindContextAction( *Test.Graph, TEXT( "Add Interactive Storyboard Panel Panel" ) ).IsValid() );

    // Context menu opened by dragging a connection from an output pin: an input value has no input pin to link it to
    const UEdGraphPin* OutputPin = Test.SourcePin( PanelValue( Boards.B, TEXT( "OutB" ) ) );
    if( TestNotNull( TEXT( "B.OutB has a pin" ), OutputPin ) )
    {
        TestFalse( TEXT( "Dragged from an output pin, the menu does not add an input value" ), FindContextAction( *Test.Graph, TEXT( "Add Input Value" ), OutputPin ).IsValid() );
        TestTrue( TEXT( "Dragged from an output pin, the menu adds an output value" ), FindContextAction( *Test.Graph, TEXT( "Add Output Value" ), OutputPin ).IsValid() );
        TestTrue( TEXT( "Dragged from an output pin, the menu adds a panel" ), FindContextAction( *Test.Graph, TEXT( "Add Board Panel" ), OutputPin ).IsValid() );
    }

    const UEdGraphPin* InputPin = Test.TargetPin( PanelValue( Boards.B, TEXT( "In" ) ) );
    if( TestNotNull( TEXT( "B.In has a pin" ), InputPin ) )
    {
        TestTrue( TEXT( "Dragged from an input pin, the menu adds an input value" ), FindContextAction( *Test.Graph, TEXT( "Add Input Value" ), InputPin ).IsValid() );
        TestFalse( TEXT( "Dragged from an input pin, the menu does not add an output value" ), FindContextAction( *Test.Graph, TEXT( "Add Output Value" ), InputPin ).IsValid() );
    }

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphRefreshTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.RefreshedOnlyOnChange", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphRefreshTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    FTestBoards& Boards = Test.Boards;

    // A refresh of the graph creates the widgets of all its nodes again
    int32 RefreshCount = 0;
    const FDelegateHandle Handle = Test.Graph->AddOnGraphChangedHandler( FOnGraphChanged::FDelegate::CreateLambda( [&RefreshCount]( const FEdGraphEditAction& ) { ++RefreshCount; } ) );

    Test.Graph->RebuildFromBoard();
    TestEqual( TEXT( "A rebuild from an unchanged board does not refresh the graph" ), RefreshCount, 0 );

    Boards.A->SetEditorNodePosition( FIntPoint( 10, 20 ) );
    Test.Graph->RebuildFromBoard();
    TestEqual( TEXT( "A moved node does not refresh the graph" ), RefreshCount, 0 );

    FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
    TestEqual( TEXT( "A renamed panel refreshes the graph once, for its title" ), RefreshCount, 1 );

    FInteractiveStoryboardBoardEditorOperations::Link( *Boards.Root, PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) );
    TestEqual( TEXT( "A new link refreshes the graph once" ), RefreshCount, 2 );

    // The values are edited like in the Details panel: the graph is told twice about the edition
    FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( *Boards.Root, TEXT( "End" ), TEXT( "Finish" ) );
    TestTrue( TEXT( "A renamed value refreshes the graph" ), RefreshCount > 2 );
    const int32 RefreshCountAfterRename = RefreshCount;
    Test.Graph->RebuildFromBoard();
    TestEqual( TEXT( "The graph is up to date after the rename" ), RefreshCount, RefreshCountAfterRename );

    Test.Graph->RemoveOnGraphChangedHandler( Handle );
    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphBlueprintCompiledTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.FollowsBlueprintCompilation", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphBlueprintCompiledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !TestNotNull( TEXT( "The editor exists" ), GEditor ) )
        return false;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;

    // The output values of a scene are edited in its blueprint: the graph only knows they changed when a blueprint is compiled.
    // Here the values of a panel change without any notification, like the output values of a scene do.
    Boards.Sub->SetOutputValues( { TEXT( "OutA" ) } );
    TestTrue( TEXT( "The node of a panel is not told about a change of the values of its panel" ), GetPinNames( Test.Graph->FindPanelNode( Boards.B ), EGPD_Output ) == TArray<FName> { TEXT( "OutA" ), TEXT( "OutB" ) } );

    GEditor->BroadcastBlueprintCompiled();
    TestTrue( TEXT( "After the compilation of a blueprint, the node of a panel has the values of its panel" ), GetPinNames( Test.Graph->FindPanelNode( Boards.B ), EGPD_Output ) == TArray<FName> { TEXT( "OutA" ) } );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphDetachTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.Detach", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphDetachTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    FTestBoards& Boards = Test.Boards;

    Test.Graph->Detach();
    TestNull( TEXT( "A detached graph forgets its board" ), Test.Graph->GetBoard() );

    FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Boards.Root, TEXT( "Retry" ), FIntPoint::ZeroValue );
    TestNull( TEXT( "A detached graph does not follow the editions of the board anymore" ), Test.Graph->FindInputValueNode( TEXT( "Retry" ) ) );
    TestEqual( TEXT( "A detached graph keeps its nodes" ), Test.Graph->Nodes.Num(), 4 );

    Test.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorGraphNodeKeysTest, "Odyssey.InteractiveStoryboard.BoardEditor.Graph.NodeKeys", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorGraphNodeKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardGraph Test;
    Test.Create();
    const FTestBoards& Boards = Test.Boards;

    // Start is the name of an input value and of an output value: their keys differ by their kind
    Boards.Root->SetOutputValues( { TEXT( "End" ), TEXT( "Start" ) } );
    Test.Graph->RebuildFromBoard();

    const UInteractiveStoryboardBoardGraphNode_Input* InputNode = Cast<UInteractiveStoryboardBoardGraphNode_Input>( Test.Graph->FindNode( FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( TEXT( "Start" ) ) ) );
    if( TestNotNull( TEXT( "The key of an input value finds the node of an input value" ), InputNode ) )
    {
        TestEqual( TEXT( "The found node is the node of this input value" ), InputNode->GetValue(), FName( TEXT( "Start" ) ) );
    }

    const UInteractiveStoryboardBoardGraphNode_Output* OutputNode = Cast<UInteractiveStoryboardBoardGraphNode_Output>( Test.Graph->FindNode( FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( TEXT( "Start" ) ) ) );
    if( TestNotNull( TEXT( "The key of an output value finds the node of an output value" ), OutputNode ) )
    {
        TestEqual( TEXT( "The found node is the node of this output value" ), OutputNode->GetValue(), FName( TEXT( "Start" ) ) );
    }

    const UInteractiveStoryboardBoardGraphNode_Panel* PanelNode = Cast<UInteractiveStoryboardBoardGraphNode_Panel>( Test.Graph->FindNode( FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Boards.B->GetId() ) ) );
    if( TestNotNull( TEXT( "The key of a panel finds the node of a panel" ), PanelNode ) )
    {
        TestTrue( TEXT( "The found node is the node of this panel" ), PanelNode->GetPanel() == Boards.B );

        // The title edited in place is the name of the panel alone: the board adds an index to the panels with the same name
        TestEqual( TEXT( "The title of a panel node is the name displayed by the board" ), PanelNode->GetNodeTitle( ENodeTitleType::FullTitle ).ToString(), FString( TEXT( "TestBoard (2)" ) ) );
        TestEqual( TEXT( "The title of a panel node edited in place has no index" ), PanelNode->GetNodeTitle( ENodeTitleType::EditableTitle ).ToString(), FString( TEXT( "TestBoard" ) ) );
    }

    // End is an output value, not an input value
    TestNull( TEXT( "The key of no node of the board finds no node" ), Test.Graph->FindNode( FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( TEXT( "End" ) ) ) );

    Test.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
