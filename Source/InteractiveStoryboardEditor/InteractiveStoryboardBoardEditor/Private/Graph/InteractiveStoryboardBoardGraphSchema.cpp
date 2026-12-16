// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Graph/InteractiveStoryboardBoardGraphSchema.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Framework/Commands/GenericCommands.h"
#include "GraphEditorActions.h"
#include "ScopedTransaction.h"
#include "ToolMenu.h"
#include "ToolMenuSection.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorTransactionsLabel.h"
#include "InteractiveStoryboardPanel.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardGraphSchema"

using Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorOperations;
using Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorTransactionsLabel;

namespace
{

/** Return the board of the graph of a node, or null. */
UInteractiveStoryboardBoard*
GetNodeBoard( const UEdGraphNode* Node )
{
    const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node );
    return BoardNode ? BoardNode->GetBoard() : nullptr;
}

/** Return the end of a link designated by a pin, or an invalid endpoint if the pin is not a pin of a board graph. */
FInteractiveStoryboardEndpoint
GetPinEndpoint( const UEdGraphPin& Pin )
{
    const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Pin.GetOwningNodeUnchecked() );
    return BoardNode ? BoardNode->GetPinEndpoint( Pin ) : FInteractiveStoryboardEndpoint();
}

/** Return the name of the transaction removing the links of a pin, in a board. */
FText
GetBreakPinLinksTransaction( const UInteractiveStoryboardBoard& Board, const UEdGraphPin& Pin )
{
    // The pin of a value of the board has the name of its node
    const UEdGraphNode* Node = Pin.GetOwningNodeUnchecked();
    const FText NodeName = Node ? Node->GetNodeTitle( ENodeTitleType::FullTitle ) : FText::GetEmpty();
    const FName PanelValue = Node && Node->IsA<UInteractiveStoryboardBoardGraphNode_Panel>() ? Pin.PinName : FName();

    return FInteractiveStoryboardBoardEditorTransactionsLabel::BreakPinLinks( Board, NodeName, PanelValue );
}

/** Return a position of a node of the graph, from a location in the graph panel. */
FIntPoint
ToNodePosition( const FVector2f& Location )
{
    return FIntPoint( FMath::RoundToInt32( Location.X ), FMath::RoundToInt32( Location.Y ) );
}

/**
 * Connect a pin the user dragged from to a new node.
 *
 * The first pin of the new node accepting the connection is used.
 */
void
ConnectToNewNode( UEdGraphPin* FromPin, UEdGraphNode* NewNode )
{
    if( !FromPin || !NewNode )
        return;

    const UEdGraphSchema* Schema = NewNode->GetSchema();
    for( UEdGraphPin* Pin : NewNode->Pins )
    {
        if( Schema && Schema->CanCreateConnection( FromPin, Pin ).Response != CONNECT_RESPONSE_DISALLOW )
        {
            Schema->TryCreateConnection( FromPin, Pin );
            return;
        }
    }
}

/**
 * Ask the views of a graph to select a new node.
 *
 * The graph knows no selection: the board editor gets the request from
 * the changes of the graph, and selects the node in its view-model.
 */
void
SelectNewNode( UEdGraph& Graph, const UEdGraphNode* NewNode )
{
    if( NewNode )
    {
        Graph.SelectNodeSet( { NewNode }, /* bFromUI */ true );
    }
}

