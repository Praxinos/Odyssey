// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MetaData/DriverMetaData.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "SPositiveActionButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/SInlineEditableTextBlock.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STableRow.h"

#include "InteractiveStoryboardBoardEditorViewModel.h"

#define LOCTEXT_NAMESPACE "SInteractiveStoryboardBoardNodeList"

namespace Odyssey
{
namespace InteractiveStoryboard
{

void
SInteractiveStoryboardBoardNodeList::Construct( const FArguments& InArgs, const TSharedRef<FInteractiveStoryboardBoardEditorViewModel>& InViewModel )
{
    ViewModel = InViewModel;
    Commands = InArgs._Commands;
    OnRenameNode = InArgs._OnRenameNode;
    OnOpenNode = InArgs._OnOpenNode;

    ViewModel->OnSelectionChanged().AddSP( this, &SInteractiveStoryboardBoardNodeList::HandleViewModelSelectionChanged );

    ChildSlot
    [
        SNew( SVerticalBox )
        + SVerticalBox::Slot()
        .AutoHeight()
        .Padding( 4.f )
        [
            SNew( SHorizontalBox )
            + SHorizontalBox::Slot()
            .AutoWidth()
            [
                SNew( SPositiveActionButton )
                .AddMetaData( FDriverMetaData::Id( FSlateDriverId::AddButton ) )
                .Text( LOCTEXT( "add", "Add" ) )
                .ToolTipText( LOCTEXT( "add.tooltip", "Add an input value, an output value or a panel to the board" ) )
                .OnGetMenuContent( InArgs._OnGetAddMenuContent )
            ]
        ]
        + SVerticalBox::Slot()
        .FillHeight( 1.f )
        [
            SAssignNew( ListView, SListView<TSharedPtr<FNodeItem>> )
            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::List ) )
            .ListItemsSource( &Items )
            .SelectionMode( ESelectionMode::Multi )
            .OnGenerateRow( this, &SInteractiveStoryboardBoardNodeList::HandleGenerateRow )
            .OnSelectionChanged( this, &SInteractiveStoryboardBoardNodeList::HandleListSelectionChanged )
            .OnMouseButtonDoubleClick( this, &SInteractiveStoryboardBoardNodeList::HandleItemDoubleClicked )
            .OnContextMenuOpening( this, &SInteractiveStoryboardBoardNodeList::HandleContextMenuOpening )
            .OnItemScrolledIntoView( this, &SInteractiveStoryboardBoardNodeList::HandleItemScrolledIntoView )
        ]
    ];

    Refresh();
}

void
SInteractiveStoryboardBoardNodeList::Refresh()
{
    const TArray<FInteractiveStoryboardBoardEditorNodeKey> Nodes = ViewModel->GetNodes();
    if( Nodes != GetListedNodes() )
    {
        // The items of the nodes still in the board are kept, with their rows
        TArray<TSharedPtr<FNodeItem>> NewItems;
        for( const FInteractiveStoryboardBoardEditorNodeKey& Node : Nodes )
        {
            const TSharedPtr<FNodeItem>* OldItem = Items.FindByPredicate( [&Node]( const TSharedPtr<FNodeItem>& Item ) { return Item->Node == Node; } );
            if( OldItem )
            {
                NewItems.Add( *OldItem );
            }
            else
            {
                TSharedPtr<FNodeItem> NewItem = MakeShared<FNodeItem>();
                NewItem->Node = Node;
                NewItems.Add( NewItem );
            }
        }

        Items = MoveTemp( NewItems );
        ListView->RequestListRefresh();
    }

    SyncSelectionFromViewModel();
}

TArray<FInteractiveStoryboardBoardEditorNodeKey>
SInteractiveStoryboardBoardNodeList::GetListedNodes() const
{
    TArray<FInteractiveStoryboardBoardEditorNodeKey> Nodes;
    for( const TSharedPtr<FNodeItem>& Item : Items )
    {
        Nodes.Add( Item->Node );
    }

    return Nodes;
}

TArray<FInteractiveStoryboardBoardEditorNodeKey>
SInteractiveStoryboardBoardNodeList::GetSelectedNodes() const
{
    TArray<FInteractiveStoryboardBoardEditorNodeKey> Nodes;
    for( const TSharedPtr<FNodeItem>& Item : Items )
    {
        if( ListView->IsItemSelected( Item ) )
        {
            Nodes.Add( Item->Node );
        }
    }

    return Nodes;
}

