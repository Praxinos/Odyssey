// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Graph/SInteractiveStoryboardBoardGraphNode.h"

#include "Engine/Texture.h"
#include "Framework/MetaData/DriverMetaData.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"

#define LOCTEXT_NAMESPACE "SInteractiveStoryboardBoardGraphNode"

namespace Odyssey
{
namespace InteractiveStoryboard
{

void
SInteractiveStoryboardBoardGraphNode::Construct( const FArguments& InArgs, UInteractiveStoryboardBoardGraphNode* InNode )
{
    GraphNode = InNode;

    // The key of a node never changes: the graph creates another node for a renamed value
    if( InNode )
    {
        const FInteractiveStoryboardBoardEditorNodeKey Node = InNode->GetKey();
        const FName NodeId = Node.Kind == EInteractiveStoryboardBoardEditorNodeKind::Panel ? FSlateDriverId::Node( Node.GetDriverKind(), Node.PanelId ) : FSlateDriverId::Node( Node.GetDriverKind(), Node.Value );
        AddMetadata( FDriverMetaData::Id( NodeId ) );
    }

    SetCursor( EMouseCursor::CardinalCross );
    UpdateGraphNode();
}

void
SInteractiveStoryboardBoardGraphNode::MoveTo( const FVector2f& NewPosition, FNodeSet& NodeFilter, bool bMarkDirty ) //override
{
    SGraphNode::MoveTo( NewPosition, NodeFilter, bMarkDirty );

    // While the user drags the node, the graph panel moves it without marking it dirty, outside of any transaction,
    // and it moves it for good, in its transaction, only when the drag ends (see SNodePanel::FinalizeNodeMovements()):
    // storing the position before would modify the board in a way the undo of the drag does not revert
    if( !bMarkDirty )
    {
        return;
    }

    if( UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( GraphNode ) )
    {
        BoardNode->StorePosition();
    }
}

bool
SInteractiveStoryboardBoardGraphNode::HasContentPreview() const
{
    return ContentPreviewBox.IsValid();
}

FVector2D
SInteractiveStoryboardBoardGraphNode::GetContentPreviewDesiredSize() const
{
    if( !ContentPreviewBox.IsValid() )
        return FVector2D::ZeroVector;

    ContentPreviewBox->SlatePrepass( 1.f );
    return FVector2D( ContentPreviewBox->GetDesiredSize() );
}

void
SInteractiveStoryboardBoardGraphNode::CreateInputSideAddButton( TSharedPtr<SVerticalBox> InputBox ) //override
{
    // The content of the widget is created again each time the node is refreshed
    ContentPreviewBox.Reset();

    UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( GraphNode );
    if( !BoardNode || !BoardNode->HasContentPreview() || !InputBox.IsValid() )
        return;

    // An image for a node with something to preview, else the place of the image, with a text
    TSharedPtr<SWidget> PreviewWidget;
    const bool bHasPreviewAsset = BoardNode->GetContentPreviewAsset() != nullptr;
    if( bHasPreviewAsset )
    {
        // The image is rendered by the node, which keeps it when its widget is created again
        BoardNode->OnContentPreviewRendered().RemoveAll( this );
        BoardNode->OnContentPreviewRendered().AddSP( this, &SInteractiveStoryboardBoardGraphNode::HandleContentPreviewRendered );
        BoardNode->RequestContentPreview();

        // The image has the proportions of the scene: its brush gives it the size fitting in the square, and
        // it is centered there, not stretched to the square
        PreviewWidget = SNew( SImage )
            .Image( this, &SInteractiveStoryboardBoardGraphNode::GetContentPreviewBrush );
    }
    else
    {
        PreviewWidget = SNew( STextBlock )
            .Text( LOCTEXT( "content-preview.none", "No Scene" ) )
            .ColorAndOpacity( FSlateColor::UseSubduedForeground() );
    }

    InputBox->AddSlot()
        .AutoHeight()
        .HAlign( HAlign_Left )
        .Padding( FMargin( 10.f, 4.f, 4.f, 6.f ) )
        [
            SAssignNew( ContentPreviewBox, SBox )
            .AddMetaData( FDriverMetaData::Id( FSlateDriverId::ContentPreview ) )
            .WidthOverride( ContentPreviewSize )
            .HeightOverride( ContentPreviewSize )
            [
                SNew( SBorder )
                .BorderImage( FAppStyle::GetBrush( "Brushes.Recessed" ) )
                .Padding( 0.f )
                .HAlign( HAlign_Center )
                .VAlign( VAlign_Center )
                [
                    PreviewWidget.ToSharedRef()
                ]
            ]
        ];
}

const FSlateBrush*
SInteractiveStoryboardBoardGraphNode::GetContentPreviewBrush() const
{
    const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( GraphNode );
    UTexture* PreviewTexture = BoardNode ? BoardNode->GetContentPreviewTexture() : nullptr;
    if( !PreviewTexture )
    {
        // Never keep an image the node does not keep alive anymore
        ContentPreviewBrush.SetResourceObject( nullptr );
        return FAppStyle::GetNoBrush();
    }

    // The node renders its image again after each compilation of its content: the size of the image may change with it
    if( ContentPreviewBrush.GetResourceObject() != PreviewTexture )
    {
        ContentPreviewBrush.SetResourceObject( PreviewTexture );
    }

    // The largest size with the proportions of the image which fits in the place of the preview
    const FVector2D TextureSize( PreviewTexture->GetSurfaceWidth(), PreviewTexture->GetSurfaceHeight() );
    if( TextureSize.X < 1. || TextureSize.Y < 1. )
        return FAppStyle::GetNoBrush();

    const double FittingScale = FMath::Min( ContentPreviewSize / TextureSize.X, ContentPreviewSize / TextureSize.Y );
    ContentPreviewBrush.ImageSize = TextureSize * FittingScale;

    return &ContentPreviewBrush;
}

void
SInteractiveStoryboardBoardGraphNode::HandleContentPreviewRendered()
{
    Invalidate( EInvalidateWidgetReason::Layout );

    // The image is rendered outside the drawing of the editor, which may wait for an input of the user to draw again
    RegisterActiveTimer( 0.f, FWidgetActiveTimerDelegate::CreateLambda( []( double CurrentTime, float DeltaTime ) { return EActiveTimerReturnType::Stop; } ) );
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
