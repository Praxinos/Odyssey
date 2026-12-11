// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphSchema.h"

#include "InteractiveStoryboardBoardGraphSchema.generated.h"

/**
 * Rules of the graph of a board, in the board editor.
 *
 * The graph is a view of the board, so the schema never edits the
 * connections of the pins itself: it edits the links of the board
 * (see FInteractiveStoryboardBoardEditorOperations), and the graph
 * follows the board.
 *
 * - A connection goes from an output pin (a source of links) to an
 *   input pin (a target), when the board accepts the link
 * - An output pin has one connection at most: a new connection
 *   replaces the previous one
 * - The context menu of the graph adds an input value, an output
 *   value, or a panel of any kind to the board
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS()
class UInteractiveStoryboardBoardGraphSchema
    : public UEdGraphSchema
{
    GENERATED_BODY()

public:
    //~ Begin UEdGraphSchema
    virtual void GetGraphContextActions( FGraphContextMenuBuilder& ContextMenuBuilder ) const override;
    virtual const FPinConnectionResponse CanCreateConnection( const UEdGraphPin* A, const UEdGraphPin* B ) const override;
    virtual bool TryCreateConnection( UEdGraphPin* A, UEdGraphPin* B ) const override;
    virtual void BreakNodeLinks( UEdGraphNode& TargetNode ) const override;
    virtual void BreakPinLinks( UEdGraphPin& TargetPin, bool bSendsNodeNotifcation ) const override;
    virtual void BreakSinglePinLink( UEdGraphPin* SourcePin, UEdGraphPin* TargetPin ) const override;
    virtual FLinearColor GetPinTypeColor( const FEdGraphPinType& PinType ) const override;
    virtual bool ShouldHidePinDefaultValue( UEdGraphPin* Pin ) const override;
    //~ End UEdGraphSchema

public:
    /** Category of all the pins of the graph of a board. */
    static const FName PinCategory;
};
