// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardEditorViewModel.h"

#include "Misc/Guid.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardPanel.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardEditorViewModel"

namespace Odyssey
{
namespace InteractiveStoryboard
{

FInteractiveStoryboardBoardEditorViewModel::~FInteractiveStoryboardBoardEditorViewModel()
{
    FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().Remove( BoardEditedHandle );
}

FInteractiveStoryboardBoardEditorViewModel::FInteractiveStoryboardBoardEditorViewModel( UInteractiveStoryboardBoard& InBoard )
    : Board( &InBoard )
{
    BoardEditedHandle = FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().AddRaw( this, &FInteractiveStoryboardBoardEditorViewModel::HandleBoardEdited );
}

UInteractiveStoryboardBoard*
FInteractiveStoryboardBoardEditorViewModel::GetBoard() const
{
    return Board.Get();
}

bool
FInteractiveStoryboardBoardEditorViewModel::IsBoardNode( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    const UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return false;

    switch( Node.Kind )
    {
        case EInteractiveStoryboardBoardEditorNodeKind::InputValue:
            return BoardPtr->IsInputValue( Node.Value );
        case EInteractiveStoryboardBoardEditorNodeKind::OutputValue:
            return BoardPtr->IsOutputValue( Node.Value );
        case EInteractiveStoryboardBoardEditorNodeKind::Panel:
            return BoardPtr->FindPanel( Node.PanelId ) != nullptr;
    }

    return false;
}

TArray<FInteractiveStoryboardBoardEditorNodeKey>
FInteractiveStoryboardBoardEditorViewModel::GetNodes() const
{
    TArray<FInteractiveStoryboardBoardEditorNodeKey> Nodes;

    const UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return Nodes;

    for( const FName& InputValue : BoardPtr->GetInputValues() )
    {
        Nodes.Add( FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( InputValue ) );
    }

    const TArray<UInteractiveStoryboardPanel*> Panels = BoardPtr->GetPanels();
    for( const UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( Panel )
        {
            Nodes.Add( FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Panel->GetId() ) );
        }
    }

    for( const FName& OutputValue : BoardPtr->GetOutputValues() )
    {
        Nodes.Add( FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( OutputValue ) );
    }

    return Nodes;
}

FText
FInteractiveStoryboardBoardEditorViewModel::GetNodeName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    if( !IsBoardNode( Node ) )
        return FText::GetEmpty();

    if( Node.Kind != EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return FText::FromName( Node.Value );

    return GetBoard()->GetPanelDisplayName( FindPanel( Node ) );
}

FText
FInteractiveStoryboardBoardEditorViewModel::GetNodeEditableName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    if( !IsBoardNode( Node ) )
        return FText::GetEmpty();

    if( Node.Kind != EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return FText::FromName( Node.Value );

    return FindPanel( Node )->GetDisplayName();
}

FText
FInteractiveStoryboardBoardEditorViewModel::GetNodeTypeName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    if( !IsBoardNode( Node ) )
        return FText::GetEmpty();

    switch( Node.Kind )
    {
        case EInteractiveStoryboardBoardEditorNodeKind::InputValue:
            return LOCTEXT( "node-type.input", "Input" );
        case EInteractiveStoryboardBoardEditorNodeKind::OutputValue:
            return LOCTEXT( "node-type.output", "Output" );
        case EInteractiveStoryboardBoardEditorNodeKind::Panel:
            return FindPanel( Node )->GetClass()->GetDisplayNameText();
    }

    return FText::GetEmpty();
}

const TArray<FInteractiveStoryboardBoardEditorNodeKey>&
FInteractiveStoryboardBoardEditorViewModel::GetSelectedNodes() const
{
    return SelectedNodes;
}

