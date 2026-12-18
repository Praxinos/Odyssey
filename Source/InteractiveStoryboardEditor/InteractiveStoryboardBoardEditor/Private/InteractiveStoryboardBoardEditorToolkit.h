// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "Framework/Docking/TabManager.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "Types/SlateEnums.h"
#include "UObject/GCObject.h"

#include "OdysseySlateDriverIds.h"

class FUICommandList;
class IDetailsView;
template<typename ItemType> class SBreadcrumbTrail;
class SBox;
class SDockTab;
class SGraphEditor;
class SWidget;
class UClass;
class UEdGraphNode;
struct FEdGraphEditAction;
class UInteractiveStoryboardBoard;
class UInteractiveStoryboardBoardGraph;

namespace Odyssey
{
namespace InteractiveStoryboard
{

class FInteractiveStoryboardBoardEditorViewModel;
class SInteractiveStoryboardBoardNodeList;
struct FInteractiveStoryboardBoardEditorNodeKey;

/**
 * Editor of a board of an interactive storyboard.
 *
 * The editor is made of five tabs:
 * - Preview: preview of the selected node
 * - Graph: the focused board as a graph of nodes (input values, output
 *   values, panels) and of links
 * - Palette: elements to add to the content of the selected node
 * - Board: list of the nodes of the focused board
 * - Details: properties of the selected node, or of the focused board
 *   when no node is selected
 *
 * Each tab is unique and has a fixed id: its content changes with the
 * selection, so the saved layouts stay valid whatever the kinds of
 * nodes.
 *
 * A graph is a transient view of a board (see
 * UInteractiveStoryboardBoardGraph): the boards stay the only source
 * of truth, and are the only objects saved.
 *
 * The selection is shared by the tabs through a view-model (see
 * FInteractiveStoryboardBoardEditorViewModel). The commands of the
 * graph (delete, rename, duplicate) edit the focused board through the
 * view-model, inside a transaction, so they can be undone; the tabs
 * are refreshed after an undo or a redo.
 *
 * The Board tab has the same commands on the nodes selected in its
 * list, and an Add button to add an input value, an output value or
 * a panel: the new node is placed in the visible part of the focused graph,
 * and selected.
 *
 * The editor shows one board at a time, the board focused by the
 * view-model: the board the editor is opened on (the root board), or
 * a board played by a board panel, entered by a double click on the
 * panel. A double click on a scene panel opens the editor of its
 * scene. The Graph tab is unique: it shows the graph of the focused
 * board, and each visited board keeps its graph and its view. Above
 * the graph, on the right, the tab shows the path of the entered
 * boards, to go back to one of them; a star follows the name of a
 * modified board of the path.
 * The visited boards are not registered as edited by the editor, so
 * they can still be opened in their own editor; they are saved with
 * the root board when they are modified.
 *
 * The undo is shared by all the boards. After an undo or a redo
 * which changed boards but not the focused board, the editor focuses
 * one of the changed boards it already visited, to show what
 * changed (see FInteractiveStoryboardBoardEditorViewModel::FocusEditedBoard()).
 * When several board editors are opened, the editor the user works
 * in is the only one to do so. The names of the transactions of the
 * editor tell the edited board and node (see
 * FInteractiveStoryboardBoardEditorTransactionsLabel).
 *
 * @note For now, the Preview tab and the Palette tab are placeholders.
 */
class FInteractiveStoryboardBoardEditorToolkit
    : public FAssetEditorToolkit
    , public FGCObject
    , public FEditorUndoClient
{
public:
    /**
     * Stop listening to the view-model, and detach the graphs of the
     * visited boards, which outlive the editor until the next garbage
     * collection.
     */
    virtual ~FInteractiveStoryboardBoardEditorToolkit() override;

    /** Create an editor not opened yet (see Initialize()). */
    FInteractiveStoryboardBoardEditorToolkit() = default;

public:
    SLATEDRIVER_IDS_BEGIN( FInteractiveStoryboardBoardEditorToolkit )
        /** The path of the entered boards, in the Graph tab. */
        SLATEDRIVER_ID( Breadcrumb )
        /** The place of the graph editor of the focused board, in the Graph tab. */
        SLATEDRIVER_ID( GraphEditorBox )
        /** The list of the nodes of the focused board, in the Board tab. */
        SLATEDRIVER_ID( BoardNodeList )
        /** The properties of the Details tab. */
        SLATEDRIVER_ID( DetailsView )
    SLATEDRIVER_IDS_END()

public:
    /**
     * Open the editor on a board.
     *
     * @param Mode          Standalone or world-centric editor.
     * @param InToolkitHost Host of a world-centric editor, else null.
     * @param InRootBoard   Root board: the board to edit, not null.
     */
    void Initialize( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InToolkitHost, UInteractiveStoryboardBoard* InRootBoard );

    /** Return the state shared by the tabs: the focused board and the selection. */
    TSharedRef<FInteractiveStoryboardBoardEditorViewModel> GetViewModel() const;

    /**
     * Open a node of the focused board, like a double click on it:
     * enter the board played by a board panel, or open the editor of
     * the scene played by a scene panel (its Widget Blueprint editor).
     * Nothing is done for another node; the user is told why a panel
     * is not opened.
     */
    void OpenNode( const FInteractiveStoryboardBoardEditorNodeKey& Node );

    //~ Begin FAssetEditorToolkit
    virtual void RegisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) override;
    virtual void UnregisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) override;
    virtual FName GetToolkitFName() const override;
    virtual FText GetBaseToolkitName() const override;
    virtual FString GetWorldCentricTabPrefix() const override;
    virtual FLinearColor GetWorldCentricTabColorScale() const override;
    /** Return the root board, and the modified boards visited from it. */
    virtual void GetSaveableObjects( TArray<UObject*>& OutObjects ) const override;
    /** Save the root board under a new name, without the visited boards. */
    virtual void SaveAssetAs_Execute() override;
    /** Show the root board in the Content Browser, without the visited boards. */
    virtual void FindInContentBrowser_Execute() override;
    //~ End FAssetEditorToolkit

