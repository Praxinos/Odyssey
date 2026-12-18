// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the context menus of the graph of the board editor,
// like the user does with the mouse: a right click in an empty place
// of the graph, on a node or on a pin, then a click on an entry of
// the menu.
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "EdGraph/EdGraphPin.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Layout/WidgetPath.h"
#include "Misc/AutomationTest.h"
#include "SGraphNode.h"
#include "SGraphPin.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardBoardTypes.h"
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

/** What the previous steps of a test of the menus of the graph did: a step sends no input when the step before failed. */
struct FGraphMenusTestSteps
{
    /** True once the right click opening the menu is done. */
    bool bIsMenuOpened = false;
};

/** Return the panel of the graph shown by the Graph tab of a board editor, or null. */
inline TSharedPtr<SWidget>
FindGraphMenusGraphPanel( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( Toolkit );
    const TSharedPtr<SWidget> GraphEditorBox = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::GraphEditorBox ) : nullptr;

    // The panel of the graph is created by the engine
    return GraphEditorBox.IsValid() ? FindWidgetOfType( GraphEditorBox.ToSharedRef(), TEXT( "SGraphPanel" ) ) : nullptr;
}

/**
 * Return the text of the entry of an opened menu with a label, or
 * null.
 *
 * Only the windows of the menus are searched: a label like Delete
 * may be shown elsewhere in the editor. Only a shown text is an
 * entry: a menu also holds texts with the same label which are not
 * drawn.
 */
inline TSharedPtr<SWidget>
FindGraphMenusEntry( const FString& Label )
{
    TArray<TSharedRef<SWindow>> Windows;
    FSlateApplication::Get().GetAllVisibleWindowsOrdered( Windows );
    for( const TSharedRef<SWindow>& Window : Windows )
    {
        if( Window->GetType() != EWindowType::Menu )
            continue;

        const TSharedPtr<SWidget> Found = FindWidget( Window, [&Label]( const TSharedRef<SWidget>& Widget )
        {
            FVector2D ShownPoint;
            return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString() == Label && GetWidgetPointOnScreen( Widget, FVector2f( 0.5f, 0.5f ), ShownPoint );
        } );
        if( Found.IsValid() )
            return Found;
    }

    return nullptr;
}

/**
 * Return true if the entry of a menu can be clicked.
 *
 * The text of an entry is never disabled itself: the entry holding
 * it is, so the widgets from the window to the text are all checked.
 */
inline bool
IsGraphMenusEntryEnabled( const TSharedRef<SWidget>& EntryText )
{
    FWidgetPath EntryPath;
    if( !FSlateApplication::Get().FindPathToWidget( EntryText, EntryPath, EVisibility::All ) )
        return false;

    for( int32 WidgetIndex = 0; WidgetIndex < EntryPath.Widgets.Num(); ++WidgetIndex )
    {
        if( !EntryPath.Widgets[WidgetIndex].Widget->IsEnabled() )
            return false;
    }

    return true;
}

/**
 * Click with the right button of the mouse in an empty place of the
 * graph of a board editor: its nodes are on the left and at the top.
 *
 * @return  False, with an error of the test, if the graph is not shown: nothing is clicked.
 */
inline bool
RightClickInGraphMenusEmptyPlace( FAutomationTestBase& Test, FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<SWidget> GraphPanel = FindGraphMenusGraphPanel( Toolkit );
    FVector2D EmptyPoint;
    if( !Test.TestTrue( TEXT( "The Graph tab shows a graph" ), GraphPanel.IsValid() ) || !Test.TestTrue( TEXT( "The graph is shown, with an empty place under its nodes" ), GetEmptyPointOfGraphPanel( GraphPanel.ToSharedRef(), EmptyPoint ) ) )
        return false;

    SimulateClickWith( EmptyPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );
    return true;
}

/**
 * Click with the right button of the mouse on the title of a node of
 * the graph of a board editor, away from its pins.
 *
 * @param NodeId    Id of the widget of the node (see SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node()).
 * @return          False, with an error of the test, if the node is not shown: nothing is clicked.
 */
