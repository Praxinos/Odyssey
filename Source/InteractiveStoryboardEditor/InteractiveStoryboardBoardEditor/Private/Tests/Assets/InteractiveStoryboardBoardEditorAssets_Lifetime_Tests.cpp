// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the board editor on board assets saved on disk: what the
// editor becomes when the assets of its boards change while it is
// opened. A board is opened in a second editor, deleted, loaded
// again from its file, or renamed.
//
// Like the tests of the saves (see InteractiveStoryboardBoardEditorAssets_Save_Tests.cpp),
// these tests create real assets, in a folder of their own (see
// FTestBoardAssets): their names start with Assets.
//
// The tests of the names of the undo transactions on these assets are
// here too: their names start with Assets.Undo.
//
// The editor of Unreal closes a board editor by itself in some of
// these cases: a test never uses a board editor after an asset is
// deleted or loaded again, it searches the editor of the board again
// (see FindTestBoardEditor()).

#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Subsystems/AssetEditorSubsystem.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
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

/** Return true if an asset editor is opened on an object; the object is never used, and may be destroyed. */
inline bool
IsEditedObject( const UObject* Object )
{
    UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem();
    return AssetEditorSubsystem && AssetEditorSubsystem->GetAllEditedAssets().Contains( Object );
}

/** Return the number of pins of the node of a panel in a graph, or -1 if the panel has no node. */
inline int32
GetPanelPinCount( const UInteractiveStoryboardBoardGraph* Graph, const UInteractiveStoryboardPanel* Panel )
{
    const UEdGraphNode* Node = Graph ? Graph->FindPanelNode( Panel ) : nullptr;
    return Node ? Node->Pins.Num() : -1;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsVisitedSubBoardOpensInItsOwnEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.VisitedSubBoardOpensInItsOwnEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsVisitedSubBoardOpensInItsOwnEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* RootToolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens on the root board" ), RootToolkit ) )
    {
        TestTrue( TEXT( "The sub-board is visited in the editor of the root board" ), RootToolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        FInteractiveStoryboardBoardEditorToolkit* SubToolkit = OpenTestBoardEditor( Boards.Sub );

        TestNotNull( TEXT( "The visited sub-board opens in its own editor" ), SubToolkit );
        TestTrue( TEXT( "The editor of the sub-board is not the editor of the root board" ), SubToolkit != RootToolkit );
        TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == RootToolkit );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsEditionInOwnEditorOfSubBoardShowsInGraphOfRootEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.EditionInOwnEditorOfSubBoardShowsInGraphOfRootEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsEditionInOwnEditorOfSubBoardShowsInGraphOfRootEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* RootToolkit = OpenTestBoardEditor( Boards.Root );
    FInteractiveStoryboardBoardEditorToolkit* SubToolkit = OpenTestBoardEditor( Boards.Sub );
    if( TestNotNull( TEXT( "The board editor opens on the root board" ), RootToolkit ) && TestNotNull( TEXT( "The board editor opens on the sub-board" ), SubToolkit ) )
    {
        RootToolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        TestNull( TEXT( "The graph of the sub-board in the editor of the root board has no node Input before the edition" ), RootToolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );

        SubToolkit->AddInputValue();

        TestTrue( TEXT( "The value is added to the sub-board by its own editor" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        TestNotNull( TEXT( "The graph of the sub-board in the editor of the root board has a node for the value added in the other editor" ), RootToolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsEditionInOwnEditorOfSubBoardShowsInPinsOfItsPanelsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.EditionInOwnEditorOfSubBoardShowsInPinsOfItsPanels", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsEditionInOwnEditorOfSubBoardShowsInPinsOfItsPanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* RootToolkit = OpenTestBoardEditor( Boards.Root );
    FInteractiveStoryboardBoardEditorToolkit* SubToolkit = OpenTestBoardEditor( Boards.Sub );
    if( TestNotNull( TEXT( "The board editor opens on the root board" ), RootToolkit ) && TestNotNull( TEXT( "The board editor opens on the sub-board" ), SubToolkit ) )
    {
        TestNull( TEXT( "The panel A has no pin Input before the edition" ), RootToolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "Input" ) ), /* bIsSource */ false ) );

        SubToolkit->AddInputValue();

        TestNotNull( TEXT( "The panel A has a pin for the value added to its board in the other editor" ), RootToolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "Input" ) ), /* bIsSource */ false ) );
        TestNotNull( TEXT( "The panel B has a pin for the value added to its board in the other editor" ), RootToolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "Input" ) ), /* bIsSource */ false ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveInOwnEditorOfSubBoardLeavesItUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveInOwnEditorOfSubBoardLeavesItUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveInOwnEditorOfSubBoardLeavesItUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* RootToolkit = OpenTestBoardEditor( Boards.Root );
    FInteractiveStoryboardBoardEditorToolkit* SubToolkit = OpenTestBoardEditor( Boards.Sub );
    if( TestNotNull( TEXT( "The board editor opens on the root board" ), RootToolkit ) && TestNotNull( TEXT( "The board editor opens on the sub-board" ), SubToolkit ) )
    {
        RootToolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        SubToolkit->AddInputValue();
        TestTrue( TEXT( "The sub-board is modified by its own editor before the save" ), IsModified( Boards.Sub ) );

        TestTrue( TEXT( "The Save command of the editor of the sub-board is executed" ), ExecuteSaveCommand( *SubToolkit ) );

        TestFalse( TEXT( "The sub-board is not modified anymore after the save in its own editor" ), IsModified( Boards.Sub ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveInOwnEditorOfSubBoardRemovesStarInPathOfRootEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveInOwnEditorOfSubBoardRemovesStarInPathOfRootEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveInOwnEditorOfSubBoardRemovesStarInPathOfRootEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* RootToolkit = OpenTestBoardEditor( Boards.Root );
    FInteractiveStoryboardBoardEditorToolkit* SubToolkit = OpenTestBoardEditor( Boards.Sub );
    if( TestNotNull( TEXT( "The board editor opens on the root board" ), RootToolkit ) && TestNotNull( TEXT( "The board editor opens on the sub-board" ), SubToolkit ) )
    {
        RootToolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        SubToolkit->AddInputValue();
        TestEqual( TEXT( "A star follows the name of the board modified in the other editor" ), RootToolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );

        TestTrue( TEXT( "The Save command of the editor of the sub-board is executed" ), ExecuteSaveCommand( *SubToolkit ) );

        TestEqual( TEXT( "No star follows the name of the board saved in the other editor" ), RootToolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsDeletingEnteredSubBoardClosesEditorOfRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.DeletingEnteredSubBoardClosesEditorOfRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsDeletingEnteredSubBoardClosesEditorOfRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The sub-board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        // The editor of Unreal closes the editors of the assets using a deleted asset: the board editor is destroyed
        TestTrue( TEXT( "The sub-board is deleted" ), Boards.Delete( Boards.Sub ) );

        TestNull( TEXT( "The editor of the root board is closed: it does not show a deleted board" ), GetAssetEditorSubsystem()->FindEditorForAsset( Boards.Root, /* bFocusIfOpen */ false ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsDeletingSubBoardVisitedEarlierClosesEditorOfRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.DeletingSubBoardVisitedEarlierClosesEditorOfRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsDeletingSubBoardVisitedEarlierClosesEditorOfRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The sub-board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );
        TestTrue( TEXT( "The sub-board is left" ), Toolkit->GetViewModel()->FocusDepth( 0 ) );

        // The editor of Unreal closes the editors of the assets using a deleted asset: the board editor is destroyed
        TestTrue( TEXT( "The sub-board is deleted" ), Boards.Delete( Boards.Sub ) );

        TestNull( TEXT( "The editor of the root board is closed: it keeps no graph of a deleted board" ), GetAssetEditorSubsystem()->FindEditorForAsset( Boards.Root, /* bFocusIfOpen */ false ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsDeletingSubBoardLeavesItsPanelsWithoutBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.DeletingSubBoardLeavesItsPanelsWithoutBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsDeletingSubBoardLeavesItsPanelsWithoutBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        TestTrue( TEXT( "The panel A plays the sub-board before it is deleted" ), Boards.A->GetBoard() == Boards.Sub );

        TestTrue( TEXT( "The sub-board is deleted" ), Boards.Delete( Boards.Sub ) );

        TestNull( TEXT( "The panel A plays no board anymore" ), Boards.A->GetBoard() );
        TestNull( TEXT( "The panel B plays no board anymore" ), Boards.B->GetBoard() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsDeletingSubBoardModifiesRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.DeletingSubBoardModifiesRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsDeletingSubBoardModifiesRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        TestFalse( TEXT( "The saved root board is not modified before the sub-board is deleted" ), IsModified( Boards.Root ) );

        TestTrue( TEXT( "The sub-board is deleted" ), Boards.Delete( Boards.Sub ) );

        TestTrue( TEXT( "The root board is modified: its panels play no board anymore" ), IsModified( Boards.Root ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsPanelsOfDeletedSubBoardHaveNoPinsInEditorOpenedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.PanelsOfDeletedSubBoardHaveNoPinsInEditorOpenedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsPanelsOfDeletedSubBoardHaveNoPinsInEditorOpenedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestEqual( TEXT( "The node of the panel A has the pins of the values of the sub-board before it is deleted" ), GetPanelPinCount( Toolkit->GetFocusedGraph(), Boards.A ), 3 );
        TestTrue( TEXT( "The sub-board is deleted" ), Boards.Delete( Boards.Sub ) );

        // The editor of the root board is closed by the deletion
        FInteractiveStoryboardBoardEditorToolkit* NewToolkit = OpenTestBoardEditor( Boards.Root );

        if( TestNotNull( TEXT( "The board editor opens again on the root board" ), NewToolkit ) )
        {
            TestEqual( TEXT( "The node of the panel A has no pins" ), GetPanelPinCount( NewToolkit->GetFocusedGraph(), Boards.A ), 0 );
            TestEqual( TEXT( "The node of the panel B has no pins" ), GetPanelPinCount( NewToolkit->GetFocusedGraph(), Boards.B ), 0 );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsPanelOfDeletedSubBoardIsNotEnteredInEditorOpenedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.PanelOfDeletedSubBoardIsNotEnteredInEditorOpenedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsPanelOfDeletedSubBoardIsNotEnteredInEditorOpenedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The panel A is entered before the sub-board is deleted" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );
        TestTrue( TEXT( "The sub-board is deleted" ), Boards.Delete( Boards.Sub ) );

        // The editor of the root board is closed by the deletion
        FInteractiveStoryboardBoardEditorToolkit* NewToolkit = OpenTestBoardEditor( Boards.Root );

        if( TestNotNull( TEXT( "The board editor opens again on the root board" ), NewToolkit ) )
        {
            TestFalse( TEXT( "The panel A, which plays no board anymore, is not entered" ), NewToolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );
            TestTrue( TEXT( "The root board stays focused" ), NewToolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsDeletingRootBoardClosesItsEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.DeletingRootBoardClosesItsEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsDeletingRootBoardClosesItsEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // Never used after the deletion: only compared with the edited assets
        const UObject* DeletedRoot = Boards.Root;
        TestTrue( TEXT( "The root board is edited before it is deleted" ), IsEditedObject( DeletedRoot ) );

        TestTrue( TEXT( "The root board is deleted" ), Boards.Delete( Boards.Root ) );

        TestFalse( TEXT( "The editor of the deleted root board is closed" ), IsEditedObject( DeletedRoot ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsReloadingRootBoardOpensEditorOnBoardLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ReloadingRootBoardOpensEditorOnBoardLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsReloadingRootBoardOpensEditorOnBoardLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // Never used after the reload: only compared with the board loaded again
        const UObject* ReplacedRoot = Boards.Root;

        // The editor of Unreal closes the editors of a reloaded asset, and opens them again on the new object
        UInteractiveStoryboardBoard* ReloadedRoot = Boards.ReloadWithOpenEditors( Boards.Root );

        if( TestNotNull( TEXT( "The root board is loaded again" ), ReloadedRoot ) )
        {
            TestTrue( TEXT( "The board loaded again is a new object" ), ReloadedRoot != ReplacedRoot );
            TestNotNull( TEXT( "A board editor is opened on the root board loaded again" ), FindTestBoardEditor( ReloadedRoot ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsReloadingRootBoardClosesEditorOfReplacedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ReloadingRootBoardClosesEditorOfReplacedBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsReloadingRootBoardClosesEditorOfReplacedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // Never used after the reload: only compared with the edited assets
        const UObject* ReplacedRoot = Boards.Root;
        TestTrue( TEXT( "The root board is edited before it is loaded again" ), IsEditedObject( ReplacedRoot ) );

        TestNotNull( TEXT( "The root board is loaded again" ), Boards.ReloadWithOpenEditors( Boards.Root ) );

        TestFalse( TEXT( "No editor stays opened on the replaced root board" ), IsEditedObject( ReplacedRoot ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsEditorOfRootBoardLoadedAgainShowsContentOfItsFileTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.EditorOfRootBoardLoadedAgainShowsContentOfItsFile", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsEditorOfRootBoardLoadedAgainShowsContentOfItsFileTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // An edition which is not saved: it is not in the file
        Toolkit->AddInputValue();
        TestNotNull( TEXT( "The graph has a node for the added value before the reload" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );

        UInteractiveStoryboardBoard* ReloadedRoot = Boards.ReloadWithOpenEditors( Boards.Root );

        FInteractiveStoryboardBoardEditorToolkit* NewToolkit = FindTestBoardEditor( ReloadedRoot );
        if( TestNotNull( TEXT( "A board editor is opened on the root board loaded again" ), NewToolkit ) && TestNotNull( TEXT( "The editor shows a graph" ), NewToolkit->GetFocusedGraph() ) )
        {
            TestNotNull( TEXT( "The graph has the node of the value Start of the file" ), NewToolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Start" ) ) );
            TestNull( TEXT( "The graph has no node for the value which was not saved" ), NewToolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsReloadingEnteredSubBoardKeepsEditorOfRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ReloadingEnteredSubBoardKeepsEditorOfRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsReloadingEnteredSubBoardKeepsEditorOfRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The sub-board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestNotNull( TEXT( "The sub-board is loaded again" ), Boards.ReloadWithOpenEditors( Boards.Sub ) );

        // The sub-board is not registered as edited by the editor of the root board: the editor of Unreal does not close it
        TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsReloadingEnteredSubBoardFocusesRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ReloadingEnteredSubBoardFocusesRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsReloadingEnteredSubBoardFocusesRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The sub-board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestNotNull( TEXT( "The sub-board is loaded again" ), Boards.ReloadWithOpenEditors( Boards.Sub ) );

        if( TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit ) )
        {
            // The entered board is replaced by a new object: the editor leaves it, like a board not played anymore by its panel
            TestTrue( TEXT( "The root board is focused: the editor does not focus the replaced board" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
            TestEqual( TEXT( "No board is entered anymore" ), Toolkit->GetViewModel()->GetFocusDepth(), 0 );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsPanelEntersSubBoardLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.PanelEntersSubBoardLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsPanelEntersSubBoardLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        // Never used after the reload: only compared with the board loaded again
        const UObject* ReplacedSub = Boards.Sub;
        UInteractiveStoryboardBoard* ReloadedSub = Boards.ReloadWithOpenEditors( Boards.Sub );
        TestTrue( TEXT( "The sub-board loaded again is a new object" ), ReloadedSub && ReloadedSub != ReplacedSub );

        if( TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit ) )
        {
            TestTrue( TEXT( "The panel A is entered again" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

            TestTrue( TEXT( "The sub-board loaded again is focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == ReloadedSub );
            TestTrue( TEXT( "The graph shown is the graph of the sub-board loaded again" ), Toolkit->GetFocusedGraph() && Toolkit->GetFocusedGraph()->GetBoard() == ReloadedSub );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsPathHasNewNameOfRenamedRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.PathHasNewNameOfRenamedRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsPathHasNewNameOfRenamedRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The root board is renamed" ), Boards.Rename( Boards.Root, TEXT( "BRD_RenamedRoot" ) ) );

        // The editor of Unreal keeps the editors of a renamed asset, and saves the asset: no star follows its name
        if( TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit ) )
        {
            TestEqual( TEXT( "The path shows the new name of the root board" ), Toolkit->GetCrumbText( 0 ).ToString(), FString( TEXT( "BRD_RenamedRoot" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoTransactionNamesRenamedRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoTransactionNamesRenamedRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoTransactionNamesRenamedRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The root board is renamed" ), Boards.Rename( Boards.Root, TEXT( "BRD_RootWithNewName" ) ) );

        if( TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit ) )
        {
            Toolkit->AddInputValue();

            TestEqual( TEXT( "The transaction tells the new name of the root board" ), GetLastTestTransactionName(), FString( TEXT( "Add Input Value in BRD_RootWithNewName" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsRenamingEnteredSubBoardKeepsFocusTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.RenamingEnteredSubBoardKeepsFocus", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsRenamingEnteredSubBoardKeepsFocusTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The sub-board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestTrue( TEXT( "The sub-board is renamed" ), Boards.Rename( Boards.Sub, TEXT( "BRD_RenamedSub" ) ) );

        if( TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit ) )
        {
            TestTrue( TEXT( "The renamed sub-board stays focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
            TestEqual( TEXT( "The sub-board stays entered from the root board" ), Toolkit->GetViewModel()->GetFocusDepth(), 1 );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsPathHasNewNameOfRenamedEnteredSubBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.PathHasNewNameOfRenamedEnteredSubBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsPathHasNewNameOfRenamedEnteredSubBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // The panel A has no name: it displays the name of its board
        TestTrue( TEXT( "The sub-board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestTrue( TEXT( "The sub-board is renamed" ), Boards.Rename( Boards.Sub, TEXT( "BRD_SubWithNewName" ) ) );

        if( TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit ) )
        {
            TestEqual( TEXT( "The path shows the new name of the entered sub-board" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "BRD_SubWithNewName" ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsRenamedSubBoardIsPlayedByRootBoardSavedAndLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.RenamedSubBoardIsPlayedByRootBoardSavedAndLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsRenamedSubBoardIsPlayedByRootBoardSavedAndLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        TestTrue( TEXT( "The sub-board is renamed" ), Boards.Rename( Boards.Sub, TEXT( "BRD_SubPlayedAgain" ) ) );
        if( TestTrue( TEXT( "The editor of the root board stays opened" ), FindTestBoardEditor( Boards.Root ) == Toolkit ) )
        {
            TestTrue( TEXT( "The Save command is executed" ), ExecuteSaveCommand( *Toolkit ) );
        }

        // Like after the editor of Unreal is closed and opened again: the boards are loaded from their files
        if( TestTrue( TEXT( "The boards are unloaded" ), Boards.Unload() ) && TestNotNull( TEXT( "The root board is loaded again" ), Boards.LoadRoot() ) && TestNotNull( TEXT( "The root board loaded again has its panel A" ), Boards.A ) )
        {
            const UInteractiveStoryboardBoard* PlayedBoard = Boards.A->GetBoard();
            if( TestNotNull( TEXT( "The panel A of the root board loaded again plays a board" ), PlayedBoard ) )
            {
                TestEqual( TEXT( "The panel A plays the renamed sub-board" ), PlayedBoard->GetName(), FString( TEXT( "BRD_SubPlayedAgain" ) ) );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoTransactionNamesRootBoardAssetTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoTransactionNamesRootBoardAsset", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoTransactionNamesRootBoardAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.CreateNamed( TEXT( "BRD_Root" ), TEXT( "BRD_Sub" ) );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->AddInputValue();

        TestEqual( TEXT( "The transaction tells the name of the asset of the root board" ), GetLastTestTransactionName(), FString( TEXT( "Add Input Value in BRD_Root" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoTransactionNamesEnteredBoardAssetTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoTransactionNamesEnteredBoardAsset", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoTransactionNamesEnteredBoardAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.CreateNamed( TEXT( "BRD_Root" ), TEXT( "BRD_Sub" ) );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The sub-board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        Toolkit->AddInputValue();

        TestEqual( TEXT( "The transaction tells the name of the asset of the entered board, not the name of the root board" ), GetLastTestTransactionName(), FString( TEXT( "Add Input Value in BRD_Sub" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
