// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor headers
#include "SArianeEditorLayerRow.h"
#include "SArianeEditorLayerStack.h"
#include "ArianeEditor.h"
#include "LayerTransformTool/ArianeEditorLayerTransformTool.h"
#include "ArianeEditorStyle.h"
#include "ArianeEditorDrawingMovieSceneTrack.h"
// Ariane headers
#include "ArianeLayer.h"
#include "ArianeLayerVector.h"
#include "ArianeLayerFolder.h"
#include "ArianeLayerStack.h"
#include "ArianePainting3DComponent.h"

// Unreal headers
#include "Editor.h"
#include "Widgets/Text/SInlineEditableTextBlock.h"
#include "Dialogs/Dialogs.h"

#define LOCTEXT_NAMESPACE "ArianeEditor"

SArianeEditorLayerRow::~SArianeEditorLayerRow()
{
}

SArianeEditorLayerRow::SArianeEditorLayerRow()
    : DropZone( DROPZONE_NONE )
    , PreviousTool ( nullptr )
{
}

ECheckBoxState
SArianeEditorLayerRow::IsHierarchicallyVisible() const
{
    bool visibility = Layer->IsVisible();

    return ( visibility ) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}
/*
bool
SArianeEditorLayerRow::IsSensitive() const
{
    return Layer->IsSensitive();
}
*/
bool
SArianeEditorLayerRow::IsVisibleCheckBoxEnabled() const
{
    return Layer->GetParentFolder() ? Layer->GetParentFolder()->IsVisible() : true;
}

ECheckBoxState
SArianeEditorLayerRow::IsHierarchicallyLocked() const
{
    bool locked = Layer->IsLocked( true );

    return ( locked ) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

bool
SArianeEditorLayerRow::IsLockedCheckBoxEnabled() const
{
    return Layer->GetParentFolder() ? Layer->GetParentFolder()->IsLocked( true ) == false : true;
}

ECheckBoxState
SArianeEditorLayerRow::IsTransforming() const
{
    const TSharedPtr< SArianeEditorLayerStack > treeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());
    const TArray<UArianeLayer*> SelectedLayers = Layer->GetLayerStack()->GetSelectedLayers();

    if( SelectedLayers.Num() )
    {
        FArianeEditor* Editor = treeView->GetEditor();
        bool Transforming = ( Layer == SelectedLayers[0] )
                         && ( Editor->IsCurrentTool( UArianeEditorLayerTransformTool::GetStaticType() ) );

        return Transforming ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
    }

    return ECheckBoxState::Unchecked;
}

void
SArianeEditorLayerRow::OnTransformStateChanged( ECheckBoxState iState )
{
    const TSharedPtr< SArianeEditorLayerStack > treeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());

    treeView->SetSelection( Layer );

    switch( iState )
    {
        case ECheckBoxState::Checked :
        {
            UArianeEditorLayerTransformTool* TransformTool = Cast<UArianeEditorLayerTransformTool>( treeView->GetEditor()->GetTool( UArianeEditorLayerTransformTool::GetStaticType() ) );
            PreviousTool = treeView->GetEditor()->GetCurrentTool();

            TransformTool->SetPreviousTool( PreviousTool );

            treeView->GetEditor()->SetCurrentTool( TransformTool
                                                 , EToolShutdownType::Accept
                                                 , true );
        }
        break;

        case ECheckBoxState::Unchecked :
            treeView->GetEditor()->SetCurrentTool( PreviousTool
                                                 , EToolShutdownType::Accept
                                                 , true );
        break;

        default :
        break;
    }
}

void
SArianeEditorLayerRow::OnVisibleStateChanged( ECheckBoxState iState )
{
    const TSharedPtr< SArianeEditorLayerStack > treeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());

    GEditor->BeginTransaction(LOCTEXT("ariane-layer-stack.layer-visibility","Layer Visibility Changed"));

    Layer->Modify();

    switch( iState )
    {
        case ECheckBoxState::Checked :
            Layer->SetVisibility( true );
        break;

        case ECheckBoxState::Unchecked :
            Layer->SetVisibility( false );
        break;

        default :
        break;
    }

    GEditor->EndTransaction();
}

void
SArianeEditorLayerRow::OnLockedStateChanged( ECheckBoxState iState )
{
    const TSharedPtr< SArianeEditorLayerStack > treeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());

    GEditor->BeginTransaction(LOCTEXT("ariane-layer-stack.layer-locking","Layer Locking Changed"));

    Layer->Modify();

    switch( iState )
    {
        case ECheckBoxState::Checked :
            Layer->SetLocked( true );
        break;

        case ECheckBoxState::Unchecked :
            Layer->SetLocked( false );
        break;

        default :
        break;
    }

    GEditor->EndTransaction();
}

