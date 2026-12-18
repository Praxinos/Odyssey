// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardEditorToolkit.h"

#include "EdGraph/EdGraph.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MetaData/DriverMetaData.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/Notifications/NotificationManager.h"
#include "GraphEditAction.h"
#include "GraphEditor.h"
#include "IDetailsView.h"
#include "Misc/ITransaction.h"
#include "Misc/TransactionObjectEvent.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Styling/AppStyle.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Navigation/SBreadcrumbTrail.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorTransactionsLabel.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardPanel.h"
#include "InteractiveStoryboardScenePanel.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardEditorToolkit"

namespace Odyssey
{
namespace InteractiveStoryboard
{

const FName FInteractiveStoryboardBoardEditorToolkit::ToolkitName( TEXT( "InteractiveStoryboardBoardEditor" ) );
const FName FInteractiveStoryboardBoardEditorToolkit::PreviewTabId( TEXT( "InteractiveStoryboardBoardEditor_Preview" ) );
const FName FInteractiveStoryboardBoardEditorToolkit::GraphTabId( TEXT( "InteractiveStoryboardBoardEditor_Graph" ) );
const FName FInteractiveStoryboardBoardEditorToolkit::PaletteTabId( TEXT( "InteractiveStoryboardBoardEditor_Palette" ) );
const FName FInteractiveStoryboardBoardEditorToolkit::BoardTabId( TEXT( "InteractiveStoryboardBoardEditor_Board" ) );
const FName FInteractiveStoryboardBoardEditorToolkit::DetailsTabId( TEXT( "InteractiveStoryboardBoardEditor_Details" ) );

TArray<FInteractiveStoryboardBoardEditorToolkit*> FInteractiveStoryboardBoardEditorToolkit::OpenEditors;

FInteractiveStoryboardBoardEditorToolkit::~FInteractiveStoryboardBoardEditorToolkit()
{
    // The editor is unregistered from the undo by FEditorUndoClient
    OpenEditors.Remove( this );

    // The view-model is shared with the widgets of the tabs, which may outlive the editor
    if( ViewModel.IsValid() )
    {
        ViewModel->OnFocusChanged().RemoveAll( this );
        ViewModel->OnSelectionChanged().RemoveAll( this );
    }

    for( const FGraphView& GraphView : VisitedGraphViews )
    {
        if( GraphView.Graph )
        {
            GraphView.Graph->RemoveOnGraphChangedHandler( GraphView.GraphChangedHandle );
            GraphView.Graph->Detach();
        }
    }
}

void
FInteractiveStoryboardBoardEditorToolkit::Initialize( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InToolkitHost, UInteractiveStoryboardBoard* InRootBoard )
{
    check( InRootBoard );
    RootBoard = InRootBoard;
    OpenEditors.AddUnique( this );

    // The focus is broadcast before the selection: the tabs show the focused board, then its selection
    ViewModel = MakeShared<FInteractiveStoryboardBoardEditorViewModel>( *InRootBoard );
    ViewModel->OnFocusChanged().AddRaw( this, &FInteractiveStoryboardBoardEditorToolkit::HandleViewModelFocusChanged );
    ViewModel->OnSelectionChanged().AddRaw( this, &FInteractiveStoryboardBoardEditorToolkit::HandleViewModelSelectionChanged );

    // The tabs are spawned by InitAssetEditor(): their content must exist before
    CreateGraphCommands();
    GraphEditorBox = SNew( SBox )
        .AddMetaData( FDriverMetaData::Id( FSlateDriverId::GraphEditorBox ) );
    ShowFocusedGraph();
    CreateBoardNodeList();

    Breadcrumb = SNew( SBreadcrumbTrail<int32> )
        .AddMetaData( FDriverMetaData::Id( FSlateDriverId::Breadcrumb ) )
        .ButtonStyle( FAppStyle::Get(), "GraphBreadcrumbButton" )
        .TextStyle( FAppStyle::Get(), "GraphBreadcrumbButtonText" )
        .ButtonContentPadding( FMargin( 4.f, 2.f ) )
        .DelimiterImage( FAppStyle::GetBrush( "BreadcrumbTrail.Delimiter" ) )
        .PersistentBreadcrumbs( true )
        .OnCrumbClicked( SBreadcrumbTrail<int32>::FOnCrumbClicked::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::HandleCrumbClicked ) );
    RefreshBreadcrumb();

    FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( "PropertyEditor" );
    FDetailsViewArgs DetailsViewArgs;
    DetailsViewArgs.bHideSelectionTip = true;
    DetailsViewArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
    DetailsView = PropertyEditorModule.CreateDetailView( DetailsViewArgs );
    DetailsView->AddMetadata( FDriverMetaData::Id( FSlateDriverId::DetailsView ) );
    DetailsView->SetObjects( ViewModel->GetDetailsObjects() );

    // The visited boards are restored by an undo or a redo: the tabs must then be refreshed
    if( GEditor )
    {
        GEditor->RegisterForUndo( this );
    }