/** Action of the context menu of the graph adding a panel to the board. */
struct FSchemaAction_NewPanel
    : public FEdGraphSchemaAction
{
    FSchemaAction_NewPanel( TSubclassOf<UInteractiveStoryboardPanel> InPanelClass, FText InMenuDesc, FText InToolTip )
        : FEdGraphSchemaAction( LOCTEXT( "category.panels", "Panels" ), MoveTemp( InMenuDesc ), MoveTemp( InToolTip ), /* InGrouping */ 0 )
        , PanelClass( InPanelClass )
    {
    }

    //~ Begin FEdGraphSchemaAction
    virtual UEdGraphNode* PerformAction( UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode = true ) override
    {
        UInteractiveStoryboardBoardGraph* BoardGraph = Cast<UInteractiveStoryboardBoardGraph>( ParentGraph );
        const UInteractiveStoryboardBoard* Board = BoardGraph ? BoardGraph->GetBoard() : nullptr;
        if( !Board )
            return nullptr;

        // The graph editor opens no transaction around the actions of its context menu
        const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::AddPanel( *Board, PanelClass ) );
        return UInteractiveStoryboardBoardGraphSchema::AddPanelNode( *BoardGraph, PanelClass, FromPin, Location, bSelectNewNode );
    }
    //~ End FEdGraphSchemaAction

    /** Class of the panel to add. */
    TSubclassOf<UInteractiveStoryboardPanel> PanelClass;
};

/** Action of the context menu of the graph adding an input value to the board. */
struct FSchemaAction_NewInputValue
    : public FEdGraphSchemaAction
{
    FSchemaAction_NewInputValue()
        : FEdGraphSchemaAction( LOCTEXT( "category.board", "Board" ), LOCTEXT( "add-input", "Add Input Value" ), LOCTEXT( "add-input.tooltip", "Add an input value to the board: a way to enter the board" ), /* InGrouping */ 1 )
    {
    }

    //~ Begin FEdGraphSchemaAction
    virtual UEdGraphNode* PerformAction( UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode = true ) override
    {
        UInteractiveStoryboardBoardGraph* BoardGraph = Cast<UInteractiveStoryboardBoardGraph>( ParentGraph );
        const UInteractiveStoryboardBoard* Board = BoardGraph ? BoardGraph->GetBoard() : nullptr;
        if( !Board )
            return nullptr;

        // The graph editor opens no transaction around the actions of its context menu
        const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::AddInputValue( *Board ) );
        return UInteractiveStoryboardBoardGraphSchema::AddInputValueNode( *BoardGraph, FromPin, Location, bSelectNewNode );
    }
    //~ End FEdGraphSchemaAction
};

/** Action of the context menu of the graph adding an output value to the board. */
struct FSchemaAction_NewOutputValue
    : public FEdGraphSchemaAction
{
    FSchemaAction_NewOutputValue()
        : FEdGraphSchemaAction( LOCTEXT( "category.board", "Board" ), LOCTEXT( "add-output", "Add Output Value" ), LOCTEXT( "add-output.tooltip", "Add an output value to the board: a way to exit the board" ), /* InGrouping */ 1 )
    {
    }

    //~ Begin FEdGraphSchemaAction
    virtual UEdGraphNode* PerformAction( UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode = true ) override
    {
        UInteractiveStoryboardBoardGraph* BoardGraph = Cast<UInteractiveStoryboardBoardGraph>( ParentGraph );
        const UInteractiveStoryboardBoard* Board = BoardGraph ? BoardGraph->GetBoard() : nullptr;
        if( !Board )
            return nullptr;

        // The graph editor opens no transaction around the actions of its context menu
        const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::AddOutputValue( *Board ) );
        return UInteractiveStoryboardBoardGraphSchema::AddOutputValueNode( *BoardGraph, FromPin, Location, bSelectNewNode );
    }
    //~ End FEdGraphSchemaAction
};

} // namespace

const FName UInteractiveStoryboardBoardGraphSchema::PinCategory( TEXT( "InteractiveStoryboardFlow" ) );

UEdGraphNode*
UInteractiveStoryboardBoardGraphSchema::AddPanelNode( UInteractiveStoryboardBoardGraph& Graph, TSubclassOf<UInteractiveStoryboardPanel> PanelClass, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode )
{
    UInteractiveStoryboardBoard* Board = Graph.GetBoard();
    if( !Board )
        return nullptr;

    // The graph follows the board: the node of the new panel exists once the panel is added
    const UInteractiveStoryboardPanel* Panel = FInteractiveStoryboardBoardEditorOperations::AddPanel( *Board, PanelClass, ToNodePosition( Location ) );
    UEdGraphNode* NewNode = Graph.FindPanelNode( Panel );
    ConnectToNewNode( FromPin, NewNode );
    if( bSelectNewNode )
    {
        SelectNewNode( Graph, NewNode );
    }

    return NewNode;
}

