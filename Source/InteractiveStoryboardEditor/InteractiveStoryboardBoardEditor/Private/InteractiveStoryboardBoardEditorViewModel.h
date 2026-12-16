// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "Templates/SubclassOf.h"
#include "UObject/WeakObjectPtr.h"

#include "InteractiveStoryboardBoardEditorNodeKey.h"

struct FPropertyChangedEvent;
class UInteractiveStoryboardBoard;
class UInteractiveStoryboardPanel;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * State shared by the views of a board editor, and the editions
 * which depend on it: the editions of the selection, and the
 * additions of nodes, which select the new node.
 *
 * The views (graph, lists, details) never talk to each other: they
 * set the selection here, and listen to its changes. The selection
 * is a list of node keys, so it stays valid when a view is rebuilt.
 *
 * The editor shows one board at a time, the focused board: the root
 * board it was opened on, or a board played by a board panel, entered
 * from the board of this panel (see FocusSubBoard()). The focus is
 * the path of the boards entered from the root board. Everything
 * below (nodes, selection, editions) is about the focused board.
 *
 * The selection only holds nodes of the focused board: the nodes removed
 * from it leave the selection, after an edition by the board
 * editor (by itself) or after an undo (see ValidateSelection()).
 * The focus leaves the boards which are not played anymore by the
 * panels they were entered from, in the same way, and after an
 * edition of a property of a board panel (see ValidateFocus()).
 * The focus can also follow an edition done outside the focused
 * board, like an undo (see FocusEditedBoard()).
 *
 * The editions never open a transaction: the commands of the editor
 * do (see FInteractiveStoryboardBoardEditorOperations).
 */
class FInteractiveStoryboardBoardEditorViewModel
{
public:
    /** Stop listening to the editions of the boards. */
    ~FInteractiveStoryboardBoardEditorViewModel();

    /**
     * Create the view-model of a root board, focused, listening to
     * the editions of the boards by the board editor, and to the
     * editions of the properties of the board panels (Details panel).
     */
    explicit FInteractiveStoryboardBoardEditorViewModel( UInteractiveStoryboardBoard& InRootBoard );

    FInteractiveStoryboardBoardEditorViewModel( const FInteractiveStoryboardBoardEditorViewModel& ) = delete;
    FInteractiveStoryboardBoardEditorViewModel& operator=( const FInteractiveStoryboardBoardEditorViewModel& ) = delete;

public:
    /** Return the board the editor was opened on, or null if the board is destroyed. */
    UInteractiveStoryboardBoard* GetRootBoard() const;

    /** Return the focused board, shown and edited, or null if the board is destroyed. */
    UInteractiveStoryboardBoard* GetFocusedBoard() const;

    /** Return the number of boards entered from the root board: 0 when the root board is focused. */
    int32 GetFocusDepth() const;

    /**
     * Return a board of the focus: the root board (depth 0), or a
     * board entered from it.
     *
     * @param Depth     Depth of the board, from 0 to GetFocusDepth().
     * @return          The board, null if no board of the focus has this depth or if the board is destroyed.
     */
    UInteractiveStoryboardBoard* GetFocusBoard( int32 Depth ) const;

    /**
     * Return the name of a board of the focus: the name of the root
     * board (depth 0), or the name displayed for the panel a board
     * was entered from.
     *
     * @param Depth     Depth of the board, from 0 to GetFocusDepth().
     * @return          The name, empty if no board of the focus has this depth.
     */
    FText GetFocusName( int32 Depth ) const;

    /**
     * Return true if the board played by a node of the focused board can be
     * focused.
     *
     * The node must be a board panel playing a board which is not
     * already in the focus: a board cannot be entered from itself.
     *
     * @param OutReason     If not null, tells why the node cannot be entered.
     */
    bool CanFocusSubBoard( const FInteractiveStoryboardBoardEditorNodeKey& Node, FText* OutReason = nullptr ) const;

    /**
     * Focus the board played by a board panel of the focused board.
     *
     * The selection is emptied.
     *
     * @param OutReason     If not null, tells why the node cannot be entered.
     * @return              True if the focus changed (see CanFocusSubBoard()): OnFocusChanged() then
     *                      OnSelectionChanged() are broadcast.
     */
    bool FocusSubBoard( const FInteractiveStoryboardBoardEditorNodeKey& Node, FText* OutReason = nullptr );