    const TSharedRef<FTabManager::FLayout> Layout = CreateLayout();
    InitAssetEditor( Mode, InToolkitHost, ToolkitName, Layout, /* bCreateDefaultStandaloneMenu */ true, /* bCreateDefaultToolbar */ true, InRootBoard );
}

TSharedRef<FInteractiveStoryboardBoardEditorViewModel>
FInteractiveStoryboardBoardEditorToolkit::GetViewModel() const
{
    return ViewModel.ToSharedRef();
}

UInteractiveStoryboardBoardGraph*
FInteractiveStoryboardBoardEditorToolkit::GetFocusedGraph() const
{
    return FocusedGraph;
}

TSharedPtr<SInteractiveStoryboardBoardNodeList>
FInteractiveStoryboardBoardEditorToolkit::GetBoardNodeList() const
{
    return BoardNodeList;
}

void
FInteractiveStoryboardBoardEditorToolkit::RegisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) //override
{
    WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory( LOCTEXT( "workspace-menu", "Interactive Storyboard Board Editor" ) );
    const TSharedRef<FWorkspaceItem> WorkspaceMenuCategoryRef = WorkspaceMenuCategory.ToSharedRef();

    FAssetEditorToolkit::RegisterTabSpawners( InTabManager );

    const FText PreviewLabel = LOCTEXT( "tab.preview", "Preview" );
    InTabManager->RegisterTabSpawner( PreviewTabId, FOnSpawnTab::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::SpawnPlaceholderTab, PreviewLabel, LOCTEXT( "tab.preview.placeholder", "The preview of the selected node will be displayed here" ) ) )
        .SetDisplayName( PreviewLabel )
        .SetGroup( WorkspaceMenuCategoryRef )
        .SetIcon( FSlateIcon( FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports" ) );

    InTabManager->RegisterTabSpawner( GraphTabId, FOnSpawnTab::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::SpawnGraphTab ) )
        .SetDisplayName( LOCTEXT( "tab.graph", "Graph" ) )
        .SetGroup( WorkspaceMenuCategoryRef )
        .SetIcon( FSlateIcon( FAppStyle::GetAppStyleSetName(), "GraphEditor.EventGraph_16x" ) );

    const FText PaletteLabel = LOCTEXT( "tab.palette", "Palette" );
    InTabManager->RegisterTabSpawner( PaletteTabId, FOnSpawnTab::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::SpawnPlaceholderTab, PaletteLabel, LOCTEXT( "tab.palette.placeholder", "The elements to add to the selected node will be listed here" ) ) )
        .SetDisplayName( PaletteLabel )
        .SetGroup( WorkspaceMenuCategoryRef )
        .SetIcon( FSlateIcon( FAppStyle::GetAppStyleSetName(), "Kismet.Tabs.Palette" ) );

    InTabManager->RegisterTabSpawner( BoardTabId, FOnSpawnTab::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::SpawnBoardTab ) )
        .SetDisplayName( LOCTEXT( "tab.board", "Board" ) )
        .SetGroup( WorkspaceMenuCategoryRef )
        .SetIcon( FSlateIcon( FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Outliner" ) );

    InTabManager->RegisterTabSpawner( DetailsTabId, FOnSpawnTab::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::SpawnDetailsTab ) )
        .SetDisplayName( LOCTEXT( "tab.details", "Details" ) )
        .SetGroup( WorkspaceMenuCategoryRef )
        .SetIcon( FSlateIcon( FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Details" ) );
}

void
FInteractiveStoryboardBoardEditorToolkit::UnregisterTabSpawners( const TSharedRef<FTabManager>& InTabManager ) //override
{
    FAssetEditorToolkit::UnregisterTabSpawners( InTabManager );

    InTabManager->UnregisterTabSpawner( PreviewTabId );
    InTabManager->UnregisterTabSpawner( GraphTabId );
    InTabManager->UnregisterTabSpawner( PaletteTabId );
    InTabManager->UnregisterTabSpawner( BoardTabId );
    InTabManager->UnregisterTabSpawner( DetailsTabId );
}

FName
FInteractiveStoryboardBoardEditorToolkit::GetToolkitFName() const //override
{
    return ToolkitName;
}

FText
FInteractiveStoryboardBoardEditorToolkit::GetBaseToolkitName() const //override
{
    return LOCTEXT( "base-toolkit-name", "Interactive Storyboard Board Editor" );
}

FString
FInteractiveStoryboardBoardEditorToolkit::GetWorldCentricTabPrefix() const //override
{
    return LOCTEXT( "world-centric-tab-prefix", "Board " ).ToString();
}

FLinearColor
FInteractiveStoryboardBoardEditorToolkit::GetWorldCentricTabColorScale() const //override
{
    // Color of the boards in the Content Browser
    return FLinearColor( FColor( 70, 160, 200 ) );
}

void
FInteractiveStoryboardBoardEditorToolkit::GetSaveableObjects( TArray<UObject*>& OutObjects ) const //override
{
    FAssetEditorToolkit::GetSaveableObjects( OutObjects );

    // The saveable objects are also the objects of other commands, which are about the root board only
    if( bIsRootBoardOnly )
        return;

    // The visited boards are not registered as edited by the editor: the ones it may have modified are saved with the root board
    for( const FGraphView& GraphView : VisitedGraphViews )
    {
        UInteractiveStoryboardBoard* VisitedBoard = GraphView.Board;
        if( VisitedBoard && VisitedBoard != RootBoard && VisitedBoard->GetPackage()->IsDirty() )
        {
            OutObjects.AddUnique( VisitedBoard );
        }
    }
}

void
FInteractiveStoryboardBoardEditorToolkit::SaveAssetAs_Execute() //override
{
    // It must not ask for a new name for each modified visited board
    TGuardValue<bool> RootBoardOnlyGuard( bIsRootBoardOnly, true );
    FAssetEditorToolkit::SaveAssetAs_Execute();
}

void
FInteractiveStoryboardBoardEditorToolkit::FindInContentBrowser_Execute() //override
{
    // The shown assets must not depend on which visited boards are modified
    TGuardValue<bool> RootBoardOnlyGuard( bIsRootBoardOnly, true );
    FAssetEditorToolkit::FindInContentBrowser_Execute();
}

void
FInteractiveStoryboardBoardEditorToolkit::AddReferencedObjects( FReferenceCollector& Collector ) //override
{
    Collector.AddReferencedObject( RootBoard );
    Collector.AddReferencedObject( FocusedGraph );
    for( FGraphView& GraphView : VisitedGraphViews )
    {
        Collector.AddReferencedObject( GraphView.Board );
        Collector.AddReferencedObject( GraphView.Graph );
    }
}

FString
FInteractiveStoryboardBoardEditorToolkit::GetReferencerName() const //override
{
    return TEXT( "FInteractiveStoryboardBoardEditorToolkit" );
}

bool
FInteractiveStoryboardBoardEditorToolkit::MatchesContext( const FTransactionContext& InContext, const TArray<TPair<UObject*, FTransactionObjectEvent>>& TransactionObjectContexts ) const //override
{
    // Only the transactions of a board or of a panel matter: the pins of a board panel are the values of another board.
    // PostUndo() and PostRedo() are called right after, without the objects of the transaction: its boards are kept for them
    TransactedBoards.Reset();
    for( const TPair<UObject*, FTransactionObjectEvent>& TransactionObjectContext : TransactionObjectContexts )
    {
        UObject* Object = TransactionObjectContext.Key;
        UInteractiveStoryboardBoard* TransactedBoard = Cast<UInteractiveStoryboardBoard>( Object );
        if( !TransactedBoard && Object )
        {
            TransactedBoard = Object->GetTypedOuter<UInteractiveStoryboardBoard>();
        }
        if( TransactedBoard )
        {
            TransactedBoards.AddUnique( TransactedBoard );
        }
    }

    return !TransactedBoards.IsEmpty();
}

void
FInteractiveStoryboardBoardEditorToolkit::PostUndo( bool bSuccess ) //override
{
    if( bSuccess )
    {
        RefreshAfterUndo();
    }
}

void
FInteractiveStoryboardBoardEditorToolkit::PostRedo( bool bSuccess ) //override
{
    if( bSuccess )
    {
        RefreshAfterUndo();
    }
}

TSharedRef<FTabManager::FLayout>
FInteractiveStoryboardBoardEditorToolkit::CreateLayout() const
{
    // Preview above the graph on the left, the lists and the details in a column on the right
    return FTabManager::NewLayout( "Standalone_InteractiveStoryboardBoardEditor_Layout_v1" )
        ->AddArea(
            FTabManager::NewPrimaryArea()
                ->SetOrientation( Orient_Horizontal )
                ->Split(
                    FTabManager::NewSplitter()
                        ->SetOrientation( Orient_Vertical )
                        ->SetSizeCoefficient( 0.72f )
                        ->Split(
                            FTabManager::NewStack()
                                ->SetSizeCoefficient( 0.45f )
                                ->AddTab( PreviewTabId, ETabState::OpenedTab ) )
                        ->Split(
                            FTabManager::NewStack()
                                ->SetSizeCoefficient( 0.55f )
                                ->AddTab( GraphTabId, ETabState::OpenedTab ) ) )
                ->Split(
                    FTabManager::NewSplitter()
                        ->SetOrientation( Orient_Vertical )
                        ->SetSizeCoefficient( 0.28f )
                        ->Split(
                            FTabManager::NewStack()
                                ->SetSizeCoefficient( 0.25f )
                                ->AddTab( PaletteTabId, ETabState::OpenedTab ) )
                        ->Split(
                            FTabManager::NewStack()
                                ->SetSizeCoefficient( 0.30f )
                                ->AddTab( BoardTabId, ETabState::OpenedTab ) )
                        ->Split(
                            FTabManager::NewStack()
                                ->SetSizeCoefficient( 0.45f )
                                ->AddTab( DetailsTabId, ETabState::OpenedTab ) ) ) );
}

TSharedRef<SDockTab>
FInteractiveStoryboardBoardEditorToolkit::SpawnPlaceholderTab( const FSpawnTabArgs& Args, FText Label, FText Message )
{
    return SNew( SDockTab )
        .Label( Label )
        [
            SNew( SBox )
            .HAlign( HAlign_Center )
            .VAlign( VAlign_Center )
            [
                SNew( STextBlock )
                .Text( Message )
                .ColorAndOpacity( FSlateColor::UseSubduedForeground() )
            ]
        ];
}

TSharedRef<SDockTab>
FInteractiveStoryboardBoardEditorToolkit::SpawnGraphTab( const FSpawnTabArgs& Args )
{
    return SNew( SDockTab )
        .Label( LOCTEXT( "tab.graph", "Graph" ) )
        [
            SNew( SVerticalBox )
            + SVerticalBox::Slot()
            .AutoHeight()
            [
                // Bar of the graph: the path of the entered boards on the right, the left is free for the options of the graph
                SNew( SBorder )
                .BorderImage( FAppStyle::GetBrush( "Brushes.Panel" ) )
                .Padding( FMargin( 4.f, 2.f ) )
                [
                    SNew( SHorizontalBox )
                    + SHorizontalBox::Slot()
                    .FillWidth( 1.f )
                    [
                        SNew( SSpacer )
                    ]
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    .HAlign( HAlign_Right )
                    .VAlign( VAlign_Center )
                    [
                        Breadcrumb.ToSharedRef()
                    ]
                ]
            ]
            + SVerticalBox::Slot()
            .FillHeight( 1.f )
            [
                GraphEditorBox.ToSharedRef()
            ]
        ];
}

TSharedRef<SDockTab>
FInteractiveStoryboardBoardEditorToolkit::SpawnDetailsTab( const FSpawnTabArgs& Args )
{
    return SNew( SDockTab )
        .Label( LOCTEXT( "tab.details", "Details" ) )
        [
            DetailsView.ToSharedRef()
        ];
}

void
FInteractiveStoryboardBoardEditorToolkit::CreateGraphCommands()
{
    GraphCommands = MakeShared<FUICommandList>();
    GraphCommands->MapAction(
        FGenericCommands::Get().Delete,
        FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::DeleteSelectedNodes ),
        FCanExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::CanDeleteSelectedNodes ) );
    GraphCommands->MapAction(
        FGenericCommands::Get().Rename,
        FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::RenameSelectedNode ),
        FCanExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::CanRenameSelectedNode ) );
    GraphCommands->MapAction(
        FGenericCommands::Get().Duplicate,
        FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::DuplicateSelectedPanels ),
        FCanExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::CanDuplicateSelectedPanels ) );
    GraphCommands->MapAction(
        FGenericCommands::Get().SelectAll,
        FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::SelectAllNodes ) );
}

