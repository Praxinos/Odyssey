// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphNode.h"

#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardTypes.h"

#include "InteractiveStoryboardBoardGraphNode.generated.h"

class UInteractiveStoryboardBoard;
class UInteractiveStoryboardPanel;

/**
 * A node of the graph of a board, in the board editor.
 *
 * The nodes are a view of the board: they hold no data of their own,
 * except their position while the user moves them. There are three
 * kinds of nodes:
 * - the node of an input value of the board, with one output pin
 * - the node of an output value of the board, with one input pin
 * - the node of a panel, with an input pin per input value of the
 *   panel, and an output pin per output value
 *
 * The name of a pin is the name of its value: a pin is an end of the
 * links of the board (see GetPinEndpoint()).
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       these classes stay in the global namespace.
 */
UCLASS( Abstract )
class UInteractiveStoryboardBoardGraphNode
    : public UEdGraphNode
{
    GENERATED_BODY()

public:
    /** Make the title of the node editable in place. */
    UInteractiveStoryboardBoardGraphNode();

public:
    /** Return the board of the graph of the node, or null if the board is destroyed. */
    UInteractiveStoryboardBoard* GetBoard() const;

    /** Return the identity of the node in the board: its value, or the id of its panel. */
    virtual Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey GetKey() const PURE_VIRTUAL( UInteractiveStoryboardBoardGraphNode::GetKey, return Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey(); );

    /**
     * Return the end of a link designated by a pin of the node.
     *
     * An output pin is a source of links, an input pin is a target.
     */
    virtual FInteractiveStoryboardEndpoint GetPinEndpoint( const UEdGraphPin& Pin ) const PURE_VIRTUAL( UInteractiveStoryboardBoardGraphNode::GetPinEndpoint, return FInteractiveStoryboardEndpoint(); );

    /**
     * Give the node the pins of its value or of its panel.
     *
     * The pins are kept when they already match, else they are all
     * created again: the links are then set again by the graph.
     *
     * @return  True if the pins changed.
     */
    bool SyncPins();

    /**
     * Remember the title of the node.
     *
     * The widget of a node keeps its title until the graph is
     * refreshed: the graph must know when the title changed.
     *
     * @return  True if the title changed since the previous call.
     */
    bool SyncTitle();

    /**
     * Return the position of the node stored in the board.
     *
     * Return an unset value if the node was never placed.
     */
    virtual TOptional<FIntPoint> GetStoredPosition() const PURE_VIRTUAL( UInteractiveStoryboardBoardGraphNode::GetStoredPosition, return TOptional<FIntPoint>(); );

    /** Store the current position of the node in the board. */
    virtual void StorePosition() PURE_VIRTUAL( UInteractiveStoryboardBoardGraphNode::StorePosition, );

    //~ Begin UEdGraphNode
    virtual void AllocateDefaultPins() override;
    virtual TSharedPtr<SGraphNode> CreateVisualWidget() override;
    virtual bool CanDuplicateNode() const override;
    //~ End UEdGraphNode

protected:
    /** Return the names of the input pins and of the output pins the node must have. */
    virtual void GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const PURE_VIRTUAL( UInteractiveStoryboardBoardGraphNode::GetPinNames, );

private:
    /** Title of the node at the last call of SyncTitle(). */
    FText SyncedTitle;
};

/** Node of an input value of a board: a way to enter the board. */
UCLASS()
class UInteractiveStoryboardBoardGraphNode_Input
    : public UInteractiveStoryboardBoardGraphNode
{
    GENERATED_BODY()

public:
    /** Return the input value of the board shown by the node. */
    FName GetValue() const;

    /** Set the input value of the board shown by the node. */
    void SetValue( FName InValue );

    //~ Begin UInteractiveStoryboardBoardGraphNode
    virtual Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey GetKey() const override;
    virtual FInteractiveStoryboardEndpoint GetPinEndpoint( const UEdGraphPin& Pin ) const override;
    virtual TOptional<FIntPoint> GetStoredPosition() const override;
    virtual void StorePosition() override;
    //~ End UInteractiveStoryboardBoardGraphNode

    //~ Begin UEdGraphNode
    virtual FText GetNodeTitle( ENodeTitleType::Type TitleType ) const override;
    virtual FLinearColor GetNodeTitleColor() const override;
    virtual FText GetTooltipText() const override;
    //~ End UEdGraphNode

protected:
    //~ Begin UInteractiveStoryboardBoardGraphNode
    virtual void GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const override;
    //~ End UInteractiveStoryboardBoardGraphNode

private:
    /** Input value of the board shown by the node. */
    UPROPERTY()
    FName Value;
};

/** Node of an output value of a board: a way to exit the board. */
UCLASS()
class UInteractiveStoryboardBoardGraphNode_Output
    : public UInteractiveStoryboardBoardGraphNode
{
    GENERATED_BODY()

public:
    /** Return the output value of the board shown by the node. */
    FName GetValue() const;

    /** Set the output value of the board shown by the node. */
    void SetValue( FName InValue );

    //~ Begin UInteractiveStoryboardBoardGraphNode
    virtual Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey GetKey() const override;
    virtual FInteractiveStoryboardEndpoint GetPinEndpoint( const UEdGraphPin& Pin ) const override;
    virtual TOptional<FIntPoint> GetStoredPosition() const override;
    virtual void StorePosition() override;
    //~ End UInteractiveStoryboardBoardGraphNode

    //~ Begin UEdGraphNode
    virtual FText GetNodeTitle( ENodeTitleType::Type TitleType ) const override;
    virtual FLinearColor GetNodeTitleColor() const override;
    virtual FText GetTooltipText() const override;
    //~ End UEdGraphNode

protected:
    //~ Begin UInteractiveStoryboardBoardGraphNode
    virtual void GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const override;
    //~ End UInteractiveStoryboardBoardGraphNode

private:
    /** Output value of the board shown by the node. */
    UPROPERTY()
    FName Value;
};

/** Node of a panel of a board, whatever the kind of the panel (scene, board, ...). */
UCLASS()
class UInteractiveStoryboardBoardGraphNode_Panel
    : public UInteractiveStoryboardBoardGraphNode
{
    GENERATED_BODY()

public:
    /** Return the panel shown by the node, or null if the panel is destroyed. */
    UInteractiveStoryboardPanel* GetPanel() const;

    /** Set the panel shown by the node. */
    void SetPanel( UInteractiveStoryboardPanel* InPanel );

    //~ Begin UInteractiveStoryboardBoardGraphNode
    virtual Odyssey::InteractiveStoryboard::FInteractiveStoryboardBoardEditorNodeKey GetKey() const override;
    virtual FInteractiveStoryboardEndpoint GetPinEndpoint( const UEdGraphPin& Pin ) const override;
    virtual TOptional<FIntPoint> GetStoredPosition() const override;
    virtual void StorePosition() override;
    //~ End UInteractiveStoryboardBoardGraphNode

    //~ Begin UEdGraphNode
    virtual FText GetNodeTitle( ENodeTitleType::Type TitleType ) const override;
    virtual FLinearColor GetNodeTitleColor() const override;
    virtual FText GetTooltipText() const override;
    //~ End UEdGraphNode

protected:
    //~ Begin UInteractiveStoryboardBoardGraphNode
    virtual void GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const override;
    //~ End UInteractiveStoryboardBoardGraphNode

private:
    /** Panel shown by the node. */
    UPROPERTY()
    TWeakObjectPtr<UInteractiveStoryboardPanel> Panel;
};