    //~ Begin FGCObject
    virtual void AddReferencedObjects( FReferenceCollector& Collector ) override;
    virtual FString GetReferencerName() const override;
    //~ End FGCObject

    //~ Begin FEditorUndoClient
    virtual bool MatchesContext( const FTransactionContext& InContext, const TArray<TPair<UObject*, FTransactionObjectEvent>>& TransactionObjectContexts ) const override;
    virtual void PostUndo( bool bSuccess ) override;
    virtual void PostRedo( bool bSuccess ) override;
    //~ End FEditorUndoClient

public:
    //~ Begin Access for the automation tests only: nothing else must call these functions

    /** Return the graph of the focused board, shown by the Graph tab. For the automation tests only. */
    UInteractiveStoryboardBoardGraph* GetFocusedGraph() const;

    /** Return the list of the nodes of the Board tab. For the automation tests only. */
    TSharedPtr<SInteractiveStoryboardBoardNodeList> GetBoardNodeList() const;

    /**
     * Return the text of a board of the path of the Graph tab: its name
     * (see FInteractiveStoryboardBoardEditorViewModel::GetFocusName()),
     * followed by a star when the board is modified and not saved.
     *
     * Used by the path itself; public for the automation tests only.
     *
     * @param Depth     Depth of the board, from 0 (the root board) to the depth of the focused board.
     */
    FText GetCrumbText( int32 Depth ) const;

    /** Return the commands of the graph editors: delete, rename, duplicate, select all. For the automation tests only. */
    TSharedPtr<FUICommandList> GetGraphCommands() const;

    /** Return the commands of the list of the Board tab: delete, rename, duplicate. For the automation tests only. */
    TSharedPtr<FUICommandList> GetBoardNodeListCommands() const;

    /**
     * Add an input value to the focused board, in a transaction, and
     * select it.
     *
     * Used by the Add button of the Board tab; public for the automation tests only.
     */
    void AddInputValue();

    /**
     * Add an output value to the focused board, in a transaction, and
     * select it.
     *
     * Used by the Add button of the Board tab; public for the automation tests only.
     */
    void AddOutputValue();

    /**
     * Add a panel to the focused board, in a transaction, and select
     * it.
     *
     * Used by the Add button of the Board tab; public for the automation tests only.
     */
    void AddPanel( UClass* PanelClass );

