// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the ids of the widgets of the board editor, used by the
// tests driving the interface to find a widget (see
// SLATEDRIVER_IDS_BEGIN()).
//
// These tests are the only ones writing an id in full: they check
// the format the ids are made with. The other tests take an id from
// the class declaring it, and never write its text.

#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"

#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDriverIdsFormatTest, "Odyssey.InteractiveStoryboard.BoardEditor.DriverIds.IdTellsModuleClassAndRoleOfWidget", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDriverIdsFormatTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    TestEqual( TEXT( "An id is the module, the class and the role of its widget" ), SInteractiveStoryboardBoardNodeList::FSlateDriverId::AddButton.ToString(), FString( TEXT( "InteractiveStoryboardBoardEditor.SInteractiveStoryboardBoardNodeList.AddButton" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDriverIdsNameKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.DriverIds.IdWithKeyEndsWithKindAndNameOfKey", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDriverIdsNameKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    TestEqual( TEXT( "The id of a widget with a key ends with the kind and the name of the key" ), SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Input" ), TEXT( "Start" ) ).ToString(), FString( TEXT( "InteractiveStoryboardBoardEditor.SInteractiveStoryboardBoardNodeList.Row.Input:Start" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDriverIdsGuidKeyTest, "Odyssey.InteractiveStoryboard.BoardEditor.DriverIds.IdWithKeyEndsWithKindAndDigitsOfGuidOfKey", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDriverIdsGuidKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    TestEqual( TEXT( "The id of a widget with a key ends with the kind and the digits of the guid of the key" ), SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Panel" ), FGuid( 1, 2, 3, 0xABCDEF ) ).ToString(), FString( TEXT( "InteractiveStoryboardBoardEditor.SInteractiveStoryboardBoardNodeList.Row.Panel:00000001000000020000000300ABCDEF" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
