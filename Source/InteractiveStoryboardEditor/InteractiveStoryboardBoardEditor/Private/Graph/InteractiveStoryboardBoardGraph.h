// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"

#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardTypes.h"

#include "InteractiveStoryboardBoardGraph.generated.h"

class UInteractiveStoryboardBoard;
class UInteractiveStoryboardBoardGraphNode;
class UInteractiveStoryboardBoardGraphNode_Input;
class UInteractiveStoryboardBoardGraphNode_Output;
class UInteractiveStoryboardBoardGraphNode_Panel;
class UInteractiveStoryboardPanel;

/**
 * Graph of a board, in the board editor.
 *
 * The graph is a view of the board: it is transient, never saved, and
 * the board stays the only source of truth. The graph has a node per
 * input value, per output value and per panel of the board, and a
 * connection between two pins per valid link of the board.
 *
 * The graph follows the board by itself: it is rebuilt after an
 * edition of the board by the board editor (see
 * FInteractiveStoryboardBoardEditorOperations::OnBoardEdited()),
 * after an edition of a property of a board, of a panel or of the
 * defaults of a scene (Details panel), and after the compilation of
 * a blueprint (the output values of a scene are the output pins of
 * its panels).
 *
 * A rebuild keeps the nodes whose value or panel is still in the
 * board, so the selection and the interactions of the user in the
 * graph are not lost. The widgets of the graph are only refreshed
 * when a node, a pin, a connection, a title or the content previewed
 * by a node (the scene of a scene panel) changed.
 *
 * The graph stops following the board when it is detached (see
 * Detach()): its editor does it when it closes, since the graph
 * outlives it until the next garbage collection.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS()
class UInteractiveStoryboardBoardGraph
    : public UEdGraph
{
    GENERATED_BODY()

public:
    /** Create the graph of a board. */
    static UInteractiveStoryboardBoardGraph* CreateForBoard( UInteractiveStoryboardBoard& InBoard );

public:
    /** Return the board shown by the graph, or null if the board is destroyed. */
    UInteractiveStoryboardBoard* GetBoard() const;

    /**
     * Make the nodes, the pins and the connections match the board.
     *
     * A node placed by the user gets its position stored in the board,
     * the other nodes are laid out in columns: the input values, the
     * panels, then the output values.
     * A link of the board with an unknown end has no connection: it is
     * left as is in the board.
     */
    void RebuildFromBoard();

    /**
     * Stop following the board, and forget it.
     *
     * To call when the graph is not shown anymore.
     */
    void Detach();

    /** Return the node with an identity in the board, or null. */
    UInteractiveStoryboardBoardGraphNode* FindNode( const Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey& Key ) const;

    /** Return the node of an input value of the board, or null. */
    UInteractiveStoryboardBoardGraphNode_Input* FindInputValueNode( FName Value ) const;

    /** Return the node of an output value of the board, or null. */
    UInteractiveStoryboardBoardGraphNode_Output* FindOutputValueNode( FName Value ) const;

    /** Return the node of a panel of the board, or null. */
    UInteractiveStoryboardBoardGraphNode_Panel* FindPanelNode( const UInteractiveStoryboardPanel* Panel ) const;

    /**
     * Return the pin of an end of a link, or null.
     *
     * @param Endpoint      End of a link of the board.
     * @param bIsSource     True for the source of a link (an output pin), false for its target (an input pin).
     */
    UEdGraphPin* FindEndpointPin( const FInteractiveStoryboardEndpoint& Endpoint, bool bIsSource ) const;

    //~ Begin UObject
    virtual void BeginDestroy() override;
    //~ End UObject

private:
    /** Add a new node to the graph, not initialized yet. */
    template<typename NodeT>
    NodeT* AddBoardNode();

    /**
     * Give a node its pins, and its stored position or else a position in a column.
     *
     * @return  True if the pins, the title or the previewed content of the node changed.
     */
    bool PlaceNode( UInteractiveStoryboardBoardGraphNode& Node, int32 Column, int32 Row );

    /** Rebuild the graph after an edition of its board by the board editor. */
    void HandleBoardEdited( UInteractiveStoryboardBoard& EditedBoard );

    /** Rebuild the graph after an edition of a property of a board, of a panel, or of the defaults of a scene. */
    void HandleObjectPropertyChanged( UObject* Object, FPropertyChangedEvent& PropertyChangedEvent );

    /** Rebuild the graph after the compilation of a blueprint: the output values of a scene may have changed. */
    void HandleBlueprintCompiled();

private:
    /** Board shown by the graph. */
    UPROPERTY()
    TWeakObjectPtr<UInteractiveStoryboardBoard> Board;

    /** True while the graph is rebuilt, to ignore the notifications raised by the rebuild itself. */
    bool bIsRebuilding { false };

    /** Handle of the registration to the editions of the boards by the board editor. */
    FDelegateHandle BoardEditedHandle;

    /** Handle of the registration to the editions of the properties of the objects. */
    FDelegateHandle ObjectPropertyChangedHandle;

    /** Handle of the registration to the compilations of the blueprints. */
    FDelegateHandle BlueprintCompiledHandle;
};
