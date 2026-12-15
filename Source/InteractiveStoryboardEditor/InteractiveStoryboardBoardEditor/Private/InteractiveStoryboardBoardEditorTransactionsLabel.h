// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

class UClass;
class UInteractiveStoryboardBoard;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Names of the transactions opened by the commands of the board
 * editor, displayed by the Undo and Redo menus and by the Undo
 * History.
 *
 * The undo is shared by all the boards: an undo may change a board
 * which is not the board shown by the editor. So each name tells
 * what is edited: the board, by the name of its asset, and the node
 * when the edition is about one node, by the name displayed for it.
 * A node without name is called "Unnamed".
 *
 * @note The transactions opened by the engine itself (a link dragged
 *       between two pins, moved nodes, a property edited in the
 *       Details panel) keep the names given by the engine.
 */
class FInteractiveStoryboardBoardEditorTransactionsLabel
{
public:
    /** Return the name of the addition of an input value to a board, like: Add Input Value in MyBoard. */
    static FText AddInputValue( const UInteractiveStoryboardBoard& Board );

    /** Return the name of the addition of an output value to a board, like: Add Output Value in MyBoard. */
    static FText AddOutputValue( const UInteractiveStoryboardBoard& Board );

    /**
     * Return the name of the addition of a panel to a board, like:
     * Add Scene Panel in MyBoard.
     *
     * @param PanelClass    Class of the added panel; if null, the kind of panel is not told.
     */
    static FText AddPanel( const UInteractiveStoryboardBoard& Board, const UClass* PanelClass );

    /**
     * Return the name of the renaming of a node of a board, like:
     * Rename "Start" in MyBoard.
     *
     * @param NodeName  Name displayed for the node before it is renamed.
     */
    static FText RenameNode( const UInteractiveStoryboardBoard& Board, const FText& NodeName );

    /**
     * Return the name of the removal of nodes from a board, like:
     * Delete "Start" in MyBoard, or Delete 3 Nodes in MyBoard.
     *
     * @param NodeNames     Names displayed for the removed nodes.
     */
    static FText DeleteNodes( const UInteractiveStoryboardBoard& Board, const TArray<FText>& NodeNames );

    /**
     * Return the name of the duplication of panels of a board, like:
     * Duplicate "Intro" in MyBoard, or Duplicate 2 Panels in MyBoard.
     *
     * @param PanelNames    Names displayed for the duplicated panels.
     */
    static FText DuplicatePanels( const UInteractiveStoryboardBoard& Board, const TArray<FText>& PanelNames );

    /**
     * Return the name of the removal of all the links of a node of a
     * board, like: Break Links of "Intro" in MyBoard.
     *
     * @param NodeName  Name displayed for the node.
     */
    static FText BreakNodeLinks( const UInteractiveStoryboardBoard& Board, const FText& NodeName );

    /**
     * Return the name of the removal of the links of a pin of a node
     * of a board, like: Break Links of "Intro.Next" in MyBoard for a
     * value of a panel, or Break Links of "Start" in MyBoard for a
     * value of the board.
     *
     * @param NodeName      Name displayed for the node of the pin.
     * @param PanelValue    Value of the pin of a panel; None for the pin of a value of the board, which
     *                      has the name of its node.
     */
    static FText BreakPinLinks( const UInteractiveStoryboardBoard& Board, const FText& NodeName, FName PanelValue );

private:
    /** Return the name of a board in the names of the transactions: the name of its asset. */
    static FText GetBoardName( const UInteractiveStoryboardBoard& Board );

    /** Return the name of a node in the names of the transactions: its displayed name, or Unnamed. */
    static FText GetNodeName( const FText& NodeName );
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
