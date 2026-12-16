// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "UObject/UnrealType.h"

#include "InteractiveStoryboardBoardTypes.h"

class UInteractiveStoryboardBoard;
class UInteractiveStoryboardPanel;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Editions of a board done by the board editor.
 *
 * Every edition of a board by the editor (graph, lists, menus) goes
 * through these functions, so it is implemented once:
 * - they keep the board consistent (removing a panel or a value also
 *   removes its links, a source keeps one link at most, ...)
 * - they mark the edited objects as modified (Modify()), so they are
 *   saved and captured by the current transaction, if any
 * - they never open a transaction themselves: the commands of the
 *   editor do, around one or several editions
 * - they tell the views of the board that it changed (see
 *   OnBoardEdited()), except for the positions of the nodes, which
 *   are only stored for the graph
 *
 * The values of the board are edited like in the Details panel
 * (PreEditChange() then PostEditChangeProperty()), so the listeners
 * of the changes of the board are notified, like the Play Board nodes.
 */
class FInteractiveStoryboardBoardEditorOperations
{
public:
    /** Event broadcast after an edition of a board. */
    DECLARE_MULTICAST_DELEGATE_OneParam( FOnBoardEdited, UInteractiveStoryboardBoard& /* Board */ );

public:
    /**
     * Return the event broadcast after an edition of a board by one of
     * the functions below, except the positions of the nodes.
     */
    static FOnBoardEdited& OnBoardEdited();

    /**
     * Return the classes of the panels to add to a board: the classes
     * of panels which are not abstract, sorted by displayed name.
     *
     * A new kind of panel is listed without any change of the editor.
     */
    static TArray<UClass*> GetPanelClasses();

    /**
     * Add a new panel to a board.
     *
     * @param Board         Board to edit.
     * @param PanelClass    Class of the panel, not abstract.
     * @param Position      Position of the node of the panel in the graph.
     * @return              The new panel, or null if the class is not a class of panels to create.
     */
    static UInteractiveStoryboardPanel* AddPanel( UInteractiveStoryboardBoard& Board, TSubclassOf<UInteractiveStoryboardPanel> PanelClass, const FIntPoint& Position );

    /**
     * Remove a panel from a board, with the links from and to the panel.
     *
     * @return  True if the panel is removed, false if it is not a panel of the board.
     */
    static bool RemovePanel( UInteractiveStoryboardBoard& Board, UInteractiveStoryboardPanel* Panel );

    /**
     * Set the name displayed for a panel of a board.
     *
     * @param Label     New name, empty to display the name of the content of the panel.
     * @return          True if the name is set, false if the panel is not a panel of the board, or if
     *                  it already displays this name.
     */
    static bool RenamePanel( UInteractiveStoryboardBoard& Board, UInteractiveStoryboardPanel* Panel, const FText& Label );

    /**
     * Duplicate panels of a board.
     *
     * Each duplicate is a new panel of the board, with the content and
     * the name of its original. The links between two duplicated
     * panels are duplicated between their duplicates; the links with
     * the rest of the board are not.
     *
     * @param Panels    Panels to duplicate; the panels which are not panels of the board are ignored.
     * @param Offset    Offset of the nodes of the duplicates from the nodes of their originals, in the graph.
     *                  The duplicate of a panel never placed in the graph is not placed either.
     * @return          The duplicates, in the order of their originals.
     */
    static TArray<UInteractiveStoryboardPanel*> DuplicatePanels( UInteractiveStoryboardBoard& Board, const TArray<UInteractiveStoryboardPanel*>& Panels, const FIntPoint& Offset );

    /**
     * Return a name for a new input value of a board: BaseValue, or
     * BaseValue followed by the first index making it unique among the
     * input values.
     */
    static FName MakeUniqueInputValue( const UInteractiveStoryboardBoard& Board, FName BaseValue );

    /**
     * Return a name for a new output value of a board: BaseValue, or
     * BaseValue followed by the first index making it unique among the
     * output values.
     */
    static FName MakeUniqueOutputValue( const UInteractiveStoryboardBoard& Board, FName BaseValue );

    /**
     * Add an input value to a board.
     *
     * @param Position      Position of the node of the value in the graph.
     * @param OutReason     If not null, tells why the value is refused.
     * @return              True if the value is added, false if it is None or already an input value.
     */
    static bool AddInputValue( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position, FText* OutReason = nullptr );

    /**
     * Add an output value to a board.
     *
     * @param Position      Position of the node of the value in the graph.
     * @param OutReason     If not null, tells why the value is refused.
     * @return              True if the value is added, false if it is None or already an output value.
     */
    static bool AddOutputValue( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position, FText* OutReason = nullptr );

    /**
     * Add an input value with a default name to a board: Input, or
     * Input followed by the first index making it unique among the
     * input values.
     *
     * @param Position      Position of the node of the value in the graph.
     * @return              The name of the new input value.
     */
    static FName AddNewInputValue( UInteractiveStoryboardBoard& Board, const FIntPoint& Position );

    /**
     * Add an output value with a default name to a board: Output, or
     * Output followed by the first index making it unique among the
     * output values.
     *
     * @param Position      Position of the node of the value in the graph.
     * @return              The name of the new output value.
     */
    static FName AddNewOutputValue( UInteractiveStoryboardBoard& Board, const FIntPoint& Position );

