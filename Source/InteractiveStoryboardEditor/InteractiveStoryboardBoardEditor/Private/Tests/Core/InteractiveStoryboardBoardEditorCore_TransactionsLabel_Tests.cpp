// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorTransactionsLabel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorTransactionsLabelBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.TransactionsLabel.AdditionsNameBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorTransactionsLabelBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    // The test boards are named TestBoard
    UInteractiveStoryboardBoard* Board = CreateTestBoard();

    TestEqual( TEXT( "The addition of an input value names the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::AddInputValue( *Board ).ToString(), FString( TEXT( "Add Input Value in TestBoard" ) ) );
    TestEqual( TEXT( "The addition of an output value names the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::AddOutputValue( *Board ).ToString(), FString( TEXT( "Add Output Value in TestBoard" ) ) );
    TestEqual( TEXT( "The addition of a panel names the kind of panel and the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::AddPanel( *Board, UInteractiveStoryboardBoardPanel::StaticClass() ).ToString(), FString( TEXT( "Add Board Panel in TestBoard" ) ) );
    TestEqual( TEXT( "The addition of a panel of an unknown kind names the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::AddPanel( *Board, nullptr ).ToString(), FString( TEXT( "Add Panel in TestBoard" ) ) );

    DestroyTestBoard( Board );
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorTransactionsLabelOneNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.TransactionsLabel.EditionsOfOneNodeNameNode", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorTransactionsLabelOneNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    UInteractiveStoryboardBoard* Board = CreateTestBoard();
    const FText Intro = FText::FromString( TEXT( "Intro" ) );

    TestEqual( TEXT( "The renaming of a node names the node and the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::RenameNode( *Board, Intro ).ToString(), FString( TEXT( "Rename \"Intro\" in TestBoard" ) ) );
    TestEqual( TEXT( "The removal of one node names the node and the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::DeleteNodes( *Board, { Intro } ).ToString(), FString( TEXT( "Delete \"Intro\" in TestBoard" ) ) );
    TestEqual( TEXT( "The duplication of one panel names the panel and the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::DuplicatePanels( *Board, { Intro } ).ToString(), FString( TEXT( "Duplicate \"Intro\" in TestBoard" ) ) );
    TestEqual( TEXT( "The removal of the links of a node names the node and the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::BreakNodeLinks( *Board, Intro ).ToString(), FString( TEXT( "Break Links of \"Intro\" in TestBoard" ) ) );

    DestroyTestBoard( Board );
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorTransactionsLabelSeveralNodesTest, "Odyssey.InteractiveStoryboard.BoardEditor.TransactionsLabel.EditionsOfSeveralNodesCountNodes", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorTransactionsLabelSeveralNodesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    UInteractiveStoryboardBoard* Board = CreateTestBoard();
    const FText Intro = FText::FromString( TEXT( "Intro" ) );
    const FText Start = FText::FromString( TEXT( "Start" ) );
    const FText End = FText::FromString( TEXT( "End" ) );

    TestEqual( TEXT( "The removal of several nodes tells their number and names the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::DeleteNodes( *Board, { Intro, Start, End } ).ToString(), FString( TEXT( "Delete 3 Nodes in TestBoard" ) ) );
    TestEqual( TEXT( "The duplication of several panels tells their number and names the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::DuplicatePanels( *Board, { Intro, Start } ).ToString(), FString( TEXT( "Duplicate 2 Panels in TestBoard" ) ) );

    DestroyTestBoard( Board );
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorTransactionsLabelPinTest, "Odyssey.InteractiveStoryboard.BoardEditor.TransactionsLabel.EditionsOfPinNamePin", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorTransactionsLabelPinTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    UInteractiveStoryboardBoard* Board = CreateTestBoard();

    TestEqual( TEXT( "The removal of the links of a value of a panel names the panel, the value and the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::BreakPinLinks( *Board, FText::FromString( TEXT( "Intro" ) ), TEXT( "Next" ) ).ToString(), FString( TEXT( "Break Links of \"Intro.Next\" in TestBoard" ) ) );
    TestEqual( TEXT( "The removal of the links of a value of the board names the value and the board" ), FInteractiveStoryboardBoardEditorTransactionsLabel::BreakPinLinks( *Board, FText::FromString( TEXT( "Start" ) ), NAME_None ).ToString(), FString( TEXT( "Break Links of \"Start\" in TestBoard" ) ) );

    DestroyTestBoard( Board );
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorTransactionsLabelUnnamedNodeTest, "Odyssey.InteractiveStoryboard.BoardEditor.TransactionsLabel.NodeWithoutNameIsUnnamed", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorTransactionsLabelUnnamedNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    UInteractiveStoryboardBoard* Board = CreateTestBoard();

    TestEqual( TEXT( "A node without name is called Unnamed" ), FInteractiveStoryboardBoardEditorTransactionsLabel::DeleteNodes( *Board, { FText::GetEmpty() } ).ToString(), FString( TEXT( "Delete \"Unnamed\" in TestBoard" ) ) );

    DestroyTestBoard( Board );
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
