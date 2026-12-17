// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNodeListNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.NodeList.ListsBoardNodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNodeListNodesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        const TSharedRef<FInteractiveStoryboardBoardEditorViewModel> ViewModel = MakeShared<FInteractiveStoryboardBoardEditorViewModel>( *Boards.Root );
        const TSharedRef<SInteractiveStoryboardBoardNodeList> NodeList = SNew( SInteractiveStoryboardBoardNodeList, ViewModel );

        TestTrue( TEXT( "A new list shows the input values, the panels, then the output values of the board" ), NodeList->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ), PanelKey( Boards.B ), OutputKey( TEXT( "End" ) ) } );
        TestTrue( TEXT( "A new list has no selection when the view-model has none" ), NodeList->GetSelectedNodes().IsEmpty() );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNodeListRefreshTest, "Odyssey.InteractiveStoryboard.BoardEditor.NodeList.RefreshFollowsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNodeListRefreshTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        const TSharedRef<FInteractiveStoryboardBoardEditorViewModel> ViewModel = MakeShared<FInteractiveStoryboardBoardEditorViewModel>( *Boards.Root );
        const TSharedRef<SInteractiveStoryboardBoardNodeList> NodeList = SNew( SInteractiveStoryboardBoardNodeList, ViewModel );
        const FInteractiveStoryboardBoardEditorNodeKey KeyOfB = PanelKey( Boards.B );
        ViewModel->SetSelectedNodes( { PanelKey( Boards.A ), KeyOfB } );

        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A );
        FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Boards.Root, TEXT( "Retry" ), FIntPoint::ZeroValue );
        NodeList->Refresh();

        TestTrue( TEXT( "A refreshed list shows the nodes the board has now" ), NodeList->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), InputKey( TEXT( "Retry" ) ), KeyOfB, OutputKey( TEXT( "End" ) ) } );
        TestTrue( TEXT( "A refreshed list keeps the selected nodes still in the board selected" ), NodeList->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { KeyOfB } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNodeListSelectionToViewModelTest, "Odyssey.InteractiveStoryboard.BoardEditor.NodeList.SelectionGoesToViewModel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNodeListSelectionToViewModelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        const TSharedRef<FInteractiveStoryboardBoardEditorViewModel> ViewModel = MakeShared<FInteractiveStoryboardBoardEditorViewModel>( *Boards.Root );
        const TSharedRef<SInteractiveStoryboardBoardNodeList> NodeList = SNew( SInteractiveStoryboardBoardNodeList, ViewModel );
        ViewModel->SetSelectedNodes( { InputKey( TEXT( "Start" ) ) } );

        int32 SelectionChangeCount = 0;
        const FDelegateHandle Handle = ViewModel->OnSelectionChanged().AddLambda( [&SelectionChangeCount]() { ++SelectionChangeCount; } );

        // Like the user selecting two rows of the list
        NodeList->SelectNodes( { OutputKey( TEXT( "End" ) ), PanelKey( Boards.B ) } );

        TestTrue( TEXT( "The nodes selected in the list are selected in the view-model, in the order of the list" ), ViewModel->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.B ), OutputKey( TEXT( "End" ) ) } );
        TestEqual( TEXT( "The view-model gets the selection of the list once" ), SelectionChangeCount, 1 );
        TestTrue( TEXT( "The list keeps the selection it gave to the view-model" ), NodeList->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.B ), OutputKey( TEXT( "End" ) ) } );

        ViewModel->OnSelectionChanged().Remove( Handle );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNodeListSelectionFromViewModelTest, "Odyssey.InteractiveStoryboard.BoardEditor.NodeList.SelectionComesFromViewModel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNodeListSelectionFromViewModelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        const TSharedRef<FInteractiveStoryboardBoardEditorViewModel> ViewModel = MakeShared<FInteractiveStoryboardBoardEditorViewModel>( *Boards.Root );
        const TSharedRef<SInteractiveStoryboardBoardNodeList> NodeList = SNew( SInteractiveStoryboardBoardNodeList, ViewModel );

        // Like a selection done in the graph
        ViewModel->SetSelectedNodes( { PanelKey( Boards.A ), InputKey( TEXT( "Start" ) ) } );
        TestTrue( TEXT( "The nodes selected in the view-model are selected in the list" ), NodeList->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ) } );
        TestTrue( TEXT( "The view-model keeps its selection, in its order" ), ViewModel->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ), InputKey( TEXT( "Start" ) ) } );

        ViewModel->SetSelectedNodes( {} );
        TestTrue( TEXT( "The list has no selection when the view-model has none anymore" ), NodeList->GetSelectedNodes().IsEmpty() );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNodeListRenameRequestTest, "Odyssey.InteractiveStoryboard.BoardEditor.NodeList.RenameNeedsOneSelectedNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNodeListRenameRequestTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        const TSharedRef<FInteractiveStoryboardBoardEditorViewModel> ViewModel = MakeShared<FInteractiveStoryboardBoardEditorViewModel>( *Boards.Root );
        const TSharedRef<SInteractiveStoryboardBoardNodeList> NodeList = SNew( SInteractiveStoryboardBoardNodeList, ViewModel );

        TestFalse( TEXT( "No name is edited without selection" ), NodeList->RenameSelectedNode() );

        NodeList->SelectNodes( { PanelKey( Boards.A ), PanelKey( Boards.B ) } );
        TestFalse( TEXT( "No name is edited with several selected nodes" ), NodeList->RenameSelectedNode() );

        NodeList->SelectNodes( { PanelKey( Boards.A ) } );
        TestTrue( TEXT( "The edition of the name of the only selected node is requested" ), NodeList->RenameSelectedNode() );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorNodeListOpenNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.NodeList.OpenAsksForListedNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorNodeListOpenNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        const TSharedRef<FInteractiveStoryboardBoardEditorViewModel> ViewModel = MakeShared<FInteractiveStoryboardBoardEditorViewModel>( *Boards.Root );
        TArray<FInteractiveStoryboardBoardEditorNodeKey> OpenedNodes;
        const TSharedRef<SInteractiveStoryboardBoardNodeList> NodeList = SNew( SInteractiveStoryboardBoardNodeList, ViewModel )
            .OnOpenNode_Lambda( [&OpenedNodes]( const FInteractiveStoryboardBoardEditorNodeKey& Node ) { OpenedNodes.Add( Node ); } );

        TestTrue( TEXT( "A listed node is opened" ), NodeList->OpenNode( PanelKey( Boards.B ) ) );
        TestFalse( TEXT( "A node which is not listed is not opened" ), NodeList->OpenNode( InputKey( TEXT( "Unknown" ) ) ) );
        TestTrue( TEXT( "The list asks once to open the listed node" ), OpenedNodes == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.B ) } );
    }
    Boards.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
