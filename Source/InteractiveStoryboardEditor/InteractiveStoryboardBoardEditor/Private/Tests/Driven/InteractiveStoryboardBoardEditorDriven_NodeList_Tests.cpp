// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the list of the nodes of the Board tab of the board
// editor, like the user does with the mouse and the keyboard: its Add
// button and the menu of this button, the keys and the context menu
// of its rows, the edition in place of the name of a row, the
// selection of its rows, and the double click on a row.
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Editor.h"
#include "Editor/Transactor.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "GraphEditor.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "InteractiveStoryboardScenePanel.h"
#include "Tests/InteractiveStoryboardBoardEditorDrivenTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * What the steps of a driven test of the list of the Board tab tell
 * each other: a step which did not do its gesture stops the next
 * ones, which must not send keys or clicks to another widget.
 */
struct FDrivenNodeListSteps
{
    /** True once the gesture of the previous step is done: its widget was found, and shown. */
    bool bIsGestureDone = false;

    /** Number of transactions of the editor before the gesture of the test. */
    int32 TransactionCount = 0;
};

/** Return the widget of the Board tab of a board editor with an id (see FindWidgetById()), or null. */
inline TSharedPtr<SWidget>
FindNodeListWidget( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName WidgetId )
{
    const TSharedPtr<SWidget> BoardTabContent = FindBoardTabContent( Toolkit );

    return BoardTabContent.IsValid() ? FindWidgetById( BoardTabContent.ToSharedRef(), WidgetId ) : nullptr;
}

/**
 * Click on the row of a node in the list of the Board tab, with a
 * button of the mouse, modifier keys being down or not.
 *
 * @param Test      Test doing the click: it fails if the row is not found, or not shown.
 * @param RowId     Id of the row (see SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row()).
 * @return          True if the click is done.
 */
inline bool
ClickOnNodeListRow( FAutomationTestBase& Test, FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName RowId, const FKey& Button, const FModifierKeysState& ModifierKeys )
{
    const TSharedPtr<SWidget> Row = FindNodeListWidget( Toolkit, RowId );
    FVector2D RowPoint;
    if( !Test.TestTrue( TEXT( "The list of the Board tab has a row for the node" ), Row.IsValid() ) || !Test.TestTrue( TEXT( "The row of the node is shown" ), GetWidgetPointOnScreen( Row.ToSharedRef(), FVector2f( 0.5f, 0.5f ), RowPoint ) ) )
        return false;

    SimulateClickWith( RowPoint, Button, ModifierKeys );

    return true;
}

/**
 * Click on the Add button of the Board tab, which opens its menu.
 *
 * @param Test      Test doing the click: it fails if the button is not found, or not shown.
 * @return          True if the click is done.
 */
inline bool
ClickOnNodeListAddButton( FAutomationTestBase& Test, FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<SWidget> AddButton = FindNodeListWidget( Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::AddButton );
    FVector2D ButtonPoint;
    if( !Test.TestTrue( TEXT( "The Board tab has an Add button" ), AddButton.IsValid() ) || !Test.TestTrue( TEXT( "The Add button is shown" ), GetWidgetPointOnScreen( AddButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonPoint ) ) )
        return false;

    SimulateClick( ButtonPoint );

    return true;
}

/**
 * Return the text of an entry of the opened menus, or null.
 *
 * Only the windows of the menus are searched: the label of an entry,
 * like Delete, may be shown elsewhere in the editor.
 */
inline TSharedPtr<SWidget>
FindNodeListMenuEntry( const FString& EntryText )
{
    TArray<TSharedRef<SWindow>> Windows;
    FSlateApplication::Get().GetAllVisibleWindowsOrdered( Windows );
    for( const TSharedRef<SWindow>& Window : Windows )
    {
        // The type of a window, not the name of its class
        if( Window->GetType() != EWindowType::Menu )
            continue;

        const TSharedPtr<SWidget> Found = FindWidget( Window, [&EntryText]( const TSharedRef<SWidget>& Widget )
        {
            return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString() == EntryText;
        } );
        if( Found.IsValid() )
            return Found;
    }

    return nullptr;
}

