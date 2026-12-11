// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardEditorToolkit.h"

#include "GraphEditor.h"
#include "IDetailsView.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Styling/AppStyle.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardPanel.h"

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

void
FInteractiveStoryboardBoardEditorToolkit::Initialize( EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InToolkitHost, UInteractiveStoryboardBoard* InBoard )
{
    check( InBoard );
    Board = InBoard;

    // The editions of the board and of its panels by the editor must be captured by the transactions, to be undone
    Board->SetFlags( RF_Transactional );
    const TArray<UInteractiveStoryboardPanel*> Panels = Board->GetPanels();
    for( UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( Panel )
        {
            Panel->SetFlags( RF_Transactional );
        }
    }

    // The tabs are spawned by InitAssetEditor(): their content must exist before
    Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *InBoard );

    FGraphAppearanceInfo GraphAppearance;
    GraphAppearance.CornerText = LOCTEXT( "graph.corner-text", "BOARD" );
    GraphEditor = SNew( SGraphEditor )
        .IsEditable( true )
        .Appearance( GraphAppearance )
        .GraphToEdit( Graph );

    FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( "PropertyEditor" );
    FDetailsViewArgs DetailsViewArgs;
    DetailsViewArgs.bHideSelectionTip = true;
    DetailsViewArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
    DetailsView = PropertyEditorModule.CreateDetailView( DetailsViewArgs );
    DetailsView->SetObject( InBoard );

    const TSharedRef<FTabManager::FLayout> Layout = CreateLayout();
    InitAssetEditor( Mode, InToolkitHost, ToolkitName, Layout, /* bCreateDefaultStandaloneMenu */ true, /* bCreateDefaultToolbar */ true, InBoard );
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

    const FText BoardLabel = LOCTEXT( "tab.board", "Board" );
    InTabManager->RegisterTabSpawner( BoardTabId, FOnSpawnTab::CreateSP( this, &FInteractiveStoryboardBoardEditorToolkit::SpawnPlaceholderTab, BoardLabel, LOCTEXT( "tab.board.placeholder", "The nodes of the board will be listed here" ) ) )
        .SetDisplayName( BoardLabel )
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
FInteractiveStoryboardBoardEditorToolkit::AddReferencedObjects( FReferenceCollector& Collector ) //override
{
    Collector.AddReferencedObject( Board );
    Collector.AddReferencedObject( Graph );
}

FString
FInteractiveStoryboardBoardEditorToolkit::GetReferencerName() const //override
{
    return TEXT( "FInteractiveStoryboardBoardEditorToolkit" );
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
            GraphEditor.ToSharedRef()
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

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
