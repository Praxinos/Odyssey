// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the names of the transactions
// of the board editor.
//
// Unlike the Core tests of the board editor, these tests open
// transactions, and undo or redo them: they are in the Undo folder,
// and their names start with Undo.

#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Framework/Commands/GenericCommands.h"
#include "Misc/AutomationTest.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoBreakNodeLinksNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.BreakNodeLinksTransactionNamesNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoBreakNodeLinksNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    Boards.Root->SetFlags( RF_Transactional );
    FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
    UInteractiveStoryboardBoardGraph* Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *Boards.Root );

    UEdGraphNode* NodeOfA = Graph->FindPanelNode( Boards.A );
    if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
    {
        GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakNodeLinks( *NodeOfA );

        TestEqual( TEXT( "The transaction removing the links of a node names the node and the board" ), GetLastTestTransactionName(), FString( TEXT( "Break Links of \"Intro\" in TestBoard" ) ) );
    }

    Graph->Detach();
    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoBreakPanelPinLinksNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.BreakPinLinksTransactionNamesPanelValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoBreakPanelPinLinksNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    Boards.Root->SetFlags( RF_Transactional );
    FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
    UInteractiveStoryboardBoardGraph* Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *Boards.Root );

    UEdGraphPin* PinOfA = Graph->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true );
    if( TestNotNull( TEXT( "The value of the panel has a pin" ), PinOfA ) )
    {
        GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakPinLinks( *PinOfA, /* bSendsNodeNotifcation */ true );

        TestEqual( TEXT( "The transaction removing the links of a value of a panel names the panel, the value and the board" ), GetLastTestTransactionName(), FString( TEXT( "Break Links of \"Intro.OutA\" in TestBoard" ) ) );
    }

    Graph->Detach();
    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoBreakLinkNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.BreakLinkTransactionNamesSource", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoBreakLinkNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    Boards.Root->SetFlags( RF_Transactional );
    FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
    UInteractiveStoryboardBoardGraph* Graph = UInteractiveStoryboardBoardGraph::CreateForBoard( *Boards.Root );

    // The link Start -> Intro.In, given from its target to its source
    UEdGraphPin* PinOfStart = Graph->FindEndpointPin( BoardValue( TEXT( "Start" ) ), /* bIsSource */ true );
    UEdGraphPin* PinOfA = Graph->FindEndpointPin( PanelValue( Boards.A, TEXT( "In" ) ), /* bIsSource */ false );
    if( TestNotNull( TEXT( "The input value of the board has a pin" ), PinOfStart ) && TestNotNull( TEXT( "The value of the panel has a pin" ), PinOfA ) )
    {
        GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakSinglePinLink( PinOfA, PinOfStart );

        TestEqual( TEXT( "The transaction removing a link names its source, a value of the board, and the board" ), GetLastTestTransactionName(), FString( TEXT( "Break Links of \"Start\" in TestBoard" ) ) );
    }

    Graph->Detach();
    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoDeleteNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.DeleteTransactionNamesNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoDeleteNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );

        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Delete );

        TestEqual( TEXT( "The transaction of the Delete command names the node and the board" ), GetLastTestTransactionName(), FString( TEXT( "Delete \"Intro\" in TestBoard" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoDuplicateNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.DuplicateTransactionNamesPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoDuplicateNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );

        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Duplicate );

        TestEqual( TEXT( "The transaction of the Duplicate command names the panel and the board" ), GetLastTestTransactionName(), FString( TEXT( "Duplicate \"Intro\" in TestBoard" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRenameNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RenameTransactionNamesNodeBeforeRenaming", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRenameNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->HandleListNodeRenamed( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( "Begin" ) ) );

        TestEqual( TEXT( "The transaction of a renaming names the node, by its name before the renaming, and the board" ), GetLastTestTransactionName(), FString( TEXT( "Rename \"Start\" in TestBoard" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoAddFromBoardTabNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.AddFromBoardTabTransactionNamesBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoAddFromBoardTabNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->AddOutputValue();

        TestEqual( TEXT( "The transaction of an addition from the Board tab names the board" ), GetLastTestTransactionName(), FString( TEXT( "Add Output Value in TestBoard" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoDeleteSeveralNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.DeleteTransactionCountsSeveralNodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoDeleteSeveralNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ), PanelKey( Boards.B ) } );

        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Delete );

        TestEqual( TEXT( "The transaction of the Delete command tells the number of nodes and names the board" ), GetLastTestTransactionName(), FString( TEXT( "Delete 2 Nodes in TestBoard" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoDuplicateMixedNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.DuplicateTransactionNamesPanelsOnly", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoDuplicateMixedNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
        Toolkit->GetViewModel()->SetSelectedNodes( { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ) } );

        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Duplicate );

        TestEqual( TEXT( "The transaction of the Duplicate command names the selected panel, not the selected value" ), GetLastTestTransactionName(), FString( TEXT( "Duplicate \"Intro\" in TestBoard" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoAddFromGraphNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.AddFromGraphTransactionNamesBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoAddFromGraphNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Board Panel" ) );
        if( TestTrue( TEXT( "The context menu of the graph adds a board panel" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), nullptr, FVector2f( 0.f, 0.f ) );

            TestEqual( TEXT( "The transaction of an addition from the graph names the kind of panel and the board" ), GetLastTestTransactionName(), FString( TEXT( "Add Board Panel in TestBoard" ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