    /**
     * Focus again a board the focused board was entered from.
     *
     * The panel the left board was entered from is selected.
     *
     * @param Depth     Depth of the board to focus, from 0 (the root board) to GetFocusDepth() - 1.
     * @return          True if the focus changed: OnFocusChanged() then OnSelectionChanged() are broadcast.
     */
    bool FocusDepth( int32 Depth );

    /**
     * Focus again a board already focused since the editor is opened.
     *
     * A board of the focus is focused like with FocusDepth(). Another
     * board is entered again through the panels it was last entered
     * through, if they still play the same boards; the selection is
     * then emptied.
     *
     * @return  True if the focus changed: OnFocusChanged() then OnSelectionChanged() are broadcast.
     *          False if the board is the focused board, was never focused, or cannot be entered
     *          the same way anymore.
     */
    bool FocusVisitedBoard( const UInteractiveStoryboardBoard& VisitedBoard );

    /**
     * Show an edition done outside the focused board: focus one of
     * the edited boards (see FocusVisitedBoard()).
     *
     * To call after an undo or a redo, with the boards it changed.
     * Nothing is done when the focused board is one of them. Else, a
     * board of the focus is preferred, the closest to the focused
     * board first, then the other boards in the given order.
     *
     * @return  True if the focus changed: OnFocusChanged() then OnSelectionChanged() are broadcast.
     */
    bool FocusEditedBoard( const TArray<UInteractiveStoryboardBoard*>& EditedBoards );

    /**
     * Leave the boards which are not played anymore by the panels
     * they were entered from: the last board still entered from its
     * panel is focused.
     *
     * To call after a change of a board not done by the board editor,
     * like an undo.
     *
     * @return  True if the focus changed: OnFocusChanged() then OnSelectionChanged() are broadcast.
     */
    bool ValidateFocus();

    /** Return the event broadcast when another board is focused, before the event of the selection. */
    FSimpleMulticastDelegate& OnFocusChanged();

