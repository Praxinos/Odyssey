// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "K2Node.h"

#include "InteractiveStoryboardPinValueOptions.h"

#include "K2Node_InteractiveStoryboardPlayBoard.generated.h"

class FCompilerResultsLog;
class UInteractiveStoryboardBoard;

/**
 * Blueprint node playing a board with the Interactive Storyboard
 * subsystem.
 *
 * When executed, play the board from its input value with the connected
 * subsystem, in place of its current scene or board (see
 * UInteractiveStoryboardSubsystem::PlayBoard()), and fire Then. When
 * the board ends, fire a pin depending on how the board is given.
 *
 * Board chosen on the Board pin (the literal board):
 * - the exec output pin of the output value the board exits with
 * - Interrupted, if it ends without output value: it is replaced by
 *   another scene or board, the level changes, or it stops on a link
 *   leading nowhere
 * - the Input Value pin is edited with the list of the input values of
 *   the board, and checked at compilation
 *
 * Board connected to the Board pin (a variable), or no board:
 * - Exited, with the Output Value pin giving the output value the board
 *   exits with
 * - Interrupted, as above
 * - nothing is checked at compilation
 *
 * The output value pins are built from the literal board when the node
 * is reconstructed, or when its Board pin changes. When the output
 * values of the board change afterwards:
 * - the editor reconstructs the nodes in memory (see
 *   FInteractiveStoryboardBoardNodeRefresher in the editor module)
 * - a pin still linked whose output value disappeared is kept as an
 *   orphaned pin, which is a compilation error
 * - a node which was not reconstructed (board changed outside of the
 *   editor) is checked against its board at compilation
 * - a Blueprint compiled before the change fires Interrupted on an
 *   output value it has no pin for, after reporting the error
 *
 * Like the asynchronous nodes, it can only be placed in an event graph.
 *
 * At compilation, the node is expanded into:
 *   Subsystem.PlayBoard( Board, Input Value, exit event ) -> Then
 *   Custom Event -> Branch on IsOutputValueValid
 *     false -> Interrupted
 *     true, literal board -> Switch on Name -> output value pins
 *                            default -> report the error -> Interrupted
 *     true, otherwise     -> Output Value variable = output value
 *                            -> Exited
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS()
class INTERACTIVESTORYBOARDBLUEPRINTNODES_API UK2Node_InteractiveStoryboardPlayBoard
    : public UK2Node
    , public IInteractiveStoryboardPinValueOptions
{
    GENERATED_BODY()

public:
    UK2Node_InteractiveStoryboardPlayBoard( const FObjectInitializer& ObjectInitializer );

public:
    /** Return the subsystem input pin. */
    UEdGraphPin* GetSubsystemPin() const;

    /** Return the board input pin. */
    UEdGraphPin* GetBoardPin() const;

    /** Return the input pin of the input value the board is played from. */
    UEdGraphPin* GetInputValuePin() const;

    /** Return the exec output pin fired once the board is played. */
    UEdGraphPin* GetThenPin() const;

    /**
     * Return the exec output pin of an output value of the literal
     * board, or nullptr if it does not exist.
     */
    UEdGraphPin* GetOutputPin( FName OutputValue ) const;

    /**
     * Return the exec output pin fired when a board which is not
     * literal exits, or nullptr if the board is literal.
     */
    UEdGraphPin* GetExitedPin() const;

    /**
     * Return the output pin giving the output value after Exited, or
     * nullptr if the board is literal.
     */
    UEdGraphPin* GetOutputValuePin() const;

    /** Return the exec output pin fired when the board ends without output value. */
    UEdGraphPin* GetInterruptedPin() const;

    /**
     * Return the board chosen on the Board pin.
     *
     * Return nullptr if no board is chosen, or if the Board pin is
     * connected.
     */
    UInteractiveStoryboardBoard* GetLiteralBoard() const;

    /**
     * Check if the pins depending on the board are the ones the literal
     * board gives now.
     *
     * Return false once the output values of the literal board changed,
     * until the node is reconstructed.
     */
    bool AreBoardPinsUpToDate() const;

    /**
     * Check if the Input Value pin is an input value of the literal
     * board.
     *
     * Return true without literal board, or if the Input Value pin is
     * connected: the value is only known when the node runs.
     */
    bool IsInputValueValid() const;

    //~ Begin IInteractiveStoryboardPinValueOptions
    virtual bool GetPinValueOptions( const UEdGraphPin& Pin, TArray<FName>& OutOptions ) const override;
    //~ End IInteractiveStoryboardPinValueOptions

    //~ Begin UEdGraphNode
    virtual void AllocateDefaultPins() override;
    virtual FText GetNodeTitle( ENodeTitleType::Type TitleType ) const override;
    virtual FText GetTooltipText() const override;
    virtual FSlateIcon GetIconAndTint( FLinearColor& OutColor ) const override;
    virtual void PinDefaultValueChanged( UEdGraphPin* Pin ) override;
    virtual void PinConnectionListChanged( UEdGraphPin* Pin ) override;
    virtual bool IsCompatibleWithGraph( const UEdGraph* TargetGraph ) const override;
    //~ End UEdGraphNode

    //~ Begin UK2Node
    virtual bool IsNodeSafeToIgnore() const override { return true; }
    virtual void ReallocatePinsDuringReconstruction( TArray<UEdGraphPin*>& OldPins ) override;
    virtual FName GetCornerIcon() const override;
    virtual FText GetToolTipHeading() const override;
    virtual void ExpandNode( FKismetCompilerContext& CompilerContext, UEdGraph* SourceGraph ) override;
    virtual void GetMenuActions( FBlueprintActionDatabaseRegistrar& ActionRegistrar ) const override;
    virtual FText GetMenuCategory() const override;
    virtual bool IsLatentForMacros() const override;
    //~ End UK2Node

private:
    /**
     * Create the pins which do not depend on the board: the exec pins,
     * Subsystem, Board and Input Value.
     */
    void CreateFixedPins();

    /**
     * Create the pins depending on the board, after the fixed pins.
     *
     * - With a literal board: its output value pins, then Interrupted
     * - Without literal board: Exited, Output Value, then Interrupted
     */
    void CreateBoardPins( const UInteractiveStoryboardBoard* LiteralBoard );

    /**
     * Rebuild the pins depending on the board, once the Board pin
     * changed.
     *
     * The other pins are kept, unlike ReconstructNode(), so the Board
     * pin being changed stays valid. The links of the rebuilt pins are
     * moved to the new pins, or kept on orphaned pins.
     */
    void RefreshBoardPins();

    /** Rebuild the pins depending on the board if needed, then refresh the display of the node. */
    void HandleBoardPinChanged();

    /**
     * Check the node against its literal board before the expansion,
     * when the links of the node are still the ones of the user.
     *
     * - Error: the Input Value pin is not an input value of the board
     * - Error: a linked pin is not a pin of the board anymore (the node
     *   was not reconstructed since the board changed)
     * - Warning: an output value of the board has no pin
     *
     * Return false, after logging the errors, if the node cannot be
     * expanded.
     */
    bool CheckLiteralBoard( FCompilerResultsLog& MessageLog, const UInteractiveStoryboardBoard& LiteralBoard ) const;
};
