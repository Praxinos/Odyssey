// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "SGraphNode.h"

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
 * would be lost.
 */
class SInteractiveStoryboardBoardGraphNode
    : public SGraphNode
{
public:
    SLATE_BEGIN_ARGS( SInteractiveStoryboardBoardGraphNode ) {}
    SLATE_END_ARGS()

public:
    /** Build the widget of a node. */
    void Construct( const FArguments& InArgs, UInteractiveStoryboardBoardGraphNode* InNode );

    //~ Begin SNodePanel::SNode
    virtual void MoveTo( const FVector2f& NewPosition, FNodeSet& NodeFilter, bool bMarkDirty = true ) override;
    //~ End SNodePanel::SNode
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