void
SArianeEditorLayerRow::Construct( const typename STableRow<UArianeLayer*>::FArguments& InArgs
                                , const TSharedRef< STableViewBase >& InOwnerTableView
                                , UArianeLayer* InLayer )
{
    SMultiColumnTableRow<UArianeLayer*>::FArguments args = InArgs;

    Layer = InLayer;

    args.Style( &FArianeEditorStyle::Get().GetWidgetStyle<FTableRowStyle>("ArianeEditor.LayerStack.AlternatedRows") )
        .Padding( FMargin(0.0f, 2.0f) )
        //.OnCanAcceptDrop(this, &SArianeEditorLayerRow::OnRowCanAcceptDrop)
        //.OnAcceptDrop(this, &SArianeEditorLayerRow::OnRowAcceptDrop)
        //.OnDragDetected(this, &SArianeEditorLayerRow::OnRowDragDetected, TWeakPtr<SOdysseyLayerStackTreeView>(iOwnerTableView)
        ;


    SMultiColumnTableRow <UArianeLayer*>::Construct( args, InOwnerTableView );

    SignalSelectionMode = ETableRowSignalSelectionMode::Instantaneous;
}

TSharedRef<SWidget>
SArianeEditorLayerRow::GenerateWidgetForColumn ( const FName& InColumnName )
{
    const TSharedPtr< SArianeEditorLayerStack > treeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());
    UArianeEditorLayerTransformTool* TransformTool = Cast<UArianeEditorLayerTransformTool>(treeView->GetEditor()->GetTool( UArianeEditorLayerTransformTool::GetStaticType() ));
    TSharedPtr<SWidget> ColumnWidget = SNullWidget::NullWidget;

    if( InColumnName == SArianeEditorLayerStack::LAYER_TRANSFORM )
    {
        const FCheckBoxStyle* isTransformedToggleStyle = &FArianeEditorStyle::Get().GetWidgetStyle<FCheckBoxStyle>("ArianeEditor.LayerStack.IsTransformedToggle");

        ColumnWidget = SNew(SBox)
                       .HAlign(HAlign_Center)
                       .VAlign(VAlign_Center)
                       [
                           SNew( SCheckBox )
                          .Style( isTransformedToggleStyle )
                          .OnCheckStateChanged( this, &SArianeEditorLayerRow::OnTransformStateChanged)
                          .IsChecked( this, &SArianeEditorLayerRow::IsTransforming)
                          .IsEnabled( this, &SArianeEditorLayerRow::IsLockedCheckBoxEnabled )
                          [
                              SNew(SImage)
                              .Image( TransformTool ? TransformTool->Icon : nullptr )
                              .DesiredSizeOverride(FVector2D(16.f, 16.f))
                          ]
                       ];
    }

    if( InColumnName == SArianeEditorLayerStack::LAYER_VISIBLE )
    {
        const FCheckBoxStyle* isVisibleToggleStyle = &FArianeEditorStyle::Get().GetWidgetStyle<FCheckBoxStyle>("ArianeEditor.LayerStack.IsVisibleToggle");

        ColumnWidget = SNew(SBox)
                       .HAlign(HAlign_Center)
                       .VAlign(VAlign_Center)
                       [
                           SNew( SCheckBox )
                          .Style( isVisibleToggleStyle )
                          .OnCheckStateChanged( this, &SArianeEditorLayerRow::OnVisibleStateChanged)
                          .IsChecked( this, &SArianeEditorLayerRow::IsHierarchicallyVisible)
                          .IsEnabled( this, &SArianeEditorLayerRow::IsVisibleCheckBoxEnabled )
                       ];
    }

    if( InColumnName == SArianeEditorLayerStack::LAYER_LOCKED )
    {
        const FCheckBoxStyle* isLockedToggleStyle = &FArianeEditorStyle::Get().GetWidgetStyle<FCheckBoxStyle>("ArianeEditor.LayerStack.IsLockedToggle");

        ColumnWidget = SNew(SBox)
                       .HAlign(HAlign_Center)
                       .VAlign(VAlign_Center)
                       [
                           SNew( SCheckBox )
                          .Style( isLockedToggleStyle )
                          .OnCheckStateChanged( this, &SArianeEditorLayerRow::OnLockedStateChanged)
                          .IsChecked( this, &SArianeEditorLayerRow::IsHierarchicallyLocked)
                          .IsEnabled( this, &SArianeEditorLayerRow::IsLockedCheckBoxEnabled )
                       ];
    }

    if( InColumnName == SArianeEditorLayerStack::LAYER_NAME )
    {
        const FSlateBrush* objectIcon = nullptr;

        if ( Cast<UArianeLayerFolder>(Layer) )
        {
            objectIcon = FAppStyle::Get().GetBrush("ContentBrowser.AssetTreeFolderClosed");
        }
        else
        if ( Cast<UArianeLayerVector>(Layer) )
        {
            objectIcon = FArianeEditorStyle::Get().GetBrush( "ArianeEditor.Layers16" );
        }

        TextBlockWidget = SNew(SInlineEditableTextBlock)
                           // display cell name only for insensitive objects, i.e objects from another cell
                           .Text_Lambda( [ this ]
                                         {
                                             return FText::FromString( Layer->GetDisplayName() );
                                         } )
                           .ToolTipText_Lambda( [ this ]
                                                {
                                                    return FText::FromString( Layer->GetDisplayName() );
                                                } )
                           .OnVerifyTextChanged( this, &SArianeEditorLayerRow::OnVerifyTextChanged )
                           .OnTextCommitted( this, &SArianeEditorLayerRow::OnTextChanged )
                           .IsSelected(this, &SArianeEditorLayerRow::IsLayerSelected );

        TextBlockWidget.Get()->SetOverflowPolicy( TOptional<ETextOverflowPolicy>(ETextOverflowPolicy::Ellipsis) );

        ColumnWidget = SNew(SHorizontalBox)
                       //.IsEnabled( Layer->IsSensitive() )
                       +SHorizontalBox::Slot()
                       .AutoWidth()
                       .Padding(6.f, 0.f, 0.f, 0.f)
                       [
                           SNew( SExpanderArrow, SharedThis(this) ).IndentAmount(12)
                       ]
                       + SHorizontalBox::Slot()
                       .AutoWidth()
                       .VAlign( EVerticalAlignment::VAlign_Center )
                       .HAlign( EHorizontalAlignment::HAlign_Center )
                       [
                           SNew( SImage )
                           .Image( objectIcon )
                       ]
                       + SHorizontalBox::Slot()
                       .Padding( 2, 0 )
                       .AutoWidth()
                       [
                           TextBlockWidget.ToSharedRef()
                       ];
    }

    // Grey-out all columns but the locking one
    if( InColumnName != SArianeEditorLayerStack::LAYER_LOCKED )
    {
           ColumnWidget->SetEnabled( TAttribute<bool>::Create( TAttribute<bool>::FGetter::CreateLambda( [ this ] () -> bool
               {
                   return ( Layer->IsLocked( true ) == false ) ? true : false;
               } ) ) );
    }

    return ColumnWidget.ToSharedRef();
}

