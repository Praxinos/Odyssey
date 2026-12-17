// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the editions of the boards in
// the board editor: additions, removals, renamings and duplications of
// panels and values.
//
// Unlike the Core tests of the board editor, these tests open
// transactions, and undo or redo them: they are in the Undo folder,
// and their names start with Undo.

#include "EdGraph/EdGraphPin.h"
#include "Editor.h"
#include "Framework/Commands/GenericCommands.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorUndoTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresRemovedPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresRemovedPanelWithItsLinks", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresRemovedPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    // Like the boards and the panels of an opened board editor
    MakeTestBoardsTransactional( Boards );

    {
        const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A );
    }
    TestEqual( TEXT( "The panel is removed before the undo" ), Boards.Root->GetPanels().Num(), 1 );

    TestTrue( TEXT( "The removal of the panel is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The panel is back in the board, at its place" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
    TestTrue( TEXT( "The link to the panel is back" ), Boards.HasLink( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
    TestTrue( TEXT( "The link from the panel to another panel is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    TestTrue( TEXT( "The link from the panel to the board is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
    TestEqual( TEXT( "The board has its four links again" ), Boards.Root->GetLinks().Num(), 4 );

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoRemovesPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoRemovesPanelAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoRemovesPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    // Like the boards and the panels of an opened board editor
    MakeTestBoardsTransactional( Boards );

    {
        const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A );
    }
    GEditor->UndoTransaction();

    TestTrue( TEXT( "The removal of the panel is redone" ), GEditor->RedoTransaction() );

    TestTrue( TEXT( "The panel is removed from the board again" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.B } );
    TestEqual( TEXT( "Only the link between the other panel and the board is left" ), Boards.Root->GetLinks().Num(), 1 );
    TestTrue( TEXT( "The link left is the link of the other panel" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresRenamedValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresRenamedValueWithItsLinkAndPosition", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresRenamedValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    // Like the boards and the panels of an opened board editor
    MakeTestBoardsTransactional( Boards );

    FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( *Boards.Root, TEXT( "Start" ), FIntPoint( -250, 70 ) );
    {
        const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
        FInteractiveStoryboardBoardEditorOperations::RenameInputValue( *Boards.Root, TEXT( "Start" ), TEXT( "Begin" ) );
    }
    TestTrue( TEXT( "The value is renamed before the undo" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Begin" ) } );

    TestTrue( TEXT( "The renaming of the value is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The value has its first name again" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
    TestTrue( TEXT( "The link of the value uses its first name again" ), Boards.HasLink( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
    TestFalse( TEXT( "No link uses the undone name" ), Boards.HasLink( BoardValue( TEXT( "Begin" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
    TestTrue( TEXT( "The position of the node is stored under the first name again" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -250, 70 ) ) );
    TestFalse( TEXT( "No position is stored under the undone name" ), Boards.Root->GetInputValueNodePosition( TEXT( "Begin" ) ).IsSet() );

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresRemovedValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresRemovedValueWithItsLinksAndPosition", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresRemovedValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    // Like the boards and the panels of an opened board editor
    MakeTestBoardsTransactional( Boards );

    FInteractiveStoryboardBoardEditorOperations::SetOutputValueNodePosition( *Boards.Root, TEXT( "End" ), FIntPoint( 900, 40 ) );
    {
        const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
        FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( *Boards.Root, TEXT( "End" ) );
    }
    TestEqual( TEXT( "The value is removed before the undo" ), Boards.Root->GetOutputValues().Num(), 0 );

    TestTrue( TEXT( "The removal of the value is undone" ), GEditor->UndoTransaction() );

    TestTrue( TEXT( "The value is back in the board" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
    TestTrue( TEXT( "The first link to the value is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
    TestTrue( TEXT( "The second link to the value is back" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
    TestTrue( TEXT( "The position of the node of the value is back" ), Boards.Root->GetOutputValueNodePosition( TEXT( "End" ) ) == TOptional<FIntPoint>( FIntPoint( 900, 40 ) ) );

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesValueAddedFromBoardTabTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesValueAddedFromBoardTab", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesValueAddedFromBoardTabTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The value is added and selected before the undo" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Input" ) ) } );

        TestTrue( TEXT( "The addition from the Board tab is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The value is removed from the board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        TestTrue( TEXT( "The list of the Board tab does not show the value anymore" ), Toolkit->GetBoardNodeList()->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ), PanelKey( Boards.B ), OutputKey( TEXT( "End" ) ) } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesPanelAddedFromBoardTabTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesPanelAddedFromBoardTab", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesPanelAddedFromBoardTabTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->AddPanel( UInteractiveStoryboardBoardPanel::StaticClass() );
        TestEqual( TEXT( "The panel is added before the undo" ), Boards.Root->GetPanels().Num(), 3 );

        TestTrue( TEXT( "The addition from the Board tab is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The panel is removed from the board" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
        TestEqual( TEXT( "The graph has the four nodes of the board again" ), Toolkit->GetFocusedGraph()->Nodes.Num(), 4 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesPanelDuplicatedFromListTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesPanelDuplicatedFromBoardTab", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesPanelDuplicatedFromListTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetBoardNodeList()->SelectNodes( { PanelKey( Boards.A ) } );
        TestTrue( TEXT( "The Duplicate command of the list of the Board tab is executed" ), ExecuteTestCommand( Toolkit->GetBoardNodeListCommands(), FGenericCommands::Get().Duplicate ) );
        TestEqual( TEXT( "The panel is duplicated before the undo" ), Boards.Root->GetPanels().Num(), 3 );

        TestTrue( TEXT( "The duplication is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The duplicate is removed from the board" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
        TestTrue( TEXT( "The list of the Board tab does not show the duplicate anymore" ), Toolkit->GetBoardNodeList()->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ), PanelKey( Boards.B ), OutputKey( TEXT( "End" ) ) } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoAddsPanelFromBoardTabTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoAddsPanelFromBoardTabAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoAddsPanelFromBoardTabTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->AddPanel( UInteractiveStoryboardBoardPanel::StaticClass() );
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The addition from the Board tab is redone" ), GEditor->RedoTransaction() );

        const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
        if( TestEqual( TEXT( "The panel is in the board again" ), Panels.Num(), 3 ) )
        {
            TestNotNull( TEXT( "The panel has a node again" ), Toolkit->GetFocusedGraph()->FindPanelNode( Panels[2] ) );
            TestTrue( TEXT( "The list of the Board tab shows the panel again" ), Toolkit->GetBoardNodeList()->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ), PanelKey( Boards.B ), PanelKey( Panels[2] ), OutputKey( TEXT( "End" ) ) } );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresDeletedPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresPanelDeletedByCommand", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresDeletedPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );
        TestTrue( TEXT( "The Delete command of the graph is executed" ), ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Delete ) );
        TestTrue( TEXT( "The panel is removed before the undo" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.B } );

        TestTrue( TEXT( "The deletion is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The panel is back in the board" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
        TestEqual( TEXT( "The board has its four links again" ), Boards.Root->GetLinks().Num(), 4 );
        TestNotNull( TEXT( "The panel has a node again" ), Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A ) );
        TestTrue( TEXT( "The pins of a link of the panel are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoDeletesPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoDeletesPanelAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoDeletesPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );
        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Delete );
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The deletion is redone" ), GEditor->RedoTransaction() );

        TestTrue( TEXT( "The panel is removed from the board again" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.B } );
        TestEqual( TEXT( "Only the link between the other panel and the board is left" ), Boards.Root->GetLinks().Num(), 1 );
        TestNull( TEXT( "The panel has no node anymore" ), Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A ) );
        TestEqual( TEXT( "The removed panel is not selected" ), Toolkit->GetViewModel()->GetSelectedNodes().Num(), 0 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresDeletedValuesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresValuesDeletedByCommand", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresDeletedValuesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { InputKey( TEXT( "Start" ) ), OutputKey( TEXT( "End" ) ) } );
        TestTrue( TEXT( "The Delete command of the graph is executed" ), ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Delete ) );
        TestTrue( TEXT( "The values are removed before the undo" ), Boards.Root->GetInputValues().IsEmpty() && Boards.Root->GetOutputValues().IsEmpty() );

        TestTrue( TEXT( "The deletion is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The input value is back, in one step" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        TestTrue( TEXT( "The output value is back, in the same step" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
        TestEqual( TEXT( "The board has its four links again" ), Boards.Root->GetLinks().Num(), 4 );
        TestTrue( TEXT( "The pins of the link of the input value are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresPanelDeletedFromListTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresPanelDeletedFromBoardTab", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresPanelDeletedFromListTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetBoardNodeList()->SelectNodes( { PanelKey( Boards.B ) } );
        TestTrue( TEXT( "The Delete command of the list of the Board tab is executed" ), ExecuteTestCommand( Toolkit->GetBoardNodeListCommands(), FGenericCommands::Get().Delete ) );
        TestTrue( TEXT( "The panel is removed before the undo" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A } );

        TestTrue( TEXT( "The deletion is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The panel is back in the board" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
        TestTrue( TEXT( "The list of the Board tab shows the panel again" ), Toolkit->GetBoardNodeList()->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ), PanelKey( Boards.B ), OutputKey( TEXT( "End" ) ) } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresRenamedValueOfEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresValueRenamedByEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresRenamedValueOfEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { InputKey( TEXT( "Start" ) ) } );
        Toolkit->HandleListNodeRenamed( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( "Begin" ) ) );
        TestTrue( TEXT( "The value is renamed, and selected under its new name, before the undo" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Begin" ) ) } );

        TestTrue( TEXT( "The renaming is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The value has its first name again" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        TestTrue( TEXT( "The link of the value uses its first name again" ), Boards.HasLink( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
        TestNotNull( TEXT( "The value has a node under its first name again" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Start" ) ) );
        TestNull( TEXT( "No node is left under the undone name" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Begin" ) ) );
        TestFalse( TEXT( "The undone name is not selected" ), Toolkit->GetViewModel()->GetSelectedNodes().Contains( InputKey( TEXT( "Begin" ) ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresRenamedPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresPanelRenamedByEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresRenamedPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        // The two boards of the test have the same name: the board played by the panel gets its own
        Boards.Sub->Rename( TEXT( "SubBoard" ), nullptr, REN_DontCreateRedirectors | REN_NonTransactional );
        Toolkit->HandleListNodeRenamed( PanelKey( Boards.A ), FText::FromString( TEXT( "Intro" ) ) );
        TestEqual( TEXT( "The panel is renamed before the undo" ), Boards.A->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );

        TestTrue( TEXT( "The renaming is undone" ), GEditor->UndoTransaction() );

        // Without name of its own, a panel displays the name of its content
        TestEqual( TEXT( "The panel displays the name of its board again" ), Boards.A->GetDisplayName().ToString(), FString( TEXT( "SubBoard" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoRenamesPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoRenamesPanelAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoRenamesPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->HandleListNodeRenamed( PanelKey( Boards.A ), FText::FromString( TEXT( "Intro" ) ) );
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The renaming is redone" ), GEditor->RedoTransaction() );

        TestEqual( TEXT( "The panel has its new name again" ), Boards.A->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresRenamedOutputValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresOutputValueRenamedByEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresRenamedOutputValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->HandleListNodeRenamed( OutputKey( TEXT( "End" ) ), FText::FromString( TEXT( "Finish" ) ) );
        TestTrue( TEXT( "The value is renamed before the undo" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "Finish" ) } );

        TestTrue( TEXT( "The renaming is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The value has its first name again" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
        TestTrue( TEXT( "The first link to the value uses its first name again" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        TestTrue( TEXT( "The second link to the value uses its first name again" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        TestNotNull( TEXT( "The value has a node under its first name again" ), Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "End" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoRenamesValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoRenamesValueAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoRenamesValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->HandleListNodeRenamed( OutputKey( TEXT( "End" ) ), FText::FromString( TEXT( "Finish" ) ) );
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The renaming is redone" ), GEditor->RedoTransaction() );

        TestTrue( TEXT( "The value has its new name again" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "Finish" ) } );
        TestTrue( TEXT( "A link to the value uses its new name again" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "Finish" ) ) ) );
        TestNotNull( TEXT( "The value has a node under its new name again" ), Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "Finish" ) ) );
        TestNull( TEXT( "No node is left under the first name" ), Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "End" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesDuplicatesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesPanelsDuplicatedByCommand", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesDuplicatesTest::RunTest( const FString& Parameters )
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
        TestTrue( TEXT( "The Duplicate command of the graph is executed" ), ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Duplicate ) );
        TestEqual( TEXT( "The two panels are duplicated before the undo" ), Boards.Root->GetPanels().Num(), 4 );
        TestEqual( TEXT( "The link between the two panels is duplicated before the undo" ), Boards.Root->GetLinks().Num(), 5 );

        TestTrue( TEXT( "The duplication is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The duplicates are removed in one step, the first panels are kept" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
        TestEqual( TEXT( "The link between the duplicates is removed: the board has its four links" ), Boards.Root->GetLinks().Num(), 4 );
        TestEqual( TEXT( "The graph has the four nodes of the board again" ), Toolkit->GetFocusedGraph()->Nodes.Num(), 4 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoDuplicatesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoDuplicatesPanelsAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoDuplicatesTest::RunTest( const FString& Parameters )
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
        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Duplicate );
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The duplication is redone" ), GEditor->RedoTransaction() );

        const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
        if( TestEqual( TEXT( "The board has the duplicates again" ), Panels.Num(), 4 ) )
        {
            TestTrue( TEXT( "The duplicates are linked like their first panels" ), Boards.HasLink( PanelValue( Panels[2], TEXT( "OutA" ) ), PanelValue( Panels[3], TEXT( "In" ) ) ) );
            TestNotNull( TEXT( "A duplicate has a node again" ), Toolkit->GetFocusedGraph()->FindPanelNode( Panels[2] ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoDuplicateUnplacesOriginalTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.DuplicatedPanelNeverPlacedIsNotPlacedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoDuplicateUnplacesOriginalTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );
        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Duplicate );
        // The command stores the position of the duplicated panel, to place its duplicate from it
        TestTrue( TEXT( "The duplicated panel is placed before the undo" ), Boards.A->GetEditorNodePosition().IsSet() );

        TestTrue( TEXT( "The duplication is undone" ), GEditor->UndoTransaction() );

        TestFalse( TEXT( "The duplicated panel has no stored position anymore" ), Boards.A->GetEditorNodePosition().IsSet() );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoKeepsAddedPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.EditionOfAddedPanelIsUndoneAlone", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoKeepsAddedPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->AddPanel( UInteractiveStoryboardBoardPanel::StaticClass() );
        const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
        if( TestEqual( TEXT( "The panel is added" ), Panels.Num(), 3 ) )
        {
            Toolkit->HandleListNodeRenamed( PanelKey( Panels[2] ), FText::FromString( TEXT( "First" ) ) );
            Toolkit->HandleListNodeRenamed( PanelKey( Panels[2] ), FText::FromString( TEXT( "Second" ) ) );

            TestTrue( TEXT( "The last renaming of the added panel is undone" ), GEditor->UndoTransaction() );

            TestEqual( TEXT( "The added panel has its previous name again" ), Panels[2]->GetDisplayName().ToString(), FString( TEXT( "First" ) ) );
            TestEqual( TEXT( "The added panel stays in the board" ), Boards.Root->GetPanels().Num(), 3 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoKeepsDuplicateTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.EditionOfDuplicateIsUndoneAlone", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoKeepsDuplicateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.A ) } );
        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Duplicate );
        const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
        if( TestEqual( TEXT( "The panel is duplicated" ), Panels.Num(), 3 ) )
        {
            Toolkit->HandleListNodeRenamed( PanelKey( Panels[2] ), FText::FromString( TEXT( "First" ) ) );
            Toolkit->HandleListNodeRenamed( PanelKey( Panels[2] ), FText::FromString( TEXT( "Second" ) ) );

            TestTrue( TEXT( "The last renaming of the duplicate is undone" ), GEditor->UndoTransaction() );

            TestEqual( TEXT( "The duplicate has its previous name again" ), Panels[2]->GetDisplayName().ToString(), FString( TEXT( "First" ) ) );
            TestEqual( TEXT( "The duplicate stays in the board" ), Boards.Root->GetPanels().Num(), 3 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