/**
 * Click on an entry of the opened menu: the menu of the Add button,
 * or the context menu of the list.
 *
 * @param Test          Test doing the click: it fails if the entry is not found, or not shown.
 * @param EntryText     Label of the entry.
 * @return              True if the click is done.
 */
inline bool
ClickOnNodeListMenuEntry( FAutomationTestBase& Test, const FString& EntryText )
{
    const TSharedPtr<SWidget> MenuEntry = FindNodeListMenuEntry( EntryText );
    FVector2D EntryPoint;
    if( !Test.TestTrue( *FString::Printf( TEXT( "The opened menu has the entry '%s'" ), *EntryText ), MenuEntry.IsValid() ) || !Test.TestTrue( *FString::Printf( TEXT( "The entry '%s' of the menu is shown" ), *EntryText ), GetWidgetPointOnScreen( MenuEntry.ToSharedRef(), FVector2f( 0.5f, 0.5f ), EntryPoint ) ) )
        return false;

    SimulateClick( EntryPoint );

    return true;
}

/**
 * Return the text box editing in place the name of a node, in its
 * row of the list of the Board tab, or null while the name is not
 * edited.
 *
 * The text box is created by the engine, and is only in the row
 * during the edition.
 *
 * @param RowId     Id of the row (see SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row()).
 */
