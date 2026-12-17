// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the board editor on board assets saved on disk: what is
// found again in a board loaded from its file, in its editor opened
// from the asset, and in a copy of the asset.
//
// Like the tests of the saves (see InteractiveStoryboardBoardEditorAssets_Save_Tests.cpp),
// these tests create real assets, in a folder of their own (see
// FTestBoardAssets): their names start with Assets.

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Toolkits/AssetEditorToolkit.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorAssetTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * Move nodes of the root board in the graph of its editor, which
 * must focus the root board, like the commands of the graph editor do:
 * - the node of the panel A to (137, -245)
 * - the node of the input value Start to (-410, 55)
 * - the node of the output value End to (905, 330)
 *
 * The node of the panel B is not moved.
 *
 * @return  False if a node is not found.
 */
inline bool
MoveNodesOfRootBoard( const FInteractiveStoryboardBoardEditorToolkit& Toolkit, const FTestBoardAssets& Boards )
{
    const UInteractiveStoryboardBoardGraphSchema* Schema = GetDefault<UInteractiveStoryboardBoardGraphSchema>();
    const UInteractiveStoryboardBoardGraph* RootGraph = Toolkit.GetFocusedGraph();
    if( !RootGraph )
        return false;

    // The graph may create its nodes again after each move: each node is searched just before its move
    UEdGraphNode* NodeOfA = RootGraph->FindPanelNode( Boards.A );
    if( !NodeOfA )
        return false;
    Schema->SetNodePosition( NodeOfA, FVector2f( 137.f, -245.f ) );

    UEdGraphNode* NodeOfStart = RootGraph->FindInputValueNode( TEXT( "Start" ) );
    if( !NodeOfStart )
        return false;
    Schema->SetNodePosition( NodeOfStart, FVector2f( -410.f, 55.f ) );

    UEdGraphNode* NodeOfEnd = RootGraph->FindOutputValueNode( TEXT( "End" ) );
    if( !NodeOfEnd )
        return false;
    Schema->SetNodePosition( NodeOfEnd, FVector2f( 905.f, 330.f ) );

    return true;
}

/**
 * Open the editor of a board asset like a double click on the asset
 * in the Content Browser does: the editor is chosen by the editor of
 * Unreal from the class of the asset.
 *
 * @return  The editor opened on the board, whatever its kind, or null if no editor is opened.
 */
inline IAssetEditorInstance*
OpenEditorOfBoardAsset( UInteractiveStoryboardBoard* Board )
{
    UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem();
    if( !AssetEditorSubsystem || !Board || !AssetEditorSubsystem->OpenEditorForAsset( Board ) )
        return nullptr;

    return AssetEditorSubsystem->FindEditorForAsset( Board, /* bFocusIfOpen */ false );
}

