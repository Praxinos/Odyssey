// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor Headers
#include "SArianeEditorSceneTreeView.h"
#include "ArianeEditor.h"
#include "ArianeEditorStyle.h"
#include "SArianeEditorSceneTreeViewRow.h"
#include "SArianeEditorSceneTreeViewContextMenu.h"
#include "ArianeLayerStack.h"
// Ariane Headers
#include "ArianeGroup.h"
#include "ArianeLayer.h"
#include "ArianeDrawing.h"
#include "ArianeLayerVector.h"
#include "ArianeLayerFolder.h"
#include "ArianePainting3DComponent.h"
// Unreal Headers
#include "Editor.h"
#include "Framework/Commands/GenericCommands.h"
#include "ScopedTransaction.h"


#define LOCTEXT_NAMESPACE "ArianeEditor"

SArianeEditorSceneTreeView::~SArianeEditorSceneTreeView()
{
    UnbindDelegates();
}

SArianeEditorSceneTreeView::SArianeEditorSceneTreeView()
    : Editor( nullptr )
    , CommandList(MakeShared<FUICommandList>())
    , bDoUpdate ( false )
{
    MapActionsToCommandList();
}

void
SArianeEditorSceneTreeView::Construct( const FArguments& InArgs, FArianeEditor* InEditor )
{
    TSharedPtr<SHeaderRow> headerRow = SNew(SHeaderRow)
                                       .Visibility( EVisibility::Visible )
                                       .CanSelectGeneratedColumn( true )
                                       + SHeaderRow::Column( VSTV_OBJECT_VISIBLE )
                                       .DefaultLabel(FText::FromString(VSTV_OBJECT_VISIBLE))
                                       .FixedWidth( 24.0f )
                                       [
                                           SNew(SHorizontalBox)
                                           + SHorizontalBox::Slot()
                                           .AutoWidth()
                                           .HAlign( EHorizontalAlignment::HAlign_Center )
                                           .VAlign( EVerticalAlignment::VAlign_Center )
                                           [
                                               SNew(SImage)
                                               .ToolTipText( FText::FromString(VSTV_OBJECT_VISIBLE))
                                               .Image( FAppStyle::Get().GetBrush("Level.VisibleIcon16x") )
                                           ]
                                       ]
                                       + SHeaderRow::Column( VSTV_OBJECT_HUDCOLOR )
                                       .DefaultLabel(FText::FromString(VSTV_OBJECT_HUDCOLOR))
                                       .FixedWidth( 8.0f )
                                       [
                                           SNullWidget::NullWidget
                                       ]
                                       + SHeaderRow::Column( VSTV_OBJECT_NAME )
                                       .DefaultLabel(FText::FromString(VSTV_OBJECT_NAME))
                                       .ShouldGenerateWidget(true)
                                       .ManualWidth( 144.0f )
                                       + SHeaderRow::Column(VSTV_OBJECT_TAGS)
                                       .DefaultLabel(FText::FromString(VSTV_OBJECT_TAGS));
    Editor = InEditor;

    STreeView<TSharedPtr<FSceneTreeViewItem>>::Construct(
        STreeView<TSharedPtr<FSceneTreeViewItem>>::FArguments()
        // for some reason, SetTreeItemsSource does not work, so we have to use an array that we
        // call mItemsSource and that we will updates with the desired items
        .TreeItemsSource(&ItemsSource)
        .OnGenerateRow( this, &SArianeEditorSceneTreeView::OnGenerateRow )
        .OnGetChildren( this, &SArianeEditorSceneTreeView::OnGetChildren )
        .OnExpansionChanged( this, &SArianeEditorSceneTreeView::OnExpansionChanged )
        .OnSelectionChanged( this, &SArianeEditorSceneTreeView::OnSelectionChanged )
        //.OnItemScrolledIntoView(this, &SOdysseyLayerStackTreeView::OnItemScrolledIntoView)
        .OnContextMenuOpening( this, &SArianeEditorSceneTreeView::OnContextMenuOpening )
        //.SelectionMode( ESelectionMode::Multi )
        .HeaderRow(headerRow)
    );

    // Not rebuilt while the Sequencer plays (saves CPU): the drawing can be swapped without notification,
    // the rows may then show a drawing without layer. Rebuilt when the playback stops (evaluated in Stopped)
    SetEnabled( TAttribute<bool>::CreateSP( this, &SArianeEditorSceneTreeView::IsEditable ) );

    BindDelegates();

    // First update. Following updates will be triggered by delegates
    Update();
}