TSharedRef<SGraphEditor>
FInteractiveStoryboardBoardEditorToolkit::CreateGraphEditor( UInteractiveStoryboardBoardGraph& InVisitedGraph )
{
    SGraphEditor::FGraphEditorEvents GraphEvents;
    GraphEvents.OnSelectionChanged = SGraphEditor::FOnSelectionChanged::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::HandleFocusedGraphSelectionChanged );
    GraphEvents.OnVerifyTextCommit = FOnNodeVerifyTextCommit::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::HandleVerifyNodeTitle );
    GraphEvents.OnTextCommitted = FOnNodeTextCommitted::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::HandleNodeTitleCommitted );
    GraphEvents.OnNodeDoubleClicked = FSingleNodeEvent::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::HandleNodeDoubleClicked );

    FGraphAppearanceInfo GraphAppearance;
    GraphAppearance.CornerText = LOCTEXT( "graph.corner-text", "BOARD" );

    return SNew( SGraphEditor )
        .AdditionalCommands( GraphCommands )
        .IsEditable( true )
        .Appearance( GraphAppearance )
        .GraphToEdit( &InVisitedGraph )
        .GraphEvents( GraphEvents );
}

void
FInteractiveStoryboardBoardEditorToolkit::ShowFocusedGraph()
{
    UInteractiveStoryboardBoard* FocusedBoard = ViewModel->GetFocusedBoard();
    if( !FocusedBoard )
        return;

    FGraphView* FocusedGraphView = VisitedGraphViews.FindByPredicate( [FocusedBoard]( const FGraphView& VisitedGraphView ) { return VisitedGraphView.Board == FocusedBoard; } );
    if( !FocusedGraphView )
    {
        // The editions of the focused board and of its panels by the editor must be captured by the transactions, to be undone
        FocusedBoard->SetFlags( RF_Transactional );
        const TArray<UInteractiveStoryboardPanel*> Panels = FocusedBoard->GetPanels();
        for( UInteractiveStoryboardPanel* Panel : Panels )
        {
            if( Panel )
            {
                Panel->SetFlags( RF_Transactional );
            }
        }

        FGraphView NewFocusedGraphView;
        NewFocusedGraphView.Board = FocusedBoard;
        NewFocusedGraphView.Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *FocusedBoard );
        NewFocusedGraphView.GraphEditor = CreateGraphEditor( *NewFocusedGraphView.Graph );
        // A graph is rebuilt after any change of its board, whatever its origin: the focus and the list of the nodes follow it
        NewFocusedGraphView.GraphChangedHandle = NewFocusedGraphView.Graph->AddOnGraphChangedHandler( FOnGraphChanged::FDelegate::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::HandleVisitedGraphChanged ) );

        FocusedGraphView = &VisitedGraphViews.Add_GetRef( NewFocusedGraphView );
    }

    FocusedGraph = FocusedGraphView->Graph;
    FocusedGraphEditor = FocusedGraphView->GraphEditor;
    GraphEditorBox->SetContent( FocusedGraphEditor.ToSharedRef() );
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleViewModelFocusChanged()
{
    // The view-model then broadcasts the selection: the Details tab and the graph editor get it from there
    ShowFocusedGraph();
    RefreshBreadcrumb();
    if( BoardNodeList.IsValid() )
    {
        BoardNodeList->Refresh();
    }
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleNodeDoubleClicked( UEdGraphNode* Node )
{
    if( const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node ) )
    {
        OpenNode( BoardNode->GetKey() );
    }
}

