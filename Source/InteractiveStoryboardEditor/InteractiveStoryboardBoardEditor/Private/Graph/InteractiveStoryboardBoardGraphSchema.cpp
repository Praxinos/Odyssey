// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Graph/InteractiveStoryboardBoardGraphSchema.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "UObject/UObjectHash.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardPanel.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardGraphSchema"

using Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorOperations;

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
        UInteractiveStoryboardBoard* Board = BoardGraph ? BoardGraph->GetBoard() : nullptr;
        if( !Board )
            return nullptr;

        // The graph follows the board: the node of the new panel exists once the panel is added
        const UInteractiveStoryboardPanel* Panel = FInteractiveStoryboardBoardEditorOperations::AddPanel( *Board, PanelClass, FIntPoint( FMath::RoundToInt32( Location.X ), FMath::RoundToInt32( Location.Y ) ) );
        UEdGraphNode* NewNode = BoardGraph->FindPanelNode( Panel );
        ConnectToNewNode( FromPin, NewNode );

        return NewNode;
    }
    //~ End FEdGraphSchemaAction

    /** Class of the panel to add. */
    TSubclassOf<UInteractiveStoryboardPanel> PanelClass;
};

/** Action of the context menu of the graph adding an input value or an output value to the board. */
struct FSchemaAction_NewBoardValue
    : public FEdGraphSchemaAction
{
    FSchemaAction_NewBoardValue( bool bInIsInput, FText InMenuDesc, FText InToolTip )
        : FEdGraphSchemaAction( LOCTEXT( "category.board", "Board" ), MoveTemp( InMenuDesc ), MoveTemp( InToolTip ), /* InGrouping */ 1 )
        , bIsInput( bInIsInput )
    {
    }

    //~ Begin FEdGraphSchemaAction
    virtual UEdGraphNode* PerformAction( UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode = true ) override
    {
        UInteractiveStoryboardBoardGraph* BoardGraph = Cast<UInteractiveStoryboardBoardGraph>( ParentGraph );
        UInteractiveStoryboardBoard* Board = BoardGraph ? BoardGraph->GetBoard() : nullptr;
        if( !Board )
            return nullptr;

        // The graph follows the board: the node of the new value exists once the value is added
        const FIntPoint Position( FMath::RoundToInt32( Location.X ), FMath::RoundToInt32( Location.Y ) );
        UEdGraphNode* NewNode = nullptr;
        if( bIsInput )
        {
            const FName Value = FInteractiveStoryboardBoardEditorOperations::MakeUniqueInputValue( *Board, TEXT( "Input" ) );
            if( FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Board, Value, Position ) )
            {
                NewNode = BoardGraph->FindInputValueNode( Value );
            }
        }
        else
        {
            const FName Value = FInteractiveStoryboardBoardEditorOperations::MakeUniqueOutputValue( *Board, TEXT( "Output" ) );
            if( FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Board, Value, Position ) )
            {
                NewNode = BoardGraph->FindOutputValueNode( Value );
            }
        }
        ConnectToNewNode( FromPin, NewNode );

        return NewNode;
    }
    //~ End FEdGraphSchemaAction

    /** True to add an input value, false to add an output value. */
    bool bIsInput;
};

} // namespace

const FName UInteractiveStoryboardBoardGraphSchema::PinCategory( TEXT( "InteractiveStoryboardFlow" ) );

void
UInteractiveStoryboardBoardGraphSchema::GetGraphContextActions( FGraphContextMenuBuilder& ContextMenuBuilder ) const //override
{
    // A panel per concrete class of panels: a new kind of panel is listed without any change here
    TArray<UClass*> PanelClasses;
    GetDerivedClasses( UInteractiveStoryboardPanel::StaticClass(), PanelClasses, /* bRecursive */ true );
    PanelClasses.Sort( []( const UClass& A, const UClass& B ) { return A.GetDisplayNameText().CompareTo( B.GetDisplayNameText() ) < 0; } );
    for( UClass* PanelClass : PanelClasses )
    {
        if( PanelClass->HasAnyClassFlags( CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists ) )
            continue;

        const FText PanelClassName = PanelClass->GetDisplayNameText();
        ContextMenuBuilder.AddAction( MakeShared<FSchemaAction_NewPanel>(
            PanelClass,
            FText::Format( LOCTEXT( "add-panel", "Add {0} Panel" ), PanelClassName ),
            FText::Format( LOCTEXT( "add-panel.tooltip", "Add a {0} panel to the board" ), PanelClassName ) ) );
    }

    ContextMenuBuilder.AddAction( MakeShared<FSchemaAction_NewBoardValue>(
        /* bInIsInput */ true,
        LOCTEXT( "add-input", "Add Input Value" ),
        LOCTEXT( "add-input.tooltip", "Add an input value to the board: a way to enter the board" ) ) );

    ContextMenuBuilder.AddAction( MakeShared<FSchemaAction_NewBoardValue>(
        /* bInIsInput */ false,
        LOCTEXT( "add-output", "Add Output Value" ),
        LOCTEXT( "add-output.tooltip", "Add an output value to the board: a way to exit the board" ) ) );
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
    return FInteractiveStoryboardBoardEditorOperations::Link( *Board, GetPinEndpoint( SourcePin ), GetPinEndpoint( TargetPin ) );
}

void
UInteractiveStoryboardBoardGraphSchema::BreakNodeLinks( UEdGraphNode& TargetNode ) const //override
{
    // BreakPinLinks() changes the connections, not the pins
    for( UEdGraphPin* Pin : TargetNode.Pins )
    {
        BreakPinLinks( *Pin, /* bSendsNodeNotifcation */ false );
    }
}

void
UInteractiveStoryboardBoardGraphSchema::BreakPinLinks( UEdGraphPin& TargetPin, bool bSendsNodeNotifcation ) const //override
{
    UInteractiveStoryboardBoard* Board = GetNodeBoard( TargetPin.GetOwningNodeUnchecked() );
    if( !Board )
        return;

    // The links are removed from the board: the graph follows the board
    const FInteractiveStoryboardEndpoint Endpoint = GetPinEndpoint( TargetPin );
    if( TargetPin.Direction == EGPD_Output )
    {
        FInteractiveStoryboardBoardEditorOperations::Unlink( *Board, Endpoint );
    }
    else
    {
        FInteractiveStoryboardBoardEditorOperations::UnlinkTarget( *Board, Endpoint );
    }
}

void
UInteractiveStoryboardBoardGraphSchema::BreakSinglePinLink( UEdGraphPin* SourcePin, UEdGraphPin* TargetPin ) const //override
{
    if( !SourcePin || !TargetPin || !SourcePin->LinkedTo.Contains( TargetPin ) )
        return;

    // A source has one link at most: removing the link of the output pin removes this connection only
    UEdGraphPin* OutputPin = SourcePin->Direction == EGPD_Output ? SourcePin : TargetPin;
    UInteractiveStoryboardBoard* Board = GetNodeBoard( OutputPin->GetOwningNodeUnchecked() );
    if( Board )
    {
        FInteractiveStoryboardBoardEditorOperations::Unlink( *Board, GetPinEndpoint( *OutputPin ) );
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
