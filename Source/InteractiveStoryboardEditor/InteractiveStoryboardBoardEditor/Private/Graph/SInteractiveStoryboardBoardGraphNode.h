// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "SGraphNode.h"
#include "Styling/SlateBrush.h"

#include "OdysseySlateDriverIds.h"

class SVerticalBox;
class UInteractiveStoryboardBoardGraphNode;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Widget of a node of the graph of a board.
 *
 * It is the default widget of a graph node, which also stores the
 * position of the node in the board when the user moves it: the nodes
 * are rebuilt from the board, so a position kept only in the node
 * would be lost. The position is stored once, when the drag of the
 * node ends: the board is not modified while the node is dragged, so
 * the undo of the drag gives back the board as it was before.
 *
 * Under its input pins, the node of a scene panel has a preview of
 * its scene: an image of the scene, fitted without distortion in a
 * square of a fixed size (see ContentPreviewSize). The square is
 * kept, empty, while the panel plays no scene, so a scene panel is
 * told from a board panel at first sight. The image belongs to the
 * node, which renders it again after each compilation of its scene
 * (see UInteractiveStoryboardBoardGraphNode::RequestContentPreview()).
 */
class SInteractiveStoryboardBoardGraphNode
    : public SGraphNode
{
public:
    SLATE_BEGIN_ARGS( SInteractiveStoryboardBoardGraphNode ) {}
    SLATE_END_ARGS()

public:
    SLATEDRIVER_IDS_BEGIN( SInteractiveStoryboardBoardGraphNode )
        /** The widget of a node, the key being the node: Input:<value>, Output:<value> or Panel:<id>. */
        SLATEDRIVER_ID_WITH_KEY( Node )
        /** The place of the preview of the content of a node, inside the widget of the node. */
        SLATEDRIVER_ID( ContentPreview )
    SLATEDRIVER_IDS_END()

public:
    /** Width and height of the preview of the content of a node, the same for all the nodes. */
    static constexpr float ContentPreviewSize = 128.f;

public:
    /** Build the widget of a node. */
    void Construct( const FArguments& InArgs, UInteractiveStoryboardBoardGraphNode* InNode );

    //~ Begin SNodePanel::SNode
    virtual void MoveTo( const FVector2f& NewPosition, FNodeSet& NodeFilter, bool bMarkDirty = true ) override;
    //~ End SNodePanel::SNode

public:
    //~ Begin Access for the automation tests only: nothing else must call these functions

    /** Return true if the widget has a preview of the content of its node, even empty. For the automation tests only. */
    bool HasContentPreview() const;

    /**
     * Return the size the preview of the content of the node asks
     * for, or a null size without preview. For the automation tests only.
     */
    FVector2D GetContentPreviewDesiredSize() const;

    //~ End Access for the automation tests only

protected:
    //~ Begin SGraphNode
    /** Add the preview of the content of the node under its input pins. */
    virtual void CreateInputSideAddButton( TSharedPtr<SVerticalBox> InputBox ) override;
    //~ End SGraphNode

private:
    /**
     * Return the brush of the image of the preview of the content of
     * the node, with the largest size of the proportions of the image
     * which fits in the place of the preview, or an empty brush while
     * the node has no image.
     */
    const FSlateBrush* GetContentPreviewBrush() const;

    /** Draw the widget again once the node rendered the image of its preview. */
    void HandleContentPreviewRendered();

private:
    /** Place of the preview of the content of the node; null without preview. */
    TSharedPtr<SWidget> ContentPreviewBox;

    /**
     * Brush of the image of the preview: the image belongs to the
     * node, which keeps it alive. The brush follows the image of the
     * node each time it is asked for, to be drawn.
     */
    mutable FSlateBrush ContentPreviewBrush;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