void
FInteractiveStoryboardBoardEditorToolkit::OpenNode( const FInteractiveStoryboardBoardEditorNodeKey& Node )
{
    // Only the panels are opened: a board panel in this editor, a scene panel in the editor of its scene
    const UInteractiveStoryboardBoardGraphNode_Panel* PanelNode = FocusedGraph ? Cast<UInteractiveStoryboardBoardGraphNode_Panel>( FocusedGraph->FindNode( Node ) ) : nullptr;
    if( !PanelNode )
        return;

    FText Reason;
    if( Cast<UInteractiveStoryboardBoardPanel>( PanelNode->GetPanel() ) )
    {
        if( ViewModel->FocusSubBoard( Node, &Reason ) )
            return;
    }
    else if( Cast<UInteractiveStoryboardScenePanel>( PanelNode->GetPanel() ) )
    {
        // The asset of a scene is its blueprint, the one previewed by the node of the panel
        UObject* SceneAsset = PanelNode->GetContentPreviewAsset();
        UAssetEditorSubsystem* AssetEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
        if( SceneAsset && AssetEditorSubsystem && AssetEditorSubsystem->OpenEditorForAsset( SceneAsset ) )
            return;

        Reason = SceneAsset ? LOCTEXT( "open-node.scene-not-opened", "The editor of the scene cannot be opened" ) : LOCTEXT( "open-node.no-scene", "The panel plays no scene" );
    }
    else
    {
        return;
    }

    FNotificationInfo Notification( Reason );
    Notification.ExpireDuration = 4.f;
    FSlateNotificationManager::Get().AddNotification( Notification );
}