void
SArianeEditorSceneTreeView::BindDelegates()
{
    FEditorDelegates::PostUndoRedo.AddSP( this, &SArianeEditorSceneTreeView::Update );

    Editor->OnPre3DPaintingComponentSelectionChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPre3DPaintingComponentSelectionChanged );
    Editor->OnPost3DPaintingComponentSelectionChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPost3DPaintingComponentSelectionChanged );

    BindComponentDelegates();
}

void
SArianeEditorSceneTreeView::UnbindDelegates()
{
    UnbindComponentDelegates();

    FEditorDelegates::PostUndoRedo.RemoveAll( this );

    Editor->OnPre3DPaintingComponentSelectionChangedDelegate().RemoveAll( this );
    Editor->OnPost3DPaintingComponentSelectionChangedDelegate().RemoveAll( this );
}

void
SArianeEditorSceneTreeView::OnPre3DPaintingComponentSelectionChanged()
{
    UnbindComponentDelegates();

    //ItemsSource.Empty();
    //ClearSelection();

    //ClearRootItemsSource();
}

void
SArianeEditorSceneTreeView::OnPost3DPaintingComponentSelectionChanged()
{
    BindComponentDelegates();

    Update();
}

void
SArianeEditorSceneTreeView::RenameSelectedItem()
{
    TArray<TSharedPtr<FSceneTreeViewItem>> LayerSelectedItems = GetSelectedItems();

    // no need to create an undo record or do anything if the selection is empty
    if( LayerSelectedItems.Num() )
    {
        TSharedPtr<ITableRow> tableRow = WidgetFromItem( LayerSelectedItems[0] );
        TSharedPtr<SArianeEditorSceneTreeViewRow> ItemWidget = StaticCastSharedPtr<SArianeEditorSceneTreeViewRow>(tableRow);

        // Rows are virtualized: no row for an item in a collapsed group or scrolled out of view
        if( ItemWidget.IsValid() )
        {
            ItemWidget->Rename();
        }
    }
}

TSharedPtr<SWidget>
SArianeEditorSceneTreeView::OnContextMenuOpening()
{
    return SArianeEditorSceneTreeViewContextMenu::CreateWidget( this );
}

FReply
SArianeEditorSceneTreeView::OnKeyDown( const FGeometry& iGeometry, const FKeyEvent& iKeyEvent )
{
    if (CommandList->ProcessCommandBindings(iKeyEvent))
        return FReply::Handled();

    return STreeView<TSharedPtr<FSceneTreeViewItem>>::OnKeyDown( iGeometry, iKeyEvent );
}

TSharedPtr<FSceneTreeViewItem>
SArianeEditorSceneTreeView::GetRootItem()
{
    return RootItem;
}

FArianeEditor*
SArianeEditorSceneTreeView::GetEditor() const
{
    return Editor;
}

void
SArianeEditorSceneTreeView::BuildTree( UArianeDrawing* Image, const TSharedPtr<FSceneTreeViewItem> InItem )
{
    TArray<FArianeObject*>& Children = InItem.Get()->GetObject()->GetChildren();

    InItem.Get()->Children.Empty();

    for( FArianeObject* Child : Children )
    {
        TSharedPtr<FSceneTreeViewItem> ChildItem = MakeShareable(new FSceneTreeViewItem(Child, true ));

        //InItem.Get()->mChildren.Add( childItem );
        // reverse order in order to get the most forward objet on top of the hierarchy
        InItem.Get()->Children.Insert( ChildItem, 0 );

        BuildTree( Image, ChildItem );
    }
}

