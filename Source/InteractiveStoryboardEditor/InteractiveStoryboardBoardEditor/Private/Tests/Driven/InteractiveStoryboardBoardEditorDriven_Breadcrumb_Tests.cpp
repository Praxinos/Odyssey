// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the path of the Graph tab of the board editor (its
// breadcrumb), like the user does with the mouse: a click on a board
// of the path goes back to this board, the path follows the entered
// boards, and it shows a star after the name of a modified board.
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "SGraphNode.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorAssetTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorDrivenTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * Add the texts shown by the buttons of the boards of a widget tree,
 * from left to right.
 *
 * The button of a board is the button showing its name as a text;
 * the buttons between two boards show an image.
 */
inline void
CollectBreadcrumbCrumbTexts( const TSharedRef<SWidget>& Widget, TArray<FString>& OutCrumbTexts )
{
    if( Widget->GetType() == FName( TEXT( "SButton" ) ) )
    {
        FChildren* ButtonChildren = Widget->GetChildren();
        if( ButtonChildren && ButtonChildren->Num() == 1 && ButtonChildren->GetChildAt( 0 )->GetType() == FName( TEXT( "STextBlock" ) ) )
        {
            // The text the widget displays, not the text the editor would give it
            OutCrumbTexts.Add( StaticCastSharedRef<STextBlock>( ButtonChildren->GetChildAt( 0 ) )->GetText().ToString() );
        }
        return;
    }

    FChildren* Children = Widget->GetAllChildren();
    for( int32 ChildIndex = 0; Children && ChildIndex < Children->Num(); ++ChildIndex )
    {
        CollectBreadcrumbCrumbTexts( Children->GetChildAt( ChildIndex ), OutCrumbTexts );
    }
}

/**
 * Return the path shown by the Graph tab of a board editor: the texts
 * of the buttons of its boards, from the root board, separated by
 * " > " (like "TestBoard > Intro").
 *
 * @return  The path, empty if the Graph tab is not opened or shows no board.
 */
inline FString
GetBreadcrumbShownPath( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( Toolkit );
    const TSharedPtr<SWidget> Breadcrumb = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::Breadcrumb ) : nullptr;
    if( !Breadcrumb.IsValid() )
        return FString();

    // The buttons of the path are created by the engine
    TArray<FString> CrumbTexts;
    CollectBreadcrumbCrumbTexts( Breadcrumb.ToSharedRef(), CrumbTexts );

    return FString::Join( CrumbTexts, TEXT( " > " ) );
}

/**
 * The test boards (see FTestBoards) with a third board, in a board
 * editor opened on the root board, shared by the steps of a test
 * which lets the editor draw between two steps:
 *
 *   Board 'Deep', without values nor panels
 *
 * C is a board panel of Sub playing Deep.
 *
 * The three boards have the same name: the panel A is named Intro and
 * the panel C is named Detail, so the path of the Graph tab tells
 * them apart (TestBoard > Intro > Detail).
 */
struct FBreadcrumbDeepTestEditor
{
    /** Create the boards and open the board editor, in front of the other tabs. */
    bool Open()
    {
        Boards.Create();
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );

        Deep = CreateTestBoard();
        C = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Sub );
        C->SetBoard( Deep );
        Boards.Sub->AddPanel( C );
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Sub, C, FText::FromString( TEXT( "Detail" ) ) );

        Toolkit = OpenTestBoardEditor( Boards.Root );
        if( !Toolkit )
            return false;

        Toolkit->FocusWindow();
        return true;
    }

    /** Enter the board Sub through the panel A, then the board Deep through the panel C; return false if a board is not entered. */
    bool EnterDeepBoard()
    {
        return Toolkit && Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) && Toolkit->GetViewModel()->FocusSubBoard( PanelKey( C ) );
    }

    /** Close the board editor and destroy the boards. */
    void Close()
    {
        Toolkit = nullptr;
        // The editor of the root board is closed with it
        Boards.Destroy();
        DestroyTestBoard( Deep );
        Deep = nullptr;
        C = nullptr;
        ResetTestTransactions();
    }

    /** Boards Root and Sub of the test. */
    FTestBoards Boards;

    /** Board Deep, played by the panel C; null before Open() and after Close(). */
    UInteractiveStoryboardBoard* Deep = nullptr;

    /** Board panel of the board Sub, null before Open() and after Close(). */
    UInteractiveStoryboardBoardPanel* C = nullptr;

    /** Board editor opened on the root board, or null. */
    FInteractiveStoryboardBoardEditorToolkit* Toolkit = nullptr;

    /** True once a step of the test did its gesture: the next steps then check its effect. */
    bool bIsGestureDone = false;
};