    /**
     * Return true if an input value of a board can be renamed.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     * @return              False if OldValue is not an input value, or if NewValue is None, the same
     *                      name (a change of case is a new name), or already another input value.
     */
    static bool CanRenameInputValue( const UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason = nullptr );

    /**
     * Return true if an output value of a board can be renamed.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     * @return              False if OldValue is not an output value, or if NewValue is None, the same
     *                      name (a change of case is a new name), or already another output value.
     */
    static bool CanRenameOutputValue( const UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason = nullptr );

    /**
     * Rename an input value of a board.
     *
     * The link and the node of the value follow the new name.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     * @return              True if the value is renamed, false if OldValue is not an input value, or if
     *                      NewValue is None or already an input value.
     */
    static bool RenameInputValue( UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason = nullptr );

    /**
     * Rename an output value of a board.
     *
     * The links and the node of the value follow the new name.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     * @return              True if the value is renamed, false if OldValue is not an output value, or if
     *                      NewValue is None or already an output value.
     */
    static bool RenameOutputValue( UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason = nullptr );

    /**
     * Remove an input value from a board, with the link from the value.
     *
     * @return  True if the value is removed, false if it is not an input value.
     */
    static bool RemoveInputValue( UInteractiveStoryboardBoard& Board, FName Value );

    /**
     * Remove an output value from a board, with the links to the value.
     *
     * @return  True if the value is removed, false if it is not an output value.
     */
    static bool RemoveOutputValue( UInteractiveStoryboardBoard& Board, FName Value );
    /**
     * Link a source to a target in a board.
     *
     * A source has one link at most: its previous link is replaced.
     *
     * @param OutReason     If not null, tells why the link is refused.
     * @return              True if the link is set, false if it is not valid (see UInteractiveStoryboardBoard::CanLink()).
     */
    static bool Link( UInteractiveStoryboardBoard& Board, const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target, FText* OutReason = nullptr );

    /**
     * Remove the link of a source in a board.
     *
     * @return  True if a link is removed, false if the source had no link.
     */
    static bool Unlink( UInteractiveStoryboardBoard& Board, const FInteractiveStoryboardEndpoint& Source );

    /**
     * Remove the links leading to a target in a board.
     *
     * @return  True if links are removed, false if no link led to the target.
     */
    static bool UnlinkTarget( UInteractiveStoryboardBoard& Board, const FInteractiveStoryboardEndpoint& Target );

    /**
     * Set the position of the node of a panel of a board in the graph.
     *
     * @return  True if the position is set, false if the panel is not a panel of the board.
     */
    static bool SetPanelNodePosition( UInteractiveStoryboardBoard& Board, UInteractiveStoryboardPanel* Panel, const FIntPoint& Position );

    /**
     * Set the position of the node of an input value of a board in the graph.
     *
     * @return  True if the position is set, false if the value is not an input value.
     */
    static bool SetInputValueNodePosition( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position );

    /**
     * Set the position of the node of an output value of a board in the graph.
     *
     * @return  True if the position is set, false if the value is not an output value.
     */
    static bool SetOutputValueNodePosition( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position );
private:
    /**
     * Return a name for a new input value (bIsInput) or output value
     * of a board: BaseValue, or BaseValue followed by the first index
     * making it unique among these values.
     */
    static FName MakeUniqueBoardValue( const UInteractiveStoryboardBoard& Board, FName BaseValue, bool bIsInput );

    /**
     * Add an input value (bIsInput) or an output value to a board.
     *
     * @param Position      Position of the node of the value in the graph.
     * @param OutReason     If not null, tells why the value is refused.
     * @return              True if the value is added, false if it is None or already one of these values.
     */
    static bool AddBoardValue( UInteractiveStoryboardBoard& Board, FName Value, bool bIsInput, const FIntPoint& Position, FText* OutReason = nullptr );

    /** Return true if an input value (bIsInput) or an output value of a board can be renamed. */
    static bool CanRenameBoardValue( const UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, bool bIsInput, FText* OutReason = nullptr );

    /**
     * Rename an input value (bIsInput) or an output value of a board.
     *
     * The links and the node of the value follow the new name.
     *
     * @param OutReason     If not null, tells why the new name is refused.
     * @return              True if the value is renamed, false if OldValue is not one of these values, or
     *                      if NewValue is None or already one of these values.
     */
    static bool RenameBoardValue( UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, bool bIsInput, FText* OutReason = nullptr );

    /**
     * Remove an input value (bIsInput) or an output value from a board,
     * with the links from the input value, or to the output value.
     *
     * @return  True if the value is removed, false if it is not one of these values.
     */
    static bool RemoveBoardValue( UInteractiveStoryboardBoard& Board, FName Value, bool bIsInput );

    /**
     * Set the position of the node of an input value (bIsInput) or of
     * an output value of a board in the graph.
     *
     * @return  True if the position is set, false if the value is not one of these values.
     */
    static bool SetBoardValueNodePosition( UInteractiveStoryboardBoard& Board, FName Value, bool bIsInput, const FIntPoint& Position );

    /**
     * Set the input values (bIsInput) or the output values of a board,
     * like an edition of the property in the Details panel.
     */
    static void EditBoardValues( UInteractiveStoryboardBoard& Board, bool bIsInput, const TArray<FName>& NewValues, EPropertyChangeType::Type ChangeType );
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