void
SArianeEditorSceneTreeView::ExpandTree( const TSharedPtr<FSceneTreeViewItem> InItem )
{
    FArianeObject* ItemObject = InItem.Get()->GetObject();

    if( ItemObject->IsExpanded() )
    {
        SetItemExpansion( InItem, true );

        for( int i = 0; i < InItem.Get()->Children.Num(); i++ )
        {
            ExpandTree( InItem.Get()->Children[i] );
        }
    }

    if( ItemObject->IsSelected() )
    {
        SelectedItems.Add( InItem );
    }
}

bool
SArianeEditorSceneTreeView::IsEditable() const
{
    return Editor->IsSequencerPlaying() == false;
}

FArianeGroup*
SArianeEditorSceneTreeView::GetRootGroup()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            return VectorLayer->GetDrawing()->GetRootGroup();
        }
    }

    return nullptr;
}

void
SArianeEditorSceneTreeView::Update()
{
    // The old root may be destroyed (deleted layer, undo, drawing swapped by the Sequencer):
    // forget it before ClearSelection, whose OnSelectionChanged reads RootItem
    RootItem.Reset();
    ItemsSource.Empty();
    ClearSelection();

    FArianeGroup* RootGroup = GetRootGroup();

    if( RootGroup )
    {
        UArianeDrawing* Image = RootGroup->GetDrawing();
        RootItem = MakeShareable(new FSceneTreeViewItem(RootGroup, true ));

        BuildTree( Image, RootItem );

        ItemsSource.Add( RootItem );

        // Expand items if need
        ExpandTree( RootItem );
    }

    // Removes the rows now, not at the next Tick: until then they would still read their object,
    // possibly destroyed. Same sequence as SListView::SetItemsSource
    ClearWidgets();
    RebuildList();
}

void
SArianeEditorSceneTreeView::OnGetChildren( TSharedPtr<FSceneTreeViewItem> Parent
                                         , TArray<TSharedPtr<FSceneTreeViewItem>>& OutChildren) const
{
    OutChildren = Parent.Get()->Children;
}

TSharedRef<ITableRow>
SArianeEditorSceneTreeView::OnGenerateRow( TSharedPtr<FSceneTreeViewItem> InItem, const TSharedRef<STableViewBase>& iOwnerTable )
{
    return SNew( SArianeEditorSceneTreeViewRow, iOwnerTable, InItem );
}

void
SArianeEditorSceneTreeView::OnExpansionChanged( TSharedPtr<FSceneTreeViewItem> InItem, bool mExpanded )
{
    FArianeObject* ExpandedObject = InItem.Get()->GetObject();

    ExpandedObject->SetExpanded( mExpanded );

    // Reselect
    //SelectedItems.Empty();
    //SelectTree( RootItem );
}

void
SArianeEditorSceneTreeView::OnSelectionChanged( TSharedPtr<FSceneTreeViewItem> InItem
                                              , ESelectInfo::Type SelectInfo )
{
    // Unregister this widget's updates when the vector scene is updated. We don't want this widget to be
    // rebuilt while it's processing stuff
    UnbindComponentDelegates();

    // RootItem can be null if the tree is empty
    if( RootItem )
    {
        FArianeGroup* RootGroup = static_cast<FArianeGroup*>(RootItem.Get()->GetObject());

        // only if the action is interactive (user action via GUI)
        if ( SelectInfo != ESelectInfo::Type::Direct )
        {
            FScopedTransaction Transaction( LOCTEXT( "vector-scene-tree-view.transaction.selection-changed", "Selection Changed" ) );

            TArray<TSharedPtr<FSceneTreeViewItem>> selectedItems = GetSelectedItems();

            // Modify( false ): a selection does not dirty the level
            RootGroup->GetDrawing()->Modify( false );

            RootGroup->GetDrawing()->ClearObjectSelection();

            for( TSharedPtr<FSceneTreeViewItem> selectedItem : selectedItems )
            {
                FArianeObject* SelectedObject = selectedItem.Get()->GetObject();

                if( SelectedObject->IsSelected() == false )
                {
                    SelectedObject->GetDrawing()->SelectObject( SelectedObject );
                }
            }
        }

        RootGroup->GetPainting3DComponent()->Update( false );
    }

    // Re-register this widget after we are done
    BindComponentDelegates();
}