    /** Return true if a key designates a node of the focused board. */
    bool IsFocusedBoardNode( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const;

    /**
     * Return the nodes of the focused board, in the order of the flow: its
     * input values, its panels, then its output values.
     */
    TArray<FInteractiveStoryboardBoardEditorNodeKey> GetNodes() const;

    /**
     * Return the name displayed for a node of the focused board: the name of
     * a value, or the name the board displays for a panel (with an
     * index when several panels have the same name).
     *
     * @return  The name, empty if the key designates no node of the focused board.
     */
    FText GetNodeName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const;

    /**
     * Return the name of a node of the focused board to edit when the node is
     * renamed: the name of a value, or the name of a panel alone
     * (without the index added by the board).
     *
     * @return  The name, empty if the key designates no node of the focused board.
     */
    FText GetNodeEditableName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const;

    /**
     * Return the name of the type of a node of the focused board: Input,
     * Output, or the name of the class of a panel.
     *
     * @return  The name, empty if the key designates no node of the focused board.
     */
    FText GetNodeTypeName( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const;

    /** Return the selected nodes, in the order of their selection. */
    const TArray<FInteractiveStoryboardBoardEditorNodeKey>& GetSelectedNodes() const;

    /**
     * Set the selected nodes.
     *
     * The keys which designate no node of the focused board, and the keys
     * given twice, are ignored.
     *
     * @return  True if the selection changed: OnSelectionChanged() is then broadcast.
     */
    bool SetSelectedNodes( const TArray<FInteractiveStoryboardBoardEditorNodeKey>& Nodes );

    /**
     * Remove from the selection the nodes which are not in the focused board
     * anymore.
     *
     * To call after a change of the focused board not done by the board
     * editor, like an undo.
     *
     * @return  True if the selection changed: OnSelectionChanged() is then broadcast.
     */
    bool ValidateSelection();

    /** Return the event broadcast when the selection changed. */
    FSimpleMulticastDelegate& OnSelectionChanged();

    /**
     * Return the objects whose properties the Details tab shows:
     * - the focused board, when no node is selected
     * - the selected panels, when panels are selected
     * - nothing, when only input values or output values are selected
     */
    TArray<UObject*> GetDetailsObjects() const;

    /**
     * Add an input value with a default name to the focused board (see
     * FInteractiveStoryboardBoardEditorOperations::AddNewInputValue()),
     * and select it.
     *
     * @param Position  Position of the node of the value in the graph.
     * @return          True if the value is added.
     */
    bool AddInputValue( const FIntPoint& Position );

    /**
     * Add an output value with a default name to the focused board (see
     * FInteractiveStoryboardBoardEditorOperations::AddNewOutputValue()),
     * and select it.
     *
     * @param Position  Position of the node of the value in the graph.
     * @return          True if the value is added.
     */
    bool AddOutputValue( const FIntPoint& Position );

    /**
     * Add a new panel to the focused board, and select it.
     *
     * @param PanelClass    Class of the panel, not abstract.
     * @param Position      Position of the node of the panel in the graph.
     * @return              True if the panel is added, false if the class is not a class of panels to
     *                      create: the selection is then kept.
     */
    bool AddPanel( TSubclassOf<UInteractiveStoryboardPanel> PanelClass, const FIntPoint& Position );

    /**
     * Return true if a node of the focused board can get a new name.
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
     * Rename a node of the focused board.
     *
     * A renamed value stays selected under its new name.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     * @return              True if the node is renamed (see CanRenameNode()); false also if a panel
     *                      already displays this name.
     */
    bool RenameNode( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName, FText* OutReason = nullptr );

    /**
     * Remove the selected nodes from the focused board, with their links.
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
    /** A board of the focus. */
    struct FFocusStep
    {
        /** Board focused at this step. */
        TWeakObjectPtr<UInteractiveStoryboardBoard> Board;

        /** Id of the panel of the board of the previous step the board was entered from; not valid for the root board. */
        FGuid PanelId;
    };

private:
    /** Return the panel of the focused board designated by a key, or null. */
    UInteractiveStoryboardPanel* FindPanel( const FInteractiveStoryboardBoardEditorNodeKey& Node ) const;

    /** Return true if a board is the root board, or a board entered from it. */
    bool IsInFocus( const UInteractiveStoryboardBoard& InBoard ) const;

    /**
     * Return the number of valid steps at the start of a focus: the
     * steps before the first board which is not played anymore by the
     * panel it was entered from.
     */
    static int32 GetValidFocusNum( const TArray<FFocusStep>& InFocus );

    /**
     * Set the focus and the selection, and broadcast their events.
     *
     * @param NewFocus      Boards from the root board to the board to focus.
     * @param NewSelection  Nodes of the board to focus to select.
     */
    void SetFocus( TArray<FFocusStep> NewFocus, const TArray<FInteractiveStoryboardBoardEditorNodeKey>& NewSelection );

    /** Validate the focus and the selection after an edition of a board of the focus by the board editor. */
    void HandleBoardEdited( UInteractiveStoryboardBoard& EditedBoard );

    /** Validate the focus after an edition of a property of a board panel: the panel may play another board. */
    void HandleObjectPropertyChanged( UObject* Object, FPropertyChangedEvent& PropertyChangedEvent );

private:
    /** Boards from the root board to the focused board; never empty. */
    TArray<FFocusStep> Focus;

    /** Last focus of each board focused since the editor is opened: the way to enter the board again. */
    TArray<TArray<FFocusStep>> VisitedFocuses;

    /** Event broadcast when another board is focused. */
    FSimpleMulticastDelegate FocusChangedEvent;

    /** Selected nodes, in the order of their selection. */
    TArray<FInteractiveStoryboardBoardEditorNodeKey> SelectedNodes;

    /** Event broadcast when the selection changed. */
    FSimpleMulticastDelegate SelectionChangedEvent;

    /** Handle of the registration to the editions of the boards by the board editor. */
    FDelegateHandle BoardEditedHandle;

    /** Handle of the registration to the editions of the properties of the objects. */
    FDelegateHandle ObjectPropertyChangedHandle;

    /** True while the view-model edits the focused board in several steps: the selection is validated once, at the end. */
    bool bIsEditing { false };
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
