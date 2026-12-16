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
#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"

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
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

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

/** Return the number of transactions of the editor which can be undone. */
inline int32
GetTestTransactionCount()
{
    const UTransactor* Transactor = GEditor ? GEditor->Trans : nullptr;

    return Transactor ? Transactor->GetQueueLength() - Transactor->GetUndoCount() : 0;
}

/** Make the editions of the root board of test boards, and of its panels, captured by the transactions. */
inline void
MakeTestBoardsTransactional( FTestBoards& Boards )
{
    Boards.Root->SetFlags( RF_Transactional );
    Boards.A->SetFlags( RF_Transactional );
    Boards.B->SetFlags( RF_Transactional );
}

/** Execute a command of the board editor, like its shortcut or its menu entry does; return false if it cannot be executed. */
inline bool
ExecuteTestCommand( const TSharedPtr<FUICommandList>& Commands, const TSharedPtr<FUICommandInfo>& Command )
{
    return Commands.IsValid() && Command.IsValid() && Commands->TryExecuteAction( Command.ToSharedRef() );
}

/** Return true if, in a graph, the pin of a source of links is connected to the pin of a target. */
inline bool
HasConnection( const UInteractiveStoryboardBoardGraph& Graph, const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target )
{
    const UEdGraphPin* SourcePin = Graph.FindEndpointPin( Source, /* bIsSource */ true );
    UEdGraphPin* TargetPin = Graph.FindEndpointPin( Target, /* bIsSource */ false );

    return SourcePin && TargetPin && SourcePin->LinkedTo.Contains( TargetPin );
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

//---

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoGraphFollowsUndoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.GraphFollowsUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoGraphFollowsUndoTest::RunTest( const FString& Parameters )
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
        TestNotNull( TEXT( "The added value has a node before the undo" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );

        TestTrue( TEXT( "The addition of the value is undone" ), GEditor->UndoTransaction() );

        TestNull( TEXT( "The graph has no node anymore for the value removed by the undo" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        TestEqual( TEXT( "The graph has the four nodes of the board again" ), Toolkit->GetFocusedGraph()->Nodes.Num(), 4 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoGraphFollowsRedoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.GraphFollowsRedo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoGraphFollowsRedoTest::RunTest( const FString& Parameters )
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
        GEditor->UndoTransaction();

        TestTrue( TEXT( "The addition of the value is redone" ), GEditor->RedoTransaction() );

        TestNotNull( TEXT( "The graph has a node again for the value added by the redo" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        TestEqual( TEXT( "The graph has five nodes" ), Toolkit->GetFocusedGraph()->Nodes.Num(), 5 );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoGraphConnectionsFollowUndoTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.GraphConnectionsFollowUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoGraphConnectionsFollowUndoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        {
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            FInteractiveStoryboardBoardEditorOperations::Unlink( *Boards.Root, PanelValue( Boards.A, TEXT( "OutA" ) ) );
        }
        TestFalse( TEXT( "The pins are not connected before the undo" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

        TestTrue( TEXT( "The removal of the link is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The pins of the link restored by the undo are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneValueOfBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.PinsOfBoardPanelFollowUndoneValueOfItsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneValueOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UInteractiveStoryboardBoardGraph* RootGraph = Toolkit->GetFocusedGraph();
        // The board played by the panels is visited, so its editions are captured by the transactions
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->GetViewModel()->FocusDepth( 0 );
        {
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Sub, TEXT( "OutC" ), FIntPoint( 0, 0 ) );
        }
        TestNotNull( TEXT( "The panel has a pin for the new value of its board before the undo" ), RootGraph->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );

        TestTrue( TEXT( "The addition of the value is undone" ), GEditor->UndoTransaction() );

        TestNull( TEXT( "The panel has no pin anymore for the value removed from its board by the undo" ), RootGraph->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );
        TestTrue( TEXT( "The connections of the panel are kept" ), HasConnection( *RootGraph, PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesCreatedLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesLinkCreatedInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesCreatedLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The graph editor opens the transaction of a connection dragged by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            TestTrue( TEXT( "The link is created before the undo" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );

            TestTrue( TEXT( "The creation of the link is undone" ), GEditor->UndoTransaction() );

            TestFalse( TEXT( "The link is removed from the board" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestFalse( TEXT( "The pins are not connected anymore" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoCreatesLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoCreatesLinkAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoCreatesLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The graph editor opens the transaction of a connection dragged by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The creation of the link is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The link is in the board again" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The pins are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresReplacedLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinkReplacedInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresReplacedLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The source is already linked to the other panel: its link is replaced
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            TestTrue( TEXT( "The link is replaced before the undo" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) && !Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );

            TestTrue( TEXT( "The replacement of the link is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The replaced link is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
            TestFalse( TEXT( "The new link is removed" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The pins of the replaced link are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresNodeLinksTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinksOfNodeBrokenInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresNodeLinksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakNodeLinks( *NodeOfA );
            TestEqual( TEXT( "The three links of the panel are removed before the undo" ), Boards.Root->GetLinks().Num(), 1 );

            TestTrue( TEXT( "The removal of the links of the node is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The link to the panel is back" ), Boards.HasLink( BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
            TestTrue( TEXT( "The first link from the panel is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
            TestTrue( TEXT( "The second link from the panel is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The pins of a restored link are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresPinLinksTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinksOfPinBrokenInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresPinLinksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* PinOfEnd = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The output value of the board has a pin" ), PinOfEnd ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakPinLinks( *PinOfEnd, /* bSendsNodeNotifcation */ true );
            TestEqual( TEXT( "The two links to the value are removed before the undo" ), Boards.Root->GetLinks().Num(), 2 );

            TestTrue( TEXT( "The removal of the links of the pin is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The first link to the value is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The second link to the value is back" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestEqual( TEXT( "The board has its four links again" ), Boards.Root->GetLinks().Num(), 4 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresSingleLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresLinkBrokenInGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresSingleLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutA" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakSinglePinLink( SourcePin, TargetPin );
            TestFalse( TEXT( "The link is removed before the undo" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

            TestTrue( TEXT( "The removal of the link is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The link is back" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestEqual( TEXT( "The board has its four links again" ), Boards.Root->GetLinks().Num(), 4 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresPanelPositionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresPositionOfMovedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresPanelPositionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( *Boards.Root, Boards.A, FIntPoint( 120, -60 ) );
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfA, FVector2f( 500.f, 300.f ) );
            }
            TestTrue( TEXT( "The new position is stored before the undo" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 500, 300 ) ) );

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The panel has its first position again" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 120, -60 ) ) );
            const UEdGraphNode* RestoredNodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
            TestTrue( TEXT( "The node of the panel is at its first position again" ), RestoredNodeOfA && RestoredNodeOfA->NodePosX == 120 && RestoredNodeOfA->NodePosY == -60 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoUnplacesPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.MovedPanelNeverPlacedIsNotPlacedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoUnplacesPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfA, FVector2f( 500.f, 300.f ) );
            }

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestFalse( TEXT( "The panel has no stored position anymore" ), Boards.A->GetEditorNodePosition().IsSet() );
            // First panel of the column of the panels
            const UEdGraphNode* RestoredNodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
            TestTrue( TEXT( "The node of the panel is back in its column" ), RestoredNodeOfA && RestoredNodeOfA->NodePosX == 400 && RestoredNodeOfA->NodePosY == 0 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRestoresValuePositionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RestoresPositionOfMovedValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRestoresValuePositionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( *Boards.Root, TEXT( "Start" ), FIntPoint( -300, 20 ) );
        UEdGraphNode* NodeOfStart = Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Start" ) );
        if( TestNotNull( TEXT( "The input value has a node" ), NodeOfStart ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfStart, FVector2f( -80.f, 240.f ) );
            }
            TestTrue( TEXT( "The new position is stored before the undo" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -80, 240 ) ) );

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The value has its first position again" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ) == TOptional<FIntPoint>( FIntPoint( -300, 20 ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoMovesPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoMovesPanelAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoMovesPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfA, FVector2f( 500.f, 300.f ) );
            }
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The move of the node is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The panel has its new position again" ), Boards.A->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 500, 300 ) ) );
            const UEdGraphNode* MovedNodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
            TestTrue( TEXT( "The node of the panel is at its new position again" ), MovedNodeOfA && MovedNodeOfA->NodePosX == 500 && MovedNodeOfA->NodePosY == 300 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoUnplacesValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.MovedOutputValueNeverPlacedIsNotPlacedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoUnplacesValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfEnd = Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "End" ) );
        if( TestNotNull( TEXT( "The output value has a node" ), NodeOfEnd ) )
        {
            {
                // The graph editor opens the transaction of the nodes moved by the user
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->SetNodePosition( NodeOfEnd, FVector2f( 900.f, 300.f ) );
            }
            TestTrue( TEXT( "The new position is stored before the undo" ), Boards.Root->GetOutputValueNodePosition( TEXT( "End" ) ) == TOptional<FIntPoint>( FIntPoint( 900, 300 ) ) );

            TestTrue( TEXT( "The move of the node is undone" ), GEditor->UndoTransaction() );

            TestFalse( TEXT( "The value has no stored position anymore" ), Boards.Root->GetOutputValueNodePosition( TEXT( "End" ) ).IsSet() );
            // First value of the column of the output values, the third column
            const UEdGraphNode* RestoredNodeOfEnd = Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "End" ) );
            TestTrue( TEXT( "The node of the value is back in its column" ), RestoredNodeOfEnd && RestoredNodeOfEnd->NodePosX == 800 && RestoredNodeOfEnd->NodePosY == 0 );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoBreaksNodeLinksTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoBreaksLinksOfNodeAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoBreaksNodeLinksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphNode* NodeOfA = Toolkit->GetFocusedGraph()->FindPanelNode( Boards.A );
        if( TestNotNull( TEXT( "The panel has a node" ), NodeOfA ) )
        {
            GetDefault<UInteractiveStoryboardBoardGraphSchema>()->BreakNodeLinks( *NodeOfA );
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The removal of the links of the node is redone" ), GEditor->RedoTransaction() );

            TestEqual( TEXT( "The three links of the panel are removed again" ), Boards.Root->GetLinks().Num(), 1 );
            TestFalse( TEXT( "The pins of a removed link are not connected anymore" ), HasConnection( *Toolkit->GetFocusedGraph(), BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoReplacesLinkTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoReplacesLinkAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoReplacesLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* SourcePin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true );
        UEdGraphPin* TargetPin = Toolkit->GetFocusedGraph()->FindEndpointPin( BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
        if( TestNotNull( TEXT( "The value of the panel has a pin" ), SourcePin ) && TestNotNull( TEXT( "The output value of the board has a pin" ), TargetPin ) )
        {
            {
                // The source is already linked to the other panel: its link is replaced
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
                GetDefault<UInteractiveStoryboardBoardGraphSchema>()->TryCreateConnection( SourcePin, TargetPin );
            }
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The replacement of the link is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The new link is back" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestFalse( TEXT( "The replaced link is removed again" ), Boards.HasLink( PanelValue( Boards.A, TEXT( "OutA" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ) );
            TestTrue( TEXT( "The pins of the new link are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.A, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoPinsFollowUnvisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.PinsOfBoardPanelFollowUndoOfBoardNeverVisited", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoPinsFollowUnvisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        // Like a board edited in its own editor: the editor of the root board never focused it
        Boards.Sub->SetFlags( RF_Transactional );
        {
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Sub, TEXT( "OutC" ), FIntPoint( 0, 0 ) );
        }
        TestNotNull( TEXT( "The panel has a pin for the new value of its board before the undo" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );

        TestTrue( TEXT( "The addition of the value is undone" ), GEditor->UndoTransaction() );

        TestNull( TEXT( "The panel has no pin anymore for the value removed from its board by the undo" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.A, TEXT( "OutC" ) ), /* bIsSource */ true ) );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesNodeAddedFromGraphTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesNodeAddedFromGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesNodeAddedFromGraphTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Input Value" ) );
        if( TestTrue( TEXT( "The context menu of the graph adds an input value" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), nullptr, FVector2f( -320.f, 48.f ) );
            TestTrue( TEXT( "The value is added before the undo" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );

            TestTrue( TEXT( "The addition from the graph is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The value is removed from the board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
            TestNull( TEXT( "The value has no node anymore" ), Toolkit->GetFocusedGraph()->FindInputValueNode( TEXT( "Input" ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRedoAddsNodeFromGraphTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RedoAddsNodeFromGraphAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRedoAddsNodeFromGraphTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Output Value" ) );
        if( TestTrue( TEXT( "The context menu of the graph adds an output value" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), nullptr, FVector2f( 880.f, 48.f ) );
            GEditor->UndoTransaction();

            TestTrue( TEXT( "The addition from the graph is redone" ), GEditor->RedoTransaction() );

            TestTrue( TEXT( "The value is in the board again" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
            TestNotNull( TEXT( "The value has a node again" ), Toolkit->GetFocusedGraph()->FindOutputValueNode( TEXT( "Output" ) ) );
            TestTrue( TEXT( "The position chosen in the graph is stored again" ), Boards.Root->GetOutputValueNodePosition( TEXT( "Output" ) ) == TOptional<FIntPoint>( FIntPoint( 880, 48 ) ) );
        }
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesValueAddedFromPinTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesValueAndLinkAddedFromPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesValueAddedFromPinTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* UnlinkedPin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Output Value" ), UnlinkedPin );
        if( TestNotNull( TEXT( "The panel has an output pin without link" ), UnlinkedPin ) && TestTrue( TEXT( "Dragged from an output pin, the menu adds an output value" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), UnlinkedPin, FVector2f( 900.f, 200.f ) );
            TestTrue( TEXT( "The value is added and linked to the pin before the undo" ), Boards.HasLink( PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "Output" ) ) ) );

            TestTrue( TEXT( "The addition from the pin is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The value is removed from the board, in one step" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
            TestEqual( TEXT( "The link to the value is removed in the same step: the board has its four links" ), Boards.Root->GetLinks().Num(), 4 );
            TestEqual( TEXT( "Nothing is left to undo" ), GetTestTransactionCount(), 0 );
        }
    }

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoDetailsShowBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.DetailsShowBoardWhenUndoRemovesSelectedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoDetailsShowBoardTest::RunTest( const FString& Parameters )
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
        TestEqual( TEXT( "The Details tab shows the added panel, selected, before the undo" ), Toolkit->GetViewModel()->GetDetailsObjects().Num(), 1 );
        TestFalse( TEXT( "The Details tab does not show the board before the undo" ), Toolkit->GetViewModel()->GetDetailsObjects().Contains( Boards.Root ) );

        TestTrue( TEXT( "The addition of the selected panel is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The Details tab shows the board, not the removed panel" ), Toolkit->GetViewModel()->GetDetailsObjects() == TArray<UObject*> { Boards.Root } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoRemovesPanelAddedFromPinTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.RemovesPanelAndLinkAddedFromPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoRemovesPanelAddedFromPinTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        UEdGraphPin* UnlinkedPin = Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutB" ) ), /* bIsSource */ true );
        const TSharedPtr<FEdGraphSchemaAction> Action = FindContextAction( *Toolkit->GetFocusedGraph(), TEXT( "Add Board Panel" ), UnlinkedPin );
        if( TestNotNull( TEXT( "The panel has an output pin without link" ), UnlinkedPin ) && TestTrue( TEXT( "Dragged from an output pin, the menu adds a board panel" ), Action.IsValid() ) )
        {
            Action->PerformAction( Toolkit->GetFocusedGraph(), UnlinkedPin, FVector2f( 900.f, 200.f ) );
            TestEqual( TEXT( "The panel is added before the undo" ), Boards.Root->GetPanels().Num(), 3 );

            TestTrue( TEXT( "The addition from the pin is undone" ), GEditor->UndoTransaction() );

            TestTrue( TEXT( "The panel is removed from the board, in one step" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.A, Boards.B } );
            TestEqual( TEXT( "Nothing is left to undo" ), GetTestTransactionCount(), 0 );
        }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoSelectionLosesRemovedNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.SelectionKeepsOnlyNodesLeftByUndo", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoSelectionLosesRemovedNodeTest::RunTest( const FString& Parameters )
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
        Toolkit->GetViewModel()->SetSelectedNodes( { InputKey( TEXT( "Input" ) ), PanelKey( Boards.B ) } );

        TestTrue( TEXT( "The addition of the selected value is undone" ), GEditor->UndoTransaction() );

        TestTrue( TEXT( "The node still in the board stays selected, alone" ), Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.B ) } );
        TestTrue( TEXT( "The list of the Board tab has the same selection" ), Toolkit->GetBoardNodeList()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.B ) } );
    }

    Boards.Destroy();
    ResetTestTransactions();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoSelectionBroadcastOnceTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.SelectionChangedByUndoIsBroadcastOnce", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoSelectionBroadcastOnceTest::RunTest( const FString& Parameters )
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
        int32 SelectionChangeCount = 0;
        const FDelegateHandle SelectionChangedHandle = Toolkit->GetViewModel()->OnSelectionChanged().AddLambda( [&SelectionChangeCount]() { ++SelectionChangeCount; } );

        TestTrue( TEXT( "The addition of the selected value is undone" ), GEditor->UndoTransaction() );

        TestEqual( TEXT( "The change of the selection is broadcast once" ), SelectionChangeCount, 1 );

        Toolkit->GetViewModel()->OnSelectionChanged().Remove( SelectionChangedHandle );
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneChoiceOfBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.PinsOfBoardPanelFollowUndoneChoiceOfItsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoPinsFollowUndoneChoiceOfBoardTest::RunTest( const FString& Parameters )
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
        Other->SetInputValues( { TEXT( "Enter" ) } );
        {
            // Like the edition of the board of the panel in the Details tab
            const FScopedTransaction Transaction( FText::FromString( TEXT( "Test of the board editor" ) ) );
            Boards.B->Modify();
            Boards.B->SetBoard( Other );
            FPropertyChangedEvent PropertyChangedEvent( nullptr );
            FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast( Boards.B, PropertyChangedEvent );
        }
        TestNull( TEXT( "The panel has no pin anymore for a value of its first board before the undo" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutA" ) ), /* bIsSource */ true ) );

        TestTrue( TEXT( "The edition of the panel is undone" ), GEditor->UndoTransaction() );

        TestNotNull( TEXT( "The panel has the pins of its first board again" ), Toolkit->GetFocusedGraph()->FindEndpointPin( PanelValue( Boards.B, TEXT( "OutA" ) ), /* bIsSource */ true ) );
        TestTrue( TEXT( "The pins of a link of the panel are connected again" ), HasConnection( *Toolkit->GetFocusedGraph(), PanelValue( Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );

        DestroyTestBoard( Other );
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorUndoAddInEnteredBoardNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Undo.AddTransactionNamesEnteredBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorUndoAddInEnteredBoardNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    ResetTestTransactions();
    FTestBoards Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) && TestNotNull( TEXT( "The editor shows the graph of the root board" ), Toolkit->GetFocusedGraph() ) )
    {
        // The two boards of the test have the same name: the entered board gets its own
        Boards.Sub->Rename( TEXT( "SubBoard" ), nullptr, REN_DontCreateRedirectors | REN_NonTransactional );
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );

        Toolkit->AddInputValue();

        TestEqual( TEXT( "The transaction of an addition names the entered board, not the root board" ), GetLastTestTransactionName(), FString( TEXT( "Add Input Value in SubBoard" ) ) );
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
