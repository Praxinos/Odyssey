// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "EdGraph/EdGraphNode.h"

#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardTypes.h"

#include "InteractiveStoryboardBoardGraphNode.generated.h"

class UBlueprint;
class UInteractiveStoryboardBoard;
class UInteractiveStoryboardPanel;
class UTexture;
class UTexture2D;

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
    /** Longest side of the image of the preview of the content of a node, in pixels. */
    static constexpr int32 ContentPreviewResolution = 256;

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

    /**
     * Return true if the widget of the node shows a preview of its
     * content, under its input pins: the node of a scene panel does,
     * even while its panel plays no scene (the preview is then empty).
     */
    virtual bool HasContentPreview() const;

    /**
     * Return the asset shown by the preview of the content of the
     * node: the blueprint of the scene of a scene panel.
     *
     * Return null if the node has no preview, or an empty preview.
     */
    virtual UObject* GetContentPreviewAsset() const;

    /**
     * Remember the asset shown by the preview of the content of the
     * node, and follow its compilations: the image of the preview is
     * outdated when the asset changed, and each time it is compiled.
     *
     * The widget of a node keeps its preview until the graph is
     * refreshed: the graph must know when the asset changed.
     *
     * @return  True if the asset changed since the previous call.
     */
    bool SyncContentPreview();

    /**
     * Return the image of the preview of the content of the node: its
     * asset drawn at its own proportions, its longest side being
     * ContentPreviewResolution.
     *
     * Return null while the image is not rendered (see RequestContentPreview()).
     */
    UTexture* GetContentPreviewTexture() const;

    /**
     * Ask for the image of the preview: it is rendered on the next
     * tick if it is outdated, and from now on, each time it is
     * outdated.
     *
     * Called by the widget of the node: the image of a node which is
     * never shown is never rendered.
     */
    void RequestContentPreview();

    /** Return the event broadcast each time the image of the preview is rendered. */
    FSimpleMulticastDelegate& OnContentPreviewRendered();

    /**
     * Stop following the asset of the preview, and forget its image.
     *
     * To call when the node is not shown anymore.
     */
    void ReleaseContentPreview();

    //~ Begin UEdGraphNode
    virtual void AllocateDefaultPins() override;
    virtual TSharedPtr<SGraphNode> CreateVisualWidget() override;
    virtual bool CanDuplicateNode() const override;
    //~ End UEdGraphNode

    //~ Begin UObject
    virtual void BeginDestroy() override;
    //~ End UObject

public:
    //~ Begin Access for the automation tests only: nothing else must call these functions

    /**
     * Return true if the image of the preview does not show the last
     * compiled state of its asset: never rendered, or rendered before
     * the asset changed or was compiled. For the automation tests only.
     */
    bool IsContentPreviewOutdated() const;

    /**
     * Render the image of the preview now, from the current state of
     * its asset. The image is then up to date, except while its asset
     * cannot be drawn yet (being compiled, or its own assets being
     * compiled): the image then stays outdated, to be rendered later.
     *
     * Used by the node itself; public for the automation tests only.
     *
     * @return  True if the image is rendered; false without asset, without rendering (automation tests), or
     *          when the asset cannot be drawn.
     */
    bool RenderContentPreview();

    //~ End Access for the automation tests only

protected:
    /** Return the names of the input pins and of the output pins the node must have. */
    virtual void GetPinNames( TArray<FName>& OutInputPinNames, TArray<FName>& OutOutputPinNames ) const PURE_VIRTUAL( UInteractiveStoryboardBoardGraphNode::GetPinNames, );

private:
    /** Render the image of the preview on the next tick, and on the following ticks while it cannot be rendered yet. */
    void ScheduleContentPreviewRender();

    /** Make the image of the preview outdated after the compilation of its asset, and render it again if it is asked for. */
    void HandleContentPreviewAssetCompiled( UBlueprint* CompiledBlueprint );

    /** Stop listening to the compilations of the asset of the preview. */
    void StopFollowingContentPreviewAsset();

private:
    /** Title of the node at the last call of SyncTitle(). */
    FText SyncedTitle;

    /** Asset shown by the preview of the content of the node at the last call of SyncContentPreview(). */
    TWeakObjectPtr<UObject> SyncedContentPreviewAsset;

    /** True if SyncedContentPreviewAsset was an asset, even if this asset is destroyed since. */
    bool bHasSyncedContentPreviewAsset { false };

    /** Image of the preview of the content of the node, or null while it is not rendered. */
    UPROPERTY( Transient )
    TObjectPtr<UTexture2D> ContentPreviewTexture;

    /** Event broadcast each time the image of the preview is rendered. */
    FSimpleMulticastDelegate ContentPreviewRenderedEvent;

    /** True if the image of the preview does not show the last compiled state of its asset. */
    bool bIsContentPreviewOutdated { true };

    /** True once the widget of the node asked for the image of the preview. */
    bool bIsContentPreviewRequested { false };

    /** Handle of the registration to the compilations of the asset of the preview. */
    FDelegateHandle ContentPreviewAssetCompiledHandle;

    /** Handle of the rendering of the image of the preview on the next tick. */
    FTSTicker::FDelegateHandle ContentPreviewRenderHandle;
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
    virtual bool HasContentPreview() const override;
    virtual UObject* GetContentPreviewAsset() const override;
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
