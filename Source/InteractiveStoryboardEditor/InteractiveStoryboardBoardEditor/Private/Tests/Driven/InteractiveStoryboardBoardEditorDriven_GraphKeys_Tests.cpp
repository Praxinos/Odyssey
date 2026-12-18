// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the keyboard in the graph of the board editor, like
// the user does: the shortcuts of the graph (delete, duplicate, select
// all), and the edition in place of the title of a node (started by
// the rename key or by a click on the title of the selected node,
// validated, refused or cancelled).
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Editor.h"
#include "Editor/Transactor.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "SGraphNode.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/SInlineEditableTextBlock.h"

#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorDrivenTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** What the first steps of a test of the keys of the graph did, for its next steps: they must not send keys which would go elsewhere. */
struct FGraphKeysTestState
{
    /** True if the gesture starting the edition of the title of a node was done: its node was found and shown. */
    bool bIsEditionAsked = false;

    /** True if a name was typed and validated in the title of a node. */
    bool bIsNameValidated = false;

    /** Number of transactions of the editor before the keys of the test. */
    int32 TransactionCount = 0;
};

/**
 * Return the title of a node of the graph shown by the Graph tab of
 * a board editor, the text edited in place, or null.
 *
 * @param NodeId    Id of the widget of the node (see SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node()).
 */
inline TSharedPtr<SInlineEditableTextBlock>
FindGraphKeysNodeTitle( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId )
{
    const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( Toolkit, NodeId );

    // The title of a node is created by the engine: it is the first text edited in place of the widget of the node
    return NodeWidget.IsValid() ? StaticCastSharedPtr<SInlineEditableTextBlock>( FindWidgetOfType( NodeWidget.ToSharedRef(), TEXT( "SInlineEditableTextBlock" ) ) ) : nullptr;
}

/**
 * Return true if the title of a node of the graph is being edited in
 * place.
 *
 * @param NodeId    Id of the widget of the node.
 */
inline bool
IsGraphKeysNodeTitleEdited( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId )
{
    const TSharedPtr<SInlineEditableTextBlock> Title = FindGraphKeysNodeTitle( Toolkit, NodeId );

    return Title.IsValid() && Title->IsInEditMode();
}

/**
 * Click on the title of a node of the graph, then press the rename
 * key, like the user does: the click selects the node and gives the
 * keyboard to the graph, and the key starts the edition in place of
 * the title, on a next tick.
 *
 * @param NodeId    Id of the widget of the node.
 * @return          False if the node has no widget, or is not shown: nothing is then done.
 */
inline bool
PressGraphKeysRenameKeyOnNode( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId )
{
    const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( Toolkit, NodeId );
    FVector2D NodePoint;
    // In the title of the node, away from its pins
    if( !NodeWidget.IsValid() || !GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) )
        return false;

    SimulateClick( NodePoint );
    SimulateKey( EKeys::F2 );

    return true;
}

/**
 * End the edition in place of the title of a node of the graph, if
 * any, with the Escape key, like the user does: a test must not leave
 * a title being edited, nor its error shown.
 *
 * @param NodeId    Id of the widget of the node.
 */
