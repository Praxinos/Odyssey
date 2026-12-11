// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

#include "InteractiveStoryboardBoardEditorNodeKey.h"

class UInteractiveStoryboardBoard;
class UInteractiveStoryboardPanel;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * State shared by the views of a board editor, and the editions they
 * do on the selection.
 *
 * The views (graph, lists, details) never talk to each other: they
 * set the selection here, and listen to its changes. The selection
 * is a list of node keys, so it stays valid when a view is rebuilt.
 *
 * The selection only holds nodes of the board: the nodes removed
 * from the board leave the selection, after an edition by the board
 * editor (by itself) or after an undo (see ValidateSelection()).
 *
 * The editions never open a transaction: the commands of the editor
 * do (see FInteractiveStoryboardBoardEditorOperations).
 */
class FInteractiveStoryboardBoardEditorViewModel
{
public:
    /** Stop listening to the editions of the board. */
    ~FInteractiveStoryboardBoardEditorViewModel();

    /** Create the view-model of a board, listening to its editions by the board editor. */
    explicit FInteractiveStoryboardBoardEditorViewModel( UInteractiveStoryboardBoard& InBoard );

    FInteractiveStoryboardBoardEditorViewModel( const FInteractiveStoryboardBoardEditorViewModel& ) = delete;
    FInteractiveStoryboardBoardEditorViewModel& operator=( const FInteractiveStoryboardBoardEditorViewModel& ) = delete;

public:
    /** Return the edited board, or null if the board is destroyed. */
    UInteractiveStoryboardBoard* GetBoard() const;

    /** Return true if a key designates a node of the board. */
    bool IsBoardNode( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const;

    /** Return the selected nodes, in the order of their selection. */
    const TArray<FInteractiveStoryboardBoardEditorNodeKey>& GetSelectedNodes() const;

    /**
     * Set the selected nodes.
     *
     * The keys which designate no node of the board, and the keys
     * given twice, are ignored.
     *
     * @return  True if the selection changed: OnSelectionChanged() is then broadcast.
     */
    bool SetSelectedNodes( const TArray<FInteractiveStoryboardBoardEditorNodeKey>& Nodes );

    /**
     * Remove from the selection the nodes which are not in the board
     * anymore.
     *
     * To call after a change of the board not done by the board
     * editor, like an undo.
     *
     * @return  True if the selection changed: OnSelectionChanged() is then broadcast.
     */
    bool ValidateSelection();

    /** Return the event broadcast when the selection changed. */
    FSimpleMulticastDelegate& OnSelectionChanged();

    /**
     * Return the objects whose properties the Details tab shows:
     * - the board, when no node is selected
     * - the selected panels, when panels are selected
     * - nothing, when only input values or output values are selected
     */
    TArray<UObject*> GetDetailsObjects() const;

    /**
     * Return true if a node of the board can get a new name.
     *
     * A panel accepts any name, the empty name included (its content
     * is then displayed). A value needs a name which is not empty,
     * not its current name, and not used by another value of its
     * kind.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     */
    bool CanRenameNode( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName, FText* OutReason = nullptr ) const;

    /**
     * Rename a node of the board.
     *
     * A renamed value stays selected under its new name.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     * @return              True if the node is renamed (see CanRenameNode()); false also if a panel
     *                      already displays this name.
     */
    bool RenameNode( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName, FText* OutReason = nullptr );

    /**
     * Remove the selected nodes from the board, with their links.
     *
     * @return  The number of removed nodes.
     */
    int32 DeleteSelectedNodes();

    /**
     * Duplicate the selected panels (see
     * FInteractiveStoryboardBoardEditorOperations::DuplicatePanels()),
     * and select their duplicates.
     *
     * @param Offset    Offset of the nodes of the duplicates from the nodes of their originals, in the graph.
     *                  The duplicate of a panel never placed in the graph is not placed either.
     * @return          The number of duplicated panels.
     */
    int32 DuplicateSelectedPanels( const FIntPoint& Offset );

private:
    /** Return the panel designated by a key, or null. */
    UInteractiveStoryboardPanel* FindPanel( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const;

    /** Validate the selection after an edition of the board by the board editor. */
    void HandleBoardEdited( UInteractiveStoryboardBoard& EditedBoard );

private:
    /** Edited board. */
    TWeakObjectPtr<UInteractiveStoryboardBoard> Board;

    /** Selected nodes, in the order of their selection. */
    TArray<FInteractiveStoryboardBoardEditorNodeKey> SelectedNodes;

    /** Event broadcast when the selection changed. */
    FSimpleMulticastDelegate SelectionChangedEvent;

    /** Handle of the registration to the editions of the boards by the board editor. */
    FDelegateHandle BoardEditedHandle;

    /** True while the view-model edits the board in several steps: the selection is validated once, at the end. */
    bool bIsEditing { false };
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