/*
FReply
SArianeEditorLayerRow::OnMouseButtonUp( const FGeometry & MyGeometry
                                      , const FPointerEvent & MouseEvent )
{
    FReply reply = FReply::Handled();

    reply = SMultiColumnTableRow::OnMouseButtonUp( MyGeometry, MouseEvent );

    return reply;
}

FReply
SArianeEditorLayerRow::OnMouseButtonDown( const FGeometry & MyGeometry
                                        , const FPointerEvent & MouseEvent )
{
    const TSharedPtr< SArianeEditorLayerStack > treeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());
    //UArianeLayer* Layer = Item.Get()->GetLayer();

    if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        if (treeView.IsValid())
        {
            treeView->SetSelection(Layer);
        }
    }

    return SMultiColumnTableRow::OnMouseButtonDown( MyGeometry, MouseEvent );
}
*/

const FSlateBrush*
SArianeEditorLayerRow::GetBorder() const
{
    const FSlateBrush* borderBrush = SMultiColumnTableRow<UArianeLayer*>::GetBorder();
    UArianeLayerStack* LayerStack = Layer->GetLayerStack();

    if( Layer != LayerStack->GetCurrentLayer() )
    {
        return borderBrush;
    }

    const bool bIsActive = OwnerTablePtr.Pin()->AsWidget()->HasKeyboardFocus();

    return bIsActive ? FArianeEditorStyle::Get().GetBrush("ArianeEditor.LayerStack.CurrentLayerBackgroundBrush")
                     : FArianeEditorStyle::Get().GetBrush("ArianeEditor.LayerStack.CurrentLayerInactiveBackgroundBrush");
}

/*
ESelectionMode::Type
SArianeEditorLayerRow::GetSelectionMode () const
{
    return Layer->IsSensitive() ? ESelectionMode::Type::Multi :  ESelectionMode::Type::None;
}
*/