void
FInteractiveStoryboardBoardEditorToolkit::RefreshBreadcrumb()
{
    if( !Breadcrumb.IsValid() )
        return;

    // The texts are read at each frame: a renamed panel and a modified or saved board are followed
    Breadcrumb->ClearCrumbs();
    const int32 FocusDepth = ViewModel->GetFocusDepth();
    for( int32 Depth = 0; Depth <= FocusDepth; ++Depth )
    {
        Breadcrumb->PushCrumb( TAttribute<FText>::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::GetCrumbText, Depth ), Depth );
    }
}

TSharedPtr<FUICommandList>
FInteractiveStoryboardBoardEditorToolkit::GetGraphCommands() const
{
    return GraphCommands;
}

TSharedPtr<FUICommandList>
FInteractiveStoryboardBoardEditorToolkit::GetBoardNodeListCommands() const
{
    return BoardNodeListCommands;
}

FText
FInteractiveStoryboardBoardEditorToolkit::GetCrumbText( int32 Depth ) const
{
    const FText Name = ViewModel->GetFocusName( Depth );

    // Like the tab of an asset editor: the star tells the board has changes to save
    const UInteractiveStoryboardBoard* CrumbBoard = ViewModel->GetFocusBoard( Depth );
    if( CrumbBoard && CrumbBoard->GetPackage()->IsDirty() )
        return FText::Format( INVTEXT( "{0}*" ), Name );

    return Name;
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleCrumbClicked( const int32& Depth )
{
    ViewModel->FocusDepth( Depth );
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleFocusedGraphSelectionChanged( const TSet<UObject*>& SelectedNodes )
{
    if( bIsSyncingSelection )
        return;

    TArray<FInteractiveStoryboardBoardEditorNodeKey> SelectedKeys;
    for( const UObject* SelectedNode : SelectedNodes )
    {
        if( const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( SelectedNode ) )
        {
            SelectedKeys.Add( BoardNode->GetKey() );
        }
    }

    // The graph editor already shows this selection: it must not get it back from the view-model
    TGuardValue<bool> SyncGuard( bIsSyncingSelection, true );
    ViewModel->SetSelectedNodes( SelectedKeys );
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleViewModelSelectionChanged()
{
    if( DetailsView.IsValid() )
    {
        DetailsView->SetObjects( ViewModel->GetDetailsObjects() );
    }

    if( bIsSyncingSelection || !FocusedGraphEditor.IsValid() || !FocusedGraph )
        return;

    // The changes of the selection of the graph editor done here must not come back to the view-model
    TGuardValue<bool> SyncGuard( bIsSyncingSelection, true );
    FocusedGraphEditor->ClearSelectionSet();
    const TArray<FInteractiveStoryboardBoardEditorNodeKey>& SelectedKeys = ViewModel->GetSelectedNodes();
    for( const FInteractiveStoryboardBoardEditorNodeKey& SelectedKey : SelectedKeys )
    {
        if( UInteractiveStoryboardBoardGraphNode* Node = FocusedGraph->FindNode( SelectedKey ) )
        {
            FocusedGraphEditor->SetNodeSelection( Node, /* bSelect */ true );
        }
    }
}

bool
FInteractiveStoryboardBoardEditorToolkit::HandleVerifyNodeTitle( const FText& NewTitle, UEdGraphNode* Node, FText& OutErrorMessage )
{
    const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node );
    return BoardNode && ViewModel->CanRenameNode( BoardNode->GetKey(), NewTitle, &OutErrorMessage );
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleNodeTitleCommitted( const FText& NewTitle, ETextCommit::Type CommitType, UEdGraphNode* Node )
{
    const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node );
    if( !BoardNode )
        return;

    // The edition in place also ends without a new title: cancelled, or validated as is
    const FString TrimmedTitle = NewTitle.ToString().TrimStartAndEnd();
    if( CommitType == ETextCommit::OnCleared || TrimmedTitle.Equals( BoardNode->GetNodeTitle( ENodeTitleType::EditableTitle ).ToString(), ESearchCase::CaseSensitive ) )
        return;

    // Same edition as a name edited in place in the list of the Board tab
    HandleListNodeRenamed( BoardNode->GetKey(), NewTitle );
}

void
FInteractiveStoryboardBoardEditorToolkit::RefreshAfterUndo()
{
    // The visited graphs already follow the boards restored by the undo: the engine notifies an edition of each
    // restored object, once they are all restored. The focus and the list of the Board tab follow the graphs.

    // The undo is shared by all the boards: when it did not change the focused board, a changed board is shown
    TArray<UInteractiveStoryboardBoard*> ChangedBoards;
    for( const TWeakObjectPtr<UInteractiveStoryboardBoard>& TransactedBoard : TransactedBoards )
    {
        if( UInteractiveStoryboardBoard* ChangedBoard = TransactedBoard.Get() )
        {
            ChangedBoards.Add( ChangedBoard );
        }
    }
    TransactedBoards.Reset();
    if( ShouldFollowUndo() )
    {
        ViewModel->FocusEditedBoard( ChangedBoards );
    }

    // The selected nodes may be gone, or back with new graph nodes: the tabs get the selection again,
    // from the broadcast of the view-model if the selection changed, else from here
    if( !ViewModel->ValidateSelection() )
    {
        HandleViewModelSelectionChanged();
    }
    if( DetailsView.IsValid() )
    {
        DetailsView->ForceRefresh();
    }
}

bool
FInteractiveStoryboardBoardEditorToolkit::IsActiveEditor() const
{
    // The editor of an asset is a tab, which may share its window with the editors of other assets
    const TSharedPtr<SDockTab> OwnerTab = TabManager.IsValid() ? TabManager->GetOwnerTab() : nullptr;
    if( !OwnerTab.IsValid() || !OwnerTab->IsForeground() || !FSlateApplication::IsInitialized() )
        return false;

    const TSharedPtr<SWindow> Window = FSlateApplication::Get().FindWidgetWindow( OwnerTab.ToSharedRef() );
    return Window.IsValid() && Window == FSlateApplication::Get().GetActiveTopLevelRegularWindow();
}

bool
FInteractiveStoryboardBoardEditorToolkit::ShouldFollowUndo() const
{
    if( IsActiveEditor() )
        return true;

    // A board may be visited by several editors: the one the user works in is the only one to move
    return !OpenEditors.ContainsByPredicate( [this]( const FInteractiveStoryboardBoardEditorToolkit* OpenEditor ) { return OpenEditor != this && OpenEditor->IsActiveEditor(); } );
}

TArray<FText>
FInteractiveStoryboardBoardEditorToolkit::GetSelectedNodeNames( bool bPanelsOnly ) const
{
    TArray<FText> NodeNames;
    for( const FInteractiveStoryboardBoardEditorNodeKey& SelectedKey : ViewModel->GetSelectedNodes() )
    {
        if( !bPanelsOnly || SelectedKey.Kind == EInteractiveStoryboardBoardEditorNodeKind::Panel )
        {
            NodeNames.Add( ViewModel->GetNodeName( SelectedKey ) );
        }
    }

    return NodeNames;
}

void
FInteractiveStoryboardBoardEditorToolkit::DeleteSelectedNodes()
{
    const UInteractiveStoryboardBoard* FocusedBoard = ViewModel->GetFocusedBoard();
    if( !FocusedBoard )
        return;

    const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::DeleteNodes( *FocusedBoard, GetSelectedNodeNames( /* bPanelsOnly */ false ) ) );
    ViewModel->DeleteSelectedNodes();
}

bool
FInteractiveStoryboardBoardEditorToolkit::CanDeleteSelectedNodes() const
{
    return !ViewModel->GetSelectedNodes().IsEmpty();
}

void
FInteractiveStoryboardBoardEditorToolkit::RenameSelectedNode()
{
    const TArray<FInteractiveStoryboardBoardEditorNodeKey>& SelectedKeys = ViewModel->GetSelectedNodes();
    if( SelectedKeys.Num() != 1 || !FocusedGraphEditor.IsValid() || !FocusedGraph )
        return;

    if( const UInteractiveStoryboardBoardGraphNode* Node = FocusedGraph->FindNode( SelectedKeys[0] ) )
    {
        // Bring the title of the node into view, and start its edition in place
        FocusedGraphEditor->IsNodeTitleVisible( Node, /* bRequestRename */ true );
    }
}

bool
FInteractiveStoryboardBoardEditorToolkit::CanRenameSelectedNode() const
{
    return ViewModel->GetSelectedNodes().Num() == 1;
}

void
FInteractiveStoryboardBoardEditorToolkit::DuplicateSelectedPanels()
{
    const UInteractiveStoryboardBoard* FocusedBoard = ViewModel->GetFocusedBoard();
    if( !FocusedBoard )
        return;

    const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::DuplicatePanels( *FocusedBoard, GetSelectedNodeNames( /* bPanelsOnly */ true ) ) );

    // A panel never placed by the user has no stored position: its duplicate is placed from where its node is shown
    const TArray<FInteractiveStoryboardBoardEditorNodeKey> SelectedKeys = ViewModel->GetSelectedNodes();
    for( const FInteractiveStoryboardBoardEditorNodeKey& SelectedKey : SelectedKeys )
    {
        UInteractiveStoryboardBoardGraphNode* Node = FocusedGraph ? FocusedGraph->FindNode( SelectedKey ) : nullptr;
        if( Node && SelectedKey.Kind == EInteractiveStoryboardBoardEditorNodeKind::Panel )
        {
            Node->StorePosition();
        }
    }

    ViewModel->DuplicateSelectedPanels( FIntPoint( 40, 40 ) );
}

