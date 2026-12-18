// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the Details tab of the board editor, like the user
// does with the mouse and the keyboard: the objects it shows follow
// the clicks in the graph, and a label typed in it renames the
// selected panel.
//
// The content of the Details tab is made of widgets of the engine:
// they are found by their type and their content, inside the details
// view, which has an id.
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Editor.h"
#include "Editor/Transactor.h"
#include "Framework/Docking/TabManager.h"
#include "IDetailsView.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "SGraphNode.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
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

/** Return the details view of the Details tab of a board editor, or null if the tab is not opened. */
inline TSharedPtr<IDetailsView>
FindDetailsViewOfDetailsTab( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<FTabManager> TabManager = Toolkit.GetTabManager();
    const TSharedPtr<SDockTab> DetailsTab = TabManager.IsValid() ? TabManager->FindExistingLiveTab( FInteractiveStoryboardBoardEditorToolkit::DetailsTabId ) : nullptr;
    if( !DetailsTab.IsValid() )
        return nullptr;

    // Only the details view of the Details tab has this id
    return StaticCastSharedPtr<IDetailsView>( FindWidgetById( DetailsTab->GetContent(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::DetailsView ) );
}

/**
 * Give the objects whose properties are shown by the Details tab of
 * a board editor, in their order.
 *
 * @return  False if the Details tab has no details view.
 */
inline bool
GetObjectsShownByDetailsTab( FInteractiveStoryboardBoardEditorToolkit& Toolkit, TArray<UObject*>& OutObjects )
{
    OutObjects.Reset();

    const TSharedPtr<IDetailsView> DetailsView = FindDetailsViewOfDetailsTab( Toolkit );
    if( !DetailsView.IsValid() )
        return false;

    const TArray<TWeakObjectPtr<UObject>>& ShownObjects = DetailsView->GetSelectedObjects();
    for( const TWeakObjectPtr<UObject>& ShownObject : ShownObjects )
    {
        OutObjects.Add( ShownObject.Get() );
    }

    return true;
}

/** Return the first text block of a widget tree showing a text, or null. */
inline TSharedPtr<SWidget>
FindTextBlockForDetailsTests( const TSharedRef<SWidget>& Root, const FString& Text )
{
    return FindWidget( Root, [&Text]( const TSharedRef<SWidget>& Widget )
    {
        return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString() == Text;
    } );
}

/**
 * Return the row of a property in a details view, or null.
 *
 * The rows are created by the engine: the row of a property is the
 * row showing the name of the property as a text. A row only exists
 * once the details view was drawn after its objects were set, and
 * while its category is expanded.
 *
 * @param PropertyName  Name displayed for the property, like Label.
 */
inline TSharedPtr<SWidget>
FindPropertyRowOfDetailsView( const TSharedRef<SWidget>& DetailsView, const FString& PropertyName )
{
    return FindWidget( DetailsView, [&PropertyName]( const TSharedRef<SWidget>& Widget )
    {
        return Widget->GetType() == FName( TEXT( "SDetailSingleItemRow" ) ) && FindTextBlockForDetailsTests( Widget, PropertyName ).IsValid();
    } );
}

/**
 * The test boards in a board editor (see FDrivenTestEditor), and the
 * progress of the edition of the label of the panel A in the Details
 * tab, shared by the steps of a test: a step only sends its input
 * when the step before did its part.
 */
struct FDetailsDrivenLabelEdition
{
    /** Boards of the test, and their board editor. */
    FDrivenTestEditor Editor;

    /** True once the node of the panel A is clicked, and the Details tab shows the panel. */
    bool bIsNodeClicked = false;

    /** True once the new label is typed in the Details tab, and validated. */
    bool bIsLabelTyped = false;

    /** Number of transactions of the editor just before the label is typed. */
    int32 TransactionCountBeforeTyping = 0;
};

/**
 * First step of the edition of the label of the panel A, named
 * Intro: click on its node in the graph, so the Details tab shows
 * the panel. The rows of its properties are created on a next tick.
 */
inline void
ClickOnNodeForDetailsLabelEdition( FAutomationTestBase& Test, FDetailsDrivenLabelEdition& Edition )
{
    FInteractiveStoryboardBoardEditorToolkit& Toolkit = *Edition.Editor.Toolkit;
    UInteractiveStoryboardBoardPanel* PanelA = Edition.Editor.Boards.A;

    const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), PanelA->GetId() ) );
    FVector2D NodePoint;
    // In the title of the node, away from its pins
    if( !Test.TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) || !Test.TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        return;

    SimulateClick( NodePoint );

    TArray<UObject*> ShownObjects;
    Edition.bIsNodeClicked = Test.TestTrue( TEXT( "The Details tab has a details view" ), GetObjectsShownByDetailsTab( Toolkit, ShownObjects ) )
                             && Test.TestTrue( TEXT( "The Details tab shows the panel of the clicked node" ), ShownObjects == TArray<UObject*> { PanelA } );
}