void
SInteractiveStoryboardBoardNodeList::SelectNodes( const TArray<FInteractiveStoryboardBoardEditorNodeKey>& Nodes )
{
    {
        // The view-model gets the selection once, when it is complete
        TGuardValue<bool> SyncGuard( bIsSyncingSelection, true );
        ListView->ClearSelection();
        for( const TSharedPtr<FNodeItem>& Item : Items )
        {
            if( Nodes.Contains( Item->Node ) )
            {
                ListView->SetItemSelection( Item, /* bSelected */ true, ESelectInfo::OnMouseClick );
            }
        }
    }

    HandleListSelectionChanged( nullptr, ESelectInfo::OnMouseClick );
}

bool
SInteractiveStoryboardBoardNodeList::RenameSelectedNode()
{
    const TArray<TSharedPtr<FNodeItem>> SelectedItems = ListView->GetSelectedItems();
    if( SelectedItems.Num() != 1 )
        return false;

    // The name is edited by the row of the node, which exists once the node is in view
    PendingRenameItem = SelectedItems[0];
    ListView->RequestScrollIntoView( SelectedItems[0] );

    return true;
}

bool
SInteractiveStoryboardBoardNodeList::OpenNode( const FInteractiveStoryboardBoardEditorNodeKey& Node )
{
    const TSharedPtr<FNodeItem>* Item = Items.FindByPredicate( [&Node]( const TSharedPtr<FNodeItem>& ListedItem ) { return ListedItem->Node == Node; } );
    if( !Item )
        return false;

    HandleItemDoubleClicked( *Item );

    return true;
}

FReply
SInteractiveStoryboardBoardNodeList::OnKeyDown( const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent ) //override
{
    if( Commands.IsValid() && Commands->ProcessCommandBindings( InKeyEvent ) )
        return FReply::Handled();

    return SCompoundWidget::OnKeyDown( MyGeometry, InKeyEvent );
}

