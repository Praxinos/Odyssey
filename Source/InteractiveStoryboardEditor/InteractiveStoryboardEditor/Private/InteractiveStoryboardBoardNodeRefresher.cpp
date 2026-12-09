// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardNodeRefresher.h"

#include "EdGraph/EdGraph.h"
#include "Engine/Blueprint.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

#include "InteractiveStoryboardBoard.h"
#include "K2Node_InteractiveStoryboardPlayBoard.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

FInteractiveStoryboardBoardNodeRefresher::~FInteractiveStoryboardBoardNodeRefresher()
{
    Unregister();
}

void
FInteractiveStoryboardBoardNodeRefresher::RefreshNodes( const UInteractiveStoryboardBoard& Board ) //static
{
    // Gathered first: refreshing a node can create objects
    TArray<UK2Node_InteractiveStoryboardPlayBoard*> Nodes;
    for( TObjectIterator<UK2Node_InteractiveStoryboardPlayBoard> NodeIterator; NodeIterator; ++NodeIterator )
    {
        UK2Node_InteractiveStoryboardPlayBoard* Node = *NodeIterator;
        if( IsValid( Node ) && !Node->IsTemplate() && Node->GetLiteralBoard() == &Board )
        {
            Nodes.Add( Node );
        }
    }

    for( UK2Node_InteractiveStoryboardPlayBoard* Node : Nodes )
    {
        // Skip the copies of the nodes made by the compilation, in transient graphs
        UEdGraph* Graph = Node->GetGraph();
        UBlueprint* Blueprint = Graph && !Graph->HasAnyFlags( RF_Transient ) ? FBlueprintEditorUtils::FindBlueprintForNode( Node ) : nullptr;
        if( !Blueprint || Blueprint->bBeingCompiled )
            continue;

        if( Node->AreBoardPinsUpToDate() )
        {
            // The list of the Input Value pin may have changed
            Graph->NotifyGraphChanged();

            // The Blueprint is compiled again before the next play, which reports the input value removed from the board
            if( !Node->IsInputValueValid() )
            {
                FBlueprintEditorUtils::MarkBlueprintAsModified( Blueprint );
            }
            continue;
        }

        // The Blueprint is compiled again before the next play, which reports the pins still linked of the removed output values
        Node->ReconstructNode();
        FBlueprintEditorUtils::MarkBlueprintAsModified( Blueprint );
    }
}

void
FInteractiveStoryboardBoardNodeRefresher::Register()
{
    if( ObjectPropertyChangedHandle.IsValid() )
        return;

    // Broadcast by the edition of a property, and by an undo or a redo (UObject::PostEditUndo() calls PostEditChange())
    ObjectPropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddRaw( this, &FInteractiveStoryboardBoardNodeRefresher::OnObjectPropertyChanged );
}

void
FInteractiveStoryboardBoardNodeRefresher::Unregister()
{
    FCoreUObjectDelegates::OnObjectPropertyChanged.Remove( ObjectPropertyChangedHandle );
    ObjectPropertyChangedHandle.Reset();
}

void
FInteractiveStoryboardBoardNodeRefresher::OnObjectPropertyChanged( UObject* Object, FPropertyChangedEvent& PropertyChangedEvent )
{
    const UInteractiveStoryboardBoard* Board = Cast<UInteractiveStoryboardBoard>( Object );
    if( !Board )
        return;

    // No property after an undo or a redo: anything may have changed
    const FName MemberPropertyName = PropertyChangedEvent.GetMemberPropertyName();
    const bool bAreValuesChanged = MemberPropertyName.IsNone()
                                || MemberPropertyName == FName( TEXT( "InputValues" ) )
                                || MemberPropertyName == FName( TEXT( "OutputValues" ) );
    if( !bAreValuesChanged )
        return;

    RefreshNodes( *Board );
}

} // namespace InteractiveStoryboard
} // namespace Odyssey
