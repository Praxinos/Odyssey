// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Graph/InteractiveStoryboardBoardGraph.h"

#include "EdGraph/EdGraphPin.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardPanel.h"

using Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorOperations;

namespace
{

/** Columns of the nodes never placed by the user. */
enum class ENodeColumn : int32
{
    InputValues = 0,
    Panels = 1,
    OutputValues = 2,
};

/** Distance between two columns of nodes never placed by the user. */
constexpr int32 ColumnWidth = 400;

/** Distance between two nodes of a column, never placed by the user. */
constexpr int32 RowHeight = 160;

} // namespace

UInteractiveStoryboardBoardGraph*
UInteractiveStoryboardBoardGraph::CreateForBoard( UInteractiveStoryboardBoard& InBoard )
{
    UInteractiveStoryboardBoardGraph* Graph = NewObject<UInteractiveStoryboardBoardGraph>( GetTransientPackage(), NAME_None, RF_Transient );
    Graph->Schema = UInteractiveStoryboardBoardGraphSchema::StaticClass();
    Graph->Board = &InBoard;

    Graph->BoardEditedHandle = FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().AddUObject( Graph, &UInteractiveStoryboardBoardGraph::HandleBoardEdited );
    Graph->ObjectPropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject( Graph, &UInteractiveStoryboardBoardGraph::HandleObjectPropertyChanged );

    Graph->RebuildFromBoard();

    return Graph;
}

UInteractiveStoryboardBoard*
UInteractiveStoryboardBoardGraph::GetBoard() const
{
    return Board.Get();
}

void
UInteractiveStoryboardBoardGraph::RebuildFromBoard()
{
    const UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr || bIsRebuilding )
        return;

    TGuardValue<bool> RebuildGuard( bIsRebuilding, true );

    // Nodes: the nodes still matching the board are kept, so the selection of the user is not lost
    TSet<const UEdGraphNode*> BoardNodes;

    int32 InputRow = 0;
    const TArray<FName>& InputValues = BoardPtr->GetInputValues();
    for( const FName& InputValue : InputValues )
    {
        if( InputValue.IsNone() )
            continue;

        UInteractiveStoryboardBoardGraphNode_Input* Node = FindInputValueNode( InputValue );
        if( BoardNodes.Contains( Node ) )
            continue; // Duplicated value

        if( !Node )
        {
            Node = AddBoardNode<UInteractiveStoryboardBoardGraphNode_Input>();
            Node->SetValue( InputValue );
        }
        PlaceNode( *Node, static_cast<int32>( ENodeColumn::InputValues ), InputRow++ );
        BoardNodes.Add( Node );
    }

    int32 PanelRow = 0;
    const TArray<UInteractiveStoryboardPanel*> Panels = BoardPtr->GetPanels();
    for( UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( !Panel )
            continue;

        UInteractiveStoryboardBoardGraphNode_Panel* Node = FindPanelNode( Panel );
        if( !Node )
        {
            Node = AddBoardNode<UInteractiveStoryboardBoardGraphNode_Panel>();
            Node->SetPanel( Panel );
        }
        PlaceNode( *Node, static_cast<int32>( ENodeColumn::Panels ), PanelRow++ );
        BoardNodes.Add( Node );
    }

    int32 OutputRow = 0;
    const TArray<FName>& OutputValues = BoardPtr->GetOutputValues();
    for( const FName& OutputValue : OutputValues )
    {
        if( OutputValue.IsNone() )
            continue;

        UInteractiveStoryboardBoardGraphNode_Output* Node = FindOutputValueNode( OutputValue );
        if( BoardNodes.Contains( Node ) )
            continue; // Duplicated value

        if( !Node )
        {
            Node = AddBoardNode<UInteractiveStoryboardBoardGraphNode_Output>();
            Node->SetValue( OutputValue );
        }
        PlaceNode( *Node, static_cast<int32>( ENodeColumn::OutputValues ), OutputRow++ );
        BoardNodes.Add( Node );
    }

    // RemoveNode() changes Nodes: iterate on a copy
    const TArray<UEdGraphNode*> OldNodes = ObjectPtrDecay( Nodes );
    for( UEdGraphNode* OldNode : OldNodes )
    {
        if( !BoardNodes.Contains( OldNode ) )
        {
            RemoveNode( OldNode, /* bBreakAllLinks */ true, /* bAlwaysMarkDirty */ false );
        }
    }

    // Connections: all set again from the links of the board
    for( UEdGraphNode* Node : Nodes )
    {
        for( UEdGraphPin* Pin : Node->Pins )
        {
            Pin->LinkedTo.Reset();
        }
    }

    const TArray<FInteractiveStoryboardLink>& Links = BoardPtr->GetLinks();
    for( const FInteractiveStoryboardLink& Link : Links )
    {
        UEdGraphPin* SourcePin = FindEndpointPin( Link.Source, /* bIsSource */ true );
        UEdGraphPin* TargetPin = FindEndpointPin( Link.Target, /* bIsSource */ false );
        if( SourcePin && TargetPin )
        {
            SourcePin->LinkedTo.AddUnique( TargetPin );
            TargetPin->LinkedTo.AddUnique( SourcePin );
        }
    }

    NotifyGraphChanged();
}

