// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the selection of the board
// editor, and of its details.
//
// Unlike the Core tests of the board editor, these tests open
// transactions, and undo or redo them: they are in the Undo folder,
// and their names start with Undo.

#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorUndoTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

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

#endif // WITH_DEV_AUTOMATION_TESTS
