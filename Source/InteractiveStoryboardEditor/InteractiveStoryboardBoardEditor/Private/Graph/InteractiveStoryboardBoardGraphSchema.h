// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphSchema.h"
#include "Templates/SubclassOf.h"

#include "InteractiveStoryboardBoardGraphSchema.generated.h"

class UInteractiveStoryboardBoardGraph;
class UInteractiveStoryboardPanel;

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
 *   value, or a panel of any kind to the board, and selects the
 *   new node
 * - The context menu of a node deletes, renames or duplicates the
 *   node, or breaks its links
 *
 * The graph editor does not always open a transaction around the
 * functions of a schema (context menu of the graph, Alt + click on a
 * pin, ...). So the overridden functions editing the board open one
 * themselves, and do the edition with the static functions below,
 * which open none: the automation tests call the static functions.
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
    /**
     * Add a panel to the board of a graph, from the context menu of the graph.
     *
     * @param Graph         Graph of the board.
     * @param PanelClass    Class of the panel, not abstract.
     * @param FromPin       Pin the user dragged a connection from, linked to the new panel if possible; else null.
     * @param Location      Position of the new node in the graph.
     * @param bSelectNewNode If true, the views of the graph are asked to select the new node (see UEdGraph::SelectNodeSet()).
     * @return              The node of the new panel, or null if no panel is added.
     */
    static UEdGraphNode* AddPanelNode( UInteractiveStoryboardBoardGraph& Graph, TSubclassOf<UInteractiveStoryboardPanel> PanelClass, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode );

    /**
     * Add an input value to the board of a graph, from the context menu of the graph.
     *
     * The value gets a default name, unique among the input values.
     *
     * @param Graph         Graph of the board.
     * @param FromPin       Pin the user dragged a connection from, linked to the new value if possible; else null.
     * @param Location      Position of the new node in the graph.
     * @param bSelectNewNode If true, the views of the graph are asked to select the new node (see UEdGraph::SelectNodeSet()).
     * @return              The node of the new input value, or null if no value is added.
     */
    static UEdGraphNode* AddInputValueNode( UInteractiveStoryboardBoardGraph& Graph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode );

    /**
     * Add an output value to the board of a graph, from the context menu of the graph.
     *
     * The value gets a default name, unique among the output values.
     *
     * @param Graph         Graph of the board.
     * @param FromPin       Pin the user dragged a connection from, linked to the new value if possible; else null.
     * @param Location      Position of the new node in the graph.
     * @param bSelectNewNode If true, the views of the graph are asked to select the new node (see UEdGraph::SelectNodeSet()).
     * @return              The node of the new output value, or null if no value is added.
     */
    static UEdGraphNode* AddOutputValueNode( UInteractiveStoryboardBoardGraph& Graph, UEdGraphPin* FromPin, const FVector2f& Location, bool bSelectNewNode );

    /**
     * Remove from the board the links of a pin: the link of an output
     * pin, or the links leading to an input pin.
     */
    static void UnlinkPin( const UEdGraphPin& Pin );

    /**
     * Remove from the board the link between two connected pins.
     *
     * Nothing is removed if the pins are not connected to each other.
     */
    static void UnlinkPins( const UEdGraphPin& PinA, const UEdGraphPin& PinB );

    /** Remove from the board the links of all the pins of a node. */
    static void UnlinkNode( const UEdGraphNode& Node );

public:
    //~ Begin UEdGraphSchema
    virtual void GetGraphContextActions( FGraphContextMenuBuilder& ContextMenuBuilder ) const override;
    virtual void GetContextMenuActions( UToolMenu* Menu, UGraphNodeContextMenuContext* Context ) const override;
    virtual const FPinConnectionResponse CanCreateConnection( const UEdGraphPin* A, const UEdGraphPin* B ) const override;
    virtual bool TryCreateConnection( UEdGraphPin* A, UEdGraphPin* B ) const override;
    virtual void BreakNodeLinks( UEdGraphNode& TargetNode ) const override;
    virtual void BreakPinLinks( UEdGraphPin& TargetPin, bool bSendsNodeNotifcation ) const override;
    virtual void BreakSinglePinLink( UEdGraphPin* SourcePin, UEdGraphPin* TargetPin ) const override;
    virtual void SetNodePosition( UEdGraphNode* Node, const FVector2f& Position ) const override;
    virtual FLinearColor GetPinTypeColor( const FEdGraphPinType& PinType ) const override;
    virtual bool ShouldHidePinDefaultValue( UEdGraphPin* Pin ) const override;
    //~ End UEdGraphSchema

public:
    /** Category of all the pins of the graph of a board. */
    static const FName PinCategory;
};