UInteractiveStoryboardBoardGraphNode_Input*
UInteractiveStoryboardBoardGraph::FindInputValueNode( FName Value ) const
{
    for( UEdGraphNode* Node : Nodes )
    {
        UInteractiveStoryboardBoardGraphNode_Input* InputNode = Cast<UInteractiveStoryboardBoardGraphNode_Input>( Node );
        if( InputNode && InputNode->GetValue() == Value )
            return InputNode;
    }

    return nullptr;
}

UInteractiveStoryboardBoardGraphNode_Output*
UInteractiveStoryboardBoardGraph::FindOutputValueNode( FName Value ) const
{
    for( UEdGraphNode* Node : Nodes )
    {
        UInteractiveStoryboardBoardGraphNode_Output* OutputNode = Cast<UInteractiveStoryboardBoardGraphNode_Output>( Node );
        if( OutputNode && OutputNode->GetValue() == Value )
            return OutputNode;
    }

    return nullptr;
}

UInteractiveStoryboardBoardGraphNode_Panel*
UInteractiveStoryboardBoardGraph::FindPanelNode( const UInteractiveStoryboardPanel* Panel ) const
{
    if( !Panel )
        return nullptr;

    for( UEdGraphNode* Node : Nodes )
    {
        UInteractiveStoryboardBoardGraphNode_Panel* PanelNode = Cast<UInteractiveStoryboardBoardGraphNode_Panel>( Node );
        if( PanelNode && PanelNode->GetPanel() == Panel )
            return PanelNode;
    }

    return nullptr;
}

UEdGraphPin*
UInteractiveStoryboardBoardGraph::FindEndpointPin( const FInteractiveStoryboardEndpoint& Endpoint, bool bIsSource ) const
{
    const UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return nullptr;

    const UEdGraphNode* Node = nullptr;
    if( !Endpoint.IsBoard() )
    {
        Node = FindPanelNode( BoardPtr->FindPanel( Endpoint.Panel ) );
    }
    else if( bIsSource )
    {
        // The input values of the board are sources of links, its output values are targets
        Node = FindInputValueNode( Endpoint.Value );
    }
    else
    {
        Node = FindOutputValueNode( Endpoint.Value );
    }

    return Node ? Node->FindPin( Endpoint.Value, bIsSource ? EGPD_Output : EGPD_Input ) : nullptr;
}

void
UInteractiveStoryboardBoardGraph::BeginDestroy() //override
{
    FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().Remove( BoardEditedHandle );
    BoardEditedHandle.Reset();
    FCoreUObjectDelegates::OnObjectPropertyChanged.Remove( ObjectPropertyChangedHandle );
    ObjectPropertyChangedHandle.Reset();

    Super::BeginDestroy();
}

template<typename NodeT>
NodeT*
UInteractiveStoryboardBoardGraph::AddBoardNode()
{
    // The nodes are not transactional: they are a view rebuilt from the board, the undo buffer must not hold them
    NodeT* Node = NewObject<NodeT>( this, NAME_None, RF_Transient );
    Node->CreateNewGuid();
    AddNode( Node, /* bUserAction */ false, /* bSelectNewNode */ false );

    return Node;
}

void
UInteractiveStoryboardBoardGraph::PlaceNode( UInteractiveStoryboardBoardGraphNode& Node, int32 Column, int32 Row )
{
    Node.SyncPins();

    const TOptional<FIntPoint> StoredPosition = Node.GetStoredPosition();
    const FIntPoint Position = StoredPosition.IsSet() ? StoredPosition.GetValue() : FIntPoint( Column * ColumnWidth, Row * RowHeight );
    Node.NodePosX = Position.X;
    Node.NodePosY = Position.Y;
}

void
UInteractiveStoryboardBoardGraph::HandleBoardEdited( UInteractiveStoryboardBoard& EditedBoard )
{
    if( &EditedBoard == GetBoard() )
    {
        RebuildFromBoard();
    }
}

void
UInteractiveStoryboardBoardGraph::HandleObjectPropertyChanged( UObject* Object, FPropertyChangedEvent& PropertyChangedEvent )
{
    if( !Object )
        return;

    // Any board matters, not only the board of the graph: the pins of a board panel are the values of another board
    if( Object->IsA<UInteractiveStoryboardBoard>() || Object->GetTypedOuter<UInteractiveStoryboardBoard>() )
    {
        RebuildFromBoard();
    }
}