bool
FInteractiveStoryboardBoardEditorViewModel::SetSelectedNodes( const TArray<FInteractiveStoryboardBoardEditorNodeKey>& Nodes )
{
    TArray<FInteractiveStoryboardBoardEditorNodeKey> NewSelectedNodes;
    for( const FInteractiveStoryboardBoardEditorNodeKey& Node : Nodes )
    {
        if( IsBoardNode( Node ) )
        {
            NewSelectedNodes.AddUnique( Node );
        }
    }

    if( NewSelectedNodes == SelectedNodes )
        return false;

    SelectedNodes = MoveTemp( NewSelectedNodes );
    SelectionChangedEvent.Broadcast();

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::ValidateSelection()
{
    // SetSelectedNodes() ignores the nodes which are not in the board anymore
    const TArray<FInteractiveStoryboardBoardEditorNodeKey> Nodes = SelectedNodes;
    return SetSelectedNodes( Nodes );
}

FSimpleMulticastDelegate&
FInteractiveStoryboardBoardEditorViewModel::OnSelectionChanged()
{
    return SelectionChangedEvent;
}

TArray<UObject*>
FInteractiveStoryboardBoardEditorViewModel::GetDetailsObjects() const
{
    TArray<UObject*> Objects;

    UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return Objects;

    if( SelectedNodes.IsEmpty() )
    {
        Objects.Add( BoardPtr );
        return Objects;
    }

    for( const FInteractiveStoryboardBoardEditorNodeKey& Node : SelectedNodes )
    {
        if( UInteractiveStoryboardPanel* Panel = FindPanel( Node ) )
        {
            Objects.Add( Panel );
        }
    }

    return Objects;
}

bool
FInteractiveStoryboardBoardEditorViewModel::AddInputValue( const FIntPoint& Position )
{
    UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return false;

    const FName Value = FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *BoardPtr, Position );
    SetSelectedNodes( { FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( Value ) } );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::AddOutputValue( const FIntPoint& Position )
{
    UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return false;

    const FName Value = FInteractiveStoryboardBoardEditorOperations::AddNewOutputValue( *BoardPtr, Position );
    SetSelectedNodes( { FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( Value ) } );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::AddPanel( TSubclassOf<UInteractiveStoryboardPanel> PanelClass, const FIntPoint& Position )
{
    UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return false;

    const UInteractiveStoryboardPanel* Panel = FInteractiveStoryboardBoardEditorOperations::AddPanel( *BoardPtr, PanelClass, Position );
    if( !Panel )
        return false;

    SetSelectedNodes( { FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Panel->GetId() ) } );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::CanRenameNode(const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName, FText* OutReason ) const
{
    const UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return false;

    const FName NewValue( *NewName.ToString().TrimStartAndEnd() );
    switch( Node.Kind )
    {
        case EInteractiveStoryboardBoardEditorNodeKind::InputValue:
            return FInteractiveStoryboardBoardEditorOperations::CanRenameInputValue( *BoardPtr, Node.Value, NewValue, OutReason );
        case EInteractiveStoryboardBoardEditorNodeKind::OutputValue:
            return FInteractiveStoryboardBoardEditorOperations::CanRenameOutputValue( *BoardPtr, Node.Value, NewValue, OutReason );
        case EInteractiveStoryboardBoardEditorNodeKind::Panel:
            return FindPanel( Node ) != nullptr;
    }

    return false;
}

bool
FInteractiveStoryboardBoardEditorViewModel::RenameNode( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName, FText* OutReason )
{
    UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return false;

    const FString TrimmedName = NewName.ToString().TrimStartAndEnd();
    if( Node.Kind == EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return FInteractiveStoryboardBoardEditorOperations::RenamePanel( *BoardPtr, FindPanel( Node ), FText::FromString( TrimmedName ) );

    const bool bIsInput = Node.Kind == EInteractiveStoryboardBoardEditorNodeKind::InputValue;
    const FName NewValue( *TrimmedName );

    // The key of a value is its name: the renamed value is selected again under its new key
    TArray<FInteractiveStoryboardBoardEditorNodeKey> NewSelectedNodes = SelectedNodes;
    const int32 SelectedIndex = NewSelectedNodes.IndexOfByKey( Node );
    if( SelectedIndex != INDEX_NONE )
    {
        NewSelectedNodes[SelectedIndex] = bIsInput ? FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( NewValue ) : FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( NewValue );
    }

    bool bIsRenamed = false;
    {
        TGuardValue<bool> EditingGuard( bIsEditing, true );
        bIsRenamed = bIsInput
            ? FInteractiveStoryboardBoardEditorOperations::RenameInputValue( *BoardPtr, Node.Value, NewValue, OutReason )
            : FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( *BoardPtr, Node.Value, NewValue, OutReason );
    }

    if( bIsRenamed )
    {
        SetSelectedNodes( NewSelectedNodes );
    }

    return bIsRenamed;
}

int32
FInteractiveStoryboardBoardEditorViewModel::DeleteSelectedNodes()
{
    UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return 0;

    int32 DeletedCount = 0;
    {
        TGuardValue<bool> EditingGuard( bIsEditing, true );

        const TArray<FInteractiveStoryboardBoardEditorNodeKey> Nodes = SelectedNodes;
        for( const FInteractiveStoryboardBoardEditorNodeKey& Node : Nodes )
        {
            bool bIsDeleted = false;
            switch( Node.Kind )
            {
                case EInteractiveStoryboardBoardEditorNodeKind::InputValue:
                    bIsDeleted = FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( *BoardPtr, Node.Value );
                    break;
                case EInteractiveStoryboardBoardEditorNodeKind::OutputValue:
                    bIsDeleted = FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( *BoardPtr, Node.Value );
                    break;
                case EInteractiveStoryboardBoardEditorNodeKind::Panel:
                    bIsDeleted = FInteractiveStoryboardBoardEditorOperations::RemovePanel( *BoardPtr, FindPanel( Node ) );
                    break;
            }

            if( bIsDeleted )
            {
                ++DeletedCount;
            }
        }
    }

    ValidateSelection();

    return DeletedCount;
}

int32
FInteractiveStoryboardBoardEditorViewModel::DuplicateSelectedPanels( const FIntPoint& Offset )
{
    UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr )
        return 0;

    TArray<UInteractiveStoryboardPanel*> Panels;
    for( const FInteractiveStoryboardBoardEditorNodeKey& Node : SelectedNodes )
    {
        if( UInteractiveStoryboardPanel* Panel = FindPanel( Node ) )
        {
            Panels.Add( Panel );
        }
    }

    TArray<UInteractiveStoryboardPanel*> Duplicates;
    {
        TGuardValue<bool> EditingGuard( bIsEditing, true );
        Duplicates = FInteractiveStoryboardBoardEditorOperations::DuplicatePanels( *BoardPtr, Panels, Offset );
    }

    if( Duplicates.IsEmpty() )
        return 0;

    TArray<FInteractiveStoryboardBoardEditorNodeKey> DuplicateNodes;
    for( const UInteractiveStoryboardPanel* Duplicate : Duplicates )
    {
        DuplicateNodes.Add( FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Duplicate->GetId() ) );
    }
    SetSelectedNodes( DuplicateNodes );

    return Duplicates.Num();
}

UInteractiveStoryboardPanel*
FInteractiveStoryboardBoardEditorViewModel::FindPanel( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    const UInteractiveStoryboardBoard* BoardPtr = GetBoard();
    if( !BoardPtr || Node.Kind != EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return nullptr;

    return BoardPtr->FindPanel( Node.PanelId );
}

void
FInteractiveStoryboardBoardEditorViewModel::HandleBoardEdited( UInteractiveStoryboardBoard& EditedBoard )
{
    if( !bIsEditing && &EditedBoard == GetBoard() )
    {
        ValidateSelection();
    }
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