inline void
CancelGraphKeysNodeTitleEdition( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId )
{
    // While the text of the title is selected, a first press only unselects it
    for( int32 PressIndex = 0; PressIndex < 2 && IsGraphKeysNodeTitleEdited( Toolkit, NodeId ); ++PressIndex )
    {
        SimulateKey( EKeys::Escape );
    }
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysDeleteKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.DeleteKeyDeletesClickedNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysDeleteKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            // The click selects the node, and gives the keyboard to the graph
            SimulateClick( NodePoint );
            TestTrue( TEXT( "The clicked node is selected" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Editor->Boards.B ) } );

            SimulateKey( EKeys::Delete );

            TestTrue( TEXT( "The Delete key removes the clicked panel from the board" ), Editor->Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Editor->Boards.A } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysDeleteSeveralTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.DeleteKeyDeletesSelectedNodesInOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysDeleteSeveralTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SGraphNode> NodeWidgetOfA = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        const TSharedPtr<SGraphNode> NodeWidgetOfB = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
        FVector2D PointOfA;
        FVector2D PointOfB;
        if( TestTrue( TEXT( "The nodes of the two panels have widgets" ), NodeWidgetOfA.IsValid() && NodeWidgetOfB.IsValid() )
            && TestTrue( TEXT( "The node of the first panel is shown" ), GetWidgetPointOnScreen( NodeWidgetOfA.ToSharedRef(), FVector2f( 0.5f, 0.12f ), PointOfA ) )
            && TestTrue( TEXT( "The node of the second panel is shown" ), GetWidgetPointOnScreen( NodeWidgetOfB.ToSharedRef(), FVector2f( 0.5f, 0.12f ), PointOfB ) ) )
        {
            // A click with the Control key down adds the clicked node to the selection
            SimulateClick( PointOfA );
            SimulateClickWith( PointOfB, EKeys::LeftMouseButton, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );
            TestTrue( TEXT( "The two clicked nodes are selected" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Editor->Boards.A ), PanelKey( Editor->Boards.B ) } );
            const int32 TransactionCount = GEditor->Trans->GetQueueLength();

            SimulateKey( EKeys::Delete );

            TestTrue( TEXT( "The Delete key removes the two selected panels from the board" ), Editor->Boards.Root->GetPanels().IsEmpty() );
            TestEqual( TEXT( "The deletion of the selected nodes is one transaction" ), GEditor->Trans->GetQueueLength(), TransactionCount + 1 );

            TestTrue( TEXT( "The deletion is undone" ), GEditor->UndoTransaction() );
            TestTrue( TEXT( "The two panels are back in the board after one undo" ), Editor->Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Editor->Boards.A, Editor->Boards.B } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysDuplicateKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.ControlDKeyDuplicatesClickedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysDuplicateKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            SimulateClick( NodePoint );
            SimulateKeyWith( EKeys::D, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );

            TestEqual( TEXT( "The D key with the Control key down adds a copy of the clicked panel to the board" ), Editor->Boards.Root->GetPanels().Num(), 3 );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysSelectAllKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.ControlAKeySelectsAllNodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysSelectAllKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // An empty place of the graph: its nodes are on the left and at the top
        const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( *Editor->Toolkit );
        const TSharedPtr<SWidget> GraphEditorBox = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::GraphEditorBox ) : nullptr;
        // The panel of the graph is created by the engine
        const TSharedPtr<SWidget> GraphPanel = GraphEditorBox.IsValid() ? FindWidgetOfType( GraphEditorBox.ToSharedRef(), TEXT( "SGraphPanel" ) ) : nullptr;
        FVector2D EmptyPoint;
        if( TestTrue( TEXT( "The Graph tab shows a graph" ), GraphPanel.IsValid() ) && TestTrue( TEXT( "The graph is shown, with an empty place under its nodes" ), GetEmptyPointOfGraphPanel( GraphPanel.ToSharedRef(), EmptyPoint ) ) )
        {
            // The click gives the keyboard to the graph, and selects nothing
            SimulateClick( EmptyPoint );
            TestTrue( TEXT( "No node is selected after a click on an empty place of the graph" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

            SimulateKeyWith( EKeys::A, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );

            // In the order of the nodes of the graph: the input values, the panels, then the output values
            TestTrue( TEXT( "The A key with the Control key down selects all the nodes of the board" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Editor->Boards.A ), PanelKey( Editor->Boards.B ), OutputKey( TEXT( "End" ) ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysTypedNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.NameTypedAfterRenameKeyRenamesNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysTypedNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphKeysTestState> State = MakeShared<FGraphKeysTestState>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // The rename key starts the edition in place of the title of the selected node, on a next tick
        State->bIsEditionAsked = TestTrue( TEXT( "The node of the panel is shown" ), PressGraphKeysRenameKeyOnNode( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // Without edition, the typed keys would go to the graph
        if( State->bIsEditionAsked && TestTrue( TEXT( "The rename key starts the edition in place of the title of the clicked node" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) ) ) )
        {
            // The title is selected when its edition starts: the typed text replaces it
            SimulateTyping( TEXT( "Hall" ) );
            SimulateKey( EKeys::Enter );

            TestEqual( TEXT( "The panel has the name typed in its title" ), Editor->Boards.B->GetDisplayName().ToString(), FString( TEXT( "Hall" ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysTypedValueNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.NameTypedAfterRenameKeyRenamesValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysTypedValueNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphKeysTestState> State = MakeShared<FGraphKeysTestState>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        State->bIsEditionAsked = TestTrue( TEXT( "The node of the input value is shown" ), PressGraphKeysRenameKeyOnNode( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // Without edition, the typed keys would go to the graph
        if( State->bIsEditionAsked && TestTrue( TEXT( "The rename key starts the edition in place of the title of the clicked node" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) ) )
        {
            // The title is selected when its edition starts: the typed text replaces it
            SimulateTyping( TEXT( "Begin" ) );
            SimulateKey( EKeys::Enter );

            TestTrue( TEXT( "The input value has the name typed in the title of its node" ), Editor->Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Begin" ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysSecondClickOnTitleTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.SecondClickOnTitleOfSelectedNodeStartsRename", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysSecondClickOnTitleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphKeysTestState> State = MakeShared<FGraphKeysTestState>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // The text of the title itself, not the bar around it: the text is what starts the edition
        const TSharedPtr<SInlineEditableTextBlock> Title = FindGraphKeysNodeTitle( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) );
        FVector2D TitlePoint;
        if( TestTrue( TEXT( "The node of the input value has a title" ), Title.IsValid() ) && TestTrue( TEXT( "The title is shown" ), GetWidgetPointOnScreen( Title.ToSharedRef(), FVector2f( 0.5f, 0.5f ), TitlePoint ) ) )
        {
            // The first click selects the node, and gives the keyboard to the graph
            SimulateClick( TitlePoint );
            TestTrue( TEXT( "The clicked node is selected" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ) } );

            // Two separate clicks, not a double click, which opens the node
            SimulateClick( TitlePoint );
            State->bIsEditionAsked = true;
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( []()
    {
        // The title waits half a second after the click before starting its edition, on a tick: it is given one more step
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        if( State->bIsEditionAsked )
        {
            TestTrue( TEXT( "A click on the title of the only selected node starts the edition in place of the title" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) );

            CancelGraphKeysNodeTitleEdition( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysOtherValueNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.NameOfOtherValueTypedAfterRenameKeyIsRefused", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysOtherValueNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    // The root board has one input value: it gets another, its node under the node of the first, on the grid of the graph
    TestTrue( TEXT( "A second input value is added to the board" ), FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Editor->Boards.Root, TEXT( "Other" ), FIntPoint( 0, 320 ) ) );

    const TSharedRef<FGraphKeysTestState> State = MakeShared<FGraphKeysTestState>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        State->bIsEditionAsked = TestTrue( TEXT( "The node of the input value is shown" ), PressGraphKeysRenameKeyOnNode( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // Without edition, the typed keys would go to the graph
        if( State->bIsEditionAsked && TestTrue( TEXT( "The rename key starts the edition in place of the title of the clicked node" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) ) )
        {
            SimulateTyping( TEXT( "Other" ) );
            SimulateKey( EKeys::Enter );
            State->bIsNameValidated = true;

            TestTrue( TEXT( "The input value keeps its name when the name typed in its title is the name of another input value" ), Editor->Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Other" ) } );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        if( State->bIsNameValidated )
        {
            CancelGraphKeysNodeTitleEdition( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysEmptyValueNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.EmptyNameValidatedAfterRenameKeyIsRefused", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysEmptyValueNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphKeysTestState> State = MakeShared<FGraphKeysTestState>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        State->bIsEditionAsked = TestTrue( TEXT( "The node of the input value is shown" ), PressGraphKeysRenameKeyOnNode( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // Without edition, the Delete key would go to the graph, and delete the selected node
        if( State->bIsEditionAsked && TestTrue( TEXT( "The rename key starts the edition in place of the title of the clicked node" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) ) )
        {
            // The title is selected when its edition starts: the Delete key empties it
            SimulateKey( EKeys::Delete );
            SimulateKey( EKeys::Enter );
            State->bIsNameValidated = true;

            TestTrue( TEXT( "The input value keeps its name when the name validated in its title is empty" ), Editor->Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        if( State->bIsNameValidated )
        {
            CancelGraphKeysNodeTitleEdition( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysEscapeKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.EscapeKeyAfterTypedNameRenamesNothing", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysEscapeKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphKeysTestState> State = MakeShared<FGraphKeysTestState>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // The panel A is named Intro by the fixture
        State->bIsEditionAsked = TestTrue( TEXT( "The node of the panel is shown" ), PressGraphKeysRenameKeyOnNode( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // Without edition, the typed keys would go to the graph
        if( State->bIsEditionAsked && TestTrue( TEXT( "The rename key starts the edition in place of the title of the clicked node" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) ) ) )
        {
            SimulateTyping( TEXT( "Hall" ) );
            SimulateKey( EKeys::Escape );

            TestEqual( TEXT( "The panel keeps its name when the Escape key cancels the edition of its title" ), Editor->Boards.A->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );
            TestFalse( TEXT( "The Escape key ends the edition of the title" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphKeysUnchangedNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphKeys.EnterKeyOnUnchangedTitleOpensNoTransaction", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphKeysUnchangedNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenTestEditor> Editor = MakeShared<FDrivenTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    const TSharedRef<FGraphKeysTestState> State = MakeShared<FGraphKeysTestState>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        State->TransactionCount = GEditor->Trans->GetQueueLength();
        State->bIsEditionAsked = TestTrue( TEXT( "The node of the input value is shown" ), PressGraphKeysRenameKeyOnNode( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, State]()
    {
        // Without edition, the Enter key would go to the graph
        if( State->bIsEditionAsked && TestTrue( TEXT( "The rename key starts the edition in place of the title of the clicked node" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) ) )
        {
            SimulateKey( EKeys::Enter );

            TestFalse( TEXT( "The Enter key ends the edition of the title" ), IsGraphKeysNodeTitleEdited( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Input" ), TEXT( "Start" ) ) ) );
            TestTrue( TEXT( "The input value keeps its name when its title is validated as is" ), Editor->Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
            TestEqual( TEXT( "A title validated as is opens no transaction" ), GEditor->Trans->GetQueueLength(), State->TransactionCount );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
