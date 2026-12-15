// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo in the board editor.
//
// Unlike the other tests of the board editor, these tests open
// transactions, and undo or redo them: they are all in this file, and
// their names start with Undo.

#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Editor.h"
#include "Editor/Transactor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/InteractiveStoryboardBoardGraphSchema.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorTestUtils.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** Forget the transactions of the editor: the transactions of a test must not be undone by another test. */
inline void
ResetTestTransactions()
{
    if( GEditor )
    {
        GEditor->ResetTransaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
    }
}

/** Add an input value with a default name (Input) to a board, in its own transaction. */
inline void
AddInputValueInTransaction( UInteractiveStoryboardBoard& Board )
{
    const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
    FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( Board, FIntPoint( 0, 0 ) );
}

/** Return the name of the last transaction of the editor, or an empty name without transaction. */
inline FString
GetLastTestTransactionName()
{
    const UTransactor* Transactor = GEditor ? GEditor->Trans : nullptr;
    const FTransaction* Transaction = Transactor && Transactor->GetQueueLength() > 0 ? Transactor->GetTransaction( Transactor->GetQueueLength() - 1 ) : nullptr;

    return Transaction ? Transaction->GetTitle().ToString() : FString();
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoContextActionSelectsNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.ContextMenuActionSelectsNewNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoContextActionSelectsNodeTest::RunTest( const FString& Parameters )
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

        // The action is performed like the context menu of the graph does: it opens its own transaction
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Input Value" ) );
        if( TestTrue( TEXT( "The context menu of the graph adds an input value" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), nullptr, FVector2f( -320.f, 48.f ) );

            TestTrue( TEXT( "The input value added by the context menu is the only selected node" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey>( { InputKey( TEXT( "Input" ) ) } ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoContextActionFromPinSelectsPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.ContextMenuActionFromPinSelectsNewPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoContextActionFromPinSelectsPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Boards.B ) } );

        // The action is performed like the menu opened by a pin dragged in the graph does: it opens its own transaction
        UEdGraphPin* UnlinkedPin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Board Panel" ), UnlinkedPin );
        if( TestNotNull( TEXT( "The panel has an output pin without link" ), UnlinkedPin ) && TestTrue( TEXT( "Dragged from an output pin, the menu adds a board panel" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), UnlinkedPin, FVector2f( 900.f, 0.f ) );

            const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
            if( TestEqual( TEXT( "The panel is added to the root board" ), Panels.Num(), 3 ) )
            {
                TestTrue( TEXT( "The panel added from a dragged pin is the only selected node" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey>( { PanelKey( Panels[2] ) } ) );
            }
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
