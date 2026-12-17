// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the focus of the board editor:
// the boards focused, entered and visited after an undo or a redo.
//
// Unlike the Core tests of the board editor, these tests open
// transactions, and undo or redo them: they are in the Undo folder,
// and their names start with Undo.

#include "Editor.h"
#include "Framework/Commands/GenericCommands.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/UObjectGlobals.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorUndoTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoFocusesParentBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.FocusesParentBoardChangedByUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoFocusesParentBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        AddInputValueInTransaction( *Boards.Root );
        TestTrue( TEXT( "A board is entered from the root board before the undo" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestTrue( TEXT( "The edition of the root board is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The undo changed the root board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        TestTrue( TEXT( "The root board, changed by the undo, is focused instead of the board entered from it" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoFocusesVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.FocusesVisitedBoardChangedByUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoFocusesVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        AddInputValueInTransaction( *Boards.Sub );
        Toolkit->GetViewModel()->FocusDepth( 0 );

        TestTrue( TEXT( "The edition of the visited board is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The undo changed the visited board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ) } );
        TestTrue( TEXT( "The visited board, changed by the undo, is focused instead of the root board" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoKeepsFocusedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.KeepsFocusedBoardChangedByUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoKeepsFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        {
            // One transaction editing the root board and the focused board
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *Boards.Root, FIntPoint( 0, 0 ) );
            FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *Boards.Sub, FIntPoint( 0, 0 ) );
        }

        TestTrue( TEXT( "The edition of the two boards is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The undo changed the root board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        TestTrue( TEXT( "The focused board, changed by the undo, stays focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoFocusesBoardOfPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.FocusesBoardOfPanelChangedByUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoFocusesBoardOfPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        {
            // The transaction holds the panel only, not its board
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            Boards.B->Modify();
            Boards.B->SetBoard( nullptr );
        }
        TestTrue( TEXT( "A board is entered from the root board before the undo" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestTrue( TEXT( "The edition of the panel is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The undo changed the panel" ), Boards.B->GetBoard() == Boards.Sub );
        TestTrue( TEXT( "The board of the panel changed by the undo is focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoKeepsFocusForUnvisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.KeepsFocusWhenUnvisitedBoardChangedByUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoKeepsFocusForUnvisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    // Like a board edited in its own editor: the editor of the root board never focused it
    Boards.Sub->SetFlags( RF_Transactional );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        AddInputValueInTransaction( *Boards.Sub );

        TestTrue( TEXT( "The edition of the board is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The undo changed the board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ) } );
        TestTrue( TEXT( "The root board stays focused: the changed board was never focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoFocusesBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.FocusesBoardChangedByRedo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoFocusesBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        AddInputValueInTransaction( *Boards.Root );
        GEditor->UndoTransaction();
        TestTrue( TEXT( "A board is entered from the root board before the redo" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestTrue( TEXT( "The edition of the root board is redone" ), GEditor->RedoTransaction() );

        TestTrue( TEXT( "The redo changed the root board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );
        TestTrue( TEXT( "The root board, changed by the redo, is focused instead of the board entered from it" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoAllEditorsFollowTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.AllEditorsFollowWhenUserWorksInNone", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoAllEditorsFollowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();
    // Another root board playing the same board
    UInteractiveStoryboardBoard* OtherRoot = CreateTestBoard();
    UInteractiveStoryboardBoardPanel* OtherPanel = NewObject<UInteractiveStoryboardBoardPanel>( OtherRoot );
    OtherPanel->SetBoard( Boards.Sub );
    OtherRoot->AddPanel( OtherPanel );

    // Without window, the user works in none of the editors
    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    FInteractiveStoryboardBoardEditorToolkit* OtherToolkit = OpenTestBoardEditor( OtherRoot );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The other board editor opens" ), OtherToolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->GetViewModel()->FocusDepth( 0 );
        OtherToolkit->GetViewModel()->FocusSubBoard( PanelKey( OtherPanel ) );
        OtherToolkit->GetViewModel()->FocusDepth( 0 );
        AddInputValueInTransaction( *Boards.Sub );

        TestTrue( TEXT( "The edition of the board visited by the two editors is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The first editor focuses the board changed by the undo" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
        TestTrue( TEXT( "The other editor focuses the board changed by the undo" ), OtherToolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
    }

    DestroyTestBoard( OtherRoot );
    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoPanelOfEnteredBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.EditionOfPanelOfEnteredBoardIsUndone", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoPanelOfEnteredBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        // A panel of the board played by A, there before the editor enters this board
        UInteractiveStoryboardBoard* Deep = CreateTestBoard();
        UInteractiveStoryboardBoardPanel* PanelOfSub = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Sub );
        PanelOfSub->SetBoard( Deep );
        Boards.Sub->AddPanel( PanelOfSub );
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Sub, PanelOfSub, FText::FromString( TEXT( "First" ) ) );

        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->HandleListNodeRenamed( PanelKey( PanelOfSub ), FText::FromString( TEXT( "Second" ) ) );
        TestEqual( TEXT( "The panel is renamed before the undo" ), PanelOfSub->GetDisplayName().ToString(), FString( TEXT( "Second" ) ) );

        TestTrue( TEXT( "The renaming is undone" ), GEditor->UndoTransaction() );

        TestEqual( TEXT( "The panel of the entered board has its previous name again" ), PanelOfSub->GetDisplayName().ToString(), FString( TEXT( "First" ) ) );

        DestroyTestBoard( Deep );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoStaysInEnteredBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.EditionOfEnteredBoardIsUndoneInPlace", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoStaysInEnteredBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The value is added to the entered board before the undo" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );

        TestTrue( TEXT( "The addition is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The value is removed from the entered board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ) } );
        TestTrue( TEXT( "The entered board stays focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
        TestTrue( TEXT( "The graph shown is still the graph of the entered board, without the value" ), Toolkit->GetFocusedGraph()->GetBoard() == Boards.Sub && !Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        TestTrue( TEXT( "The list of the Board tab shows the nodes of the entered board, without the value" ), Toolkit->GetBoardNodeList()->GetListedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "In" ) ), OutputKey( TEXT( "OutA" ) ), OutputKey( TEXT( "OutB" ) ) } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoInEnteredBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.EditionOfEnteredBoardIsRedoneInPlace", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoInEnteredBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The addition is redone" ), GEditor->RedoTransaction() );

        TestTrue( TEXT( "The value is in the entered board again" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        TestTrue( TEXT( "The entered board stays focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
        TestNotNull( TEXT( "The graph of the entered board has a node for the value again" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoLeavesBoardNotPlayedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.LeavesBoardNotPlayedAnymoreAfterUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoLeavesBoardNotPlayedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UInteractiveStoryboardBoard* Other = CreateTestBoard();
        {
            // Like the choice of the board of the panel in the Details tab
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            Boards.A->Modify();
            Boards.A->SetBoard( Other );
        }
        TestTrue( TEXT( "The new board of the panel is entered before the undo" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) && Toolkit->GetViewModel()->GetFocusedBoard() == Other );

        TestTrue( TEXT( "The choice of the board of the panel is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The panel plays its first board again" ), Boards.A->GetBoard() == Boards.Sub );
        TestTrue( TEXT( "The board not played anymore by the panel is left for the root board" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
        TestEqual( TEXT( "No board is entered anymore" ), Toolkit->GetViewModel()->GetFocusDepth(), 0 );

        DestroyTestBoard( Other );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoLeavesBoardOfPanelRemovedByRedoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.LeavesBoardOfPanelRemovedByRedo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoLeavesBoardOfPanelRemovedByRedoTest::RunTest( const FString& Parameters )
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
        TestTrue( TEXT( "The board of the restored panel is entered before the redo" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestTrue( TEXT( "The deletion of the panel is redone" ), GEditor->RedoTransaction() );

        TestTrue( TEXT( "The board of the panel removed by the redo is left for the root board" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
        TestEqual( TEXT( "No board is entered anymore" ), Toolkit->GetViewModel()->GetFocusDepth(), 0 );
        TestEqual( TEXT( "The removed panel is not selected" ), Toolkit->GetViewModel()->GetSelectedNodes().Num(), 0 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoIgnoresOtherTransactionsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.KeepsFocusAndSelectionWhenUndoChangesNoBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoIgnoresOtherTransactionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->GetViewModel()->SetSelectedNodes( { InputKey( TEXT( "In" ) ) } );
        // An object which is not in a board, edited in a transaction
        UEdGraph* OtherObject = NewObject<UEdGraph>( GetTransientPackage(), NAME_None, RF_Transactional | RF_Transient );
        {
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            OtherObject->Modify();
            OtherObject->bEditable = !OtherObject->bEditable;
        }
        int32 ChangeCount = 0;
        const FDelegateHandle FocusChangedHandle = Toolkit->GetViewModel()->OnFocusChanged().AddLambda( [&ChangeCount]() { ++ChangeCount; } );
        const FDelegateHandle SelectionChangedHandle = Toolkit->GetViewModel()->OnSelectionChanged().AddLambda( [&ChangeCount]() { ++ChangeCount; } );

        TestTrue( TEXT( "The edition of the other object is undone" ), GEditor->UndoTransaction() );

        TestEqual( TEXT( "Neither the focus nor the selection is broadcast" ), ChangeCount, 0 );
        TestTrue( TEXT( "The entered board stays focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
        TestTrue( TEXT( "The selection is kept" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "In" ) ) } );

        Toolkit->GetViewModel()->OnFocusChanged().Remove( FocusChangedHandle );
        Toolkit->GetViewModel()->OnSelectionChanged().Remove( SelectionChangedHandle );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoDeletedEntryPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.DeletedEntryPanelIsEnteredAgainAfterUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoDeletedEntryPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->GetViewModel()->FocusDepth( 0 );
        // The panel the board was entered from is selected
        ExecuteTestCommand( Toolkit->GetGraphCommands(), FGenericCommands::Get().Delete );
        TestFalse( TEXT( "The deleted panel is not entered before the undo" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestTrue( TEXT( "The deletion is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The root board stays focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Root );
        TestTrue( TEXT( "The panel restored by the undo is entered again" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );
        TestTrue( TEXT( "Its board is focused" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoUndoesLastEditedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.UndoesEditionOfLastEditedBoardOnly", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoUndoesLastEditedBoardTest::RunTest( const FString& Parameters )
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
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddOutputValue();

        TestTrue( TEXT( "The last edition, of the entered board, is undone" ), GEditor->UndoTransaction() );
        TestTrue( TEXT( "The entered board is restored" ), Boards.Sub->GetOutputValues() == TArray<FName> { TEXT( "OutA" ), TEXT( "OutB" ) } );
        TestTrue( TEXT( "The root board keeps its edition, done before" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoClimbSelectsEntryPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.EntryPanelIsSelectedWhenUndoFocusesParentBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoClimbSelectsEntryPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        AddInputValueInTransaction( *Boards.Root );
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );

        TestTrue( TEXT( "The edition of the root board is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The panel the left board was entered from is selected in the root board" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ) } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoFocusesVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.FocusesVisitedBoardChangedByRedo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoFocusesVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        AddInputValueInTransaction( *Boards.Sub );
        GEditor->UndoTransaction();
        Toolkit->GetViewModel()->FocusDepth( 0 );

        TestTrue( TEXT( "The edition of the visited board is redone" ), GEditor->RedoTransaction() );

        TestTrue( TEXT( "The redo changed the visited board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        TestTrue( TEXT( "The visited board, changed by the redo, is focused instead of the root board" ), Toolkit->GetViewModel()->GetFocusedBoard() == Boards.Sub );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