bool
FInteractiveStoryboardBoardEditorToolkit::CanDuplicateSelectedPanels() const
{
    return ViewModel->GetSelectedNodes().ContainsByPredicate( []( const FInteractiveStoryboardBoardEditorNodeKey& Key ) { return Key.Kind == EInteractiveStoryboardBoardEditorNodeKind::Panel; } );
}

void
FInteractiveStoryboardBoardEditorToolkit::SelectAllNodes()
{
    if( FocusedGraphEditor.IsValid() )
    {
        FocusedGraphEditor->SelectAllNodes();
    }
}

TSharedRef<SDockTab>
FInteractiveStoryboardBoardEditorToolkit::SpawnBoardTab( const FSpawnTabArgs& Args )
{
    return SNew( SDockTab )
        .Label( LOCTEXT( "tab.board", "Board" ) )
        [
            BoardNodeList.ToSharedRef()
        ];
}

void
FInteractiveStoryboardBoardEditorToolkit::CreateBoardNodeList()
{
    // Same commands as the graph editor, except the edition in place of a name, done in the list
    BoardNodeListCommands = MakeShared<FUICommandList>();
    BoardNodeListCommands->MapAction(
        FGenericCommands::Get().Delete,
        FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::DeleteSelectedNodes ),
        FCanExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::CanDeleteSelectedNodes ) );
    BoardNodeListCommands->MapAction(
        FGenericCommands::Get().Rename,
        FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::RenameSelectedNodeInList ),
        FCanExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::CanRenameSelectedNode ) );
    BoardNodeListCommands->MapAction(
        FGenericCommands::Get().Duplicate,
        FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::DuplicateSelectedPanels ),
        FCanExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::CanDuplicateSelectedPanels ) );

    BoardNodeList = SNew( SInteractiveStoryboardBoardNodeList, ViewModel.ToSharedRef() )
        .AddMetaData( FDriverMetaData::Id( FSlateDriverId::BoardNodeList ) )
        .Commands( BoardNodeListCommands )
        .OnGetAddMenuContent( FOnGetContent::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::CreateAddNodeMenu ) )
        .OnRenameNode( SInteractiveStoryboardBoardNodeList::FOnRenameNode::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::HandleListNodeRenamed ) )
        .OnOpenNode( SInteractiveStoryboardBoardNodeList::FOnOpenNode::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::OpenNode ) );
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleVisitedGraphChanged( const FEdGraphEditAction& Action )
{
    // A node created from the graph asks to be selected: the selection is the one of the view-model
    if( Action.Action & GRAPHACTION_SelectNode )
    {
        if( Action.Graph == FocusedGraph )
        {
            TArray<FInteractiveStoryboardBoardEditorNodeKey> SelectedKeys;
            for( const UEdGraphNode* Node : Action.Nodes )
            {
                if( const UInteractiveStoryboardBoardGraphNode* BoardNode = Cast<UInteractiveStoryboardBoardGraphNode>( Node ) )
                {
                    SelectedKeys.Add( BoardNode->GetKey() );
                }
            }
            ViewModel->SetSelectedNodes( SelectedKeys );
        }
        return;
    }

    // The panel a board was entered from may be gone, or play another board
    ViewModel->ValidateFocus();

    if( BoardNodeList.IsValid() )
    {
        BoardNodeList->Refresh();
    }
}

