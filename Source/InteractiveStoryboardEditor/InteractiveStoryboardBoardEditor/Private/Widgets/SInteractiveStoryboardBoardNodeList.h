// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Framework/SlateDelegates.h"
#include "Types/SlateEnums.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "OdysseySlateDriverIds.h"

class FUICommandList;
class ITableRow;
class SInlineEditableTextBlock;
class STableViewBase;

namespace Odyssey
{
namespace InteractiveStoryboard
{

class FInteractiveStoryboardBoardEditorViewModel;

/**
 * List of the nodes of a board, in the Board tab of the board editor:
 * the input values, the panels, then the output values of the board.
 *
 * The list is a view of the view-model of the editor (see
 * FInteractiveStoryboardBoardEditorViewModel):
 * - it shows the nodes of the board given by the view-model (see
 *   Refresh())
 * - its selection and the selection of the view-model follow each
 *   other, so a node selected in the list is selected in the graph,
 *   and the other way round
 *
 * The board is the board focused by the view-model: the editor
 * refreshes the list when another board is focused.
 *
 * The list never edits the board itself: the editor gives it the
 * menu of its Add button, the commands of its context menu (rename,
 * duplicate, delete), the function renaming a node whose name is
 * edited in place, and the function opening a node whose row is
 * double clicked.
 */
class SInteractiveStoryboardBoardNodeList
    : public SCompoundWidget
{
public:
    /** Called to rename a node, after its name is edited in place in the list. */
    DECLARE_DELEGATE_TwoParams( FOnRenameNode, const FInteractiveStoryboardBoardEditorNodeKey& /* Node */, const FText& /* NewName */ );

    /** Called to open a node, after a double click on its row. */
    DECLARE_DELEGATE_OneParam( FOnOpenNode, const FInteractiveStoryboardBoardEditorNodeKey& /* Node */ );

public:
    SLATE_BEGIN_ARGS( SInteractiveStoryboardBoardNodeList ) {}
        /** Commands of the context menu and of the keyboard shortcuts of the list: rename, duplicate, delete. */
        SLATE_ARGUMENT( TSharedPtr<FUICommandList>, Commands )
        /** Called to create the menu of the Add button. */
        SLATE_EVENT( FOnGetContent, OnGetAddMenuContent )
        /** Called to rename a node, after its name is edited in place with a valid new name. */
        SLATE_EVENT( FOnRenameNode, OnRenameNode )
        /** Called to open a node, after a double click on its row. */
        SLATE_EVENT( FOnOpenNode, OnOpenNode )
    SLATE_END_ARGS()

public:
    SLATEDRIVER_IDS_BEGIN( SInteractiveStoryboardBoardNodeList )
        /** The button adding a node to the board. */
        SLATEDRIVER_ID( AddButton )
        /** The list of the nodes. */
        SLATEDRIVER_ID( List )
        /** The row of a node, the key being the node: Input:<value>, Output:<value> or Panel:<id>. */
        SLATEDRIVER_ID_WITH_KEY( Row )
    SLATEDRIVER_IDS_END()

public:
    /** Build the list of the nodes of the board of a view-model. */
    void Construct( const FArguments& InArgs, const TSharedRef<FInteractiveStoryboardBoardEditorViewModel>& InViewModel );

    /**
     * List the current nodes of the board, and select the nodes
     * selected in the view-model.
     *
     * To call after a change of the nodes of the board.
     */
    void Refresh();

    /** Return the listed nodes, in the order of the list. */
    TArray<FInteractiveStoryboardBoardEditorNodeKey> GetListedNodes() const;

    /** Return the nodes selected in the list, in the order of the list. */
    TArray<FInteractiveStoryboardBoardEditorNodeKey> GetSelectedNodes() const;

    /**
     * Start the edition in place of the name of the selected node.
     *
     * @return  True if the edition is requested, false if the list does not have one selected node.
     */
    bool RenameSelectedNode();

    //~ Begin SWidget
    virtual FReply OnKeyDown( const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent ) override;
    //~ End SWidget

public:
    //~ Begin Access for the automation tests only: nothing else must call these functions

    /**
     * Select nodes in the list, like the user does: the view-model
     * gets the selection. For the automation tests only.
     *
     * The nodes which are not listed are ignored.
     */
    void SelectNodes( const TArray<FInteractiveStoryboardBoardEditorNodeKey>& Nodes );

    /**
     * Ask to open a node, like the user does with a double click on
     * its row. For the automation tests only.
     *
     * @return  True if the node is listed: the opening is then requested.
     */
    bool OpenNode( const FInteractiveStoryboardBoardEditorNodeKey& Node );

    //~ End Access for the automation tests only

private:
    /** Node of the board shown by a row of the list. */
    struct FNodeItem
    {
        /** Key of the node. */
        FInteractiveStoryboardBoardEditorNodeKey Node;

        /** True while the name of the node is edited in place: the row then shows the name to edit. */
        bool bIsRenaming { false };

        /** Name of the node in its row, edited in place; null while the node has no row. */
        TWeakPtr<SInlineEditableTextBlock> NameWidget;
    };

private:
    /** Create the row of a node. */
    TSharedRef<ITableRow> HandleGenerateRow( TSharedPtr<FNodeItem> Item, const TSharedRef<STableViewBase>& OwnerTable );

    /** Give the selection of the list to the view-model. */
    void HandleListSelectionChanged( TSharedPtr<FNodeItem> Item, ESelectInfo::Type SelectInfo );

    /** Show the selection of the view-model in the list. */
    void HandleViewModelSelectionChanged();

    /** Ask to open a node, after a double click on its row. */
    void HandleItemDoubleClicked( TSharedPtr<FNodeItem> Item );

    /** Create the context menu of the selected nodes, or nothing without selection. */
    TSharedPtr<SWidget> HandleContextMenuOpening();

    /** Start the edition in place of the name of a node, once its row is in view. */
    void HandleItemScrolledIntoView( TSharedPtr<FNodeItem> Item, const TSharedPtr<ITableRow>& Row );

    /** Return the name shown by the row of a node. */
    FText GetItemName( TSharedPtr<FNodeItem> Item ) const;

    /** Return the name of the type of a node, shown by its row. */
    FText GetItemTypeName( TSharedPtr<FNodeItem> Item ) const;

    /** Return true if a name edited in place is the name to edit of a node, or a valid new name for it. */
    bool HandleVerifyItemName( const FText& NewName, FText& OutErrorMessage, TSharedPtr<FNodeItem> Item ) const;

    /** Ask to rename a node, after its name is edited in place. */
    void HandleItemNameCommitted( const FText& NewName, ETextCommit::Type CommitType, TSharedPtr<FNodeItem> Item );

    /** Return true if a name is the name to edit of a node, without the spaces around it. */
    bool IsEditableNameOfItem( const FText& Name, const FNodeItem& Item ) const;

    /** Select in the list the listed nodes selected in the view-model. */
    void SyncSelectionFromViewModel();

private:
    /** State of the editor shown by the list. */
    TSharedPtr<FInteractiveStoryboardBoardEditorViewModel> ViewModel;

    /** Commands of the context menu and of the keyboard shortcuts. */
    TSharedPtr<FUICommandList> Commands;

    /** Called to rename a node. */
    FOnRenameNode OnRenameNode;

    /** Called to open a node. */
    FOnOpenNode OnOpenNode;

    /** Listed nodes. */
    TArray<TSharedPtr<FNodeItem>> Items;

    /** List of the nodes. */
    TSharedPtr<SListView<TSharedPtr<FNodeItem>>> ListView;

    /** Node whose name is edited in place once its row is in view. */
    TWeakPtr<FNodeItem> PendingRenameItem;

    /** True while the selection is copied between the list and the view-model, to not copy it back. */
    bool bIsSyncingSelection { false };
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