UEdGraphNode*
UInteractiveStoryboardBoardGraphSchema::AddInputValueNode( UInteractiveStoryboardBoardGraph& Graph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode )
{
    UInteractiveStoryboardBoard* Board = Graph.GetBoard();
    if( !Board )
        return nullptr;

    // The graph follows the board: the node of the new value exists once the value is added
    const FName Value = FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *Board, ToNodePosition( Location ) );
    UEdGraphNode* NewNode = Graph.FindInputValueNode( Value );
    ConnectToNewNode( FromPin, NewNode );
    if( bSelectNewNode )
    {
        SelectNewNode( Graph, NewNode );
    }

    return NewNode;
}

UEdGraphNode*
UInteractiveStoryboardBoardGraphSchema::AddOutputValueNode( UInteractiveStoryboardBoardGraph& Graph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode )
{
    UInteractiveStoryboardBoard* Board = Graph.GetBoard();
    if( !Board )
        return nullptr;

    // The graph follows the board: the node of the new value exists once the value is added
    const FName Value = FInteractiveStoryboardBoardEditorOperations::AddNewOutputValue( *Board, ToNodePosition( Location ) );
    UEdGraphNode* NewNode = Graph.FindOutputValueNode( Value );
    ConnectToNewNode( FromPin, NewNode );
    if( bSelectNewNode )
    {
        SelectNewNode( Graph, NewNode );
    }

    return NewNode;
}

void
UInteractiveStoryboardBoardGraphSchema::UnlinkPin( const UEdGraphPin& Pin )
{
    UInteractiveStoryboardBoard* Board = GetNodeBoard( Pin.GetOwningNodeUnchecked() );
    if( !Board )
        return;

    // The links are removed from the board: the graph follows the board
    const FInteractiveStoryboardEndpoint Endpoint = GetPinEndpoint( Pin );
    if( Pin.Direction == EGPD_Output )
    {
        FInteractiveStoryboardBoardEditorOperations::Unlink( *Board, Endpoint );
    }
    else
    {
        FInteractiveStoryboardBoardEditorOperations::UnlinkTarget( *Board, Endpoint );
    }
}

void
UInteractiveStoryboardBoardGraphSchema::UnlinkPins( const UEdGraphPin& PinA, const UEdGraphPin& PinB )
{
    if( !PinA.LinkedTo.Contains( &PinB ) )
        return;

    // A source has one link at most: removing the link of the output pin removes this connection only
    const UEdGraphPin& OutputPin = PinA.Direction == EGPD_Output ? PinA : PinB;
    UInteractiveStoryboardBoard* Board = GetNodeBoard( OutputPin.GetOwningNodeUnchecked() );
    if( Board )
    {
        FInteractiveStoryboardBoardEditorOperations::Unlink( *Board, GetPinEndpoint( OutputPin ) );
    }
}

void
UInteractiveStoryboardBoardGraphSchema::UnlinkNode( const UEdGraphNode& Node )
{
    UInteractiveStoryboardBoard* Board = GetNodeBoard( &Node );
    if( !Board )
        return;

    /** An end of links of the node: a source (an output pin), or a target (an input pin). */
    struct FNodeEndpoint
    {
        FInteractiveStoryboardEndpoint Endpoint;
        bool bIsSource;
    };

    // Each removed link rebuilds the graph, which may create the pins of the node again: the ends are read first, then the pins are left alone
    TArray<FNodeEndpoint> NodeEndpoints;
    for( const UEdGraphPin* Pin : Node.Pins )
    {
        NodeEndpoints.Add( { GetPinEndpoint( *Pin ), Pin->Direction == EGPD_Output } );
    }

    for( const FNodeEndpoint& NodeEndpoint : NodeEndpoints )
    {
        if( NodeEndpoint.bIsSource )
        {
            FInteractiveStoryboardBoardEditorOperations::Unlink( *Board, NodeEndpoint.Endpoint );
        }
        else
        {
            FInteractiveStoryboardBoardEditorOperations::UnlinkTarget( *Board, NodeEndpoint.Endpoint );
        }
    }
}

