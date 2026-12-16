// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardEditorViewModel.h"

#include "Misc/Guid.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardEditorViewModel"

namespace Odyssey
{
namespace InteractiveStoryboard
{

FInteractiveStoryboardBoardEditorViewModel::~FInteractiveStoryboardBoardEditorViewModel()
{
    FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().Remove( BoardEditedHandle );
    FCoreUObjectDelegates::OnObjectPropertyChanged.Remove( ObjectPropertyChangedHandle );
}

FInteractiveStoryboardBoardEditorViewModel::FInteractiveStoryboardBoardEditorViewModel( UInteractiveStoryboardBoard& InRootBoard )
{
    FFocusStep RootStep;
    RootStep.Board = &InRootBoard;
    Focus.Add( RootStep );
    VisitedFocuses.Add( Focus );

    BoardEditedHandle = FInteractiveStoryboardBoardEditorOperations::OnBoardEdited().AddRaw( this, &FInteractiveStoryboardBoardEditorViewModel::HandleBoardEdited );
    ObjectPropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddRaw( this, &FInteractiveStoryboardBoardEditorViewModel::HandleObjectPropertyChanged );
}

UInteractiveStoryboardBoard*
FInteractiveStoryboardBoardEditorViewModel::GetRootBoard() const
{
    return Focus[0].Board.Get();
}

UInteractiveStoryboardBoard*
FInteractiveStoryboardBoardEditorViewModel::GetFocusedBoard() const
{
    return Focus.Last().Board.Get();
}

int32
FInteractiveStoryboardBoardEditorViewModel::GetFocusDepth() const
{
    return Focus.Num() - 1;
}

UInteractiveStoryboardBoard*
FInteractiveStoryboardBoardEditorViewModel::GetFocusBoard( int32 Depth ) const
{
    return Focus.IsValidIndex( Depth ) ? Focus[Depth].Board.Get() : nullptr;
}

FText
FInteractiveStoryboardBoardEditorViewModel::GetFocusName( int32 Depth ) const
{
    if( !Focus.IsValidIndex( Depth ) )
        return FText::GetEmpty();

    if( Depth == 0 )
    {
        const UInteractiveStoryboardBoard* RootBoard = GetRootBoard();
        return RootBoard ? FText::FromString( RootBoard->GetName() ) : FText::GetEmpty();
    }

    // The name of the panel in its board: two panels of a board may play the same board
    const UInteractiveStoryboardBoard* ParentBoard = Focus[Depth - 1].Board.Get();
    UInteractiveStoryboardPanel* Panel = ParentBoard ? ParentBoard->FindPanel( Focus[Depth].PanelId ) : nullptr;

    return Panel ? ParentBoard->GetPanelDisplayName( Panel ) : FText::GetEmpty();
}

bool
FInteractiveStoryboardBoardEditorViewModel::CanFocusSubBoard( const FInteractiveStoryboardBoardEditorNodeKey& Node, FText* OutReason ) const
{
    const UInteractiveStoryboardBoardPanel* BoardPanel = Cast<UInteractiveStoryboardBoardPanel>( FindPanel( Node ) );
    if( !BoardPanel )
    {
        if( OutReason )
        {
            *OutReason = LOCTEXT( "focus.not-board-panel", "Only a board panel can be entered" );
        }
        return false;
    }

    const UInteractiveStoryboardBoard* SubBoard = BoardPanel->GetBoard();
    if( !SubBoard )
    {
        if( OutReason )
        {
            *OutReason = LOCTEXT( "focus.no-board", "The panel plays no board" );
        }
        return false;
    }

    if( IsInFocus( *SubBoard ) )
    {
        if( OutReason )
        {
            *OutReason = FText::Format( LOCTEXT( "focus.cycle", "The board {0} is already entered: a board cannot be entered from itself" ), FText::FromString( SubBoard->GetName() ) );
        }
        return false;
    }

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::FocusSubBoard( const FInteractiveStoryboardBoardEditorNodeKey& Node, FText* OutReason )
{
    if( !CanFocusSubBoard( Node, OutReason ) )
        return false;

    FFocusStep SubStep;
    SubStep.Board = CastChecked<UInteractiveStoryboardBoardPanel>( FindPanel( Node ) )->GetBoard();
    SubStep.PanelId = Node.PanelId;

    TArray<FFocusStep> NewFocus = Focus;
    NewFocus.Add( SubStep );
    SetFocus( MoveTemp( NewFocus ), {} );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::FocusDepth( int32 Depth )
{
    if( Depth < 0 || Depth >= GetFocusDepth() )
        return false;

    // The panel the left board was entered from shows where the user comes from
    const FInteractiveStoryboardBoardEditorNodeKey LeftPanel = FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Focus[Depth + 1].PanelId );

    TArray<FFocusStep> NewFocus = Focus;
    NewFocus.SetNum( Depth + 1 );
    SetFocus( MoveTemp( NewFocus ), { LeftPanel } );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::FocusVisitedBoard( const UInteractiveStoryboardBoard& VisitedBoard )
{
    if( &VisitedBoard == GetFocusedBoard() )
        return false;

    const int32 Depth = Focus.IndexOfByPredicate( [&VisitedBoard]( const FFocusStep& Step ) { return Step.Board.Get() == &VisitedBoard; } );
    if( Depth != INDEX_NONE )
        return FocusDepth( Depth );

    const TArray<FFocusStep>* VisitedFocus = VisitedFocuses.FindByPredicate( [&VisitedBoard]( const TArray<FFocusStep>& Visited ) { return Visited.Last().Board.Get() == &VisitedBoard; } );
    if( !VisitedFocus || GetValidFocusNum( *VisitedFocus ) != VisitedFocus->Num() )
        return false;

    // SetFocus() changes the visited focuses: it gets a copy
    TArray<FFocusStep> NewFocus = *VisitedFocus;
    SetFocus( MoveTemp( NewFocus ), {} );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::FocusEditedBoard( const TArray<UInteractiveStoryboardBoard*>& EditedBoards )
{
    const UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( FocusedBoard && EditedBoards.Contains( FocusedBoard ) )
        return false;

    // The edited board the closest to the focused board, among the boards it was entered from
    for( int32 Depth = GetFocusDepth() - 1; Depth >= 0; --Depth )
    {
        const UInteractiveStoryboardBoard* EnteredBoard = Focus[Depth].Board.Get();
        if( EnteredBoard && EditedBoards.Contains( EnteredBoard ) )
            return FocusDepth( Depth );
    }

    for( const UInteractiveStoryboardBoard* EditedBoard : EditedBoards )
    {
        if( EditedBoard && FocusVisitedBoard( *EditedBoard ) )
            return true;
    }

    return false;
}

bool
FInteractiveStoryboardBoardEditorViewModel::ValidateFocus()
{
    const int32 ValidNum = GetValidFocusNum( Focus );
    if( ValidNum == Focus.Num() )
        return false;

    // A panel still in its board, but playing another board, shows where the user comes from
    TArray<FInteractiveStoryboardBoardEditorNodeKey> NewSelection;
    const UInteractiveStoryboardBoard* ParentBoard = Focus[ValidNum - 1].Board.Get();
    if( ParentBoard && ParentBoard->FindPanel( Focus[ValidNum].PanelId ) )
    {
        NewSelection.Add( FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Focus[ValidNum].PanelId ) );
    }

    TArray<FFocusStep> NewFocus = Focus;
    NewFocus.SetNum( ValidNum );
    SetFocus( MoveTemp( NewFocus ), NewSelection );

    return true;
}

FSimpleMulticastDelegate&
FInteractiveStoryboardBoardEditorViewModel::OnFocusChanged()
{
    return FocusChangedEvent;
}

bool
FInteractiveStoryboardBoardEditorViewModel::IsFocusedBoardNode( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    const UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return false;

    switch( Node.Kind )
    {
        case EInteractiveStoryboardBoardEditorNodeKind::InputValue:
            return FocusedBoard->IsInputValue( Node.Value );
        case EInteractiveStoryboardBoardEditorNodeKind::OutputValue:
            return FocusedBoard->IsOutputValue( Node.Value );
        case EInteractiveStoryboardBoardEditorNodeKind::Panel:
            return FocusedBoard->FindPanel( Node.PanelId ) != nullptr;
    }

    return false;
}

TArray<FInteractiveStoryboardBoardEditorNodeKey>
FInteractiveStoryboardBoardEditorViewModel::GetNodes() const
{
    TArray<FInteractiveStoryboardBoardEditorNodeKey> Nodes;

    const UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return Nodes;

    for( const FName& InputValue : FocusedBoard->GetInputValues() )
    {
        Nodes.Add( FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( InputValue ) );
    }

    const TArray<UInteractiveStoryboardPanel*> Panels = FocusedBoard->GetPanels();
    for( const UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( Panel )
        {
            Nodes.Add( FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Panel->GetId() ) );
        }
    }

    for( const FName& OutputValue : FocusedBoard->GetOutputValues() )
    {
        Nodes.Add( FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( OutputValue ) );
    }

    return Nodes;
}

FText
FInteractiveStoryboardBoardEditorViewModel::GetNodeName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    if( !IsFocusedBoardNode( Node ) )
        return FText::GetEmpty();

    if( Node.Kind != EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return FText::FromName( Node.Value );

    return GetFocusedBoard()->GetPanelDisplayName( FindPanel( Node ) );
}

FText
FInteractiveStoryboardBoardEditorViewModel::GetNodeEditableName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    if( !IsFocusedBoardNode( Node ) )
        return FText::GetEmpty();

    if( Node.Kind != EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return FText::FromName( Node.Value );

    return FindPanel( Node )->GetDisplayName();
}

FText
FInteractiveStoryboardBoardEditorViewModel::GetNodeTypeName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const
{
    if( !IsFocusedBoardNode( Node ) )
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
        if( IsFocusedBoardNode( Node ) )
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
    // SetSelectedNodes() ignores the nodes which are not in the focused board anymore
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

    UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return Objects;

    if( SelectedNodes.IsEmpty() )
    {
        Objects.Add( FocusedBoard );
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
    UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return false;

    const FName Value = FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *FocusedBoard, Position );
    SetSelectedNodes( { FInteractiveStoryboardBoardEditorNodeKey::MakeInputValue( Value ) } );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::AddOutputValue( const FIntPoint& Position )
{
    UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return false;

    const FName Value = FInteractiveStoryboardBoardEditorOperations::AddNewOutputValue( *FocusedBoard, Position );
    SetSelectedNodes( { FInteractiveStoryboardBoardEditorNodeKey::MakeOutputValue( Value ) } );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::AddPanel( TSubclassOf<UInteractiveStoryboardPanel> PanelClass, const FIntPoint& Position )
{
    UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return false;

    const UInteractiveStoryboardPanel* Panel = FInteractiveStoryboardBoardEditorOperations::AddPanel( *FocusedBoard, PanelClass, Position );
    if( !Panel )
        return false;

    SetSelectedNodes( { FInteractiveStoryboardBoardEditorNodeKey::MakePanel( Panel->GetId() ) } );

    return true;
}

bool
FInteractiveStoryboardBoardEditorViewModel::CanRenameNode(const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName, FText* OutReason ) const
{
    const UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return false;

    const FName NewValue( *NewName.ToString().TrimStartAndEnd() );
    switch( Node.Kind )
    {
        case EInteractiveStoryboardBoardEditorNodeKind::InputValue:
            return FInteractiveStoryboardBoardEditorOperations::CanRenameInputValue( *FocusedBoard, Node.Value, NewValue, OutReason );
        case EInteractiveStoryboardBoardEditorNodeKind::OutputValue:
            return FInteractiveStoryboardBoardEditorOperations::CanRenameOutputValue( *FocusedBoard, Node.Value, NewValue, OutReason );
        case EInteractiveStoryboardBoardEditorNodeKind::Panel:
            return FindPanel( Node ) != nullptr;
    }

    return false;
}

bool
FInteractiveStoryboardBoardEditorViewModel::RenameNode( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName, FText* OutReason )
{
    UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
        return false;

    const FString TrimmedName = NewName.ToString().TrimStartAndEnd();
    if( Node.Kind == EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return FInteractiveStoryboardBoardEditorOperations::RenamePanel( *FocusedBoard, FindPanel( Node ), FText::FromString( TrimmedName ) );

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
            ? FInteractiveStoryboardBoardEditorOperations::RenameInputValue( *FocusedBoard, Node.Value, NewValue, OutReason )
            : FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( *FocusedBoard, Node.Value, NewValue, OutReason );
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
    UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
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
                    bIsDeleted = FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( *FocusedBoard, Node.Value );
                    break;
                case EInteractiveStoryboardBoardEditorNodeKind::OutputValue:
                    bIsDeleted = FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( *FocusedBoard, Node.Value );
                    break;
                case EInteractiveStoryboardBoardEditorNodeKind::Panel:
                    bIsDeleted = FInteractiveStoryboardBoardEditorOperations::RemovePanel( *FocusedBoard, FindPanel( Node ) );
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
    UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard )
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
        Duplicates = FInteractiveStoryboardBoardEditorOperations::DuplicatePanels( *FocusedBoard, Panels, Offset );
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
    const UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    if( !FocusedBoard || Node.Kind != EInteractiveStoryboardBoardEditorNodeKind::Panel )
        return nullptr;

    return FocusedBoard->FindPanel( Node.PanelId );
}

bool
FInteractiveStoryboardBoardEditorViewModel::IsInFocus( const UInteractiveStoryboardBoard& InBoard ) const
{
    return Focus.ContainsByPredicate( [&InBoard]( const FFocusStep& Step ) { return Step.Board.Get() == &InBoard; } );
}

int32
FInteractiveStoryboardBoardEditorViewModel::GetValidFocusNum( const TArray<FFocusStep>& InFocus ) //static
{
    for( int32 Depth = 1; Depth < InFocus.Num(); ++Depth )
    {
        const UInteractiveStoryboardBoard* ParentBoard = InFocus[Depth - 1].Board.Get();
        const UInteractiveStoryboardBoard* SubBoard = InFocus[Depth].Board.Get();
        const UInteractiveStoryboardBoardPanel* BoardPanel = ParentBoard ? Cast<UInteractiveStoryboardBoardPanel>( ParentBoard->FindPanel( InFocus[Depth].PanelId ) ) : nullptr;
        if( !BoardPanel || !SubBoard || BoardPanel->GetBoard() != SubBoard )
            return Depth;
    }

    return InFocus.Num();
}

void
FInteractiveStoryboardBoardEditorViewModel::SetFocus( TArray<FFocusStep> NewFocus, const TArray<FInteractiveStoryboardBoardEditorNodeKey>& NewSelection )
{
    check( !NewFocus.IsEmpty() );
    Focus = MoveTemp( NewFocus );

    // The focus is the last way to enter the focused board; the destroyed boards are forgotten
    const UInteractiveStoryboardBoard* FocusedBoard = GetFocusedBoard();
    VisitedFocuses.RemoveAll( [FocusedBoard]( const TArray<FFocusStep>& Visited ) { return !Visited.Last().Board.IsValid() || Visited.Last().Board.Get() == FocusedBoard; } );
    VisitedFocuses.Add( Focus );

    // The keys of the nodes of the left board mean nothing in the focused board
    SelectedNodes.Reset();
    for( const FInteractiveStoryboardBoardEditorNodeKey& Node : NewSelection )
    {
        if( IsFocusedBoardNode( Node ) )
        {
            SelectedNodes.AddUnique( Node );
        }
    }

    // The views must show the focused board before they show its selection
    FocusChangedEvent.Broadcast();
    SelectionChangedEvent.Broadcast();
}

void
FInteractiveStoryboardBoardEditorViewModel::HandleBoardEdited( UInteractiveStoryboardBoard& EditedBoard )
{
    if( bIsEditing || !IsInFocus( EditedBoard ) )
        return;

    // A change of focus already sets the selection
    if( !ValidateFocus() )
    {
        ValidateSelection();
    }
}

void
FInteractiveStoryboardBoardEditorViewModel::HandleObjectPropertyChanged( UObject* Object, FPropertyChangedEvent& PropertyChangedEvent )
{
    // The panel a board was entered from may be edited by another editor, where its board is focused
    if( Object && Object->IsA<UInteractiveStoryboardBoardPanel>() && PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive )
    {
        ValidateFocus();
    }
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
