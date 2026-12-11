// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Graph/SInteractiveStoryboardBoardGraphNode.h"

#include "Graph/InteractiveStoryboardBoardGraphNode.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

void
SInteractiveStoryboardBoardGraphNode::Construct( const FArguments& InArgs, UInteractiveStoryboardBoardGraphNode* InNode )
{
    GraphNode = InNode;

    SetCursor( EMouseCursor::CardinalCross );
    UpdateGraphNode();
}

void
SInteractiveStoryboardBoardGraphNode::MoveTo( const FVector2f& NewPosition, FNodeSet& NodeFilter, bool bMarkDirty ) //override
{
    SGraphNode::MoveTo( NewPosition, NodeFilter, bMarkDirty );

    if( UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( GraphNode ) )
    {
        BoardNode->StorePosition();
    }
}

} // namespace InteractiveStoryboard
} // namespace Odyssey
