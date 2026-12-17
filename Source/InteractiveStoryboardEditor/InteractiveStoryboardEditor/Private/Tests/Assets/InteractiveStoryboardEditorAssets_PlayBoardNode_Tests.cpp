// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the Blueprints saved on disk which play a board with a
// Play Board node.
//
// Unlike the Core tests of this module, these tests create real
// assets, in a folder of their own (see FTestAssets), save them and
// load them again: they are in the Assets folder, and their names
// start with Assets.

#include "EdGraph/EdGraphPin.h"
#include "Engine/Blueprint.h"
#include "Misc/AutomationTest.h"

#include "InteractiveStoryboardBoard.h"
#include "K2Node_InteractiveStoryboardPlayBoard.h"
#include "Tests/InteractiveStoryboardEditorAssetTestUtils.h"
#include "Tests/InteractiveStoryboardEditorNodeTestUtils.h"
#include "Tests/InteractiveStoryboardEditorPlayBoardNodeTestUtils.h"
#include "Tests/InteractiveStoryboardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsPlayBoardNodeOfLoadedBlueprintKeepsBoardTest, "Odyssey.InteractiveStoryboard.Assets.PlayBoardNodeOfLoadedBlueprintKeepsBoard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsPlayBoardNodeOfLoadedBlueprintKeepsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The blueprint and the board are unloaded" ), Storyboard.UnloadAll() );

        if( TestTrue( TEXT( "The blueprint is loaded again from its file, with its Play Board node" ), Storyboard.LoadPlayer() ) )
        {
            // The name of an asset of the tests ends with a unique suffix: its path cannot be written here, and was asked to the board before it was unloaded
            const UInteractiveStoryboardBoard* LiteralBoard = Storyboard.Player.Node->GetLiteralBoard();
            TestNotNull( TEXT( "The Play Board node loaded from its file has a board chosen on its Board pin" ), LiteralBoard );
            TestEqual( TEXT( "The board of the Play Board node loaded from its file is the board asset" ), LiteralBoard ? LiteralBoard->GetPathName() : FString(), Storyboard.BoardPath );
            TestTrue( TEXT( "The board asset is loaded with the blueprint playing it" ), LiteralBoard && LiteralBoard == Storyboard.Board );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsPlayBoardNodeOfLoadedBlueprintKeepsOutputPinsAndLinksTest, "Odyssey.InteractiveStoryboard.Assets.PlayBoardNodeOfLoadedBlueprintKeepsOutputPinsAndLinks", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsPlayBoardNodeOfLoadedBlueprintKeepsOutputPinsAndLinksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The blueprint and the board are unloaded" ), Storyboard.UnloadAll() );

        if( TestTrue( TEXT( "The blueprint is loaded again from its file, with its Play Board node" ), Storyboard.LoadPlayer() ) )
        {
            const UK2Node_InteractiveStoryboardPlayBoard* Node = Storyboard.Player.Node;
            TestTrue( TEXT( "The pin of the first output value of the board is loaded, with its link" ), Storyboard.IsLinkedBoardPin( Node->GetOutputPin( TEXT( "Win" ) ) ) );
            TestTrue( TEXT( "The pin of the second output value of the board is loaded, with its link" ), Storyboard.IsLinkedBoardPin( Node->GetOutputPin( TEXT( "Lose" ) ) ) );
            TestTrue( TEXT( "The Interrupted pin is loaded, with its link" ), Storyboard.IsLinkedBoardPin( Node->GetInterruptedPin() ) );
            TestNull( TEXT( "The node loaded from its file, with a board chosen, has no Exited pin" ), Node->GetExitedPin() );
            TestFalse( TEXT( "The node loaded from its file has no orphaned pin" ), Storyboard.Player.HasOrphanedPin() );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsPlayBoardNodeOfLoadedBlueprintKeepsInputValueTest, "Odyssey.InteractiveStoryboard.Assets.PlayBoardNodeOfLoadedBlueprintKeepsInputValue", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsPlayBoardNodeOfLoadedBlueprintKeepsInputValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The blueprint and the board are unloaded" ), Storyboard.UnloadAll() );

        if( TestTrue( TEXT( "The blueprint is loaded again from its file, with its Play Board node" ), Storyboard.LoadPlayer() ) )
        {
            const UEdGraphPin* InputValuePin = Storyboard.Player.Node->GetInputValuePin();
            if( TestNotNull( TEXT( "The node loaded from its file has its Input Value pin" ), InputValuePin ) )
            {
                TestEqual( TEXT( "The Input Value pin loaded from its file is the input value of the board" ), InputValuePin->GetDefaultAsString(), FString( TEXT( "Start" ) ) );
            }
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsLoadedBlueprintWithPlayBoardNodeIsCompiledTest, "Odyssey.InteractiveStoryboard.Assets.LoadedBlueprintWithPlayBoardNodeIsCompiled", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsLoadedBlueprintWithPlayBoardNodeIsCompiledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The blueprint and the board are unloaded" ), Storyboard.UnloadAll() );

        if( TestTrue( TEXT( "The blueprint is loaded again from its file, with its Play Board node" ), Storyboard.LoadPlayer() ) )
        {
            TestTrue( TEXT( "The blueprint loaded from its file is compiled without error nor warning" ), Storyboard.Player.Blueprint->Status == BS_UpToDate );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsLoadedBlueprintWithPlayBoardNodeIsUnmodifiedTest, "Odyssey.InteractiveStoryboard.Assets.LoadedBlueprintWithPlayBoardNodeIsUnmodified", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsLoadedBlueprintWithPlayBoardNodeIsUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The blueprint and the board are unloaded" ), Storyboard.UnloadAll() );

        if( TestTrue( TEXT( "The blueprint is loaded again from its file, with its Play Board node" ), Storyboard.LoadPlayer() ) )
        {
            // The node is reconstructed when the blueprint is loaded: nothing changes, so nothing is to save
            TestFalse( TEXT( "The blueprint loaded from its file is not modified" ), IsModified( Storyboard.Player.Blueprint ) );
            TestFalse( TEXT( "The board loaded with the blueprint is not modified" ), IsModified( Storyboard.Board ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardOutputValueRemovedModifiesLoadedBlueprintTest, "Odyssey.InteractiveStoryboard.Assets.BoardOutputValueRemovedModifiesLoadedBlueprint", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardOutputValueRemovedModifiesLoadedBlueprintTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        UInteractiveStoryboardBoard* Board = Storyboard.Board;
        TestFalse( TEXT( "The saved blueprint is not modified before the edition of the board" ), IsModified( Storyboard.Player.Blueprint ) );

        const bool bIsValueRemoved = EditBoardProperty( *Board, TEXT( "OutputValues" ), EPropertyChangeType::ValueSet, [ Board ]()
        {
            Board->SetOutputValues( { TEXT( "Win" ) } );
        } );

        const UEdGraphPin* LosePin = Storyboard.Player.Node->GetOutputPin( TEXT( "Lose" ) );
        TestTrue( TEXT( "The output values of the board are edited" ), bIsValueRemoved );
        TestTrue( TEXT( "The pin of the removed output value, still linked, is kept orphaned" ), LosePin && LosePin->bOrphanedPin && LosePin->LinkedTo.Num() == 1 );
        TestTrue( TEXT( "The blueprint asset whose node is refreshed is modified" ), IsModified( Storyboard.Player.Blueprint ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardOutputValueRenamedModifiesLoadedBlueprintTest, "Odyssey.InteractiveStoryboard.Assets.BoardOutputValueRenamedModifiesLoadedBlueprint", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardOutputValueRenamedModifiesLoadedBlueprintTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        UInteractiveStoryboardBoard* Board = Storyboard.Board;
        TestFalse( TEXT( "The saved blueprint is not modified before the edition of the board" ), IsModified( Storyboard.Player.Blueprint ) );

        const bool bIsValueRenamed = EditBoardProperty( *Board, TEXT( "OutputValues" ), EPropertyChangeType::ValueSet, [ Board ]()
        {
            Board->SetOutputValues( { TEXT( "Win" ), TEXT( "Defeat" ) } );
        } );

        const UEdGraphPin* DefeatPin = Storyboard.Player.Node->GetOutputPin( TEXT( "Defeat" ) );
        TestTrue( TEXT( "The output values of the board are edited" ), bIsValueRenamed );
        TestTrue( TEXT( "The node has a pin for the new name of the output value" ), DefeatPin && !DefeatPin->bOrphanedPin );
        TestTrue( TEXT( "The blueprint asset whose node is refreshed is modified" ), IsModified( Storyboard.Player.Blueprint ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardInputValueAddedLeavesLoadedBlueprintUnmodifiedTest, "Odyssey.InteractiveStoryboard.Assets.BoardInputValueAddedLeavesLoadedBlueprintUnmodified", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardInputValueAddedLeavesLoadedBlueprintUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        UInteractiveStoryboardBoard* Board = Storyboard.Board;

        // The node has no pin to refresh, and its input value is still an input value of the board
        const bool bIsValueAdded = EditBoardProperty( *Board, TEXT( "InputValues" ), EPropertyChangeType::ValueSet, [ Board ]()
        {
            Board->SetInputValues( { TEXT( "Start" ), TEXT( "Retry" ) } );
        } );

        TestTrue( TEXT( "The input values of the board are edited" ), bIsValueAdded );
        TestFalse( TEXT( "The blueprint asset whose node has nothing to refresh is not modified" ), IsModified( Storyboard.Player.Blueprint ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardOutputValueRemovedWhileBlueprintIsUnloadedOrphansPinWhenLoadedTest, "Odyssey.InteractiveStoryboard.Assets.BoardOutputValueRemovedWhileBlueprintIsUnloadedOrphansPinWhenLoaded", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardOutputValueRemovedWhileBlueprintIsUnloadedOrphansPinWhenLoadedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    // The linked pin of the removed output value, reported when the blueprint is loaded
    AddExpectedError( TEXT( "no longer exists on node" ), EAutomationExpectedErrorFlags::Contains, 0 );

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        if( TestTrue( TEXT( "The board is changed and saved while the blueprint is unloaded, then the blueprint is loaded" ), Storyboard.ChangeBoardOutputValuesWithoutPlayer( { TEXT( "Win" ) } ) ) )
        {
            // The engine reconstructs the nodes of a blueprint it loads: unlike a board changed in memory without
            // notification, the node is refreshed with the board of the file
            const UEdGraphPin* LosePin = Storyboard.Player.Node->GetOutputPin( TEXT( "Lose" ) );
            TestTrue( TEXT( "The pin of the removed output value, still linked, is loaded orphaned" ), LosePin && LosePin->bOrphanedPin && LosePin->LinkedTo.Num() == 1 );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardOutputValueRemovedWhileBlueprintIsUnloadedIsCompilationErrorTest, "Odyssey.InteractiveStoryboard.Assets.BoardOutputValueRemovedWhileBlueprintIsUnloadedIsCompilationError", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardOutputValueRemovedWhileBlueprintIsUnloadedIsCompilationErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    // The linked pin of the removed output value, reported when the blueprint is loaded and when it is compiled
    AddExpectedError( TEXT( "no longer exists on node" ), EAutomationExpectedErrorFlags::Contains, 0 );

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        if( TestTrue( TEXT( "The board is changed and saved while the blueprint is unloaded, then the blueprint is loaded" ), Storyboard.ChangeBoardOutputValuesWithoutPlayer( { TEXT( "Win" ) } ) ) )
        {
            // The node is refreshed with the board of the file when the blueprint is loaded (see
            // BoardOutputValueRemovedWhileBlueprintIsUnloadedOrphansPinWhenLoaded): the error is the one of the engine
            const FBlueprintCompilation Compilation( *Storyboard.Player.Blueprint );

            TestEqual( FString::Printf( TEXT( "The compilation of the blueprint has one error: %s" ), *Compilation.Messages ), Compilation.ErrorCount, 1 );
            TestTrue( FString::Printf( TEXT( "The linked pin of the output value removed from the board is the compilation error: %s" ), *Compilation.Messages ), Compilation.Messages.Contains( TEXT( "In use pin  Lose  no longer exists on node  Play Board " ) ) );
            TestTrue( TEXT( "The blueprint is not compiled" ), Storyboard.Player.Blueprint->Status == BS_Error );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardOutputValueAddedWhileBlueprintIsUnloadedGivesPinWhenLoadedTest, "Odyssey.InteractiveStoryboard.Assets.BoardOutputValueAddedWhileBlueprintIsUnloadedGivesPinWhenLoaded", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardOutputValueAddedWhileBlueprintIsUnloadedGivesPinWhenLoadedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        if( TestTrue( TEXT( "The board is changed and saved while the blueprint is unloaded, then the blueprint is loaded" ), Storyboard.ChangeBoardOutputValuesWithoutPlayer( { TEXT( "Win" ), TEXT( "Lose" ), TEXT( "Bonus" ) } ) ) )
        {
            // The engine reconstructs the nodes of a blueprint it loads: unlike a board changed in memory without
            // notification, the node is refreshed with the board of the file, and no output value is without pin
            const UEdGraphPin* BonusPin = Storyboard.Player.Node->GetOutputPin( TEXT( "Bonus" ) );
            TestTrue( TEXT( "The node loaded from its file has a pin, without link, for the output value added to the board" ), BonusPin && !BonusPin->bOrphanedPin && BonusPin->LinkedTo.Num() == 0 );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardOutputValueAddedWhileBlueprintIsUnloadedCompilesWithoutErrorTest, "Odyssey.InteractiveStoryboard.Assets.BoardOutputValueAddedWhileBlueprintIsUnloadedCompilesWithoutError", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardOutputValueAddedWhileBlueprintIsUnloadedCompilesWithoutErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestPlayerAssets Storyboard;
    if( TestTrue( TEXT( "The board and the blueprint playing it are created and saved" ), Storyboard.Create() ) )
    {
        if( TestTrue( TEXT( "The board is changed and saved while the blueprint is unloaded, then the blueprint is loaded" ), Storyboard.ChangeBoardOutputValuesWithoutPlayer( { TEXT( "Win" ), TEXT( "Lose" ), TEXT( "Bonus" ) } ) ) )
        {
            // The node has a pin without link for the added output value (see
            // BoardOutputValueAddedWhileBlueprintIsUnloadedGivesPinWhenLoaded): an output value without link is not an error
            const FBlueprintCompilation Compilation( *Storyboard.Player.Blueprint );

            TestEqual( FString::Printf( TEXT( "The compilation of the blueprint has no error: %s" ), *Compilation.Messages ), Compilation.ErrorCount, 0 );
            TestEqual( FString::Printf( TEXT( "The compilation of the blueprint has no warning: %s" ), *Compilation.Messages ), Compilation.WarningCount, 0 );
            TestTrue( TEXT( "The blueprint is compiled" ), Storyboard.Player.Blueprint->Status == BS_UpToDate );
        }
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