/** Return the number of board assets in the folder of the assets of a test, saved or not. */
inline int32
CountBoardAssets( const FTestBoardAssets& Boards )
{
    TArray<FAssetData> Assets;
    IAssetRegistry::GetChecked().GetAssetsByPath( FName( *Boards.Sandbox.Folder() ), Assets, /* bRecursive */ true );

    int32 BoardCount = 0;
    for( const FAssetData& Asset : Assets )
    {
        if( Asset.AssetClassPath == UInteractiveStoryboardBoard::StaticClass()->GetClassPathName() )
        {
            BoardCount++;
        }
    }

    return BoardCount;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsPanelNodePositionSavedByEditorIsLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.PanelNodePositionSavedByEditorIsLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsPanelNodePositionSavedByEditorIsLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestFalse( TEXT( "The node of the panel is not placed before its move" ), Boards.A->GetEditorNodePosition().IsSet() );
        TestTrue( TEXT( "The nodes are moved" ), MoveNodesOfRootBoard( *Toolkit, Boards ) );
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        if( TestNotNull( TEXT( "The root board is loaded again from its file" ), Boards.Reload( Boards.Root ) ) && TestNotNull( TEXT( "The loaded board has its first panel" ), Boards.A ) )
        {
            TestTrue( TEXT( "The panel loaded from the file has the position of its node" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 137, -245 ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsInputValueNodePositionSavedByEditorIsLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.InputValueNodePositionSavedByEditorIsLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsInputValueNodePositionSavedByEditorIsLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestFalse( TEXT( "The node of the input value is not placed before its move" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ).IsSet() );
        TestTrue( TEXT( "The nodes are moved" ), MoveNodesOfRootBoard( *Toolkit, Boards ) );
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        const UInteractiveStoryboardBoard* ReloadedRoot = Boards.Reload( Boards.Root );

        if( TestNotNull( TEXT( "The root board is loaded again from its file" ), ReloadedRoot ) )
        {
            TestTrue( TEXT( "The board loaded from the file has the position of the node of its input value" ), ReloadedRoot->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -410, 55 ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsOutputValueNodePositionSavedByEditorIsLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.OutputValueNodePositionSavedByEditorIsLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsOutputValueNodePositionSavedByEditorIsLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestFalse( TEXT( "The node of the output value is not placed before its move" ), Boards.Root->GetOutputValueNodePosition( TEXT( "End" ) ).IsSet() );
        TestTrue( TEXT( "The nodes are moved" ), MoveNodesOfRootBoard( *Toolkit, Boards ) );
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        const UInteractiveStoryboardBoard* ReloadedRoot = Boards.Reload( Boards.Root );

        if( TestNotNull( TEXT( "The root board is loaded again from its file" ), ReloadedRoot ) )
        {
            TestTrue( TEXT( "The board loaded from the file has the position of the node of its output value" ), ReloadedRoot->GetOutputValueNodePosition( TEXT( "End" ) ) == TOptional<FIntPoint>( FIntPoint( 905, 330 ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsGraphOfBoardLoadedAgainHasSavedNodePositionsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.GraphOfBoardLoadedAgainHasSavedNodePositions", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsGraphOfBoardLoadedAgainHasSavedNodePositionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The nodes are moved" ), MoveNodesOfRootBoard( *Toolkit, Boards ) );
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );
        // Without it, the editor would open again on the board in memory, whose nodes are where they were just moved
        const bool bIsReloaded = TestNotNull( TEXT( "The root board is loaded again from its file" ), Boards.Reload( Boards.Root ) );

        FInteractiveStoryboardBoardEditorToolkit* ReopenedToolkit = bIsReloaded ? OpenTestBoardEditor( Boards.Root ) : nullptr;

        const UInteractiveStoryboardBoardGraph* RootGraph = ReopenedToolkit ? ReopenedToolkit->GetFocusedGraph() : nullptr;
        if( bIsReloaded && TestNotNull( TEXT( "The board editor opens again on the board loaded from its file" ), RootGraph ) )
        {
            const UEdGraphNode* NodeOfA = RootGraph->FindPanelNode( Boards.A );
            const UEdGraphNode* NodeOfStart = RootGraph->FindInputValueNode( TEXT( "Start" ) );
            const UEdGraphNode* NodeOfEnd = RootGraph->FindOutputValueNode( TEXT( "End" ) );
            if( TestNotNull( TEXT( "The panel has its node" ), NodeOfA ) && TestNotNull( TEXT( "The input value has its node" ), NodeOfStart ) && TestNotNull( TEXT( "The output value has its node" ), NodeOfEnd ) )
            {
                TestEqual( TEXT( "The node of the panel is where it was saved, in X" ), NodeOfA->NodePosX, 137 );
                TestEqual( TEXT( "The node of the panel is where it was saved, in Y" ), NodeOfA->NodePosY, -245 );
                TestEqual( TEXT( "The node of the input value is where it was saved, in X" ), NodeOfStart->NodePosX, -410 );
                TestEqual( TEXT( "The node of the input value is where it was saved, in Y" ), NodeOfStart->NodePosY, 55 );
                TestEqual( TEXT( "The node of the output value is where it was saved, in X" ), NodeOfEnd->NodePosX, 905 );
                TestEqual( TEXT( "The node of the output value is where it was saved, in Y" ), NodeOfEnd->NodePosY, 330 );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsNodeNeverPlacedIsNotPlacedInBoardLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.NodeNeverPlacedIsNotPlacedInBoardLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsNodeNeverPlacedIsNotPlacedInBoardLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // The node of the panel B is laid out by the graph, and is the only node which is not moved
        TestTrue( TEXT( "The other nodes are moved" ), MoveNodesOfRootBoard( *Toolkit, Boards ) );
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        if( TestNotNull( TEXT( "The root board is loaded again from its file" ), Boards.Reload( Boards.Root ) ) && TestNotNull( TEXT( "The loaded board has its second panel" ), Boards.B ) )
        {
            TestFalse( TEXT( "The panel whose node was never moved has no position of node" ), Boards.B->GetEditorNodePosition().IsSet() );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsValuesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.BoardLoadedAgainKeepsValues", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsValuesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Boards.Root, TEXT( "Restart" ), FIntPoint( 0, 0 ) );
    FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Root, TEXT( "Abort" ), FIntPoint( 0, 0 ) );
    TestTrue( TEXT( "The boards are saved" ), Boards.Save() );

    const UInteractiveStoryboardBoard* ReloadedRoot = Boards.Reload( Boards.Root );

    if( TestNotNull( TEXT( "The root board is loaded again from its file" ), ReloadedRoot ) )
    {
        TestTrue( TEXT( "The board loaded from its file has its input values, in order" ), ReloadedRoot->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Restart" ) } );
        TestTrue( TEXT( "The board loaded from its file has its output values, in order" ), ReloadedRoot->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Abort" ) } );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsPanelsInOrderWithTheirIdsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.BoardLoadedAgainKeepsPanelsInOrderWithTheirIds", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsPanelsInOrderWithTheirIdsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    const FGuid IdOfA = Boards.A->GetId();
    const FGuid IdOfB = Boards.B->GetId();
    TestTrue( TEXT( "The panels have ids before the load" ), IdOfA.IsValid() && IdOfB.IsValid() && IdOfA != IdOfB );

    const UInteractiveStoryboardBoard* ReloadedRoot = Boards.Reload( Boards.Root );

    if( TestNotNull( TEXT( "The root board is loaded again from its file" ), ReloadedRoot ) )
    {
        const TArray<UInteractiveStoryboardPanel*> Panels = ReloadedRoot->GetPanels();
        if( TestEqual( TEXT( "The board loaded from its file has its two panels" ), Panels.Num(), 2 ) && TestNotNull( TEXT( "The first panel is loaded" ), Panels[0] ) && TestNotNull( TEXT( "The second panel is loaded" ), Panels[1] ) )
        {
            TestTrue( TEXT( "The first panel has the id of the first saved panel" ), Panels[0]->GetId() == IdOfA );
            TestTrue( TEXT( "The second panel has the id of the second saved panel" ), Panels[1]->GetId() == IdOfB );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsPanelLabelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.BoardLoadedAgainKeepsPanelLabel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsPanelLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    TestTrue( TEXT( "The panel is renamed" ), FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) ) );
    TestTrue( TEXT( "The boards are saved" ), Boards.Save() );

    if( TestNotNull( TEXT( "The root board is loaded again from its file" ), Boards.Reload( Boards.Root ) ) && TestNotNull( TEXT( "The loaded board has its first panel" ), Boards.A ) )
    {
        TestEqual( TEXT( "The panel loaded from the file has its name" ), Boards.A->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsLinksOfItsPanelsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.BoardLoadedAgainKeepsLinksOfItsPanels", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsBoardLoadedAgainKeepsLinksOfItsPanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    const UInteractiveStoryboardBoard* ReloadedRoot = Boards.Reload( Boards.Root );

    if( TestNotNull( TEXT( "The root board is loaded again from its file" ), ReloadedRoot ) && TestNotNull( TEXT( "The loaded board has its first panel" ), Boards.A ) && TestNotNull( TEXT( "The loaded board has its second panel" ), Boards.B ) )
    {
        // The links are searched with the panels loaded from the file
        TestEqual( TEXT( "The board loaded from its file has its four links" ), ReloadedRoot->GetLinks().Num(), 4 );
        TestTrue( TEXT( "The link from the input value to the first panel is loaded" ), Boards.HasLink( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
        TestTrue( TEXT( "The link between the panels is loaded" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
        TestTrue( TEXT( "The link from the first panel to the output value is loaded" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        TestTrue( TEXT( "The link from the second panel to the output value is loaded" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsBoardPanelsOfBoardLoadedAgainPlaySubBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.BoardPanelsOfBoardLoadedAgainPlaySubBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsBoardPanelsOfBoardLoadedAgainPlaySubBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    // Never used after the reload: only compared with the panels loaded again
    const UObject* ReplacedA = Boards.A;

    // Without it, the panels would be the panels in memory, which play the sub-board since they are created
    const bool bIsReloaded = TestNotNull( TEXT( "The root board is loaded again from its file" ), Boards.Reload( Boards.Root ) ) && TestTrue( TEXT( "The panels are loaded again: the first one is a new object" ), Boards.A != ReplacedA );

    if( bIsReloaded && TestNotNull( TEXT( "The loaded board has its first board panel" ), Boards.A ) && TestNotNull( TEXT( "The loaded board has its second board panel" ), Boards.B ) )
    {
        TestTrue( TEXT( "The first panel loaded from the file plays the sub-board asset" ), Boards.A->GetBoard() == Boards.Sub );
        TestTrue( TEXT( "The second panel loaded from the file plays the sub-board asset" ), Boards.B->GetBoard() == Boards.Sub );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsLoadingRootBoardLoadsItsSubBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.LoadingRootBoardLoadsItsSubBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsLoadingRootBoardLoadsItsSubBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    if( TestTrue( TEXT( "The boards are unloaded" ), Boards.Unload() ) )
    {
        TestFalse( TEXT( "The sub-board is not in memory before the load" ), Boards.IsSubLoaded() );

        Boards.LoadRoot();

        if( TestNotNull( TEXT( "The root board is loaded by its path" ), Boards.Root ) && TestNotNull( TEXT( "The loaded board has its first board panel" ), Boards.A ) )
        {
            TestTrue( TEXT( "The sub-board is loaded with the root board" ), Boards.IsSubLoaded() );
            TestNotNull( TEXT( "The panel of the loaded root board plays a board" ), Boards.A->GetBoard() );
            TestTrue( TEXT( "The panel of the loaded root board plays the loaded sub-board" ), Boards.A->GetBoard() == Boards.Sub );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsOpeningLoadedBoardAssetOpensBoardEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.OpeningLoadedBoardAssetOpensBoardEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsOpeningLoadedBoardAssetOpensBoardEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    if( TestTrue( TEXT( "The boards are unloaded" ), Boards.Unload() ) && TestNotNull( TEXT( "The root board is loaded by its path" ), Boards.LoadRoot() ) )
    {
        IAssetEditorInstance* AssetEditor = OpenEditorOfBoardAsset( Boards.Root );

        if( TestNotNull( TEXT( "An editor opens on the board asset" ), AssetEditor ) )
        {
            TestEqual( TEXT( "The editor opened on the board asset is the board editor" ), AssetEditor->GetEditorName(), FName( TEXT( "InteractiveStoryboardBoardEditor" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsEditorOfOpenedBoardAssetShowsNodesOfLoadedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.EditorOfOpenedBoardAssetShowsNodesOfLoadedBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsEditorOfOpenedBoardAssetShowsNodesOfLoadedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    if( TestTrue( TEXT( "The boards are unloaded" ), Boards.Unload() ) && TestNotNull( TEXT( "The root board is loaded by its path" ), Boards.LoadRoot() ) )
    {
        const bool bIsEditorOpened = TestNotNull( TEXT( "An editor opens on the board asset" ), OpenEditorOfBoardAsset( Boards.Root ) );

        const FInteractiveStoryboardBoardEditorToolkit* Toolkit = bIsEditorOpened ? FindTestBoardEditor( Boards.Root ) : nullptr;
        if( bIsEditorOpened && TestNotNull( TEXT( "The editor is the board editor" ), Toolkit ) )
        {
            const UInteractiveStoryboardBoardGraph* RootGraph = Toolkit->GetFocusedGraph();
            if( TestNotNull( TEXT( "The editor shows a graph" ), RootGraph ) )
            {
                TestTrue( TEXT( "The graph is the graph of the loaded board" ), RootGraph->GetBoard() == Boards.Root );
                TestEqual( TEXT( "The graph has the four nodes of the loaded board" ), RootGraph->Nodes.Num(), 4 );
                TestNotNull( TEXT( "The graph has the node of the input value" ), RootGraph->FindInputValueNode( TEXT( "Start" ) ) );
                TestNotNull( TEXT( "The graph has the node of the output value" ), RootGraph->FindOutputValueNode( TEXT( "End" ) ) );
                TestNotNull( TEXT( "The graph has the node of the first panel" ), RootGraph->FindPanelNode( Boards.A ) );
                TestNotNull( TEXT( "The graph has the node of the second panel" ), RootGraph->FindPanelNode( Boards.B ) );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasItsValuesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CopyOfRootBoardHasItsValues", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasItsValuesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    const UInteractiveStoryboardBoard* Copy = Boards.DuplicateRoot();

    if( TestNotNull( TEXT( "The root board is copied" ), Copy ) )
    {
        TestTrue( TEXT( "The copy is another board" ), Copy != Boards.Root );
        TestTrue( TEXT( "The copy has the input values of the root board" ), Copy->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        TestTrue( TEXT( "The copy has the output values of the root board" ), Copy->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardOwnsItsPanelsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CopyOfRootBoardOwnsItsPanels", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardOwnsItsPanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    const UInteractiveStoryboardBoard* Copy = Boards.DuplicateRoot();

    if( TestNotNull( TEXT( "The root board is copied" ), Copy ) )
    {
        const TArray<UInteractiveStoryboardPanel*> Panels = Copy->GetPanels();
        if( TestEqual( TEXT( "The copy has two panels" ), Panels.Num(), 2 ) && TestNotNull( TEXT( "The copy has its first panel" ), Panels[0] ) && TestNotNull( TEXT( "The copy has its second panel" ), Panels[1] ) )
        {
            TestTrue( TEXT( "The first panel of the copy is not a panel of the root board" ), Panels[0] != Boards.A && Panels[0] != Boards.B );
            TestTrue( TEXT( "The second panel of the copy is not a panel of the root board" ), Panels[1] != Boards.A && Panels[1] != Boards.B );
            TestTrue( TEXT( "The first panel of the copy is owned by the copy" ), Panels[0]->GetOuter() == Copy );
            TestTrue( TEXT( "The second panel of the copy is owned by the copy" ), Panels[1]->GetOuter() == Copy );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasItsPanelLabelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CopyOfRootBoardHasItsPanelLabel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasItsPanelLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    TestTrue( TEXT( "The panel is renamed" ), FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) ) );
    TestTrue( TEXT( "The boards are saved" ), Boards.Save() );

    const UInteractiveStoryboardBoard* Copy = Boards.DuplicateRoot();

    if( TestNotNull( TEXT( "The root board is copied" ), Copy ) )
    {
        const TArray<UInteractiveStoryboardPanel*> Panels = Copy->GetPanels();
        if( TestEqual( TEXT( "The copy has two panels" ), Panels.Num(), 2 ) && TestNotNull( TEXT( "The copy has its first panel" ), Panels[0] ) )
        {
            TestEqual( TEXT( "The first panel of the copy has the name of the first panel of the root board" ), Panels[0]->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasLinksOfItsPanelsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CopyOfRootBoardHasLinksOfItsPanels", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasLinksOfItsPanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    const UInteractiveStoryboardBoard* Copy = Boards.DuplicateRoot();

    if( TestNotNull( TEXT( "The root board is copied" ), Copy ) )
    {
        const TArray<UInteractiveStoryboardPanel*> Panels = Copy->GetPanels();
        if( TestEqual( TEXT( "The copy has two panels" ), Panels.Num(), 2 ) && TestNotNull( TEXT( "The copy has its first panel" ), Panels[0] ) && TestNotNull( TEXT( "The copy has its second panel" ), Panels[1] ) )
        {
            // The links are followed from the panels of the copy
            TestEqual( TEXT( "The copy has four links" ), Copy->GetLinks().Num(), 4 );
            TestTrue( TEXT( "The input value of the copy goes to its first panel" ), Copy->ResolveLink( BoardValue( TEXT( "Start" ) ) ) == PanelValue( Panels[0], TEXT( "In" ) ) );
            TestTrue( TEXT( "The first panel of the copy goes to its second panel" ), Copy->ResolveLink( PanelValue( Panels[0], TEXT( "OutA" ) ) ) == PanelValue( Panels[1], TEXT( "In" ) ) );
            TestTrue( TEXT( "The first panel of the copy goes to its output value" ), Copy->ResolveLink( PanelValue( Panels[0], TEXT( "OutB" ) ) ) == BoardValue( TEXT( "End" ) ) );
            TestTrue( TEXT( "The second panel of the copy goes to its output value" ), Copy->ResolveLink( PanelValue( Panels[1], TEXT( "OutA" ) ) ) == BoardValue( TEXT( "End" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasItsNodePositionsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CopyOfRootBoardHasItsNodePositions", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardHasItsNodePositionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( *Boards.Root, Boards.A, FIntPoint( 137, -245 ) );
    FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( *Boards.Root, TEXT( "Start" ), FIntPoint( -410, 55 ) );
    FInteractiveStoryboardBoardEditorOperations::SetOutputValueNodePosition( *Boards.Root, TEXT( "End" ), FIntPoint( 905, 330 ) );
    TestTrue( TEXT( "The boards are saved" ), Boards.Save() );

    const UInteractiveStoryboardBoard* Copy = Boards.DuplicateRoot();

    if( TestNotNull( TEXT( "The root board is copied" ), Copy ) )
    {
        const TArray<UInteractiveStoryboardPanel*> Panels = Copy->GetPanels();
        if( TestEqual( TEXT( "The copy has two panels" ), Panels.Num(), 2 ) && TestNotNull( TEXT( "The copy has its first panel" ), Panels[0] ) && TestNotNull( TEXT( "The copy has its second panel" ), Panels[1] ) )
        {
            TestTrue( TEXT( "The node of the first panel of the copy has the position of the copied one" ), Panels[0]->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 137, -245 ) ) );
            TestFalse( TEXT( "The node of the second panel of the copy is not placed, like the copied one" ), Panels[1]->GetEditorNodePosition().IsSet() );
        }
        TestTrue( TEXT( "The node of the input value of the copy has the position of the copied one" ), Copy->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -410, 55 ) ) );
        TestTrue( TEXT( "The node of the output value of the copy has the position of the copied one" ), Copy->GetOutputValueNodePosition( TEXT( "End" ) ) == TOptional<FIntPoint>( FIntPoint( 905, 330 ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardPlaysSameSubBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CopyOfRootBoardPlaysSameSubBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCopyOfRootBoardPlaysSameSubBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    TestEqual( TEXT( "The boards are the only board assets of the test before the copy" ), CountBoardAssets( Boards ), 2 );

    const UInteractiveStoryboardBoard* Copy = Boards.DuplicateRoot();

    if( TestNotNull( TEXT( "The root board is copied" ), Copy ) )
    {
        const TArray<UInteractiveStoryboardPanel*> Panels = Copy->GetPanels();
        const UInteractiveStoryboardBoardPanel* CopyOfA = Panels.IsValidIndex( 0 ) ? Cast<UInteractiveStoryboardBoardPanel>( Panels[0] ) : nullptr;
        const UInteractiveStoryboardBoardPanel* CopyOfB = Panels.IsValidIndex( 1 ) ? Cast<UInteractiveStoryboardBoardPanel>( Panels[1] ) : nullptr;
        if( TestNotNull( TEXT( "The first panel of the copy is a board panel" ), CopyOfA ) && TestNotNull( TEXT( "The second panel of the copy is a board panel" ), CopyOfB ) )
        {
            TestTrue( TEXT( "The first panel of the copy plays the sub-board asset" ), CopyOfA->GetBoard() == Boards.Sub );
            TestTrue( TEXT( "The second panel of the copy plays the sub-board asset" ), CopyOfB->GetBoard() == Boards.Sub );
        }
        TestEqual( TEXT( "The copy is the only new board asset: the sub-board is not copied" ), CountBoardAssets( Boards ), 3 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsClosingEditorKeepsEditionOfModifiedVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ClosingEditorKeepsEditionOfModifiedVisitedBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsClosingEditorKeepsEditionOfModifiedVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The board entered and edited is modified before the editor is closed" ), IsModified( Boards.Sub ) );

        GetAssetEditorSubsystem()->CloseAllEditorsForAsset( Boards.Root );

        TestNull( TEXT( "The editor of the root board is closed" ), GetAssetEditorSubsystem()->FindEditorForAsset( Boards.Root, /* bFocusIfOpen */ false ) );
        TestTrue( TEXT( "The visited board is still modified, not saved, after the editor is closed" ), IsModified( Boards.Sub ) );
        TestTrue( TEXT( "The visited board still has the value added in the editor" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