void
SArianeEditorSceneTreeView::SelectAll()
{
    if( RootItem )
    {
        GEditor->BeginTransaction( LOCTEXT("ariane-scene-tree-view.transaction.select-all-objects", "Select All Objects") );

        Editor->SelectAllObjects();

        GEditor->EndTransaction();
    }
}

void
SArianeEditorSceneTreeView::DeleteObjects()
{
    if( RootItem )
    {
        FArianeGroup* RootGroup = static_cast<FArianeGroup*>(RootItem.Get()->GetObject());

        if( RootGroup->IsSelected() == false )
        {
            GEditor->BeginTransaction( LOCTEXT("ariane-scene-tree-view.transaction.delete-selected-objects", "Delete Selected Objects") );

            Editor->DeleteSelectedObjects();

            GEditor->EndTransaction();
        }
    }
}

void
SArianeEditorSceneTreeView::CutObjects()
{
    SArianeEditorSceneTreeView::CopyObjects();
    SArianeEditorSceneTreeView::DeleteObjects();
}

void
SArianeEditorSceneTreeView::CopyObjects()
{
    if( RootItem )
    {
        FArianeGroup* RootGroup = static_cast<FArianeGroup*>(RootItem.Get()->GetObject());

        Editor->CopySelectedObjects();
    }
}

void
SArianeEditorSceneTreeView::PasteObjects()
{
    if( RootItem )
    {
        GEditor->BeginTransaction( LOCTEXT("ariane-scene-tree-view.transaction.paste-objects", "Paste Objects") );

        Editor->PasteObjects();

        GEditor->EndTransaction();
    }
}

void
SArianeEditorSceneTreeView::MapActionsToCommandList()
{
    CommandList->MapAction(
        FGenericCommands::Get().SelectAll,
        FExecuteAction::CreateRaw( this, &SArianeEditorSceneTreeView::SelectAll )
    );

    CommandList->MapAction(
        FGenericCommands::Get().Delete,
        FExecuteAction::CreateRaw( this, &SArianeEditorSceneTreeView::DeleteObjects )
    );

    CommandList->MapAction(
        FGenericCommands::Get().Cut,
        FExecuteAction::CreateRaw( this, &SArianeEditorSceneTreeView::CutObjects )
    );

    CommandList->MapAction(
        FGenericCommands::Get().Copy,
        FExecuteAction::CreateRaw( this, &SArianeEditorSceneTreeView::CopyObjects )
    );

    CommandList->MapAction(
        FGenericCommands::Get().Paste,
        FExecuteAction::CreateRaw( this, &SArianeEditorSceneTreeView::PasteObjects )
    );

    CommandList->MapAction(
        FGenericCommands::Get().Rename,
        FExecuteAction::CreateRaw( this, &SArianeEditorSceneTreeView::RenameSelectedItem )
    );
}

void
SArianeEditorSceneTreeView::OnPrePainting3DComponentUpdate( bool bInteractive )
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        // the bInteractive is voluntarily ignored. During a MouseDown, the flag is set but we still need to mark the widget
        // as needing an update
        if( VectorLayer )
        {
            FArianeGroup* RootGroup = VectorLayer->GetDrawing()->GetRootGroup();

            FArianeObject::Traverse ( RootGroup
                                    , FArianeObject::ETraversalPolicy::InvalidatedChildren
                                    , [this] ( FArianeObject* Object ) -> FArianeObject::ETraversalReturnValue
                {
                    if( Object->GetInvalidationFlags().Hierarchy
                     || Object->GetInvalidationFlags().Name
                     || Object->GetInvalidationFlags().Tags )
                    {
                        bDoUpdate = true;
                    }

                    return bDoUpdate ? FArianeObject::ETraversalReturnValue::Stop
                                     : FArianeObject::ETraversalReturnValue::Continue;
                } );
        }
    }
}