    /**
     * Rename a node of the focused board, in a transaction named
     * after it: after its name is edited in place in the list of the
     * Board tab, or its title in the focused graph. Nothing is done,
     * and no transaction is opened, for a refused name.
     *
     * Used by the list and by the graph editors; public for the automation tests only.
     */
    void HandleListNodeRenamed( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName );

    //~ End Access for the automation tests only

private:
    /** Graph of a visited board, and its view in the Graph tab. */
    struct FGraphView
    {
        /** Visited board. */
        TObjectPtr<UInteractiveStoryboardBoard> Board;

        /** Graph of the board. */
        TObjectPtr<UInteractiveStoryboardBoardGraph> Graph;

        /** Graph editor of the graph, shown by the Graph tab while the board is focused. */
        TSharedPtr<SGraphEditor> GraphEditor;

        /** Handle of the registration to the changes of the graph. */
        FDelegateHandle GraphChangedHandle;
    };

private:
    /** Create the default layout of the tabs. */
    TSharedRef<FTabManager::FLayout> CreateLayout() const;

    /** Create a tab without content yet, displaying a message. */
    TSharedRef<SDockTab> SpawnPlaceholderTab( const FSpawnTabArgs& Args, FText Label, FText Message );

    /** Create the Graph tab: a bar with the path of the entered boards, above the graph editor of the focused board. */
    TSharedRef<SDockTab> SpawnGraphTab( const FSpawnTabArgs& Args );

    /** Create the Details tab. */
    TSharedRef<SDockTab> SpawnDetailsTab( const FSpawnTabArgs& Args );

    /** Create the commands of the graph editors: delete, rename, duplicate, select all. */
    void CreateGraphCommands();

    /** Create the graph editor of the graph of a visited board. */
    TSharedRef<SGraphEditor> CreateGraphEditor( UInteractiveStoryboardBoardGraph& InVisitedGraph );

    /**
     * Show the graph of the focused board in the Graph tab.
     *
     * The graph and its graph editor are created the first time the
     * board is focused. The editions of the board and of its panels
     * by the editor are then captured by the transactions.
     */
    void ShowFocusedGraph();

    /** Show the focused board in the tabs and in the path of the Graph tab, after another board is focused. */
    void HandleViewModelFocusChanged();

    /** Enter the board played by a board panel, after a double click on its node. */
    void HandleNodeDoubleClicked( UEdGraphNode* Node );

    /** Make the path of the Graph tab match the boards entered from the root board. */
    void RefreshBreadcrumb();

    /** Focus again a board of the path of the Graph tab. */
    void HandleCrumbClicked( const int32& Depth );

    /** Give the selection of the focused graph editor to the view-model. */
    void HandleFocusedGraphSelectionChanged( const TSet<UObject*>& SelectedNodes );

    /** Show the selection of the view-model in the Details tab and in the focused graph editor. */
    void HandleViewModelSelectionChanged();

    /** Return true if the title edited in place of a node is a valid name for the node. */
    bool HandleVerifyNodeTitle( const FText& NewTitle, UEdGraphNode* Node, FText& OutErrorMessage );

    /** Rename a node, after its title is edited in place. */
    void HandleNodeTitleCommitted( const FText& NewTitle, ETextCommit::Type CommitType, UEdGraphNode* Node );

    /**
     * After an undo or a redo changed boards: focus one of these
     * boards if the focused board is not one of them (see
     * ShouldFollowUndo()), then show the selection again, without
     * the nodes which are gone.
     *
     * The graphs, the focus on a board still played by its panel and
     * the list of the Board tab need nothing here: they follow the
     * edition the engine notifies for each object restored by the
     * undo (see UInteractiveStoryboardBoardGraph and
     * HandleVisitedGraphChanged()).
     */
    void RefreshAfterUndo();

    /**
     * Return true if the tab of the editor is in front in the window
     * the user works in.
     */
    bool IsActiveEditor() const;

    /**
     * Return true if the editor must focus a board changed by an undo
     * or a redo: when it is the editor the user works in, or when the
     * user works in no board editor (the undo then comes from
     * elsewhere, like the Undo History).
     */
    bool ShouldFollowUndo() const;

    /** Return the names displayed for the selected nodes, or for the selected panels only. */
    TArray<FText> GetSelectedNodeNames( bool bPanelsOnly ) const;

