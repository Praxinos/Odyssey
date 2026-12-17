// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Framework/Docking/TabManager.h"
#include "Misc/AutomationTest.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Toolkits/IToolkit.h"
#include "Widgets/Docking/SDockTab.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorModule.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitDefaultTabsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.DefaultTabs", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitDefaultTabsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem();
    if( !TestNotNull( TEXT( "The asset editor subsystem exists" ), AssetEditorSubsystem ) )
        return false;

    UInteractiveStoryboardBoard* Board = CreateTestBoard();
    TestTrue( TEXT( "The board editor opens" ), IInteractiveStoryboardBoardEditorModule::Get().OpenBoardEditor( EToolkitMode::Standalone, nullptr, Board ) );

    IAssetEditorInstance* AssetEditor = AssetEditorSubsystem->FindEditorForAsset( Board, /* bFocusIfOpen */ false );
    TSharedPtr<FTabManager> TabManager = AssetEditor ? AssetEditor->GetAssociatedTabManager() : nullptr;
    if( !TestTrue( TEXT( "The board is registered as edited by an editor with tabs" ), TabManager.IsValid() ) )
    {
        DestroyTestBoard( Board );
        return false;
    }

    /** A tab of the default layout. */
    struct FDefaultTab
    {
        const TCHAR* Description;
        FName TabId;
    };

    const TArray<FDefaultTab> DefaultTabs {
        { TEXT( "Preview" ), FInteractiveStoryboardBoardEditorToolkit::PreviewTabId },
        { TEXT( "Graph" ), FInteractiveStoryboardBoardEditorToolkit::GraphTabId },
        { TEXT( "Palette" ), FInteractiveStoryboardBoardEditorToolkit::PaletteTabId },
        { TEXT( "Board" ), FInteractiveStoryboardBoardEditorToolkit::BoardTabId },
        { TEXT( "Details" ), FInteractiveStoryboardBoardEditorToolkit::DetailsTabId },
    };

    for( const FDefaultTab& DefaultTab : DefaultTabs )
    {
        TestTrue( FString::Printf( TEXT( "The %s tab is opened by the default layout" ), DefaultTab.Description ), TabManager->FindExistingLiveTab( DefaultTab.TabId ).IsValid() );
    }

    DestroyTestBoard( Board );
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitNullBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.NullBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitNullBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    TestFalse( TEXT( "No editor opens without a board" ), IInteractiveStoryboardBoardEditorModule::Get().OpenBoardEditor( EToolkitMode::Standalone, nullptr, nullptr ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitSelectsNewPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.PanelAddedFromGraphIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitSelectsNewPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );

        UInteractiveStoryboardBoardGraphSchema::AddPanelNode( *Toolkit->GetFocusedGraph(), UInteractiveStoryboardBoardPanel::StaticClass(), nullptr, FVector2f( 100.f, 50.f ), /* bSelectNewNode */ true );

        const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
        if( TestEqual( TEXT( "The panel is added to the root board" ), Panels.Num(), 3 ) )
        {
            TestTrue( TEXT( "The panel added from the graph is the only selected node" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey>( { PanelKey( Panels[2] ) } ) );
        }
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitSelectsNewInputValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.InputValueAddedFromGraphIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitSelectsNewInputValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );

        UInteractiveStoryboardBoardGraphSchema::AddInputValueNode( *Toolkit->GetFocusedGraph(), nullptr, FVector2f( -320.f, 48.f ), /* bSelectNewNode */ true );

        TestTrue( TEXT( "The input value added from the graph is the only selected node" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey>( { InputKey( TEXT( "Input" ) ) } ) );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitSelectsNewNodeFromPinTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.OutputValueAddedFromPinIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitSelectsNewNodeFromPinTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.B ) } );

        // The new node is linked to the pin it is dragged from: the graph is rebuilt before the node is selected
        UEdGraphPin* UnlinkedPin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        if( TestNotNull( TEXT( "The panel has an output pin without link" ), UnlinkedPin ) )
        {
            UInteractiveStoryboardBoardGraphSchema::AddOutputValueNode( *Toolkit->GetFocusedGraph(), UnlinkedPin, FVector2f( 900.f, 0.f ), /* bSelectNewNode */ true );

            TestTrue( TEXT( "The output value added from a pin is the only selected node" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey>( { OutputKey( TEXT( "Output" ) ) } ) );
        }
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitKeepsSelectionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.NodeAddedWithoutSelectionKeepsSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitKeepsSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );

        UInteractiveStoryboardBoardGraphSchema::AddInputValueNode( *Toolkit->GetFocusedGraph(), nullptr, FVector2f( -320.f, 48.f ), /* bSelectNewNode */ false );

        TestTrue( TEXT( "The selection is unchanged" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey>( { PanelKey( Boards.A ) } ) );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitIgnoresOtherGraphTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.NodeAddedToUnfocusedGraphKeepsSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitIgnoresOtherGraphTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // The graph of the root board is kept by the editor while the board played by A is focused
        UInteractiveStoryboardBoardGraph* RootGraph = Toolkit->GetFocusedGraph();
        if( TestNotNull( TEXT( "The editor shows the graph of the root board" ), RootGraph ) && TestTrue( TEXT( "The board played by a panel is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) ) )
        {
            Toolkit->GetViewModel()->SetSelectedNodes( { InputKey( TEXT( "In" ) ) } );

            UInteractiveStoryboardBoardGraphSchema::AddInputValueNode( *RootGraph, nullptr, FVector2f( -320.f, 48.f ), /* bSelectNewNode */ true );

            TestTrue( TEXT( "The selection of the focused board is unchanged" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey>( { InputKey( TEXT( "In" ) ) } ) );
        }
    }

    Boards.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
