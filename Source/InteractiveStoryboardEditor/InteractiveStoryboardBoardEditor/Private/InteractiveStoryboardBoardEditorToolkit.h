// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "Framework/Docking/TabManager.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "Types/SlateEnums.h"
#include "UObject/GCObject.h"

class FUICommandList;
class IDetailsView;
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
 * - Graph: the board as a graph of nodes (input values, output values,
 *   panels) and of links
 * - Palette: elements to add to the content of the selected node
 * - Board: list of the nodes of the board
 * - Details: properties of the selected node, or of the board when no
 *   node is selected
 *
 * Each tab is unique and has a fixed id: its content changes with the
 * selection, so the saved layouts stay valid whatever the kinds of
 * nodes.
 *
 * The graph is a transient view of the board (see
 * UInteractiveStoryboardBoardGraph): the board stays the only source
 * of truth, and is the only object saved.
 *
 * The selection is shared by the tabs through a view-model (see
 * FInteractiveStoryboardBoardEditorViewModel). The commands of the
 * graph (delete, rename, duplicate) edit the board through the
 * view-model, inside a transaction, so they can be undone; the tabs
 * are refreshed after an undo or a redo.
 *
 * The Board tab has the same commands on the nodes selected in its
 * list, and an Add button to add an input value, an output value or
 * a panel: the new node is placed in the visible part of the graph,
 * and selected.
 *
 * @note For now, the Preview tab and the Palette tab are placeholders.
 */
class FInteractiveStoryboardBoardEditorToolkit
    : public FAssetEditorToolkit
    , public FGCObject
    , public FEditorUndoClient
{
public:
    /** Detach the graph of the board, which outlives the editor until the next garbage collection. */
    virtual ~FInteractiveStoryboardBoardEditorToolkit() override;

    /** Create an editor not opened yet (see Initialize()). */
    FInteractiveStoryboardBoardEditorToolkit() = default;

public:
    /**
     * Open the editor on a board.
     *
     * @param Mode          Standalone or world-centric editor.
     * @param InToolkitHost Host of a world-centric editor, else null.
     * @param InBoard       Board to edit, not null.
     */
    void Initialize( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InToolkitHost, UInteractiveStoryboardBoard* InBoard );

    //~ Begin FAssetEditorToolkit
    virtual void RegisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) override;
    virtual void UnregisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) override;
    virtual FName GetToolkitFName() const override;
    virtual FText GetBaseToolkitName() const override;
    virtual FString GetWorldCentricTabPrefix() const override;
    virtual FLinearColor GetWorldCentricTabColorScale() const override;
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

private:
    /** Create the default layout of the tabs. */
    TSharedRef<FTabManager::FLayout> CreateLayout() const;

    /** Create a tab without content yet, displaying a message. */
    TSharedRef<SDockTab> SpawnPlaceholderTab( const FSpawnTabArgs& Args, FText Label, FText Message );

    /** Create the Graph tab. */
    TSharedRef<SDockTab> SpawnGraphTab( const FSpawnTabArgs& Args );

    /** Create the Details tab. */
    TSharedRef<SDockTab> SpawnDetailsTab( const FSpawnTabArgs& Args );

    /** Create the graph editor of the Graph tab, with its commands. */
    void CreateGraphEditor();

    /** Give the selection of the graph editor to the view-model. */
    void HandleGraphSelectionChanged( const TSet<UObject*>& SelectedNodes );

    /** Show the selection of the view-model in the Details tab and in the graph editor. */
    void HandleViewModelSelectionChanged();

    /** Return true if the title edited in place of a node is a valid name for the node. */
    bool HandleVerifyNodeTitle( const FText& NewTitle, UEdGraphNode* Node, FText& OutErrorMessage );

    /** Rename a node, after its title is edited in place. */
    void HandleNodeTitleCommitted( const FText& NewTitle, ETextCommit::Type CommitType, UEdGraphNode* Node );

    /** Refresh the tabs after an undo or a redo changed the board. */
    void RefreshAfterUndo();

    /** Remove the selected nodes from the board. */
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

    /** Select all the nodes of the graph. */
    void SelectAllNodes();

    /** Create the Board tab. */
    TSharedRef<SDockTab> SpawnBoardTab( const FSpawnTabArgs& Args );

    /** Create the list of the nodes of the Board tab, with its commands. */
    void CreateBoardNodeList();

    /** Refresh the list of the nodes of the Board tab, after a change of the graph. */
    void HandleGraphChanged( const FEdGraphEditAction& Action );

    /** Create the menu of the Add button of the Board tab: the values and the panels to add to the board. */
    TSharedRef<SWidget> CreateAddNodeMenu();

    /** Add an input value to the board, and select it. */
    void AddInputValue();

    /** Add an output value to the board, and select it. */
    void AddOutputValue();

    /** Add a panel to the board, and select it. */
    void AddPanel( UClass* PanelClass );

    /**
     * Return a position for a node added without a position chosen by
     * the user: in the top left corner of the visible part of the
     * graph, moved until no node is at this position.
     */
    FIntPoint FindNewNodePosition() const;

    /** Start the edition in place of the name of the node selected in the list of the Board tab. */
    void RenameSelectedNodeInList();

    /** Rename a node, after its name is edited in place in the list of the Board tab. */
    void HandleListNodeRenamed( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName );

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
    /** Edited board. */
    TObjectPtr<UInteractiveStoryboardBoard> Board;

    /** Graph of the edited board, shown by the Graph tab. */
    TObjectPtr<UInteractiveStoryboardBoardGraph> Graph;

    /** Selection shared by the tabs, and editions of the selection. */
    TSharedPtr<FInteractiveStoryboardBoardEditorViewModel> ViewModel;

    /** Commands of the graph editor: delete, rename, duplicate, select all. */
    TSharedPtr<FUICommandList> GraphCommands;

    /** Graph editor of the Graph tab. */
    TSharedPtr<SGraphEditor> GraphEditor;

    /** True while the selection is copied between the graph editor and the view-model, to not copy it back. */
    bool bIsSyncingSelection { false };

    /** Handle of the registration to the changes of the graph. */
    FDelegateHandle GraphChangedHandle;

    /** Commands of the list of the Board tab: delete, rename, duplicate. */
    TSharedPtr<FUICommandList> BoardNodeListCommands;

    /** List of the nodes of the Board tab. */
    TSharedPtr<SInteractiveStoryboardBoardNodeList> BoardNodeList;

    /** Details view of the Details tab. */
    TSharedPtr<IDetailsView> DetailsView;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