    /** Remove the selected nodes from the focused board. */
    void DeleteSelectedNodes();

    /** Return true if nodes are selected. */
    bool CanDeleteSelectedNodes() const;

    /** Start the edition in place of the title of the selected node. */
    void RenameSelectedNode();

    /** Return true if one node is selected. */
    bool CanRenameSelectedNode() const;

    /** Duplicate the selected panels. */
    void DuplicateSelectedPanels();

    /** Return true if panels are selected. */
    bool CanDuplicateSelectedPanels() const;

    /** Select all the nodes of the focused graph. */
    void SelectAllNodes();

    /** Create the Board tab. */
    TSharedRef<SDockTab> SpawnBoardTab( const FSpawnTabArgs& Args );

    /** Create the list of the nodes of the Board tab, with its commands. */
    void CreateBoardNodeList();

    /**
     * Follow a change of the graph of a visited board: the focus and
     * the list of the nodes of the Board tab. When the focused graph
     * asks to select nodes (a node created from the graph), they are
     * selected in the view-model.
     */
    void HandleVisitedGraphChanged( const FEdGraphEditAction& Action );

    /** Create the menu of the Add button of the Board tab: the values and the panels to add to the focused board. */
    TSharedRef<SWidget> CreateAddNodeMenu();

    /**
     * Return a position for a node added without a position chosen by
     * the user: in the top left corner of the visible part of the focused
     * graph, moved until no node is at this position.
     */
    FIntPoint FindNewNodePosition() const;

    /** Start the edition in place of the name of the node selected in the list of the Board tab. */
    void RenameSelectedNodeInList();

public:
    /** Name of the board editors, returned by GetToolkitFName(). */
    static const FName ToolkitName;

    /** Id of the Preview tab. */
    static const FName PreviewTabId;

    /** Id of the Graph tab. */
    static const FName GraphTabId;

    /** Id of the Palette tab. */
    static const FName PaletteTabId;

    /** Id of the Board tab. */
    static const FName BoardTabId;

    /** Id of the Details tab. */
    static const FName DetailsTabId;

private:
    /** Opened board editors. */
    static TArray<FInteractiveStoryboardBoardEditorToolkit*> OpenEditors;

private:
    /** Board the editor is opened on: the root of the visited boards. */
    TObjectPtr<UInteractiveStoryboardBoard> RootBoard;

    /** Graphs of the visited boards, with their views. */
    TArray<FGraphView> VisitedGraphViews;

    /** Graph of the focused board, shown by the Graph tab. */
    TObjectPtr<UInteractiveStoryboardBoardGraph> FocusedGraph;

    /** Focused board and selection shared by the tabs, and editions of the selection. */
    TSharedPtr<FInteractiveStoryboardBoardEditorViewModel> ViewModel;

    /** Commands of the graph editors: delete, rename, duplicate, select all. */
    TSharedPtr<FUICommandList> GraphCommands;

    /** Graph editor of the focused board, shown by the Graph tab. */
    TSharedPtr<SGraphEditor> FocusedGraphEditor;

    /** Content of the Graph tab, holding the graph editor of the focused board. */
    TSharedPtr<SBox> GraphEditorBox;

    /** Path of the boards entered from the root board, above the graph in the Graph tab. */
    TSharedPtr<SBreadcrumbTrail<int32>> Breadcrumb;

    /**
     * Boards changed by the undo or the redo being notified: set when
     * the editor is asked if the transaction matters to it (see
     * MatchesContext(), which is const), used right after by
     * PostUndo() or PostRedo().
     */
    mutable TArray<TWeakObjectPtr<UInteractiveStoryboardBoard>> TransactedBoards;

    /** True while a command is about the root board only: the visited boards are then not saveable objects. */
    bool bIsRootBoardOnly { false };

    /** True while the selection is copied between the focused graph editor and the view-model, to not copy it back. */
    bool bIsSyncingSelection { false };

    /** Commands of the list of the Board tab: delete, rename, duplicate. */
    TSharedPtr<FUICommandList> BoardNodeListCommands;

    /** List of the nodes of the Board tab. */
    TSharedPtr<SInteractiveStoryboardBoardNodeList> BoardNodeList;

    /** Details view of the Details tab. */
    TSharedPtr<IDetailsView> DetailsView;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