bool
SArianeEditorLayerRow::OnVerifyTextChanged( const FText& NewText
                                          , FText& OutErrorMessage )
{
    // A layer must keep a visible name: empty or whitespace-only names are refused
    if( NewText.IsEmptyOrWhitespace() )
    {
        OutErrorMessage = LOCTEXT( "ariane-layer-row.empty-name", "A layer name cannot be empty" );
        return false;
    }

    return true;
}

void
SArianeEditorLayerRow::Rename()
{
    TextBlockWidget.Get()->EnterEditingMode();
}

void
SArianeEditorLayerRow::OnTextChanged( const FText& InText
                                    , ETextCommit::Type CommitInfo )
{
    const TSharedPtr< SArianeEditorLayerStack > treeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());

    Layer->SetDisplayName( *InText.ToString() );
    FArianeEditorDrawingMovieSceneTrack::UpdateLayerBindingNames();
}

FReply
SArianeEditorLayerRow::OnDrop( const FGeometry& iGeometry
                             , const FDragDropEvent& iDragDropEvent )
{
    const TSharedPtr< SArianeEditorLayerStack > TreeView = StaticCastSharedPtr<SArianeEditorLayerStack>(OwnerTablePtr.Pin());

    if( IsDropAllowed( iDragDropEvent ) == false )
    {
        DropZone = DROPZONE_NONE;

        return FReply::Unhandled();
    }

    // work on a copy because the removal will later the selection status
    const TArray<UArianeLayer*> SelectedLayers = TreeView->GetEditor()->GetCurrentPainting3DComponent()->GetLayerStack()->GetSelectedLayers();
    UArianePainting3DComponent* Painting3DComponent = TreeView->GetEditor()->GetCurrentPainting3DComponent();
    TArray<UArianeLayer*> SelectedTrees;

    // Unregister this widget's updates when the vector scene is updated. We don't want this widget to be
    // rebuilt while it's processing stuff
    //TreeView->UnbindComponentDelegates();

    Painting3DComponent->GetLayerStack()->GetSelectedTrees( SelectedTrees );

    // ABOVE: each tree goes right after the previously moved one, so the selection keeps its order
    UArianeLayer* InsertAfter = Layer;

    GEditor->BeginTransaction(LOCTEXT("ariane-layer-stack.drag-drop-layers","Move Layers"));

    for( UArianeLayer* SelectedTree : SelectedTrees )
    {
        switch( DropZone )
        {
            case DROPZONE_BELOW:
            {
                UArianeLayerFolder* ParentFolder = Layer->GetParentFolder();

                // The moved layer and both folders change their attachment: all must be recorded for undo
                SelectedTree->Modify();
                SelectedTree->GetParentFolder()->Modify();
                ParentFolder->Modify();

                SelectedTree->GetParentFolder()->RemoveChild( SelectedTree, false );
                // Display is reversed (last child on top): visually below Layer = right before Layer in the array.
                // Computed after the removal: SelectedTree may have been Layer's previous sibling
                ParentFolder->InsertChild( SelectedTree
                                         , ParentFolder->GetPreviousChild( Layer )
                                         , FAttachmentTransformRules::KeepWorldTransform );
            }
            break;

            case DROPZONE_ONTO:
                if( Layer->GetClass() == UArianeLayerFolder::StaticClass() )
                {
                    UArianeLayerFolder* FolderLayer = Cast<UArianeLayerFolder>(Layer);

                    // Already in this folder: nothing to move
                    if( SelectedTree->GetParentFolder() != FolderLayer )
                    {
                        // The moved layer and both folders change their attachment: all must be recorded for undo
                        SelectedTree->Modify();
                        SelectedTree->GetParentFolder()->Modify();
                        FolderLayer->Modify();

                        FolderLayer->AppendChild( SelectedTree, FAttachmentTransformRules::KeepWorldTransform );
                    }
                }
            break;

            // case DROPZONE_BELOW:
            // reverse order in order to get the most forward objet on top of the hierarchy
            case DROPZONE_ABOVE:
            {
                UArianeLayerFolder* ParentFolder = Layer->GetParentFolder();

                // The moved layer and both folders change their attachment: all must be recorded for undo
                SelectedTree->Modify();
                SelectedTree->GetParentFolder()->Modify();
                ParentFolder->Modify();

                SelectedTree->GetParentFolder()->RemoveChild( SelectedTree, false );
                // Display is reversed (last child on top): visually above Layer = right after Layer in the array
                ParentFolder->InsertChild( SelectedTree
                                         , InsertAfter
                                         , FAttachmentTransformRules::KeepWorldTransform );
                InsertAfter = SelectedTree;
            }
            break;

            default :
            break;
        }
    }

    GEditor->EndTransaction();

    DropZone = DROPZONE_NONE;
    TreeView->Update();

    return FReply::Handled();
}