void
UInteractiveStoryboardBoardGraphSchema::GetGraphContextActions( FGraphContextMenuBuilder& ContextMenuBuilder ) const //override
{
    // A panel per concrete class of panels: a new kind of panel is listed without any change here
    const TArray<UClass*> PanelClasses = FInteractiveStoryboardBoardEditorOperations::GetPanelClasses();
    for( UClass* PanelClass : PanelClasses )
    {
        const FText PanelClassName = PanelClass->GetDisplayNameText();
        ContextMenuBuilder.AddAction( MakeShared<FSchemaAction_NewPanel>(
            PanelClass,
            FText::Format( LOCTEXT( "add-panel", "Add {0} Panel" ), PanelClassName ),
            FText::Format( LOCTEXT( "add-panel.tooltip", "Add a {0} panel to the board" ), PanelClassName ) ) );
    }

    // When the user drags a connection from a pin, only the values the pin can be linked to are proposed:
    // an input value is a source of links like an output pin, an output value is a target like an input pin
    const UEdGraphPin* FromPin = ContextMenuBuilder.FromPin;
    if( !FromPin || FromPin->Direction == EGPD_Input )
    {
        ContextMenuBuilder.AddAction( MakeShared<FSchemaAction_NewInputValue>() );
    }
    if( !FromPin || FromPin->Direction == EGPD_Output )
    {
        ContextMenuBuilder.AddAction( MakeShared<FSchemaAction_NewOutputValue>() );
    }
}

void
UInteractiveStoryboardBoardGraphSchema::GetContextMenuActions( UToolMenu* Menu, UGraphNodeContextMenuContext* Context ) const //override
{
    // The entries of a pin (Break Link(s), ...) are added by the graph editor itself
    if( !Menu || !Context || Context->Pin || !Context->Node )
        return;

    // Commands of the graph editor, mapped by the board editor
    FToolMenuSection& Section = Menu->AddSection( "InteractiveStoryboardBoardGraphNode", LOCTEXT( "menu.node", "Node" ) );
    Section.AddMenuEntry( FGenericCommands::Get().Delete );
    Section.AddMenuEntry( FGenericCommands::Get().Rename );
    Section.AddMenuEntry( FGenericCommands::Get().Duplicate );
    Section.AddMenuEntry( FGraphEditorCommands::Get().BreakNodeLinks );
}

const FPinConnectionResponse
UInteractiveStoryboardBoardGraphSchema::CanCreateConnection( const UEdGraphPin* A, const UEdGraphPin* B ) const //override
{
    if( !A || !B || A->Direction == B->Direction )
        return FPinConnectionResponse( CONNECT_RESPONSE_DISALLOW, LOCTEXT( "connection.direction", "A link goes from an output to an input" ) );

    const bool bIsASource = A->Direction == EGPD_Output;
    const UEdGraphPin& SourcePin = bIsASource ? *A : *B;
    const UEdGraphPin& TargetPin = bIsASource ? *B : *A;

    const UInteractiveStoryboardBoard* Board = GetNodeBoard( SourcePin.GetOwningNodeUnchecked() );
    if( !Board || Board != GetNodeBoard( TargetPin.GetOwningNodeUnchecked() ) )
        return FPinConnectionResponse( CONNECT_RESPONSE_DISALLOW, LOCTEXT( "connection.board", "The two ends are not in the same board" ) );

    FText Reason;
    if( !Board->CanLink( GetPinEndpoint( SourcePin ), GetPinEndpoint( TargetPin ), &Reason ) )
        return FPinConnectionResponse( CONNECT_RESPONSE_DISALLOW, Reason );

    // A source has one link at most
    if( !SourcePin.LinkedTo.IsEmpty() )
        return FPinConnectionResponse( bIsASource ? CONNECT_RESPONSE_BREAK_OTHERS_A : CONNECT_RESPONSE_BREAK_OTHERS_B, LOCTEXT( "connection.replace", "Replace the link of the output" ) );

    return FPinConnectionResponse( CONNECT_RESPONSE_MAKE, FText::GetEmpty() );
}

