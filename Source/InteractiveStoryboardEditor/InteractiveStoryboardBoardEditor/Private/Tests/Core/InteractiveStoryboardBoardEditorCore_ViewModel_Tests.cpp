// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/** Count the broadcasts of the selection changes of a view-model. */
struct FSelectionChangeCounter
{
    explicit FSelectionChangeCounter( FInteractiveStoryboardBoardEditorViewModel& InViewModel )
        : ViewModel( InViewModel )
    {
        Handle = ViewModel.OnSelectionChanged().AddLambda( [this]() { ++Count; } );
    }

    ~FSelectionChangeCounter()
    {
        ViewModel.OnSelectionChanged().Remove( Handle );
    }

    FInteractiveStoryboardBoardEditorViewModel& ViewModel;
    FDelegateHandle Handle;
    int32 Count = 0;
};

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelSelectionTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.Selection", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        FSelectionChangeCounter Counter( ViewModel );

        TestTrue( TEXT( "Selecting nodes changes the selection" ), ViewModel.SetSelectedNodes( { PanelKey( Boards.A ), InputKey( TEXT( "Start" ) ) } ) );
        TestEqual( TEXT( "A change of the selection is broadcast once" ), Counter.Count, 1 );
        TestTrue( TEXT( "The selection holds the nodes in the order of their selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ), InputKey( TEXT( "Start" ) ) } );

        TestFalse( TEXT( "Selecting the same nodes again changes nothing" ), ViewModel.SetSelectedNodes( { PanelKey( Boards.A ), InputKey( TEXT( "Start" ) ) } ) );
        TestEqual( TEXT( "An unchanged selection is not broadcast" ), Counter.Count, 1 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelSelectionFilterTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.SelectionHoldsBoardNodesOnly", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelSelectionFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        // End is an output value of the board, not an input value
        ViewModel.SetSelectedNodes( { InputKey( TEXT( "End" ) ), PanelKey( Boards.B ) } );
        TestTrue( TEXT( "A value of the other kind is not a node of the board" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.B ) } );

        ViewModel.SetSelectedNodes( { FInteractiveStoryboardBoardEditorNodeKey::MakePanel( FGuid::NewGuid() ), OutputKey( TEXT( "End" ) ) } );
        TestTrue( TEXT( "The id of no panel of the board is not a node of the board" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "End" ) ) } );

        ViewModel.SetSelectedNodes( { PanelKey( Boards.A ), PanelKey( Boards.B ), PanelKey( Boards.A ) } );
        TestTrue( TEXT( "A node given twice is selected once" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ), PanelKey( Boards.B ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelSelectionFollowsBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.SelectionFollowsBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelSelectionFollowsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        const FInteractiveStoryboardBoardEditorNodeKey KeyOfA = PanelKey( Boards.A );
        const FInteractiveStoryboardBoardEditorNodeKey KeyOfB = PanelKey( Boards.B );
        ViewModel.SetSelectedNodes( { KeyOfA, KeyOfB } );
        FSelectionChangeCounter Counter( ViewModel );

        // An edition of the board by the board editor, not done through the view-model
        FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.A );
        TestTrue( TEXT( "A panel removed by the editor leaves the selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { KeyOfB } );
        TestEqual( TEXT( "The change of the selection is broadcast once" ), Counter.Count, 1 );

        FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Boards.Root, TEXT( "Retry" ), FIntPoint::ZeroValue );
        TestEqual( TEXT( "An edition keeping the selected nodes does not broadcast" ), Counter.Count, 1 );

        // A change of the board the editor is not told about, like an undo
        Boards.Root->RemovePanel( Boards.B );
        TestTrue( TEXT( "The selection is not validated by itself after a change it is not told about" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { KeyOfB } );
        TestTrue( TEXT( "Validating the selection tells it changed" ), ViewModel.ValidateSelection() );
        TestTrue( TEXT( "Validating the selection removes the nodes which are not in the board anymore" ), ViewModel.GetSelectedNodes().IsEmpty() );
        TestEqual( TEXT( "The validation broadcasts the change" ), Counter.Count, 2 );

        TestFalse( TEXT( "Validating a valid selection tells nothing changed" ), ViewModel.ValidateSelection() );
        TestEqual( TEXT( "The validation of a valid selection does not broadcast" ), Counter.Count, 2 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelDetailsObjectsTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.DetailsObjects", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelDetailsObjectsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        TestTrue( TEXT( "Without selection, the details are the details of the board" ), ViewModel.GetDetailsObjects() == TArray<UObject*> { Boards.Root } );

        ViewModel.SetSelectedNodes( { PanelKey( Boards.B ) } );
        TestTrue( TEXT( "With a selected panel, the details are the details of the panel" ), ViewModel.GetDetailsObjects() == TArray<UObject*> { Boards.B } );

        ViewModel.SetSelectedNodes( { PanelKey( Boards.B ), InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ) } );
        TestTrue( TEXT( "With several selected nodes, the details are the details of the selected panels" ), ViewModel.GetDetailsObjects() == TArray<UObject*> { Boards.B, Boards.A } );

        ViewModel.SetSelectedNodes( { InputKey( TEXT( "Start" ) ), OutputKey( TEXT( "End" ) ) } );
        TestTrue( TEXT( "With only values selected, there are no details" ), ViewModel.GetDetailsObjects().IsEmpty() );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelRenameValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.RenameValueNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelRenameValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.SetSelectedNodes( { PanelKey( Boards.A ), InputKey( TEXT( "Start" ) ) } );
        FSelectionChangeCounter Counter( ViewModel );

        // Like the title of the node of the input value, edited in place with spaces around the name
        TestTrue( TEXT( "An input value is renamed" ), ViewModel.RenameNode( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( " Begin " ) ) ) );
        TestTrue( TEXT( "The board holds the new name, without the spaces around it" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Begin" ) } );
        TestTrue( TEXT( "The link of the renamed value follows the new name" ), Boards.HasLink( BoardValue( TEXT( "Begin" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ) );

        // The key of a value is its name: the views must never see the selection without the renamed value
        TestTrue( TEXT( "The renamed value stays selected, at its place in the selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Boards.A ), InputKey( TEXT( "Begin" ) ) } );
        TestEqual( TEXT( "The selection changes once, to the new key of the value" ), Counter.Count, 1 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelRenamePanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.RenamePanelNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelRenamePanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        TestTrue( TEXT( "A panel is renamed" ), ViewModel.RenameNode( PanelKey( Boards.A ), FText::FromString( TEXT( "Intro" ) ) ) );
        TestEqual( TEXT( "The board displays the new name of the panel" ), Boards.Root->GetPanelDisplayName( Boards.A ).ToString(), FString( TEXT( "Intro" ) ) );

        TestFalse( TEXT( "A panel is not renamed with the name it already displays" ), ViewModel.RenameNode( PanelKey( Boards.A ), FText::FromString( TEXT( "Intro" ) ) ) );

        // The panel A plays a board created with the name TestBoard
        TestTrue( TEXT( "A panel accepts an empty name" ), ViewModel.RenameNode( PanelKey( Boards.A ), FText::GetEmpty() ) );
        TestEqual( TEXT( "A panel with an empty name displays the name of its content" ), Boards.Root->GetPanelDisplayName( Boards.A ).ToString(), FString( TEXT( "TestBoard" ) ) );

        TestFalse( TEXT( "A panel which is not in the board is not renamed" ), ViewModel.RenameNode( FInteractiveStoryboardBoardEditorNodeKey::MakePanel( FGuid::NewGuid() ), FText::FromString( TEXT( "Other" ) ) ) );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelRefusedNamesTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.RefusedValueNames", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelRefusedNamesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    Boards.Root->SetInputValues( { TEXT( "Start" ), TEXT( "Retry" ) } );
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.SetSelectedNodes( { InputKey( TEXT( "Start" ) ) } );

        FText DuplicateReason;
        TestFalse( TEXT( "The name of another input value is not a valid name" ), ViewModel.CanRenameNode( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( "Retry" ) ), &DuplicateReason ) );
        TestEqual( TEXT( "The reason tells the name is already used" ), DuplicateReason.ToString(), FString( TEXT( "The board already has a value named 'Retry'" ) ) );
        TestFalse( TEXT( "A value is not renamed with the name of another input value" ), ViewModel.RenameNode( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( "Retry" ) ) ) );

        FText EmptyReason;
        TestFalse( TEXT( "A name made of spaces is not a valid name for a value" ), ViewModel.CanRenameNode( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( "   " ) ), &EmptyReason ) );
        TestEqual( TEXT( "The reason tells the name is empty" ), EmptyReason.ToString(), FString( TEXT( "The name of a value cannot be empty" ) ) );

        // End is the name of an output value: the input values and the output values are different lists
        TestTrue( TEXT( "The name of an output value is a valid name for an input value" ), ViewModel.CanRenameNode( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( "End" ) ) ) );

        TestTrue( TEXT( "The refused renames keep the input values" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Retry" ) } );
        TestTrue( TEXT( "The refused renames keep the selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelDeleteSelectedNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.DeleteSelectedNodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelDeleteSelectedNodesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        const FGuid IdOfA = Boards.A->GetId();
        ViewModel.SetSelectedNodes( { PanelKey( Boards.A ), OutputKey( TEXT( "End" ) ) } );
        FSelectionChangeCounter Counter( ViewModel );

        TestEqual( TEXT( "The selected panel and the selected output value are deleted" ), ViewModel.DeleteSelectedNodes(), 2 );
        TestNull( TEXT( "The deleted panel is not in the board anymore" ), Boards.Root->FindPanel( IdOfA ) );
        TestTrue( TEXT( "The deleted output value is not in the board anymore" ), Boards.Root->GetOutputValues().IsEmpty() );
        TestTrue( TEXT( "The input value which is not selected is kept" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );
        TestTrue( TEXT( "The panel which is not selected is kept" ), Boards.Root->GetPanels() == TArray<UInteractiveStoryboardPanel*> { Boards.B } );

        // Every link of the test board starts from A, enters A, or leads to End
        TestTrue( TEXT( "The links of the deleted nodes are removed from the board" ), Boards.Root->GetLinks().IsEmpty() );

        TestTrue( TEXT( "The deleted nodes leave the selection" ), ViewModel.GetSelectedNodes().IsEmpty() );
        TestEqual( TEXT( "The change of the selection is broadcast once for the whole deletion" ), Counter.Count, 1 );

        TestEqual( TEXT( "Nothing is deleted without selection" ), ViewModel.DeleteSelectedNodes(), 0 );
        TestEqual( TEXT( "A deletion without selection keeps the panels" ), Boards.Root->GetPanels().Num(), 1 );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelDuplicateSelectedPanelsTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.DuplicateSelectedPanels", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelDuplicateSelectedPanelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    Boards.A->SetEditorNodePosition( FIntPoint( 10, 20 ) );
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        // The input value Start is selected with the panel A: only panels are duplicated
        ViewModel.SetSelectedNodes( { PanelKey( Boards.A ), InputKey( TEXT( "Start" ) ) } );
        TestEqual( TEXT( "The selected panel is duplicated" ), ViewModel.DuplicateSelectedPanels( FIntPoint( 40, 40 ) ), 1 );
        TestTrue( TEXT( "The input values of the board are untouched" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ) } );

        const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
        if( TestEqual( TEXT( "The board has one more panel" ), Panels.Num(), 3 ) )
        {
            const UInteractiveStoryboardPanel* Duplicate = Panels.Last();
            TestTrue( TEXT( "The duplicate is placed at the offset from its original" ), Duplicate->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 50, 60 ) ) );
            TestTrue( TEXT( "The duplicate is selected, instead of the previous selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( Duplicate ) } );
        }

        ViewModel.SetSelectedNodes( { InputKey( TEXT( "Start" ) ) } );
        TestEqual( TEXT( "Nothing is duplicated when no panel is selected" ), ViewModel.DuplicateSelectedPanels( FIntPoint( 40, 40 ) ), 0 );
        TestEqual( TEXT( "The board keeps its panels when nothing is duplicated" ), Boards.Root->GetPanels().Num(), 3 );
        TestTrue( TEXT( "The selection is kept when nothing is duplicated" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.Nodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelNodesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );

        TestTrue( TEXT( "The nodes are the input values, the panels, then the output values" ), ViewModel.GetNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ), PanelKey( Boards.A ), PanelKey( Boards.B ), OutputKey( TEXT( "End" ) ) } );

        TestEqual( TEXT( "The name of a value node is the value" ), ViewModel.GetNodeName( InputKey( TEXT( "Start" ) ) ).ToString(), FString( TEXT( "Start" ) ) );
        TestEqual( TEXT( "The type of an input value node is Input" ), ViewModel.GetNodeTypeName( InputKey( TEXT( "Start" ) ) ).ToString(), FString( TEXT( "Input" ) ) );
        TestEqual( TEXT( "The type of an output value node is Output" ), ViewModel.GetNodeTypeName( OutputKey( TEXT( "End" ) ) ).ToString(), FString( TEXT( "Output" ) ) );

        // A and B play the same board, created with the name TestBoard: the board tells them apart with an index
        TestEqual( TEXT( "The name of a panel node is the name the board displays for the panel" ), ViewModel.GetNodeName( PanelKey( Boards.B ) ).ToString(), FString( TEXT( "TestBoard (2)" ) ) );
        TestEqual( TEXT( "The name to edit of a panel node has no index" ), ViewModel.GetNodeEditableName( PanelKey( Boards.B ) ).ToString(), FString( TEXT( "TestBoard" ) ) );
        TestEqual( TEXT( "The type of a board panel node is the displayed name of its class" ), ViewModel.GetNodeTypeName( PanelKey( Boards.B ) ).ToString(), FString( TEXT( "Board" ) ) );

        // End is an output value of the board, not an input value
        TestTrue( TEXT( "A key which designates no node of the board has no name" ), ViewModel.GetNodeName( InputKey( TEXT( "End" ) ) ).IsEmpty() );
        TestTrue( TEXT( "A key which designates no node of the board has no type" ), ViewModel.GetNodeTypeName( InputKey( TEXT( "End" ) ) ).IsEmpty() );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelAddValueTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.AddedValueIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelAddValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.SetSelectedNodes( { PanelKey( Boards.A ) } );
        FSelectionChangeCounter Counter( ViewModel );

        TestTrue( TEXT( "An input value is added" ), ViewModel.AddInputValue( FIntPoint( 10, 20 ) ) );
        TestTrue( TEXT( "The board has the new input value, with the default name" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );
        TestTrue( TEXT( "The node of the new input value is at the requested position" ), Boards.Root->GetInputValueNodePosition( TEXT( "Input" ) ) == TOptional<FIntPoint>( FIntPoint( 10, 20 ) ) );
        TestTrue( TEXT( "The new input value is selected, instead of the previous selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Input" ) ) } );
        TestEqual( TEXT( "The selection changes once for the added input value" ), Counter.Count, 1 );

        TestTrue( TEXT( "An output value is added" ), ViewModel.AddOutputValue( FIntPoint( 30, 40 ) ) );
        TestTrue( TEXT( "The board has the new output value, with the default name" ), Boards.Root->GetOutputValues() == TArray<FName> { TEXT( "End" ), TEXT( "Output" ) } );
        TestTrue( TEXT( "The new output value is selected, instead of the previous selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { OutputKey( TEXT( "Output" ) ) } );
    }
    Boards.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorViewModelAddPanelTest, "Odyssey.InteractiveStoryboard.BoardEditor.ViewModel.AddedPanelIsSelected", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorViewModelAddPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoards Boards;
    Boards.Create();
    {
        FInteractiveStoryboardBoardEditorViewModel ViewModel( *Boards.Root );
        ViewModel.SetSelectedNodes( { InputKey( TEXT( "Start" ) ) } );

        TestTrue( TEXT( "A panel of a concrete class is added" ), ViewModel.AddPanel( UInteractiveStoryboardBoardPanel::StaticClass(), FIntPoint( 10, 20 ) ) );
        const TArray<UInteractiveStoryboardPanel*> Panels = Boards.Root->GetPanels();
        if( TestEqual( TEXT( "The board has one more panel" ), Panels.Num(), 3 ) )
        {
            const UInteractiveStoryboardPanel* NewPanel = Panels.Last();
            TestTrue( TEXT( "The node of the new panel is at the requested position" ), NewPanel->GetEditorNodePosition() == TOptional<FIntPoint>( FIntPoint( 10, 20 ) ) );
            TestTrue( TEXT( "The new panel is selected, instead of the previous selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { PanelKey( NewPanel ) } );
        }

        ViewModel.SetSelectedNodes( { InputKey( TEXT( "Start" ) ) } );
        TestFalse( TEXT( "No panel is added from the abstract class of the panels" ), ViewModel.AddPanel( UInteractiveStoryboardPanel::StaticClass(), FIntPoint::ZeroValue ) );
        TestEqual( TEXT( "A refused panel is not added to the board" ), Boards.Root->GetPanels().Num(), 3 );
        TestTrue( TEXT( "A refused panel keeps the selection" ), ViewModel.GetSelectedNodes() == TArray<FInteractiveStoryboardBoardEditorNodeKey> { InputKey( TEXT( "Start" ) ) } );
    }
    Boards.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