inline TSharedPtr<SEditableTextBox>
FindNodeListEditedName( FInteractiveStoryboardBoardEditorToolkit& Toolkit, FName RowId )
{
    const TSharedPtr<SWidget> Row = FindNodeListWidget( Toolkit, RowId );

    return Row.IsValid() ? StaticCastSharedPtr<SEditableTextBox>( FindWidgetOfType( Row.ToSharedRef(), TEXT( "SEditableTextBox" ) ) ) : nullptr;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddMenuTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.ClickOnAddButtonOpensMenuOfValuesAndPanelClasses", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddMenuTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    // The menu is a window of its own, drawn on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The menu of the Add button has an entry adding an input value" ), FindNodeListMenuEntry( TEXT( "Input Value" ) ).IsValid() );
            TestTrue( TEXT( "The menu of the Add button has an entry adding an output value" ), FindNodeListMenuEntry( TEXT( "Output Value" ) ).IsValid() );
            // One entry for each class of panels: the board panels and the scene panels
            TestTrue( TEXT( "The menu of the Add button has an entry adding a board panel" ), FindNodeListMenuEntry( TEXT( "Board Panel" ) ).IsValid() );
            TestTrue( TEXT( "The menu of the Add button has an entry adding a scene panel" ), FindNodeListMenuEntry( TEXT( "Scene Panel" ) ).IsValid() );
        }

        // No entry is clicked: the menu is still opened
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddInputValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.InputValueEntryOfAddMenuAddsInputValueToBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddInputValueTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Input Value" ) ) )
        {
            TestTrue( TEXT( "A click on the entry Input Value adds an input value to the board, with the default name" ), Editor->Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddOutputValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.OutputValueEntryOfAddMenuAddsOutputValueToBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddOutputValueTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Output Value" ) ) )
        {
            TestTrue( TEXT( "A click on the entry Output Value adds an output value to the board, with the default name" ), Editor->Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddBoardPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.BoardPanelEntryOfAddMenuAddsBoardPanelToBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddBoardPanelTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Board Panel" ) ) )
        {
            // The new panel is added after the panels A and B
            const TArray<UInteractiveStoryboardPanel*> Panels = Editor->Boards.Root->GetPanels();
            TestTrue( TEXT( "A click on the entry Board Panel adds a board panel to the board" ), Panels.Num() == 3 && Panels[2] && Panels[2]->IsA<UInteractiveStoryboardBoardPanel>() );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddScenePanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.ScenePanelEntryOfAddMenuAddsScenePanelToBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddScenePanelTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Scene Panel" ) ) )
        {
            // The new panel is added after the panels A and B
            const TArray<UInteractiveStoryboardPanel*> Panels = Editor->Boards.Root->GetPanels();
            TestTrue( TEXT( "A click on the entry Scene Panel adds a scene panel to the board" ), Panels.Num() == 3 && Panels[2] && Panels[2]->IsA<UInteractiveStoryboardScenePanel>() );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddedNodeSelectedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.NodeAddedFromAddMenuIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddedNodeSelectedTest::RunTest( const FString& Parameters )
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

    // Another node is selected before the addition
    TestTrue( TEXT( "The panel B is selected" ), Editor->Toolkit->GetViewModel()->SetSelectedNodes( { PanelKey( Editor->Boards.B ) } ) );

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Output Value" ) ) )
        {
            TestTrue( TEXT( "The node added from the menu of the Add button is the only selected node" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "Output" ) ) } );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddedNodePlaceTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.NodeAddedFromAddMenuIsPlacedAtTopLeftOfVisibleGraph", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddedNodePlaceTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The graph shows the point (200, 100) in its top left corner, without zoom
        const TSharedPtr<SGraphEditor> RootGraphEditor = FindFocusedGraphEditor( *Editor->Toolkit );
        if( TestTrue( TEXT( "The Graph tab shows a graph editor" ), RootGraphEditor.IsValid() ) )
        {
            RootGraphEditor->SetViewLocation( FVector2f( 200.f, 100.f ), 1.f );
            Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Input Value" ) ) )
        {
            // The new node is 80 away from the top left corner of the visible part of the graph
            TestTrue( TEXT( "The node added from the menu of the Add button is placed near the top left corner of the visible part of the graph" ), Editor->Boards.Root->GetInputValueNodePosition( TEXT( "Input" ) ) == TOptional<FIntPoint>( FIntPoint( 280, 180 ) ) );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListAddedNodeMovedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.NodeAddedFromAddMenuIsMovedAwayFromNodeAtItsPlace", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListAddedNodeMovedTest::RunTest( const FString& Parameters )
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

    // A node is already where a new node is placed: 80 away from the top left corner of the visible part of the graph
    TestTrue( TEXT( "The board gets an input value placed where the new nodes are placed" ), FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Editor->Boards.Root, TEXT( "Retry" ), FIntPoint( 280, 180 ) ) );

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The graph shows the point (200, 100) in its top left corner, without zoom
        const TSharedPtr<SGraphEditor> RootGraphEditor = FindFocusedGraphEditor( *Editor->Toolkit );
        if( TestTrue( TEXT( "The Graph tab shows a graph editor" ), RootGraphEditor.IsValid() ) )
        {
            RootGraphEditor->SetViewLocation( FVector2f( 200.f, 100.f ), 1.f );
            Steps->bIsGestureDone = ClickOnNodeListAddButton( *this, *Editor->Toolkit );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Output Value" ) ) )
        {
            TestTrue( TEXT( "The node added from the menu of the Add button is moved by 30 when a node is already at its place" ), Editor->Boards.Root->GetOutputValueNodePosition( TEXT( "Output" ) ) == TOptional<FIntPoint>( FIntPoint( 310, 210 ) ) );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListRenameKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.RenameKeyOnClickedRowStartsEditionOfItsName", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListRenameKeyTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        const FName RowId = SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() );
        TestFalse( TEXT( "No name is edited before the key" ), FindNodeListEditedName( *Editor->Toolkit, RowId ).IsValid() );

        // The click selects the node, and gives the keyboard to the list
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::LeftMouseButton, MakeNoModifierKeys() );
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::F2 );
        }
    }, DrawDelay ) );

    // The edition starts once the row is in view, on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The edition is cancelled before the editor is closed
            if( TestTrue( TEXT( "The rename key starts the edition in place of the name of the clicked row" ), FindNodeListEditedName( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ) ).IsValid() ) )
            {
                SimulateKey( EKeys::Escape );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListDuplicateKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.ControlDKeyOnClickedRowDuplicatesItsPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListDuplicateKeyTest::RunTest( const FString& Parameters )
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
        // The click selects the node, and gives the keyboard to the list
        if( ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ), EKeys::LeftMouseButton, MakeNoModifierKeys() ) )
        {
            SimulateKeyWith( EKeys::D, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );

            const TArray<UInteractiveStoryboardPanel*> Panels = Editor->Boards.Root->GetPanels();
            // The panel B is the only panel displayed as the board it plays: the panel A is named
            TestTrue( TEXT( "The D key with the Control key down adds a copy of the panel of the clicked row to the board" ), Panels.Num() == 3 && Panels[2] != Editor->Boards.B && Panels[2]->GetDisplayName().ToString() == TEXT( "TestBoard" ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListDeleteKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.DeleteKeyOnClickedRowDeletesItsNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListDeleteKeyTest::RunTest( const FString& Parameters )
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
        // The click selects the node, and gives the keyboard to the list
        if( ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ), EKeys::LeftMouseButton, MakeNoModifierKeys() ) )
        {
            SimulateKey( EKeys::Delete );

            TestTrue( TEXT( "The Delete key removes the panel of the clicked row from the board" ), Editor->Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Editor->Boards.A } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListRowMenuTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.RightClickOnSelectedRowOpensMenuWithRenameDuplicateAndDelete", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListRowMenuTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        const FName RowId = SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() );
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::LeftMouseButton, MakeNoModifierKeys() )
            && ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::RightMouseButton, MakeNoModifierKeys() );
    }, DrawDelay ) );

    // The menu is a window of its own, drawn on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The context menu of a selected row has an entry renaming its node" ), FindNodeListMenuEntry( TEXT( "Rename" ) ).IsValid() );
            TestTrue( TEXT( "The context menu of a selected row has an entry duplicating its node" ), FindNodeListMenuEntry( TEXT( "Duplicate" ) ).IsValid() );
            TestTrue( TEXT( "The context menu of a selected row has an entry deleting its node" ), FindNodeListMenuEntry( TEXT( "Delete" ) ).IsValid() );
        }

        // No entry is clicked: the menu is still opened
        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListRenameEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.RenameEntryOfRowMenuStartsEditionOfItsName", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListRenameEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        const FName RowId = SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() );
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::LeftMouseButton, MakeNoModifierKeys() )
            && ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::RightMouseButton, MakeNoModifierKeys() );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        Steps->bIsGestureDone = Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Rename" ) );

        // The menu is closed by the click on its entry; it is closed here if its entry is not found
        FSlateApplication::Get().DismissAllMenus();
    }, DrawDelay ) );

    // The edition starts once the row is in view, on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The edition is cancelled before the editor is closed
            if( TestTrue( TEXT( "The entry Rename of the context menu starts the edition in place of the name of the row" ), FindNodeListEditedName( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ) ).IsValid() ) )
            {
                SimulateKey( EKeys::Escape );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListDuplicateEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.DuplicateEntryOfRowMenuDuplicatesItsPanel", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListDuplicateEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        const FName RowId = SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() );
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::LeftMouseButton, MakeNoModifierKeys() )
            && ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::RightMouseButton, MakeNoModifierKeys() );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Duplicate" ) ) )
        {
            const TArray<UInteractiveStoryboardPanel*> Panels = Editor->Boards.Root->GetPanels();
            // The panel B is the only panel displayed as the board it plays: the panel A is named
            TestTrue( TEXT( "The entry Duplicate of the context menu adds a copy of the panel of the row to the board" ), Panels.Num() == 3 && Panels[2] != Editor->Boards.B && Panels[2]->GetDisplayName().ToString() == TEXT( "TestBoard" ) );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListDeleteEntryTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.DeleteEntryOfRowMenuDeletesItsNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListDeleteEntryTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        const FName RowId = SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() );
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::LeftMouseButton, MakeNoModifierKeys() )
            && ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::RightMouseButton, MakeNoModifierKeys() );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnNodeListMenuEntry( *this, TEXT( "Delete" ) ) )
        {
            TestTrue( TEXT( "The entry Delete of the context menu removes the panel of the row from the board" ), Editor->Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Editor->Boards.A } );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListNoMenuTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.RightClickOnListWithoutSelectionOpensNoMenu", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListNoMenuTest::RunTest( const FString& Parameters )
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
        // A right click on a row selects it: the list is clicked under its last row, where it is empty
        const TSharedPtr<SWidget> List = FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::List );
        const TSharedPtr<SWidget> LastRow = FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Output" ), TEXT( "End" ) ) );
        FVector2D EmptyPoint;
        FVector2D LastRowBottom;
        if( TestTrue( TEXT( "The Board tab has a list with a row for its last node" ), List.IsValid() && LastRow.IsValid() )
            && TestTrue( TEXT( "The list is shown" ), GetWidgetPointOnScreen( List.ToSharedRef(), FVector2f( 0.5f, 0.9f ), EmptyPoint ) )
            && TestTrue( TEXT( "The last row is shown" ), GetWidgetPointOnScreen( LastRow.ToSharedRef(), FVector2f( 0.5f, 1.f ), LastRowBottom ) )
            && TestTrue( TEXT( "The list has an empty place under its last row" ), EmptyPoint.Y > LastRowBottom.Y + 2. ) )
        {
            TestTrue( TEXT( "No node is selected before the click" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

            SimulateClickWith( EmptyPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );

            // A menu is opened by the click itself, even if it is only drawn later
            TestFalse( TEXT( "A right click on the list opens no menu when no node is selected" ), FSlateApplication::Get().AnyMenusVisible() );
            TestTrue( TEXT( "A right click on the empty place of the list selects no node" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListEditedNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.EditedNameOfRowIsNameOfPanelWithoutItsIndex", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListEditedNameTest::RunTest( const FString& Parameters )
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

    // Without its own name, the panel A displays the name of its board, like the panel B: the board then adds an index to the name of B
    TestTrue( TEXT( "The panel A displays the name of its board again" ), FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Editor->Boards.Root, Editor->Boards.A, FText::GetEmpty() ) );

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        const FName RowId = SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() );
        const TSharedPtr<SWidget> Row = FindNodeListWidget( *Editor->Toolkit, RowId );
        // The text of the name is created by the engine
        const TSharedPtr<SWidget> IndexedName = Row.IsValid() ? FindWidget( Row.ToSharedRef(), []( const TSharedRef<SWidget>& Widget )
        {
            return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().ToString() == TEXT( "TestBoard (2)" );
        } ) : nullptr;
        if( !TestTrue( TEXT( "The row of the panel B shows its name followed by its index" ), IndexedName.IsValid() ) )
            return;

        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, RowId, EKeys::LeftMouseButton, MakeNoModifierKeys() );
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::F2 );
        }
    }, DrawDelay ) );

    // The edition starts once the row is in view, on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SEditableTextBox> EditedName = FindNodeListEditedName( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ) );
            if( TestTrue( TEXT( "The name of the row is edited in place" ), EditedName.IsValid() ) )
            {
                TestEqual( TEXT( "The name to edit is the name of the panel alone, without the index added by the board" ), EditedName->GetText().ToString(), FString( TEXT( "TestBoard" ) ) );

                // The edition is cancelled before the editor is closed
                SimulateKey( EKeys::Escape );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListTypedNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.NameTypedInEditedRowRenamesItsNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListTypedNameTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ), EKeys::LeftMouseButton, MakeNoModifierKeys() );
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::F2 );
        }
    }, DrawDelay ) );

    // The edition starts once the row is in view, on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The keys must go to the edited name, not to the list
        if( Steps->bIsGestureDone && TestTrue( TEXT( "The name of the row is edited in place" ), FindNodeListEditedName( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ) ).IsValid() ) )
        {
            // The name is selected when its edition starts: the typed text replaces it
            SimulateTyping( TEXT( "Hall" ) );
            SimulateKey( EKeys::Enter );

            TestEqual( TEXT( "The panel has the name typed in its row" ), Editor->Boards.B->GetDisplayName().ToString(), FString( TEXT( "Hall" ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListRefusedNameTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.RefusedNameTypedInEditedRowKeepsNameOfValue", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListRefusedNameTest::RunTest( const FString& Parameters )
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

    // An input value cannot get the name of another input value
    TestTrue( TEXT( "The board gets a second input value" ), FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Editor->Boards.Root, TEXT( "Retry" ), FIntPoint( 0, 160 ) ) );

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ), EKeys::LeftMouseButton, MakeNoModifierKeys() );
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::F2 );
        }
    }, DrawDelay ) );

    // The edition starts once the row is in view, on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The keys must go to the edited name, not to the list
        Steps->bIsGestureDone = Steps->bIsGestureDone && TestTrue( TEXT( "The name of the row is edited in place" ), FindNodeListEditedName( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ) ).IsValid() );
        if( Steps->bIsGestureDone )
        {
            Steps->TransactionCount = GEditor->Trans->GetQueueLength();
            SimulateTyping( TEXT( "Retry" ) );

            SimulateKey( EKeys::Enter );

            TestTrue( TEXT( "The value keeps its name when the typed name is refused" ), Editor->Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Retry" ) } );
            TestEqual( TEXT( "A refused name is no transaction" ), GEditor->Trans->GetQueueLength(), Steps->TransactionCount );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // The edition is cancelled before the editor is closed: its error is closed with it
        if( Steps->bIsGestureDone && FindNodeListEditedName( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ) ).IsValid() )
        {
            SimulateKey( EKeys::Escape );
        }

        FSlateApplication::Get().DismissAllMenus();
        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListEscapeKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.EscapeKeyInEditedRowKeepsNameOfItsNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListEscapeKeyTest::RunTest( const FString& Parameters )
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

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        Steps->bIsGestureDone = ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ), EKeys::LeftMouseButton, MakeNoModifierKeys() );
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::F2 );
        }
    }, DrawDelay ) );

    // The edition starts once the row is in view, on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        const FName RowId = SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() );
        // The keys must go to the edited name, not to the list
        if( Steps->bIsGestureDone && TestTrue( TEXT( "The name of the row is edited in place" ), FindNodeListEditedName( *Editor->Toolkit, RowId ).IsValid() ) )
        {
            Steps->TransactionCount = GEditor->Trans->GetQueueLength();

            SimulateTyping( TEXT( "Hall" ) );
            SimulateKey( EKeys::Escape );

            // The panel B has no name of its own: it displays the name of its board
            TestEqual( TEXT( "The panel keeps its name when the edition is cancelled by the Escape key" ), Editor->Boards.B->GetDisplayName().ToString(), FString( TEXT( "TestBoard" ) ) );
            TestEqual( TEXT( "A cancelled edition is no transaction" ), GEditor->Trans->GetQueueLength(), Steps->TransactionCount );
            TestFalse( TEXT( "The name is not edited anymore after the Escape key" ), FindNodeListEditedName( *Editor->Toolkit, RowId ).IsValid() );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListClickOnRowTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.ClickOnRowOfBoardTabSelectsItsNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListClickOnRowTest::RunTest( const FString& Parameters )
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
        const TSharedPtr<SWidget> BoardTabContent = FindBoardTabContent( *Editor->Toolkit );
        const TSharedPtr<SWidget> Row = BoardTabContent.IsValid() ? FindWidgetById( BoardTabContent.ToSharedRef(), SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Output" ), TEXT( "End" ) ) ) : nullptr;
        FVector2D RowPoint;
        if( TestTrue( TEXT( "The list of the Board tab has a row for the output value" ), Row.IsValid() ) && TestTrue( TEXT( "The row is shown" ), GetWidgetPointOnScreen( Row.ToSharedRef(), FVector2f( 0.5f, 0.5f ), RowPoint ) ) )
        {
            SimulateClick( RowPoint );

            TestTrue( TEXT( "A click on the row of a node selects the node" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "End" ) ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListControlClickTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.ControlClickOnRowAddsItsNodeToSelection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListControlClickTest::RunTest( const FString& Parameters )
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
        // The rows of the first and of the last node of the list: the nodes between them must stay unselected
        if( ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ), EKeys::LeftMouseButton, MakeNoModifierKeys() )
            && ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Output" ), TEXT( "End" ) ), EKeys::LeftMouseButton, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) ) )
        {
            TestTrue( TEXT( "A click on a row with the Control key down adds its node to the selected nodes" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), OutputKey( TEXT( "End" ) ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListShiftClickTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.ShiftClickOnRowSelectsNodesFromLastClickedRow", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListShiftClickTest::RunTest( const FString& Parameters )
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
        // The list shows the input value Start, the panels A and B, then the output value End
        if( ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ), EKeys::LeftMouseButton, MakeNoModifierKeys() )
            && ClickOnNodeListRow( *this, *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.B->GetId() ), EKeys::LeftMouseButton, MakeModifierKeys( /* bIsControlDown */ false, /* bIsShiftDown */ true, /* bIsAltDown */ false ) ) )
        {
            TestTrue( TEXT( "A click on a row with the Shift key down selects the nodes from the last clicked row to this row" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Editor->Boards.A ), PanelKey( Editor->Boards.B ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListScrollIntoViewTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.NodeSelectedOutsideListIsScrolledIntoView", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListScrollIntoViewTest::RunTest( const FString& Parameters )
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

    // More nodes than the list can show at once: the output values Exit001 to Exit200, whatever the height of the tab, at the end of the list
    for( int32 ValueIndex = 1; ValueIndex <= 200; ++ValueIndex )
    {
        FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Editor->Boards.Root, FName( *FString::Printf( TEXT( "Exit%03d" ), ValueIndex ) ), FIntPoint( 800, 160 * ValueIndex ) );
    }
    TestEqual( TEXT( "The board has its output value and the 200 added ones" ), Editor->Boards.Root->GetOutputValues().Num(), 201 );

    const TSharedRef<FDrivenNodeListSteps> Steps = MakeShared<FDrivenNodeListSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        // A list only creates the rows it shows
        const bool bIsFirstRowShown = FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ) ).IsValid();
        const bool bIsLastRowShown = FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Output" ), TEXT( "Exit200" ) ) ).IsValid();
        if( !TestTrue( TEXT( "The list shows its first row, and not its last row, before the selection" ), bIsFirstRowShown && !bIsLastRowShown ) )
            return;

        // Selected like another view does, the graph for instance: through the view-model
        Steps->bIsGestureDone = TestTrue( TEXT( "The last node of the board is selected in the view-model" ), Editor->Toolkit->GetViewModel()->SetSelectedNodes( { OutputKey( TEXT( "Exit200" ) ) } ) );
    }, DrawDelay ) );

    // The list scrolls on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SWidget> List = FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::List );
            const TSharedPtr<SWidget> Row = FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Output" ), TEXT( "Exit200" ) ) );
            FVector2D ListTop = FVector2D::ZeroVector;
            FVector2D ListBottom = FVector2D::ZeroVector;
            FVector2D RowPoint = FVector2D::ZeroVector;
            if( TestTrue( TEXT( "The list has a row for the node selected outside the list" ), List.IsValid() && Row.IsValid() )
                && TestTrue( TEXT( "The list is shown" ), GetWidgetPointOnScreen( List.ToSharedRef(), FVector2f( 0.5f, 0.f ), ListTop ) && GetWidgetPointOnScreen( List.ToSharedRef(), FVector2f( 0.5f, 1.f ), ListBottom ) )
                && TestTrue( TEXT( "The row of the node selected outside the list is shown" ), GetWidgetPointOnScreen( Row.ToSharedRef(), FVector2f( 0.5f, 0.5f ), RowPoint ) ) )
            {
                TestTrue( TEXT( "The row of a node selected outside the list is scrolled into the visible part of the list" ), RowPoint.Y > ListTop.Y && RowPoint.Y < ListBottom.Y );
                TestFalse( TEXT( "The first row of the list is scrolled out of view" ), FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ) ).IsValid() );
            }
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenNodeListDoubleClickOnRowTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.NodeList.DoubleClickOnRowOfBoardPanelEntersItsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenNodeListDoubleClickOnRowTest::RunTest( const FString& Parameters )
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
        const TSharedPtr<SWidget> Row = FindNodeListWidget( *Editor->Toolkit, SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        FVector2D RowPoint;
        if( TestTrue( TEXT( "The list of the Board tab has a row for the board panel" ), Row.IsValid() ) && TestTrue( TEXT( "The row is shown" ), GetWidgetPointOnScreen( Row.ToSharedRef(), FVector2f( 0.5f, 0.5f ), RowPoint ) ) )
        {
            TestTrue( TEXT( "The root board is focused before the double click" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Root );

            SimulateDoubleClick( RowPoint );

            TestTrue( TEXT( "A double click on the row of a board panel focuses the board it plays" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