void
SArianeEditorSceneTreeView::OnPostPainting3DComponentUpdate( bool bInteractive )
{
    if( bInteractive == false )
    {
        if( bDoUpdate )
        {
            Update();

            bDoUpdate = false;
        }
    }
}

void
SArianeEditorSceneTreeView::OnPreDrawingChanged()
{
    //ItemsSource.Empty();
    //ClearSelection();
    // Immediate rebuild or else expect some crashes from old references
    //ClearExpandedItems();
}

void
SArianeEditorSceneTreeView::OnPostDrawingChanged()
{
    Update();
}

void
SArianeEditorSceneTreeView::OnPreLayerStackSelectionChanged()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            VectorLayer->OnPreDrawingChangedDelegate().RemoveAll( this );
            VectorLayer->OnPostDrawingChangedDelegate().RemoveAll( this );
        }
    }

    //ItemsSource.Empty();
    //ClearSelection();
    // Immediate rebuild or else expect some crashes from old references
    //ClearExpandedItems();
}

void
SArianeEditorSceneTreeView::OnPostLayerStackSelectionChanged()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            VectorLayer->OnPreDrawingChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPreDrawingChanged );
            VectorLayer->OnPostDrawingChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPostDrawingChanged );
        }
    }

    Update();
}

UArianeLayerVector*
SArianeEditorSceneTreeView::GetCurrentVectorLayer()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>(Painting3DComponent->GetLayerStack()->GetCurrentLayer());

        if( VectorLayer )
        {
            return VectorLayer;
        }
    }

    return nullptr;
}

void
SArianeEditorSceneTreeView::OnPreLayerStackHierarchyChanged()
{
    //ItemsSource.Empty();
    //ClearSelection();
    // Immediate rebuild or else expect some crashes from old references
    //ClearExpandedItems();
}

void
SArianeEditorSceneTreeView::OnPostLayerStackHierarchyChanged()
{
    Update();
}

void
SArianeEditorSceneTreeView::BindComponentDelegates()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();

        Painting3DComponent->GetLayerStack()->OnPreHierarchyChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPreLayerStackHierarchyChanged );
        Painting3DComponent->GetLayerStack()->OnPostHierarchyChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPostLayerStackHierarchyChanged );

        Painting3DComponent->GetLayerStack()->OnPreSelectionChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPreLayerStackSelectionChanged );
        Painting3DComponent->GetLayerStack()->OnPostSelectionChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPostLayerStackSelectionChanged );

        Painting3DComponent->OnPreUpdateDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPrePainting3DComponentUpdate );
        Painting3DComponent->OnPostUpdateDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPostPainting3DComponentUpdate );

        if( VectorLayer )
        {
            VectorLayer->OnPreDrawingChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPreDrawingChanged );
            VectorLayer->OnPostDrawingChangedDelegate().AddSP( this, &SArianeEditorSceneTreeView::OnPostDrawingChanged );
        }
    }
}

void
SArianeEditorSceneTreeView::UnbindComponentDelegates()
{
    UArianePainting3DComponent* Painting3DComponent = Editor->GetCurrentPainting3DComponent();

    if( Painting3DComponent )
    {
        UArianeLayerVector* VectorLayer = GetCurrentVectorLayer();

        Painting3DComponent->GetLayerStack()->OnPreHierarchyChangedDelegate().RemoveAll( this );
        Painting3DComponent->GetLayerStack()->OnPostHierarchyChangedDelegate().RemoveAll( this );

        Painting3DComponent->GetLayerStack()->OnPreSelectionChangedDelegate().RemoveAll( this );
        Painting3DComponent->GetLayerStack()->OnPostSelectionChangedDelegate().RemoveAll( this );

        Painting3DComponent->OnPreUpdateDelegate().RemoveAll( this );
        Painting3DComponent->OnPostUpdateDelegate().RemoveAll( this );

        if( VectorLayer )
        {
            VectorLayer->OnPreDrawingChangedDelegate().RemoveAll( this );
            VectorLayer->OnPostDrawingChangedDelegate().RemoveAll( this );
        }
    }
}

#undef LOCTEXT_NAMESPACE