bool
UInteractiveStoryboardBoardGraphSchema::TryCreateConnection( UEdGraphPin* A, UEdGraphPin* B ) const //override
{
    if( CanCreateConnection( A, B ).Response == CONNECT_RESPONSE_DISALLOW )
        return false;

    const bool bIsASource = A->Direction == EGPD_Output;
    const UEdGraphPin& SourcePin = bIsASource ? *A : *B;
    const UEdGraphPin& TargetPin = bIsASource ? *B : *A;

    UInteractiveStoryboardBoard* Board = GetNodeBoard( SourcePin.GetOwningNodeUnchecked() );
    if( !Board )
        return false;

    // The link is set in the board (replacing the link of the source): the graph follows the board
    // (the graph editor opens the transaction of a connection dragged by the user)
    return FInteractiveStoryboardBoardEditorOperations::Link( *Board, GetPinEndpoint( SourcePin ), GetPinEndpoint( TargetPin ) );
}

void
UInteractiveStoryboardBoardGraphSchema::BreakNodeLinks( UEdGraphNode& TargetNode ) const //override
{
    const UInteractiveStoryboardBoard* Board = GetNodeBoard( &TargetNode );
    if( !Board )
        return;

    const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::BreakNodeLinks( *Board, TargetNode.GetNodeTitle( ENodeTitleType::FullTitle ) ) );
    UnlinkNode( TargetNode );
}

void
UInteractiveStoryboardBoardGraphSchema::BreakPinLinks( UEdGraphPin& TargetPin, bool bSendsNodeNotifcation ) const //override
{
    const UInteractiveStoryboardBoard* Board = GetNodeBoard( TargetPin.GetOwningNodeUnchecked() );
    if( !Board )
        return;

    // The graph editor does not always open a transaction (Alt + click on a pin, for example)
    const FScopedTransaction Transaction( GetBreakPinLinksTransaction( *Board, TargetPin ) );
    UnlinkPin( TargetPin );
}

void
UInteractiveStoryboardBoardGraphSchema::BreakSinglePinLink( UEdGraphPin* SourcePin, UEdGraphPin* TargetPin ) const //override
{
    if( !SourcePin || !TargetPin )
        return;

    // A source has one link at most: the link is the link of the output pin
    const UEdGraphPin& OutputPin = SourcePin->Direction == EGPD_Output ? *SourcePin : *TargetPin;
    const UInteractiveStoryboardBoard* Board = GetNodeBoard( OutputPin.GetOwningNodeUnchecked() );
    if( !Board )
        return;

    // The graph editor does not always open a transaction (Alt + click on a wire, for example)
    const FScopedTransaction Transaction( GetBreakPinLinksTransaction( *Board, OutputPin ) );
    UnlinkPins( *SourcePin, *TargetPin );
}

void
UInteractiveStoryboardBoardGraphSchema::SetNodePosition( UEdGraphNode* Node, const FVector2f& Position ) const //override
{
    Super::SetNodePosition( Node, Position );

    // The commands of the graph editor moving nodes (Straighten Connections, ...) do not go through the widget of the node
    if( UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node ) )
    {
        BoardNode->StorePosition();
    }
}

FLinearColor
UInteractiveStoryboardBoardGraphSchema::GetPinTypeColor( const FEdGraphPinType& PinType ) const //override
{
    return FLinearColor::White;
}

bool
UInteractiveStoryboardBoardGraphSchema::ShouldHidePinDefaultValue( UEdGraphPin* Pin ) const //override
{
    // The pins are ends of links: they have no value to edit
    return true;
}

#undef LOCTEXT_NAMESPACE