/**
 * The test boards as real assets (see FTestBoardAssets) in a board
 * editor opened on the root board, shared by the steps of a test
 * which lets the editor draw between two steps.
 *
 * Only a board saved in a file can be modified since its save: the
 * star of the path follows it.
 *
 * The assets are named BRD_CrumbRoot and BRD_CrumbSub, and the panel
 * A is named Intro: the texts of the path are known by the tests.
 */
struct FBreadcrumbAssetTestEditor
{
    /** Create the boards, save them, and open the board editor, in front of the other tabs. */
    bool Open()
    {
        Boards = MakeUnique<FTestBoardAssets>();
        Boards->CreateNamed( TEXT( "BRD_CrumbRoot" ), TEXT( "BRD_CrumbSub" ) );
        FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards->Root, Boards->A, FText::FromString( TEXT( "Intro" ) ) );
        if( !Boards->Save() )
            return false;

        Toolkit = OpenTestBoardEditor( Boards->Root );
        if( !Toolkit )
            return false;

        Toolkit->FocusWindow();
        return true;
    }

    /** Close the board editor, and delete the assets and their files. */
    void Close()
    {
        Toolkit = nullptr;
        // Deleted here, in a step of the test, and not when the last step is forgotten by the automation tests
        Boards.Reset();
    }

    /** Board assets of the test, null before Open() and after Close(). */
    TUniquePtr<FTestBoardAssets> Boards;

    /** Board editor opened on the root board, or null. */
    FInteractiveStoryboardBoardEditorToolkit* Toolkit = nullptr;

    /** True once the menu of the graph is asked for by a right click. */
    bool bIsMenuAsked = false;

    /** True once a board is edited by a gesture: the next step then checks the path. */
    bool bIsBoardEdited = false;
};

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfRootBoardFocusesRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfRootBoardTest::RunTest( const FString& Parameters )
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

    TestTrue( TEXT( "The board played by the panel is entered" ), Editor->Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Editor->Boards.A ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SButton> RootCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "TestBoard" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the root board" ), RootCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( RootCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            SimulateClick( ButtonCenter );

            TestTrue( TEXT( "A click on the root board in the path focuses the root board" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Root );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfRootBoardSelectionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfRootBoardSelectsPanelOfLeftBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfRootBoardSelectionTest::RunTest( const FString& Parameters )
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

    TestTrue( TEXT( "The board played by the panel is entered" ), Editor->Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Editor->Boards.A ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SButton> RootCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "TestBoard" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the root board" ), RootCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( RootCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            TestTrue( TEXT( "No node of the entered board is selected before the click" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes().IsEmpty() );

            SimulateClick( ButtonCenter );

            // The panel shows where the user comes from
            TestTrue( TEXT( "A click on the root board in the path selects the panel the left board was entered from" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Editor->Boards.A ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfIntermediateBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfIntermediateBoardFocusesIntermediateBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfIntermediateBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FBreadcrumbDeepTestEditor> Editor = MakeShared<FBreadcrumbDeepTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    TestTrue( TEXT( "The boards played by the panels are entered, one from the other" ), Editor->EnterDeepBoard() );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // The board Sub is shown under the name of the panel A it was entered from
        const TSharedPtr<SButton> SubCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "Intro" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the board entered first" ), SubCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( SubCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            TestTrue( TEXT( "The board entered last is focused before the click" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Deep );

            SimulateClick( ButtonCenter );

            TestTrue( TEXT( "A click on a board in the middle of the path focuses this board" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
            TestEqual( TEXT( "The board is still entered from the root board" ), Editor->Toolkit->GetViewModel()->GetFocusDepth(), 1 );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfIntermediateBoardSelectionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfIntermediateBoardSelectsPanelOfLeftBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfIntermediateBoardSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FBreadcrumbDeepTestEditor> Editor = MakeShared<FBreadcrumbDeepTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    TestTrue( TEXT( "The boards played by the panels are entered, one from the other" ), Editor->EnterDeepBoard() );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SButton> SubCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "Intro" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the board entered first" ), SubCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( SubCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            SimulateClick( ButtonCenter );

            // The panel C of the board Sub, not the panel A of the root board the board Sub was entered from
            TestTrue( TEXT( "A click on a board in the middle of the path selects the panel of this board the left board was entered from" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Editor->C ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfRootBoardFromDeepBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfRootBoardFromDeepBoardSelectsFirstPanelOfPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfRootBoardFromDeepBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FBreadcrumbDeepTestEditor> Editor = MakeShared<FBreadcrumbDeepTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    TestTrue( TEXT( "The boards played by the panels are entered, one from the other" ), Editor->EnterDeepBoard() );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SButton> RootCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "TestBoard" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the root board" ), RootCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( RootCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            SimulateClick( ButtonCenter );

            TestTrue( TEXT( "The root board is focused by the click, two boards being left at once" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Root );
            // The panel A of the root board, not the panel C the focused board was entered from: it is not a panel of the root board
            TestTrue( TEXT( "A click on the root board in the path selects the panel of the root board the path went through" ), Editor->Toolkit->GetViewModel()->GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Editor->Boards.A ) } );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfFocusedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfFocusedBoardKeepsItFocused", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbClickOnCrumbOfFocusedBoardTest::RunTest( const FString& Parameters )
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

    TestTrue( TEXT( "The board played by the panel is entered" ), Editor->Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Editor->Boards.A ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // The last button of the path: the one of the focused board
        const TSharedPtr<SButton> FocusedCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "Intro" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the focused board" ), FocusedCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( FocusedCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            SimulateClick( ButtonCenter );

            TestTrue( TEXT( "A click on the focused board in the path keeps this board focused" ), Editor->Toolkit->GetViewModel()->GetFocusedBoard() == Editor->Boards.Sub );
            TestEqual( TEXT( "The board is still entered from the root board" ), Editor->Toolkit->GetViewModel()->GetFocusDepth(), 1 );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbEnteredBoardCrumbTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.DoubleClickOnNodeOfBoardPanelAddsCrumbOfEnteredBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbEnteredBoardCrumbTest::RunTest( const FString& Parameters )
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

    // True once the node is double clicked: the next step then checks the path
    const TSharedRef<bool> bIsGestureDone = MakeShared<bool>( false );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, bIsGestureDone]()
    {
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards.A->GetId() ) );
        FVector2D NodePoint;
        // In the title of the node, away from its pins
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            TestEqual( TEXT( "The path only shows the root board before a board is entered" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "TestBoard" ) ) );

            SimulateDoubleClick( NodePoint );
            *bIsGestureDone = true;
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor, bIsGestureDone]()
    {
        if( *bIsGestureDone )
        {
            // The entered board is shown under the name of the panel it was entered from
            TestEqual( TEXT( "A double click on the node of a board panel adds the entered board at the end of the path" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "TestBoard > Intro" ) ) );

            const TSharedPtr<SButton> EnteredCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "Intro" ) );
            FVector2D ButtonCenter;
            TestTrue( TEXT( "The button of the entered board is shown" ), EnteredCrumbButton.IsValid() && GetWidgetPointOnScreen( EnteredCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbIntermediateCrumbCountTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfIntermediateBoardRemovesCrumbsAfterIt", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbIntermediateCrumbCountTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FBreadcrumbDeepTestEditor> Editor = MakeShared<FBreadcrumbDeepTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    TestTrue( TEXT( "The boards played by the panels are entered, one from the other" ), Editor->EnterDeepBoard() );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SButton> SubCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "Intro" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the board entered first" ), SubCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( SubCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            TestEqual( TEXT( "The path shows the root board and the two entered boards before the click" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "TestBoard > Intro > Detail" ) ) );

            SimulateClick( ButtonCenter );
            Editor->bIsGestureDone = true;
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        if( Editor->bIsGestureDone )
        {
            // The path is the way to the focused board: a left board is not kept after it
            TestEqual( TEXT( "A click on a board in the middle of the path removes the boards after it from the path" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "TestBoard > Intro" ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbRootCrumbCountTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.ClickOnCrumbOfRootBoardRemovesCrumbsOfEnteredBoards", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbRootCrumbCountTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FBreadcrumbDeepTestEditor> Editor = MakeShared<FBreadcrumbDeepTestEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    TestTrue( TEXT( "The boards played by the panels are entered, one from the other" ), Editor->EnterDeepBoard() );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SButton> RootCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "TestBoard" ) );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The path of the Graph tab has a button for the root board" ), RootCrumbButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( RootCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            TestEqual( TEXT( "The path shows the root board and the two entered boards before the click" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "TestBoard > Intro > Detail" ) ) );

            SimulateClick( ButtonCenter );
            Editor->bIsGestureDone = true;
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        if( Editor->bIsGestureDone )
        {
            TestEqual( TEXT( "A click on the root board in the path only leaves the root board in the path" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "TestBoard" ) ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbModifiedRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.CrumbOfRootBoardShowsStarOnceNodeIsDeleted", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbModifiedRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FBreadcrumbAssetTestEditor> Editor = MakeShared<FBreadcrumbAssetTestEditor>();
    if( !TestTrue( TEXT( "The boards are saved and the board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editor->Boards->B->GetId() ) );
        FVector2D NodePoint;
        // In the title of the node, away from its pins
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            TestEqual( TEXT( "The path shows the name of the saved root board alone before its edition" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "BRD_CrumbRoot" ) ) );

            // The click selects the node, and gives the keyboard to the graph
            SimulateClick( NodePoint );
            SimulateKey( EKeys::Delete );

            Editor->bIsBoardEdited = TestTrue( TEXT( "The Delete key removes the clicked panel from the root board" ), Editor->Boards->Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Editor->Boards->A } );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        if( Editor->bIsBoardEdited )
        {
            // Like the tab of an asset editor: the star tells the board has changes to save
            TestEqual( TEXT( "The path shows a star after the name of the root board once a node of the board is deleted" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "BRD_CrumbRoot*" ) ) );

            const TSharedPtr<SButton> RootCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "BRD_CrumbRoot*" ) );
            FVector2D ButtonCenter;
            TestTrue( TEXT( "The button of the root board with its star is shown" ), RootCrumbButton.IsValid() && GetWidgetPointOnScreen( RootCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenBreadcrumbModifiedEnteredBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Breadcrumb.CrumbOfEnteredBoardShowsStarOnceValueIsAdded", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenBreadcrumbModifiedEnteredBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FBreadcrumbAssetTestEditor> Editor = MakeShared<FBreadcrumbAssetTestEditor>();
    if( !TestTrue( TEXT( "The boards are saved and the board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    TestTrue( TEXT( "The board played by the panel is entered" ), Editor->Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Editor->Boards->A ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        // An empty place of the graph of the entered board: it has no panel, and its values are on the left and on the right
        const TSharedPtr<SWidget> GraphTabContent = FindGraphTabContent( *Editor->Toolkit );
        const TSharedPtr<SWidget> GraphEditorBox = GraphTabContent.IsValid() ? FindWidgetById( GraphTabContent.ToSharedRef(), FInteractiveStoryboardBoardEditorToolkit::FSlateDriverId::GraphEditorBox ) : nullptr;
        // The panel of the graph is created by the engine
        const TSharedPtr<SWidget> GraphPanel = GraphEditorBox.IsValid() ? FindWidgetOfType( GraphEditorBox.ToSharedRef(), TEXT( "SGraphPanel" ) ) : nullptr;
        FVector2D EmptyPoint;
        if( TestTrue( TEXT( "The Graph tab shows a graph" ), GraphPanel.IsValid() ) && TestTrue( TEXT( "The graph is shown, with an empty place under its nodes" ), GetEmptyPointOfGraphPanel( GraphPanel.ToSharedRef(), EmptyPoint ) ) )
        {
            TestEqual( TEXT( "The path shows the names of the saved boards alone before their edition" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "BRD_CrumbRoot > Intro" ) ) );

            // The menu is opened on a next tick
            SimulateClickWith( EmptyPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );
            Editor->bIsMenuAsked = true;
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        if( !Editor->bIsMenuAsked )
            return;

        const TSharedPtr<SWidget> MenuEntry = FindTextInWindows( TEXT( "Add Input Value" ) );
        FVector2D EntryPoint;
        if( TestTrue( TEXT( "The right click opens a menu with an entry adding an input value" ), MenuEntry.IsValid() ) && TestTrue( TEXT( "The entry is shown" ), GetWidgetPointOnScreen( MenuEntry.ToSharedRef(), FVector2f( 0.5f, 0.5f ), EntryPoint ) ) )
        {
            SimulateClick( EntryPoint );

            Editor->bIsBoardEdited = TestTrue( TEXT( "A click on the entry adds an input value to the entered board" ), Editor->Boards->Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        }
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        if( Editor->bIsBoardEdited )
        {
            // The star follows the modified board only: the root board is still as in its file
            TestEqual( TEXT( "The path shows a star after the name of the entered board once a value is added to the board" ), GetBreadcrumbShownPath( *Editor->Toolkit ), FString( TEXT( "BRD_CrumbRoot > Intro*" ) ) );

            const TSharedPtr<SButton> EnteredCrumbButton = FindCrumbButton( *Editor->Toolkit, TEXT( "Intro*" ) );
            FVector2D ButtonCenter;
            TestTrue( TEXT( "The button of the entered board with its star is shown" ), EnteredCrumbButton.IsValid() && GetWidgetPointOnScreen( EnteredCrumbButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) );
        }

        // A menu whose entry was not found is still opened: a test leaves no menu behind it
        FSlateApplication::Get().DismissAllMenus();

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