TSharedRef<SWidget>
FInteractiveStoryboardBoardEditorToolkit::CreateAddNodeMenu()
{
    FMenuBuilder MenuBuilder( /* bInShouldCloseWindowAfterMenuSelection */ true, nullptr );

    MenuBuilder.BeginSection( "InteractiveStoryboardBoardValues", LOCTEXT( "add-menu.board", "Board" ) );
    MenuBuilder.AddMenuEntry(
        LOCTEXT( "add-menu.input", "Input Value" ),
        LOCTEXT( "add-menu.input.tooltip", "Add an input value to the board: a way to enter the board" ),
        FSlateIcon(),
        FUIAction( FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::AddInputValue ) ) );
    MenuBuilder.AddMenuEntry(
        LOCTEXT( "add-menu.output", "Output Value" ),
        LOCTEXT( "add-menu.output.tooltip", "Add an output value to the board: a way to exit the board" ),
        FSlateIcon(),
        FUIAction( FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::AddOutputValue ) ) );
    MenuBuilder.EndSection();

    // Same panels as the context menu of the graph
    MenuBuilder.BeginSection( "InteractiveStoryboardBoardPanels", LOCTEXT( "add-menu.panels", "Panels" ) );
    const TArray<UClass*> PanelClasses = FInteractiveStoryboardBoardEditorOperations::GetPanelClasses();
    for( UClass* PanelClass : PanelClasses )
    {
        const FText PanelClassName = PanelClass->GetDisplayNameText();
        MenuBuilder.AddMenuEntry(
            FText::Format( LOCTEXT( "add-menu.panel", "{0} Panel" ), PanelClassName ),
            FText::Format( LOCTEXT( "add-menu.panel.tooltip", "Add a {0} panel to the board" ), PanelClassName ),
            FSlateIcon(),
            FUIAction( FExecuteAction::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::AddPanel, PanelClass ) ) );
    }
    MenuBuilder.EndSection();

    return MenuBuilder.MakeWidget();
}