inline bool
RightClickOnGraphMenusNode( FAutomationTestBase& Test, FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId )
{
    const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( Toolkit, NodeId );
    FVector2D NodePoint;
    if( !Test.TestTrue( TEXT( "The node has a widget" ), NodeWidget.IsValid() ) || !Test.TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        return false;

    SimulateClickWith( NodePoint, EKeys::RightMouseButton, MakeNoModifierKeys() );
    return true;
}

/**
 * Click with the right button of the mouse on a pin of a node of the
 * graph of a board editor.
 *
 * @param NodeId        Id of the widget of the node of the pin (see SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node()).
 * @param Endpoint      End of a link designated by the pin.
 * @param bIsSource     True for an output pin (the source of a link), false for an input pin (a target).
 * @return              False, with an error of the test, if the pin is not shown: nothing is clicked.
 */
inline bool
RightClickOnGraphMenusPin( FAutomationTestBase& Test, FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName NodeId, const FInteractiveStoryboardEndpoint& Endpoint, bool bIsSource )
{
    UInteractiveStoryboardBoardGraph* FocusedGraph = Toolkit.GetFocusedGraph();
    UEdGraphPin* Pin = FocusedGraph ? FocusedGraph->FindEndpointPin( Endpoint, bIsSource ) : nullptr;
    const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( Toolkit, NodeId );
    // The widget of the pin is created by the engine
    const TSharedPtr<SGraphPin> PinWidget = NodeWidget.IsValid() && Pin ? NodeWidget->FindWidgetForPin( Pin ) : nullptr;
    FVector2D PinPoint;
    if( !Test.TestTrue( TEXT( "The pin has a widget" ), PinWidget.IsValid() ) || !Test.TestTrue( TEXT( "The pin is shown" ), GetWidgetPointOnScreen( PinWidget.ToSharedRef(), FVector2f( 0.5f, 0.5f ), PinPoint ) ) )
        return false;

    SimulateClickWith( PinPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );
    return true;
}

/**
 * Click on the entry of an opened menu with a label.
 *
 * @return  False, with an error of the test, if the entry is not shown: nothing is clicked.
 */
inline bool
ClickOnGraphMenusEntry( FAutomationTestBase& Test, const FString& Label )
{
    const TSharedPtr<SWidget> Entry = FindGraphMenusEntry( Label );
    FVector2D EntryPoint;
    if( !Test.TestTrue( *FString::Printf( TEXT( "The right click opens a menu with an entry named %s" ), *Label ), Entry.IsValid() ) || !Test.TestTrue( TEXT( "The entry is shown" ), GetWidgetPointOnScreen( Entry.ToSharedRef(), FVector2f( 0.5f, 0.5f ), EntryPoint ) ) )
        return false;

    SimulateClick( EntryPoint );
    return true;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusContextMenuEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.ContextMenuEntryAddsNodeToGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusContextMenuEntryTest::RunTest( const FString& Parameters )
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
        // An empty place of the graph: its nodes are on the left and at the top
        const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( *Editor->Toolkit );
        const TSharedPtr<SWidget> GraphEditorBox = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::GraphEditorBox ) : nullptr;
        // The panel of the graph is created by the engine
        const TSharedPtr<SWidget> GraphPanel = GraphEditorBox.IsValid() ? FindWidgetOfType( GraphEditorBox.ToSharedRef(), TEXT( "SGraphPanel" ) ) : nullptr;
        FVector2D EmptyPoint;
        if( TestTrue( TEXT( "The Graph tab shows a graph" ), GraphPanel.IsValid() ) && TestTrue( TEXT( "The graph is shown, with an empty place under its nodes" ), GetEmptyPointOfGraphPanel( GraphPanel.ToSharedRef(), EmptyPoint ) ) )
        {
            SimulateClickWith( EmptyPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SWidget> MenuEntry = FindTextInWindows( TEXT( "Add Input Value" ) );
        FVector2D EntryPoint;
        if( TestTrue( TEXT( "The right click opens a menu with an entry adding an input value" ), MenuEntry.IsValid() ) && TestTrue( TEXT( "The entry is shown" ), GetWidgetPointOnScreen( MenuEntry.ToSharedRef(), FVector2f( 0.5f, 0.5f ), EntryPoint ) ) )
        {
            SimulateClick( EntryPoint );

            TestTrue( TEXT( "A click on the entry adds an input value to the board" ), Editor->Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );
            TestTrue( TEXT( "The node of the new value is placed in the graph" ), Editor->Boards.Root->GetInputValueNodePosition( TEXT( "Input" ) ).IsSet() );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        TestFalse( TEXT( "The menu is closed once its entry is clicked" ), FindTextInWindows( TEXT( "Add Output Value" ) ).IsValid() );

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusEmptyPlaceEntriesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.RightClickInEmptyPlaceOpensMenuAddingValuesAndPanels", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusEmptyPlaceEntriesTest::RunTest( const FString& Parameters )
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
        RightClickInGraphMenusEmptyPlace( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        TestTrue( TEXT( "The menu of an empty place of the graph has an entry adding an input value" ), FindGraphMenusEntry( TEXT( "Add Input Value" ) ).IsValid() );
        TestTrue( TEXT( "The menu of an empty place of the graph has an entry adding an output value" ), FindGraphMenusEntry( TEXT( "Add Output Value" ) ).IsValid() );
        // An entry per class of panels
        TestTrue( TEXT( "The menu of an empty place of the graph has an entry adding a board panel" ), FindGraphMenusEntry( TEXT( "Add Board Panel" ) ).IsValid() );
        TestTrue( TEXT( "The menu of an empty place of the graph has an entry adding a scene panel" ), FindGraphMenusEntry( TEXT( "Add Scene Panel" ) ).IsValid() );

        // No entry is clicked: the menu is still opened
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusNewNodePositionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.NodeAddedFromContextMenuIsPlacedAtRightClickedPoint", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusNewNodePositionTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphMenusTestSteps> Steps = MakeShared<FGraphMenusTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The panel A was never placed: the top left corner of its node is at (400, 0) in the graph, which is shown without zoom
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        const TSharedPtr<SWidget> GraphPanel = FindGraphMenusGraphPanel( *Editor->Toolkit );
        FVector2D NodeCorner;
        FVector2D GraphTopLeft = FVector2D::ZeroVector;
        FVector2D GraphBottomRight = FVector2D::ZeroVector;
        // The graph editor chooses its first view itself: it keeps the graph without zoom when its nodes fit in the tab
        const TSharedPtr<SGraphEditor> RootGraphEditor = FindFocusedGraphEditor( *Editor->Toolkit );
        FVector2f ViewLocation = FVector2f::ZeroVector;
        float ZoomAmount = 0.f;
        if( RootGraphEditor.IsValid() )
        {
            RootGraphEditor->GetViewLocation( ViewLocation, ZoomAmount );
        }
        if( TestEqual( TEXT( "The graph is shown without zoom" ), ZoomAmount, 1.f )
            && TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() )
            && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.f, 0.f ), NodeCorner ) )
            && TestTrue( TEXT( "The Graph tab shows a graph" ), GraphPanel.IsValid() )
            && TestTrue( TEXT( "The graph is shown" ), GetWidgetPointOnScreen( GraphPanel.ToSharedRef(), FVector2f( 0.f, 0.f ), GraphTopLeft ) && GetWidgetPointOnScreen( GraphPanel.ToSharedRef(), FVector2f( 0.99f, 0.99f ), GraphBottomRight ) ) )
        {
            // The point (64, 168) of the graph: under the node of the input value Start, on the left of the links
            // going to the panels, which are at 400. A menu opened on a link would add a node linked to its pins.
            const FVector2D EmptyPoint = NodeCorner + FVector2D( -336., 168. );
            if( TestTrue( TEXT( "The point (64, 168) of the graph is shown" ), EmptyPoint.X > GraphTopLeft.X && EmptyPoint.Y > GraphTopLeft.Y && EmptyPoint.X < GraphBottomRight.X && EmptyPoint.Y < GraphBottomRight.Y ) )
            {
                SimulateClickWith( EmptyPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );
                Steps->bIsMenuOpened = true;
            }
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsMenuOpened && ClickOnGraphMenusEntry( *this, TEXT( "Add Input Value" ) ) )
        {
            // The schema places the node at the point of the graph under the mouse, rounded to whole coordinates, without moving it to the grid
            TestTrue( TEXT( "The node of the new value is placed at the point of the graph which was right clicked" ), Editor->Boards.Root->GetInputValueNodePosition( TEXT( "Input" ) ) == TOptional<FIntPoint>( FIntPoint( 64, 168 ) ) );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        // The menu is closed by its clicked entry: it is only still opened if the entry was not found
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusNewNodeSelectionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.NodeAddedFromContextMenuIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusNewNodeSelectionTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphMenusTestSteps> Steps = MakeShared<FGraphMenusTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsMenuOpened = RightClickInGraphMenusEmptyPlace( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsMenuOpened && ClickOnGraphMenusEntry( *this, TEXT( "Add Output Value" ) ) )
        {
            TestTrue( TEXT( "The node added from the menu of the graph is the only selected node" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "Output" ) ) } );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        // The menu is closed by its clicked entry: it is only still opened if the entry was not found
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusNodeEntriesTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.RightClickOnNodeOpensMenuWithCommandsOfNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusNodeEntriesTest::RunTest( const FString& Parameters )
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
        RightClickOnGraphMenusNode( *this, *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        TestTrue( TEXT( "The menu of a node has an entry deleting the node" ), FindGraphMenusEntry( TEXT( "Delete" ) ).IsValid() );
        TestTrue( TEXT( "The menu of a node has an entry renaming the node" ), FindGraphMenusEntry( TEXT( "Rename" ) ).IsValid() );
        TestTrue( TEXT( "The menu of a node has an entry duplicating the node" ), FindGraphMenusEntry( TEXT( "Duplicate" ) ).IsValid() );
        TestTrue( TEXT( "The menu of a node has an entry breaking the links of the node" ), FindGraphMenusEntry( TEXT( "Break Node Link(s)" ) ).IsValid() );

        // No entry is clicked: the menu is still opened
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusDeleteEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.DeleteEntryOfNodeMenuDeletesRightClickedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusDeleteEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphMenusTestSteps> Steps = MakeShared<FGraphMenusTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The commands of the menu are about the selected nodes: the right click selects the node, which was not
        Steps->bIsMenuOpened = RightClickOnGraphMenusNode( *this, *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsMenuOpened && ClickOnGraphMenusEntry( *this, TEXT( "Delete" ) ) )
        {
            TestTrue( TEXT( "The Delete entry of the menu of a node removes the right clicked panel from the board" ), Editor->Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Editor->Boards.A } );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        // The menu is closed by its clicked entry: it is only still opened if the entry was not found
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusDuplicateEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.DuplicateEntryOfNodeMenuDuplicatesRightClickedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusDuplicateEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphMenusTestSteps> Steps = MakeShared<FGraphMenusTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsMenuOpened = RightClickOnGraphMenusNode( *this, *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsMenuOpened && ClickOnGraphMenusEntry( *this, TEXT( "Duplicate" ) ) )
        {
            // The board has the panels A and B before
            TestEqual( TEXT( "The Duplicate entry of the menu of a node adds a copy of the right clicked panel to the board" ), Editor->Boards.Root->GetPanels().Num(), 3 );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        // The menu is closed by its clicked entry: it is only still opened if the entry was not found
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusBreakNodeLinksEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.BreakNodeLinksEntryOfNodeMenuRemovesLinksOfRightClickedNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusBreakNodeLinksEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphMenusTestSteps> Steps = MakeShared<FGraphMenusTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The panel A has three of the four links of the board: one to its input, one from each of its outputs
        Steps->bIsMenuOpened = RightClickOnGraphMenusNode( *this, *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsMenuOpened && ClickOnGraphMenusEntry( *this, TEXT( "Break Node Link(s)" ) ) )
        {
            TestFalse( TEXT( "The Break Node Link(s) entry removes the link leading to the input of the right clicked panel" ), HasTestLink( Editor->Boards.Root, BoardValue( TEXT( "Start" ) ), PanelValue( Editor->Boards.A, TEXT( "In" ) ) ) );
            TestFalse( TEXT( "The Break Node Link(s) entry removes the link of the first output of the right clicked panel" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
            TestFalse( TEXT( "The Break Node Link(s) entry removes the link of the second output of the right clicked panel" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestEqual( TEXT( "The Break Node Link(s) entry keeps the only link which is not a link of the right clicked panel" ), Editor->Boards.Root->GetLinks().Num(), 1 );
            TestTrue( TEXT( "The kept link is the link between the other panel and the output value of the board" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        // The menu is closed by its clicked entry: it is only still opened if the entry was not found
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusDuplicateValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.DuplicateEntryOfNodeMenuIsDisabledForValueNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusDuplicateValueTest::RunTest( const FString& Parameters )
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
        RightClickOnGraphMenusNode( *this, *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SWidget> DeleteEntry = FindGraphMenusEntry( TEXT( "Delete" ) );
        const TSharedPtr<SWidget> DuplicateEntry = FindGraphMenusEntry( TEXT( "Duplicate" ) );
        if( TestTrue( TEXT( "The menu of the node of a value has an entry deleting the node" ), DeleteEntry.IsValid() ) && TestTrue( TEXT( "The menu of the node of a value has an entry duplicating the node" ), DuplicateEntry.IsValid() ) )
        {
            // The entries of the menu follow the commands of the editor: a value can be deleted
            TestTrue( TEXT( "The Delete entry is enabled for the node of a value" ), IsGraphMenusEntryEnabled( DeleteEntry.ToSharedRef() ) );

            // Only the panels are duplicated
            TestFalse( TEXT( "The Duplicate entry is disabled for the node of a value" ), IsGraphMenusEntryEnabled( DuplicateEntry.ToSharedRef() ) );
        }

        // No entry is clicked: the menu is still opened
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusBreakThisLinkEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.BreakThisLinkEntryOfPinMenuRemovesOnlyLinkOfRightClickedPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusBreakThisLinkEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphMenusTestSteps> Steps = MakeShared<FGraphMenusTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The output OutA of the panel A has one link, to the panel B: the engine then proposes to break this link
        TestTrue( TEXT( "The pin is linked before the click" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
        Steps->bIsMenuOpened = RightClickOnGraphMenusPin( *this, *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ), PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), /* bIsSource */ true );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsMenuOpened && ClickOnGraphMenusEntry( *this, TEXT( "Break This Link" ) ) )
        {
            TestFalse( TEXT( "The Break This Link entry of the menu of a pin removes the link of the right clicked pin" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutA" ) ), PanelValue( Editor->Boards.B, TEXT( "In" ) ) ) );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        // The menu is closed by its clicked entry: it is only still opened if the entry was not found
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenGraphMenusBreakAllPinLinksEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.GraphMenus.BreakAllPinLinksEntryOfPinMenuRemovesAllLinksOfRightClickedPin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenGraphMenusBreakAllPinLinksEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FGraphMenusTestSteps> Steps = MakeShared<FGraphMenusTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // Two links lead to the output value End of the board, one from each panel: the engine then proposes to break all the links of the pin
        TestTrue( TEXT( "The pin is linked to the panel A before the click" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
        TestTrue( TEXT( "The pin is linked to the panel B before the click" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        Steps->bIsMenuOpened = RightClickOnGraphMenusPin( *this, *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ), BoardValue( TEXT( "End" ) ), /* bIsSource */ false );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsMenuOpened && ClickOnGraphMenusEntry( *this, TEXT( "Break All Pin Links" ) ) )
        {
            TestFalse( TEXT( "The Break All Pin Links entry of the menu of a pin removes the first link of the right clicked pin" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.A, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestFalse( TEXT( "The Break All Pin Links entry of the menu of a pin removes the second link of the right clicked pin" ), HasTestLink( Editor->Boards.Root, PanelValue( Editor->Boards.B, TEXT( "OutA" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [Editor]()
    {
        // The menu is closed by its clicked entry: it is only still opened if the entry was not found
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
