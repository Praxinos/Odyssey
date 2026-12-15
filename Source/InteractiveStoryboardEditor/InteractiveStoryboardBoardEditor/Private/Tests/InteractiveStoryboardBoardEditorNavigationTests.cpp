// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorModule.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorTestUtils.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "InteractiveStoryboardScenePanel.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * The boards of FTestBoards, with a third board:
 *
 *   Board 'Deep', without values nor panels
 *
 * C is a board panel of Sub playing Deep.
 */
struct FDeepTestBoards
    : public FTestBoards
{
    /** Create the boards. */
    void Create()
    {
        FTestBoards::Create();

        Deep = CreateTestBoard();
        C = NewObject<UInteractiveStoryboardBoardPanel>( Sub );
        C->SetBoard( Deep );
        Sub->AddPanel( C );
    }

    /** Destroy the boards. */
    void Destroy()
    {
        DestroyTestBoard( Deep );
        Deep = nullptr;

        FTestBoards::Destroy();
    }

    UInteractiveStoryboardBoard* Deep = nullptr;

    UInteractiveStoryboardBoardPanel* C = nullptr;
};

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationEntersSubBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EntersSubBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationEntersSubBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        TestTrue( TEXT( "The root board is focused first" ), ViewModel.GetFocusedBoard() == Boards.Root );
        TestEqual( TEXT( "No board is entered first" ), ViewModel.GetFocusDepth(), 0 );

        TestTrue( TEXT( "A board panel is entered" ), ViewModel.FocusSubBoard( PanelKey( Boards.A ) ) );
        TestTrue( TEXT( "The board played by the panel is focused" ), ViewModel.GetFocusedBoard() == Boards.Sub );
        TestEqual( TEXT( "One board is entered" ), ViewModel.GetFocusDepth(), 1 );
        TestTrue( TEXT( "The root board stays the root board" ), ViewModel.GetRootBoard() == Boards.Root );
        TestTrue( TEXT( "The nodes are the nodes of the focused board" ), ViewModel.GetNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "In" ) ), OutputKey( TEXT( "OutA" ) ), OutputKey( TEXT( "OutB" ) ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationEnteringEmptiesSelectionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EnteringEmptiesSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationEnteringEmptiesSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.SetSelectedNodes( { PanelKey( Boards.B ), InputKey( TEXT( "Start" ) ) } );

        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        TestEqual( TEXT( "The nodes of the left board are not selected anymore" ), ViewModel.GetSelectedNodes().Num(), 0 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationFocusBroadcastTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.FocusIsBroadcastBeforeSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationFocusBroadcastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        FString Events;
        ViewModel.OnFocusChanged().AddLambda( [&Events]() { Events += TEXT( "F" ); } );
        ViewModel.OnSelectionChanged().AddLambda( [&Events]() { Events += TEXT( "S" ); } );

        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        TestEqual( TEXT( "Entering a board broadcasts the focus once, then the selection once" ), Events, FString( TEXT( "FS" ) ) );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationReturnsToParentTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ReturnsToParentBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationReturnsToParentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        TestTrue( TEXT( "The root board is focused again" ), ViewModel.FocusDepth( 0 ) );
        TestTrue( TEXT( "The focused board is the root board" ), ViewModel.GetFocusedBoard() == Boards.Root );
        TestEqual( TEXT( "No board is entered anymore" ), ViewModel.GetFocusDepth(), 0 );
        TestTrue( TEXT( "The panel the left board was entered from is selected" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationFocusDepthRangeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.FocusDepthNeedsAnEnteredBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationFocusDepthRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        TestFalse( TEXT( "The focused board is not focused again" ), ViewModel.FocusDepth( 1 ) );
        TestFalse( TEXT( "A depth after the focused board is refused" ), ViewModel.FocusDepth( 2 ) );
        TestFalse( TEXT( "A depth before the root board is refused" ), ViewModel.FocusDepth( -1 ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Sub );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationRefusesCycleTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.RefusesCycle", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationRefusesCycleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        // Sub plays the root board, and itself
        UInteractiveStoryboardBoardPanel* BackToRoot = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Sub );
        BackToRoot->SetBoard( Boards.Root );
        Boards.Sub->AddPanel( BackToRoot );
        UInteractiveStoryboardBoardPanel* BackToSub = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Sub );
        BackToSub->SetBoard( Boards.Sub );
        Boards.Sub->AddPanel( BackToSub );

        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        FText Reason;
        TestFalse( TEXT( "A panel playing the root board is not entered from a board entered from the root board" ), ViewModel.FocusSubBoard( PanelKey( BackToRoot ), &Reason ) );
        TestFalse( TEXT( "The refusal has a reason" ), Reason.IsEmpty() );
        TestFalse( TEXT( "A panel playing the focused board is not entered" ), ViewModel.FocusSubBoard( PanelKey( BackToSub ) ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Sub );
        TestEqual( TEXT( "The number of entered boards is unchanged" ), ViewModel.GetFocusDepth(), 1 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationRefusesOtherNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EntersBoardPanelsOnly", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationRefusesOtherNodesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        UInteractiveStoryboardBoardPanel* Empty = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Root );
        Boards.Root->AddPanel( Empty );
        UInteractiveStoryboardScenePanel* ScenePanel = NewObject<UInteractiveStoryboardScenePanel>( Boards.Root );
        Boards.Root->AddPanel( ScenePanel );

        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        TestFalse( TEXT( "An input value is not entered" ), ViewModel.FocusSubBoard( InputKey( TEXT( "Start" ) ) ) );
        TestFalse( TEXT( "An output value is not entered" ), ViewModel.FocusSubBoard( OutputKey( TEXT( "End" ) ) ) );
        TestFalse( TEXT( "A board panel playing no board is not entered" ), ViewModel.FocusSubBoard( PanelKey( Empty ) ) );
        FText Reason;
        TestFalse( TEXT( "A panel which is not a board panel is not entered" ), ViewModel.FocusSubBoard( PanelKey( ScenePanel ), &Reason ) );
        TestFalse( TEXT( "The refusal has a reason" ), Reason.IsEmpty() );
        TestFalse( TEXT( "A panel which is not in the board is not entered" ), ViewModel.FocusSubBoard( FInteractiveStoryboardBoardEditorNodeKey::MakePanel( FGuid::NewGuid() ) ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Root );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationRemovedPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.LeavesBoardOfRemovedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationRemovedPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A );

        TestTrue( TEXT( "The board of the removed panel is left for its parent board" ), ViewModel.GetFocusedBoard() == Boards.Root );
        TestEqual( TEXT( "No board is entered anymore" ), ViewModel.GetFocusDepth(), 0 );
        TestEqual( TEXT( "Nothing is selected" ), ViewModel.GetSelectedNodes().Num(), 0 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationChangedPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.LeavesBoardNotPlayedAnymore", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationChangedPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard* Other = CreateTestBoard();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        // Like an edition of the panel in the Details panel, or an undo
        Boards.A->SetBoard( Other );

        TestTrue( TEXT( "The focus is not valid anymore" ), ViewModel.ValidateFocus() );
        TestTrue( TEXT( "The board not played anymore by its panel is left for its parent board" ), ViewModel.GetFocusedBoard() == Boards.Root );
        TestTrue( TEXT( "The panel the left board was entered from is selected" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ) } );
        TestFalse( TEXT( "The focus is valid again" ), ViewModel.ValidateFocus() );
    }
    DestroyTestBoard( Other );
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationFocusNamesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.FocusNames", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationFocusNamesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.B, FText::FromString( TEXT( "Chapter" ) ) );

        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.B ) );

        TestEqual( TEXT( "The root board has its own name" ), ViewModel.GetFocusName( 0 ).ToString(), FString( TEXT( "TestBoard" ) ) );
        TestEqual( TEXT( "An entered board has the name displayed for its panel" ), ViewModel.GetFocusName( 1 ).ToString(), FString( TEXT( "Chapter" ) ) );
        TestTrue( TEXT( "A depth after the focused board has no name" ), ViewModel.GetFocusName( 2 ).IsEmpty() );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationEditsFocusedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EditsFocusedBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationEditsFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        ViewModel.AddInputValue( FIntPoint( 0, 0 ) );

        TestTrue( TEXT( "The input value is added to the focused board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        TestTrue( TEXT( "The root board is not edited" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationGraphFollowsFocusTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.GraphFollowsFocus", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationGraphFollowsFocusTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        const UInteractiveStoryboardBoardGraph* RootGraph = Toolkit->GetFocusedGraph();
        TestTrue( TEXT( "The graph of the root board is shown first" ), RootGraph && RootGraph->GetBoard() == Boards.Root );

        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        TestTrue( TEXT( "The graph of the entered board is shown" ), Toolkit->GetFocusedGraph() && Toolkit->GetFocusedGraph()->GetBoard() == Boards.Sub );

        Toolkit->GetViewModel()->FocusDepth( 0 );
        TestTrue( TEXT( "The root board gets its graph back" ), Toolkit->GetFocusedGraph() == RootGraph );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationSavesModifiedBoardsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.SavesModifiedVisitedBoards", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationSavesModifiedBoardsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The board is visited" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );
        Boards.Sub->GetPackage()->SetDirtyFlag( true );

        TArray<UObject*> SaveableObjects;
        Toolkit->GetSaveableObjects( SaveableObjects );

        TestTrue( TEXT( "A modified board visited from the root board is saved by the editor" ), SaveableObjects.Contains( Boards.Sub ) );

        Boards.Sub->GetPackage()->SetDirtyFlag( false );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationKeepsUnmodifiedBoardsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.DoesNotSaveUnmodifiedVisitedBoards", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationKeepsUnmodifiedBoardsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    Boards.Sub->GetPackage()->SetDirtyFlag( false );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The board is visited" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );
        TestTrue( TEXT( "The graph of the visited board is shown" ), Toolkit->GetFocusedGraph() && Toolkit->GetFocusedGraph()->GetBoard() == Boards.Sub );

        TArray<UObject*> SaveableObjects;
        Toolkit->GetSaveableObjects( SaveableObjects );

        TestFalse( TEXT( "A board only visited from the root board is not saved by the editor" ), SaveableObjects.Contains( Boards.Sub ) );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationReturnsToIntermediateTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ReturnsToIntermediateBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationReturnsToIntermediateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );
        TestTrue( TEXT( "A board is entered from an entered board" ), ViewModel.GetFocusedBoard() == Boards.Deep );
        TestEqual( TEXT( "Two boards are entered" ), ViewModel.GetFocusDepth(), 2 );

        TestTrue( TEXT( "The board entered first is focused again" ), ViewModel.FocusDepth( 1 ) );
        TestTrue( TEXT( "The focused board is the board entered first" ), ViewModel.GetFocusedBoard() == Boards.Sub );
        TestEqual( TEXT( "One board stays entered" ), ViewModel.GetFocusDepth(), 1 );
        TestTrue( TEXT( "The panel the left board was entered from is selected" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.C ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationReturnsToRootTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ReturnsToRootBoardAcrossBoards", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationReturnsToRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );

        TestTrue( TEXT( "The root board is focused again" ), ViewModel.FocusDepth( 0 ) );
        TestTrue( TEXT( "The focused board is the root board" ), ViewModel.GetFocusedBoard() == Boards.Root );
        TestTrue( TEXT( "The panel of the root board the left boards were entered from is selected" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationRemovedFirstPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.LeavesBoardsEnteredFromRemovedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationRemovedFirstPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );

        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A );

        TestTrue( TEXT( "All the boards entered through the removed panel are left for the root board" ), ViewModel.GetFocusedBoard() == Boards.Root );
        TestEqual( TEXT( "No board is entered anymore" ), ViewModel.GetFocusDepth(), 0 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationRemovedSecondPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.KeepsBoardsEnteredBeforeRemovedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationRemovedSecondPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );

        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Sub, Boards.C );

        TestTrue( TEXT( "The board of the removed panel is left for the board of the panel" ), ViewModel.GetFocusedBoard() == Boards.Sub );
        TestEqual( TEXT( "The board entered first stays entered" ), ViewModel.GetFocusDepth(), 1 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationDeepFocusNamesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.FocusNamesAcrossBoards", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationDeepFocusNamesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Chapter" ) ) );
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Sub, Boards.C, FText::FromString( TEXT( "Ending" ) ) );

        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );

        TestEqual( TEXT( "The board entered first has the name of its panel in the root board" ), ViewModel.GetFocusName( 1 ).ToString(), FString( TEXT( "Chapter" ) ) );
        TestEqual( TEXT( "The board entered next has the name of its panel in the board entered first" ), ViewModel.GetFocusName( 2 ).ToString(), FString( TEXT( "Ending" ) ) );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationRefusesDeepCycleTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.RefusesCycleThroughIntermediateBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationRefusesDeepCycleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        // Deep plays Sub, the board it is entered from
        UInteractiveStoryboardBoardPanel* BackToSub = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Deep );
        BackToSub->SetBoard( Boards.Sub );
        Boards.Deep->AddPanel( BackToSub );

        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );

        TestFalse( TEXT( "A panel playing a board entered before the focused board is not entered" ), ViewModel.FocusSubBoard( PanelKey( BackToSub ) ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Deep );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationReturnBroadcastTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ReturnIsBroadcastBeforeSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationReturnBroadcastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        FString Events;
        ViewModel.OnFocusChanged().AddLambda( [&Events]() { Events += TEXT( "F" ); } );
        ViewModel.OnSelectionChanged().AddLambda( [&Events]() { Events += TEXT( "S" ); } );

        ViewModel.FocusDepth( 0 );

        TestEqual( TEXT( "Returning to a board broadcasts the focus once, then the selection once" ), Events, FString( TEXT( "FS" ) ) );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationLeaveBroadcastTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.LeaveIsBroadcastBeforeSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationLeaveBroadcastTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        FString Events;
        ViewModel.OnFocusChanged().AddLambda( [&Events]() { Events += TEXT( "F" ); } );
        ViewModel.OnSelectionChanged().AddLambda( [&Events]() { Events += TEXT( "S" ); } );

        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A );

        TestEqual( TEXT( "Leaving the board of a removed panel broadcasts the focus once, then the selection once" ), Events, FString( TEXT( "FS" ) ) );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationPanelPropertyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.LeavesBoardAfterPanelPropertyChanged", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationPanelPropertyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    // Same values as Sub: the graph of the root board does not change when the panel plays this board instead
    UInteractiveStoryboardBoard* Other = CreateTestBoard();
    Other->SetInputValues( { TEXT( "In" ) } );
    Other->SetOutputValues( { TEXT( "OutA" ), TEXT( "OutB" ) } );
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        // Like an edition of the panel in the Details panel of another editor
        Boards.A->SetBoard( Other );
        FPropertyChangedEvent PropertyChangedEvent( nullptr );
        FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast( Boards.A, PropertyChangedEvent );

        TestTrue( TEXT( "The board not played anymore by its panel is left for its parent board" ), ViewModel.GetFocusedBoard() == Boards.Root );
        TestEqual( TEXT( "No board is entered anymore" ), ViewModel.GetFocusDepth(), 0 );
    }
    DestroyTestBoard( Other );
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationOpenNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.OpeningBoardPanelEntersItsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationOpenNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->OpenNode( PanelKey( Boards.A ) );

        TestTrue( TEXT( "The board played by the opened board panel is focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationOpenValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.OpeningValueKeepsFocus", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationOpenValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->OpenNode( InputKey( TEXT( "Start" ) ) );

        TestTrue( TEXT( "The root board stays focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationListOpensNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ListOpensBoardPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationListOpensNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    const TSharedPtr<SInteractiveStoryboardBoardNodeList> NodeList = Toolkit ? Toolkit->GetBoardNodeList() : nullptr;
    if( TestTrue( TEXT( "The board editor opens with the list of its Board tab" ), NodeList.IsValid() ) )
    {
        NodeList->OpenNode( PanelKey( Boards.A ) );

        TestTrue( TEXT( "The board played by the board panel opened in the list is focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationListFollowsFocusTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ListFollowsFocus", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationListFollowsFocusTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    const TSharedPtr<SInteractiveStoryboardBoardNodeList> NodeList = Toolkit ? Toolkit->GetBoardNodeList() : nullptr;
    if( TestTrue( TEXT( "The board editor opens with the list of its Board tab" ), NodeList.IsValid() ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );

        TestTrue( TEXT( "The list of the Board tab shows the nodes of the entered board" ), NodeList->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "In" ) ), OutputKey( TEXT( "OutA" ) ), OutputKey( TEXT( "OutB" ) ) } );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationVisitedBoardNotRegisteredTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.VisitedBoardKeepsItsOwnEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationVisitedBoardNotRegisteredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The board is visited" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestNull( TEXT( "A visited board is not registered as edited by the editor of the root board: it can be opened in its own editor" ), GetAssetEditorSubsystem()->FindEditorForAsset( Boards.Sub, /* bFocusIfOpen */ false ) );
        TestNotNull( TEXT( "The root board stays registered as edited" ), GetAssetEditorSubsystem()->FindEditorForAsset( Boards.Root, /* bFocusIfOpen */ false ) );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationFocusVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EntersVisitedBoardAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationFocusVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );
        ViewModel.FocusDepth( 0 );

        TestTrue( TEXT( "A board left for the root board is focused again" ), ViewModel.FocusVisitedBoard( *Boards.Deep ) );
        TestTrue( TEXT( "The focused board is the visited board" ), ViewModel.GetFocusedBoard() == Boards.Deep );
        TestEqual( TEXT( "The board is entered through the boards it was entered through" ), ViewModel.GetFocusDepth(), 2 );
        TestEqual( TEXT( "Nothing is selected" ), ViewModel.GetSelectedNodes().Num(), 0 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationFocusUnvisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.FocusVisitedBoardNeedsVisitedBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationFocusUnvisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        TestFalse( TEXT( "A board never focused is not focused" ), ViewModel.FocusVisitedBoard( *Boards.Sub ) );
        TestFalse( TEXT( "The focused board is not focused again" ), ViewModel.FocusVisitedBoard( *Boards.Root ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Root );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationFocusVisitedBoardInvalidTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.FocusVisitedBoardNeedsSameWay", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationFocusVisitedBoardInvalidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard* Other = CreateTestBoard();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusDepth( 0 );

        // The panel the board was entered through plays another board (the panel B still plays the board)
        Boards.A->SetBoard( Other );

        TestFalse( TEXT( "A visited board is not entered through a panel which plays another board" ), ViewModel.FocusVisitedBoard( *Boards.Sub ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Root );
    }
    DestroyTestBoard( Other );
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationEditedFocusedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EditedFocusedBoardKeepsFocus", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationEditedFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );

        TestFalse( TEXT( "The focus does not change when the focused board is one of the edited boards" ), ViewModel.FocusEditedBoard( { Boards.Root, Boards.Sub } ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Sub );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationEditedEnteredBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EditedBoardOfFocusIsFocused", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationEditedEnteredBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FDeepTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusSubBoard( PanelKey( Boards.C ) );

        TestTrue( TEXT( "The focus changes when the focused board is not one of the edited boards" ), ViewModel.FocusEditedBoard( { Boards.Root, Boards.Sub } ) );
        TestTrue( TEXT( "The edited board the closest to the left board is focused" ), ViewModel.GetFocusedBoard() == Boards.Sub );
        TestTrue( TEXT( "The panel the left board was entered from is selected" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.C ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationEditedVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EditedVisitedBoardIsFocused", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationEditedVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusDepth( 0 );

        TestTrue( TEXT( "The focus changes when a visited board is edited" ), ViewModel.FocusEditedBoard( { Boards.Sub } ) );
        TestTrue( TEXT( "The edited board is focused" ), ViewModel.GetFocusedBoard() == Boards.Sub );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationEditedUnvisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EditedUnvisitedBoardKeepsFocus", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationEditedUnvisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        TestFalse( TEXT( "The focus does not change when the edited board was never focused" ), ViewModel.FocusEditedBoard( { Boards.Sub } ) );
        TestTrue( TEXT( "The focused board is unchanged" ), ViewModel.GetFocusedBoard() == Boards.Root );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationFocusVisitedBoardLastWayTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.EntersVisitedBoardAgainThroughLastPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationFocusVisitedBoardLastWayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    UInteractiveStoryboardBoard* Other = CreateTestBoard();
    {
        // The board is entered through the panel A, then through the panel B
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.FocusSubBoard( PanelKey( Boards.A ) );
        ViewModel.FocusDepth( 0 );
        ViewModel.FocusSubBoard( PanelKey( Boards.B ) );
        ViewModel.FocusDepth( 0 );

        // The first panel cannot be used anymore
        Boards.A->SetBoard( Other );

        TestTrue( TEXT( "A visited board is focused again" ), ViewModel.FocusVisitedBoard( *Boards.Sub ) );
        TestTrue( TEXT( "The focused board is the visited board" ), ViewModel.GetFocusedBoard() == Boards.Sub );

        ViewModel.FocusDepth( 0 );
        TestTrue( TEXT( "The board was entered through the panel it was last entered through" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.B ) } );
    }
    DestroyTestBoard( Other );
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationModifiedRootCrumbTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ModifiedRootBoardHasStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationModifiedRootCrumbTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Boards.Root->GetPackage()->SetDirtyFlag( true );

        TestEqual( TEXT( "A star follows the name of the modified root board" ), Toolkit->GetCrumbText( 0 ).ToString(), FString( TEXT( "TestBoard*" ) ) );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationSavedRootCrumbTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.SavedRootBoardHasNoStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationSavedRootCrumbTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // The star leaves when the board is saved
        Boards.Root->GetPackage()->SetDirtyFlag( true );
        Boards.Root->GetPackage()->SetDirtyFlag( false );

        TestEqual( TEXT( "The root board without changes to save has its name alone" ), Toolkit->GetCrumbText( 0 ).ToString(), FString( TEXT( "TestBoard" ) ) );
    }

    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNavigationModifiedSubCrumbTest, "Odyssey.InteractiveStoryboard.BoardEditor.Navigation.ModifiedEnteredBoardHasStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNavigationModifiedSubCrumbTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestTrue( TEXT( "The board played by a panel is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) ) )
    {
        // The entered board is named after its panel in the path: the star is about the entered board, not about the board of the panel
        Boards.Root->GetPackage()->SetDirtyFlag( false );
        Boards.Sub->GetPackage()->SetDirtyFlag( true );

        TestEqual( TEXT( "A star follows the name of the modified entered board" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );
        TestEqual( TEXT( "The root board without changes to save has its name alone" ), Toolkit->GetCrumbText( 0 ).ToString(), FString( TEXT( "TestBoard" ) ) );
    }

    Boards.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