bool
SArianeEditorLayerRow::IsLayerSelected() const
{
    return Layer->IsSelected();
}

int32
SArianeEditorLayerRow::OnPaint( const FPaintArgs& Args
                              , const FGeometry& AllottedGeometry
                              , const FSlateRect& MyCullingRect
                              , FSlateWindowElementList& OutDrawElements
                              , int32 LayerId
                              , const FWidgetStyle& InWidgetStyle
                              , bool bParentEnabled ) const
{
    const FTableRowStyle& style = FArianeEditorStyle::Get().GetWidgetStyle<FTableRowStyle>("ArianeEditor.LayerStack.AlternatedRows");
    const FSlateBrush* DropIndicatorBrush = nullptr;

    int32 rowLayerId = SMultiColumnTableRow<UArianeLayer*>::OnPaint( Args
                                                                                           , AllottedGeometry
                                                                                           , MyCullingRect
                                                                                           , OutDrawElements
                                                                                           , LayerId
                                                                                           , InWidgetStyle
                                                                                           , bParentEnabled );
    if( DropZone )
    {
        switch( DropZone )
        {
            case DROPZONE_ABOVE :
                DropIndicatorBrush = &style.DropIndicator_Above;
            break;

            case DROPZONE_ONTO :
                DropIndicatorBrush = &style.DropIndicator_Onto;
            break;

            case DROPZONE_BELOW :
                DropIndicatorBrush = &style.DropIndicator_Below;
            break;

            default :
            break;
        }

        FSlateDrawElement::MakeBox
        (
            OutDrawElements
          , rowLayerId++
          , AllottedGeometry.ToPaintGeometry()
          , DropIndicatorBrush //&myBrush
          , ESlateDrawEffect::None
          , DropIndicatorBrush->GetTint(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
        );
    }

    return rowLayerId;
}

void
SArianeEditorLayerRow::OnDragEnter( const FGeometry& MyGeometry
                                  , const FDragDropEvent& DragDropEvent )
{
    DropZone = IsDropAllowed( DragDropEvent ) ? DROPZONE_ONTO : DROPZONE_NONE;
}

bool
SArianeEditorLayerRow::IsDropAllowed( const FDragDropEvent& DragDropEvent ) const
{
    // Only layer drags move layers (not assets from the Content Browser, etc.)
    bool bDropAllowed = DragDropEvent.GetOperationAs<FArianeLayerDragDropOp>().IsValid();
    TArray<UArianeLayer*> SelectedTrees;

    Layer->GetLayerStack()->GetSelectedTrees( SelectedTrees );

    // Dropping onto the moved selection, or inside it, has no meaningful destination
    // (and could create a parent-child cycle): the whole drop is refused
    for( UArianeLayer* SelectedTree : SelectedTrees )
    {
        if( ( Layer == SelectedTree ) || ( Layer->HasAncestor( SelectedTree ) ) )
        {
            bDropAllowed = false;
        }
    }

    return bDropAllowed;
}

void
SArianeEditorLayerRow::OnDragLeave( const FDragDropEvent& DragDropEvent )
{
    DropZone = DROPZONE_NONE;
}

FReply
SArianeEditorLayerRow::OnDragOver( const FGeometry& iGeometry
                                 , const FDragDropEvent& iDragDropEvent )
{
    const FVector2D localPointerPos = iGeometry.AbsoluteToLocal( iDragDropEvent.GetScreenSpacePosition() );
    const FVector2D& widgetSize = iGeometry.GetLocalSize();

    if( IsDropAllowed( iDragDropEvent ) == false )
    {
        DropZone = DROPZONE_NONE;

        return FReply::Unhandled();
    }

    if( localPointerPos.Y < 5 )
    {
        DropZone = DROPZONE_ABOVE;
    }
    else
    if( localPointerPos.Y > widgetSize.Y - 5 )
    {
        DropZone = DROPZONE_BELOW;
    }
    else
    {
        DropZone = DROPZONE_ONTO;
    }

    return FReply::Handled();
}

FReply
SArianeEditorLayerRow::OnDragDetected ( const FGeometry& iGeometry
                                      , const FPointerEvent& iMouseEvent )
{
    TSharedRef<FArianeLayerDragDropOp> Operation = MakeShared<FArianeLayerDragDropOp>();

    return FReply::Handled().BeginDragDrop( Operation );
}

#undef LOCTEXT_NAMESPACE
