// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Graph/InteractiveStoryboardBoardGraph.h"

#include "EdGraph/EdGraphPin.h"
#include "Editor.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardPanel.h"
#include "InteractiveStoryboardScene.h"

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
    if( GEditor )
    {
        Graph->BlueprintCompiledHandle = GEditor->OnBlueprintCompiled().AddUObject( Graph, &UInteractiveStoryboardBoardGraph::HandleBlueprintCompiled );
    }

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
    bool bHasChanged = false;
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
            bHasChanged = true;
        }
        // Also for a kept node: a value renamed with another case is the same name, displayed differently
        Node->SetValue( InputValue );
        bHasChanged |= PlaceNode( *Node, static_cast<int32>( ENodeColumn::InputValues ), InputRow++ );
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
            bHasChanged = true;
        }
        bHasChanged |= PlaceNode( *Node, static_cast<int32>( ENodeColumn::Panels ), PanelRow++ );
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
            bHasChanged = true;
        }
        // Also for a kept node: a value renamed with another case is the same name, displayed differently
        Node->SetValue( OutputValue );
        bHasChanged |= PlaceNode( *Node, static_cast<int32>( ENodeColumn::OutputValues ), OutputRow++ );
        BoardNodes.Add( Node );
    }

    // RemoveNode() changes Nodes: iterate on a copy
    const TArray<UEdGraphNode*> OldNodes = ObjectPtrDecay( Nodes );
    for( UEdGraphNode* OldNode : OldNodes )
    {
        if( !BoardNodes.Contains( OldNode ) )
        {
            if( UInteractiveStoryboardBoardGraphNode* OldBoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( OldNode ) )
            {
                OldBoardNode->ReleaseContentPreview();
            }
            RemoveNode( OldNode, /* bBreakAllLinks */ true, /* bAlwaysMarkDirty */ false );
            bHasChanged = true;
        }
    }

    // Connections: the connections of each output pin are compared with the links of the board, and set again when they differ
    // (a connection is on its two pins: the output pins are enough to compare)
    TMap<UEdGraphPin*, TArray<UEdGraphPin*>> BoardConnections;
    const TArray<FInteractiveStoryboardLink>& Links = BoardPtr->GetLinks();
    for( const FInteractiveStoryboardLink& Link : Links )
    {
        UEdGraphPin* SourcePin = FindEndpointPin( Link.Source, /* bIsSource */ true );
        UEdGraphPin* TargetPin = FindEndpointPin( Link.Target, /* bIsSource */ false );
        if( SourcePin && TargetPin )
        {
            BoardConnections.FindOrAdd( SourcePin ).AddUnique( TargetPin );
        }
    }

    bool bHasSameConnections = true;
    for( const UEdGraphNode* Node : Nodes )
    {
        for( UEdGraphPin* Pin : Node->Pins )
        {
            if( Pin->Direction != EGPD_Output )
                continue;

            const TArray<UEdGraphPin*>* BoardPinConnections = BoardConnections.Find( Pin );
            const bool bIsSame = BoardPinConnections ? Pin->LinkedTo == *BoardPinConnections : Pin->LinkedTo.IsEmpty();
            if( !bIsSame )
            {
                bHasSameConnections = false;
            }
        }
    }

    if( !bHasSameConnections )
    {
        for( UEdGraphNode* Node : Nodes )
        {
            for( UEdGraphPin* Pin : Node->Pins )
            {
                Pin->LinkedTo.Reset();
            }
        }

        for( const TPair<UEdGraphPin*, TArray<UEdGraphPin*>>& BoardConnection : BoardConnections )
        {
            UEdGraphPin* SourcePin = BoardConnection.Key;
            for( UEdGraphPin* TargetPin : BoardConnection.Value )
            {
                SourcePin->LinkedTo.AddUnique( TargetPin );
                TargetPin->LinkedTo.AddUnique( SourcePin );
            }
        }
        bHasChanged = true;
    }

    // Refreshing the graph creates all the widgets of the nodes again: only done when needed
    // (the titles and the positions of the nodes are read by their widgets at each frame)
    if( bHasChanged )
    {
        NotifyGraphChanged();
    }
}

void
UInteractiveStoryboardBoardGraph::Detach()
{
    FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().Remove( BoardEditedHandle );
    BoardEditedHandle.Reset();
    FCoreUObjectDelegates::OnObjectPropertyChanged.Remove( ObjectPropertyChangedHandle );
    ObjectPropertyChangedHandle.Reset();
    if( GEditor )
    {
        GEditor->OnBlueprintCompiled().Remove( BlueprintCompiledHandle );
    }
    BlueprintCompiledHandle.Reset();

    // The nodes outlive the graph editor until the next garbage collection: their previews are not shown anymore
    for( UEdGraphNode* Node : Nodes )
    {
        if( UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node ) )
        {
            BoardNode->ReleaseContentPreview();
        }
    }

    Board.Reset();
}
UInteractiveStoryboardBoardGraphNode*
UInteractiveStoryboardBoardGraph::FindNode( const Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey& Key ) const
{
    for( UEdGraphNode* Node : Nodes )
    {
        UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node );
        if( BoardNode && BoardNode->GetKey() == Key )
            return BoardNode;
    }

    return nullptr;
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
    Detach();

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

bool
UInteractiveStoryboardBoardGraph::PlaceNode( UInteractiveStoryboardBoardGraphNode& Node, int32 Column, int32 Row )
{
    const bool bHasNewPins = Node.SyncPins();
    const bool bHasNewTitle = Node.SyncTitle();
    const bool bHasNewContentPreview = Node.SyncContentPreview();

    const TOptional<FIntPoint> StoredPosition = Node.GetStoredPosition();
    const FIntPoint Position = StoredPosition.IsSet() ? StoredPosition.GetValue() : FIntPoint( Column * ColumnWidth, Row * RowHeight );
    Node.NodePosX = Position.X;
    Node.NodePosY = Position.Y;

    return bHasNewPins || bHasNewTitle || bHasNewContentPreview;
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
    // An interactive edition (a slider being dragged, ...) is followed by a final edition: the graph waits for it
    if( !Object || PropertyChangedEvent.ChangeType == EPropertyChangeType::Interactive )
        return;

    // Any board matters, not only the board of the graph: the pins of a board panel are the values of another board.
    // The defaults of a scene matter too: the output pins of a scene panel are the output values of its scene.
    const bool bIsBoardOrPanel = Object->IsA<UInteractiveStoryboardBoard>() || Object->GetTypedOuter<UInteractiveStoryboardBoard>();
    const bool bIsSceneDefaults = Object->HasAnyFlags( RF_ClassDefaultObject ) && Object->IsA<UInteractiveStoryboardScene>();
    if( bIsBoardOrPanel || bIsSceneDefaults )
    {
        RebuildFromBoard();
    }
}

void
UInteractiveStoryboardBoardGraph::HandleBlueprintCompiled()
{
    RebuildFromBoard();
}