/**
 * Second step of the edition of the label of the panel A: click on
 * the text of the property Label in the Details tab, type a new
 * label, and validate it with the Enter key.
 *
 * Nothing is typed if the text of the label did not get the
 * keyboard: the characters would go to another widget, as shortcuts.
 */
inline void
TypeLabelForDetailsLabelEdition( FAutomationTestBase& Test, FDetailsDrivenLabelEdition& Edition, const FString& NewLabel )
{
    if( !Edition.bIsNodeClicked )
        return;

    const TSharedPtr<IDetailsView> DetailsView = FindDetailsViewOfDetailsTab( *Edition.Editor.Toolkit );
    // The rows and their content are created by the engine
    const TSharedPtr<SWidget> LabelRow = DetailsView.IsValid() ? FindPropertyRowOfDetailsView( DetailsView.ToSharedRef(), TEXT( "Label" ) ) : nullptr;
    const TSharedPtr<SWidget> LabelTextBox = LabelRow.IsValid() ? FindWidgetOfType( LabelRow.ToSharedRef(), TEXT( "SEditableTextBox" ) ) : nullptr;
    FVector2D TextPoint;
    if( !Test.TestTrue( TEXT( "The Details tab has a row for the label of the selected panel" ), LabelRow.IsValid() )
        || !Test.TestTrue( TEXT( "The row of the label has a text to edit" ), LabelTextBox.IsValid() )
        || !Test.TestTrue( TEXT( "The text of the label is shown" ), GetWidgetPointOnScreen( LabelTextBox.ToSharedRef(), FVector2f( 0.5f, 0.5f ), TextPoint ) ) )
        return;

    Edition.TransactionCountBeforeTyping = GEditor->Trans->GetQueueLength();

    // The click gives the keyboard to the text, and selects it all: the typed text replaces it
    SimulateClick( TextPoint );
    if( !Test.TestTrue( TEXT( "A click on the text of the label gives it the keyboard" ), LabelTextBox->HasKeyboardFocus() || LabelTextBox->HasFocusedDescendants() ) )
        return;

    SimulateTyping( NewLabel );
    SimulateKey( EKeys::Enter );
    Edition.bIsLabelTyped = true;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsShowFocusedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.DetailsShowFocusedBoardWhenNoNodeIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsShowFocusedBoardTest::RunTest( const FString& Parameters )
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
        TestTrue( TEXT( "No node is selected in an editor just opened" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

        TArray<UObject*> ShownObjects;
        if( TestTrue( TEXT( "The Details tab has a details view" ), GetObjectsShownByDetailsTab( *Editor->Toolkit, ShownObjects ) ) )
        {
            TestTrue( TEXT( "Without selected node, the Details tab shows the focused board" ), ShownObjects == TArray<UObject*> { Editor->Boards.Root } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsClickOnPanelNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.ClickOnNodeOfPanelShowsPanelInDetails", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsClickOnPanelNodeTest::RunTest( const FString& Parameters )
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
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            SimulateClick( NodePoint );

            TArray<UObject*> ShownObjects;
            if( TestTrue( TEXT( "The Details tab has a details view" ), GetObjectsShownByDetailsTab( *Editor->Toolkit, ShownObjects ) ) )
            {
                TestTrue( TEXT( "A click on the node of a panel shows the panel, alone, in the Details tab" ), ShownObjects == TArray<UObject*> { Editor->Boards.B } );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsClickOnValueNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.ClickOnNodeOfValueEmptiesDetails", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsClickOnValueNodeTest::RunTest( const FString& Parameters )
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
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Output" ), TEXT( "End" ) ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the output value has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            SimulateClick( NodePoint );
            TestTrue( TEXT( "The clicked node is selected" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "End" ) ) } );

            // A value has no properties of its own: the Details tab must not keep showing the board as if nothing was selected
            TArray<UObject*> ShownObjects;
            if( TestTrue( TEXT( "The Details tab has a details view" ), GetObjectsShownByDetailsTab( *Editor->Toolkit, ShownObjects ) ) )
            {
                TestEqual( TEXT( "A click on the node of a value leaves no object in the Details tab" ), ShownObjects.Num(), 0 );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsClickOnEmptyGraphTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.ClickOnEmptyPlaceOfGraphShowsFocusedBoardInDetails", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsClickOnEmptyGraphTest::RunTest( const FString& Parameters )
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
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
        const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( *Editor->Toolkit );
        const TSharedPtr<SWidget> GraphEditorBox = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::GraphEditorBox ) : nullptr;
        // The panel of the graph is created by the engine
        const TSharedPtr<SWidget> GraphPanel = GraphEditorBox.IsValid() ? FindWidgetOfType( GraphEditorBox.ToSharedRef(), TEXT( "SGraphPanel" ) ) : nullptr;
        FVector2D NodePoint;
        FVector2D EmptyPoint;
        // An empty place of the graph: its nodes are on the left and at the top
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() )
            && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) )
            && TestTrue( TEXT( "The Graph tab shows a graph" ), GraphPanel.IsValid() )
            && TestTrue( TEXT( "The graph is shown, with an empty place under its nodes" ), GetEmptyPointOfGraphPanel( GraphPanel.ToSharedRef(), EmptyPoint ) ) )
        {
            SimulateClick( NodePoint );

            TArray<UObject*> ShownObjects;
            if( TestTrue( TEXT( "The Details tab has a details view" ), GetObjectsShownByDetailsTab( *Editor->Toolkit, ShownObjects ) )
                && TestTrue( TEXT( "The Details tab shows the panel of the clicked node before the click on the empty place" ), ShownObjects == TArray<UObject*> { Editor->Boards.B } ) )
            {
                SimulateClick( EmptyPoint );

                GetObjectsShownByDetailsTab( *Editor->Toolkit, ShownObjects );
                TestTrue( TEXT( "A click on an empty place of the graph shows the focused board again in the Details tab" ), ShownObjects == TArray<UObject*> { Editor->Boards.Root } );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsDoubleClickOnNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.DoubleClickOnNodeOfBoardPanelShowsItsBoardInDetails", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsDoubleClickOnNodeTest::RunTest( const FString& Parameters )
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
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            // The first click of the double click selects the panel: the Details tab must leave it for the entered board
            SimulateDoubleClick( NodePoint );

            TArray<UObject*> ShownObjects;
            if( TestTrue( TEXT( "The Details tab has a details view" ), GetObjectsShownByDetailsTab( *Editor->Toolkit, ShownObjects ) ) )
            {
                TestTrue( TEXT( "A double click on the node of a board panel shows the board it plays, now focused, in the Details tab" ), ShownObjects == TArray<UObject*> { Editor->Boards.Sub } );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsTypedLabelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.LabelTypedInDetailsRenamesSelectedPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsTypedLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDetailsDrivenLabelEdition> Edition = MakeShared<FDetailsDrivenLabelEdition>();
    if( !TestTrue( TEXT( "The board editor opens" ), Edition->Editor.Open() ) )
    {
        Edition->Editor.Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Edition]()
    {
        TestEqual( TEXT( "The panel is named Intro before its label is edited" ), Edition->Editor.Boards.A->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );

        // The rows of the Details tab are created on a next tick
        ClickOnNodeForDetailsLabelEdition( *this, *Edition );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Edition]()
    {
        TypeLabelForDetailsLabelEdition( *this, *Edition, TEXT( "Hall" ) );
        if( Edition->bIsLabelTyped )
        {
            TestEqual( TEXT( "The panel has the name typed as its label in the Details tab" ), Edition->Editor.Boards.A->GetDisplayName().ToString(), FString( TEXT( "Hall" ) ) );
        }

        Edition->Editor.Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsNodeTitleTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.LabelTypedInDetailsIsShownByTitleOfNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsNodeTitleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDetailsDrivenLabelEdition> Edition = MakeShared<FDetailsDrivenLabelEdition>();
    if( !TestTrue( TEXT( "The board editor opens" ), Edition->Editor.Open() ) )
    {
        Edition->Editor.Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Edition]()
    {
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Edition->Editor.Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Edition->Editor.Boards.A->GetId() ) );
        // The title of a node is created by the engine
        TestTrue( TEXT( "The title of the node of the panel is Intro before its label is edited" ), NodeWidget.IsValid() && FindTextBlockForDetailsTests( NodeWidget.ToSharedRef(), TEXT( "Intro" ) ).IsValid() );

        // The rows of the Details tab are created on a next tick
        ClickOnNodeForDetailsLabelEdition( *this, *Edition );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Edition]()
    {
        // The graph refreshes the widgets of its nodes on a next tick
        TypeLabelForDetailsLabelEdition( *this, *Edition, TEXT( "Hall" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Edition]()
    {
        if( Edition->bIsLabelTyped )
        {
            // The widget of a node may be created again when the graph is refreshed: it is found again
            const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Edition->Editor.Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Edition->Editor.Boards.A->GetId() ) );
            if( TestTrue( TEXT( "The node of the panel still has a widget once its label is edited" ), NodeWidget.IsValid() ) )
            {
                TestTrue( TEXT( "The title of the node of the panel is the label typed in the Details tab" ), FindTextBlockForDetailsTests( NodeWidget.ToSharedRef(), TEXT( "Hall" ) ).IsValid() );
                TestFalse( TEXT( "The title of the node of the panel is not its previous name anymore" ), FindTextBlockForDetailsTests( NodeWidget.ToSharedRef(), TEXT( "Intro" ) ).IsValid() );
            }
        }

        Edition->Editor.Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenDetailsUndoLabelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Details.LabelTypedInDetailsIsUndoneInOneUndoStep", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenDetailsUndoLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDetailsDrivenLabelEdition> Edition = MakeShared<FDetailsDrivenLabelEdition>();
    if( !TestTrue( TEXT( "The board editor opens" ), Edition->Editor.Open() ) )
    {
        Edition->Editor.Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Edition]()
    {
        // The rows of the Details tab are created on a next tick
        ClickOnNodeForDetailsLabelEdition( *this, *Edition );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Edition]()
    {
        TypeLabelForDetailsLabelEdition( *this, *Edition, TEXT( "Hall" ) );
        if( Edition->bIsLabelTyped && TestEqual( TEXT( "The panel has the name typed as its label before the undo" ), Edition->Editor.Boards.A->GetDisplayName().ToString(), FString( TEXT( "Hall" ) ) ) )
        {
            TestEqual( TEXT( "The label typed in the Details tab is one transaction" ), GEditor->Trans->GetQueueLength(), Edition->TransactionCountBeforeTyping + 1 );
            TestEqual( TEXT( "The transaction is the one of the Details tab, named after the edited property" ), GetLastTestTransactionName(), FString( TEXT( "Edit Label" ) ) );

            TestTrue( TEXT( "The edition of the label is undone" ), GEditor->UndoTransaction() );
            TestEqual( TEXT( "The panel has its previous name back after one undo" ), Edition->Editor.Boards.A->GetDisplayName().ToString(), FString( TEXT( "Intro" ) ) );
        }

        Edition->Editor.Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