void
FInteractiveStoryboardBoardEditorToolkit::AddInputValue()
{
    const UInteractiveStoryboardBoard* FocusedBoard = ViewModel->GetFocusedBoard();
    if( !FocusedBoard )
        return;

    const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::AddInputValue( *FocusedBoard ) );
    ViewModel->AddInputValue( FindNewNodePosition() );
}

void
FInteractiveStoryboardBoardEditorToolkit::AddOutputValue()
{
    const UInteractiveStoryboardBoard* FocusedBoard = ViewModel->GetFocusedBoard();
    if( !FocusedBoard )
        return;

    const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::AddOutputValue( *FocusedBoard ) );
    ViewModel->AddOutputValue( FindNewNodePosition() );
}

void
FInteractiveStoryboardBoardEditorToolkit::AddPanel( UClass* PanelClass )
{
    const UInteractiveStoryboardBoard* FocusedBoard = ViewModel->GetFocusedBoard();
    if( !FocusedBoard )
        return;

    const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::AddPanel( *FocusedBoard, PanelClass ) );
    ViewModel->AddPanel( PanelClass, FindNewNodePosition() );
}

FIntPoint
FInteractiveStoryboardBoardEditorToolkit::FindNewNodePosition() const
{
    FVector2f ViewLocation = FVector2f::ZeroVector;
    float ZoomAmount = 1.f;
    if( FocusedGraphEditor.IsValid() )
    {
        FocusedGraphEditor->GetViewLocation( ViewLocation, ZoomAmount );
    }

    // The margin from the corner of the view is a size on screen
    const float Margin = 80.f / FMath::Max( ZoomAmount, UE_KINDA_SMALL_NUMBER );
    FIntPoint Position( FMath::RoundToInt32( ViewLocation.X + Margin ), FMath::RoundToInt32( ViewLocation.Y + Margin ) );

    // Several nodes added in a row must not hide each other
    const FIntPoint Step( 30, 30 );
    while( FocusedGraph && FocusedGraph->Nodes.ContainsByPredicate( [&Position]( const UEdGraphNode* Node ) { return Node && Node->NodePosX == Position.X && Node->NodePosY == Position.Y; } ) )
    {
        Position += Step;
    }

    return Position;
}

void
FInteractiveStoryboardBoardEditorToolkit::RenameSelectedNodeInList()
{
    if( BoardNodeList.IsValid() )
    {
        BoardNodeList->RenameSelectedNode();
    }
}

void
FInteractiveStoryboardBoardEditorToolkit::HandleListNodeRenamed( const FInteractiveStoryboardBoardEditorNodeKey& Node, const FText& NewName )
{
    const UInteractiveStoryboardBoard* FocusedBoard = ViewModel->GetFocusedBoard();
    if( !FocusedBoard || !ViewModel->CanRenameNode( Node, NewName ) )
        return;

    const FScopedTransaction Transaction( FInteractiveStoryboardBoardEditorTransactionsLabel::RenameNode( *FocusedBoard, ViewModel->GetNodeName( Node ) ) );
    ViewModel->RenameNode( Node, NewName );
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