TSharedRef<ITableRow>
SInteractiveStoryboardBoardNodeList::HandleGenerateRow( TSharedPtr<FNodeItem> Item, const TSharedRef<STableViewBase>& OwnerTable )
{
    // The name is only edited on request (see RenameSelectedNode()): the row then shows the name to edit
    const TWeakPtr<FNodeItem> WeakItem = Item;
    const TSharedRef<SInlineEditableTextBlock> NameWidget = SNew( SInlineEditableTextBlock )
        .Text( this, &SInteractiveStoryboardBoardNodeList::GetItemName, Item )
        .OnVerifyTextChanged( this, &SInteractiveStoryboardBoardNodeList::HandleVerifyItemName, Item )
        .OnTextCommitted( this, &SInteractiveStoryboardBoardNodeList::HandleItemNameCommitted, Item )
        .OnExitEditingMode_Lambda( [WeakItem]()
        {
            if( const TSharedPtr<FNodeItem> PinnedItem = WeakItem.Pin() )
            {
                PinnedItem->bIsRenaming = false;
            }
        } );
    Item->NameWidget = NameWidget;

    const FInteractiveStoryboardBoardEditorNodeKey& Node = Item->Node;
    const FName RowId = Node.Kind == EInteractiveStoryboardBoardEditorNodeKind::Panel ? FSlateDriverId::Row( Node.GetDriverKind(), Node.PanelId ) : FSlateDriverId::Row( Node.GetDriverKind(), Node.Value );

    return SNew( STableRow<TSharedPtr<FNodeItem>>, OwnerTable )
        .AddMetaData( FDriverMetaData::Id( RowId ) )
        .Padding( FMargin( 4.f, 2.f ) )
        [
            SNew( SHorizontalBox )
            + SHorizontalBox::Slot()
            .FillWidth( 1.f )
            .VAlign( VAlign_Center )
            [
                NameWidget
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign( VAlign_Center )
            .Padding( 8.f, 0.f, 0.f, 0.f )
            [
                SNew( STextBlock )
                .Text( this, &SInteractiveStoryboardBoardNodeList::GetItemTypeName, Item )
                .ColorAndOpacity( FSlateColor::UseSubduedForeground() )
            ]
        ];
}

void
SInteractiveStoryboardBoardNodeList::HandleListSelectionChanged( TSharedPtr<FNodeItem> Item, ESelectInfo::Type SelectInfo )
{
    if( bIsSyncingSelection )
        return;

    // The list already shows this selection: it must not get it back from the view-model
    TGuardValue<bool> SyncGuard( bIsSyncingSelection, true );
    ViewModel->SetSelectedNodes( GetSelectedNodes() );
}

void
SInteractiveStoryboardBoardNodeList::HandleViewModelSelectionChanged()
{
    if( bIsSyncingSelection )
        return;

    SyncSelectionFromViewModel();

    // A node selected in another view is brought into view
    const TArray<TSharedPtr<FNodeItem>> SelectedItems = ListView->GetSelectedItems();
    if( !SelectedItems.IsEmpty() )
    {
        ListView->RequestScrollIntoView( SelectedItems[0] );
    }
}

void
SInteractiveStoryboardBoardNodeList::HandleItemDoubleClicked( TSharedPtr<FNodeItem> Item )
{
    if( Item.IsValid() )
    {
        // The list may be refreshed while the node is opened: the item must not be used after
        const FInteractiveStoryboardBoardEditorNodeKey Node = Item->Node;
        OnOpenNode.ExecuteIfBound( Node );
    }
}

TSharedPtr<SWidget>
SInteractiveStoryboardBoardNodeList::HandleContextMenuOpening()
{
    if( ListView->GetNumItemsSelected() == 0 )
        return nullptr;

    // Commands mapped by the board editor
    FMenuBuilder MenuBuilder( /* bInShouldCloseWindowAfterMenuSelection */ true, Commands );
    MenuBuilder.BeginSection( "InteractiveStoryboardBoardNodeList", LOCTEXT( "menu.node", "Node" ) );
    MenuBuilder.AddMenuEntry( FGenericCommands::Get().Rename );
    MenuBuilder.AddMenuEntry( FGenericCommands::Get().Duplicate );
    MenuBuilder.AddMenuEntry( FGenericCommands::Get().Delete );
    MenuBuilder.EndSection();

    return MenuBuilder.MakeWidget();
}

void
SInteractiveStoryboardBoardNodeList::HandleItemScrolledIntoView( TSharedPtr<FNodeItem> Item, const TSharedPtr<ITableRow>& Row )
{
    if( !Item.IsValid() || PendingRenameItem != Item )
        return;

    PendingRenameItem.Reset();

    if( const TSharedPtr<SInlineEditableTextBlock> NameWidget = Item->NameWidget.Pin() )
    {
        // The name to edit must be shown before the edition starts: the edition starts with the shown name
        Item->bIsRenaming = true;
        NameWidget->EnterEditingMode();
        Item->bIsRenaming = NameWidget->IsInEditMode();
    }
}

FText
SInteractiveStoryboardBoardNodeList::GetItemName( TSharedPtr<FNodeItem> Item ) const
{
    return Item->bIsRenaming ? ViewModel->GetNodeEditableName( Item->Node ) : ViewModel->GetNodeName( Item->Node );
}

FText
SInteractiveStoryboardBoardNodeList::GetItemTypeName( TSharedPtr<FNodeItem> Item ) const
{
    return ViewModel->GetNodeTypeName( Item->Node );
}

bool
SInteractiveStoryboardBoardNodeList::HandleVerifyItemName( const FText& NewName, FText& OutErrorMessage, TSharedPtr<FNodeItem> Item ) const
{
    // The edition in place can be validated without a new name
    return IsEditableNameOfItem( NewName, *Item ) || ViewModel->CanRenameNode( Item->Node, NewName, &OutErrorMessage );
}

void
SInteractiveStoryboardBoardNodeList::HandleItemNameCommitted( const FText& NewName, ETextCommit::Type CommitType, TSharedPtr<FNodeItem> Item )
{
    // The edition in place also ends without a new name: cancelled, or validated as is
    const bool bIsNewName = CommitType != ETextCommit::OnCleared && !IsEditableNameOfItem( NewName, *Item );
    Item->bIsRenaming = false;

    if( bIsNewName )
    {
        OnRenameNode.ExecuteIfBound( Item->Node, NewName );
    }
}

bool
SInteractiveStoryboardBoardNodeList::IsEditableNameOfItem( const FText& Name, const FNodeItem& Item ) const
{
    return Name.ToString().TrimStartAndEnd().Equals( ViewModel->GetNodeEditableName( Item.Node ).ToString(), ESearchCase::CaseSensitive );
}

void
SInteractiveStoryboardBoardNodeList::SyncSelectionFromViewModel()
{
    // The changes of the selection of the list done here must not come back to the view-model
    TGuardValue<bool> SyncGuard( bIsSyncingSelection, true );

    const TArray<FInteractiveStoryboardBoardEditorNodeKey>& SelectedNodes = ViewModel->GetSelectedNodes();
    ListView->ClearSelection();
    for( const TSharedPtr<FNodeItem>& Item : Items )
    {
        if( SelectedNodes.Contains( Item->Node ) )
        {
            ListView->SetItemSelection( Item, /* bSelected */ true );
        }
    }
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
