// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the board editor on board assets saved on disk: what the
// editor saves, and which boards are modified.
//
// Unlike the other tests of the board editor, these tests create real
// assets, in a folder of their own (see FTestBoardAssets), save them
// and load them again: their names start with Assets.
//
// The tests of the undo and of the redo on these assets are here too:
// their names start with Assets.Undo.

#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "Templates/Function.h"

#include "Graph/InteractiveStoryboardBoardGraph.h"
#include "Graph/InteractiveStoryboardBoardGraphNode.h"
#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorAssetTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * Create a third board asset, Other (inputs: In / outputs: Out),
 * played by a new panel of the root board, without links, and save
 * the boards: their packages are not modified.
 *
 * To call after the boards Root and Sub are created.
 *
 * @return  The new panel of the root board, playing the board Other.
 */
inline UInteractiveStoryboardBoardPanel*
CreateOtherBoardPanel( FTestBoardAssets& Boards )
{
    UInteractiveStoryboardBoard* Other = Boards.CreateBoard( TEXT( "Other" ) );
    Other->SetInputValues( { TEXT( "In" ) } );
    Other->SetOutputValues( { TEXT( "Out" ) } );

    UInteractiveStoryboardBoardPanel* OtherPanel = NewObject<UInteractiveStoryboardBoardPanel>( Boards.Root, NAME_None, RF_Transactional );
    OtherPanel->SetBoard( Other );
    Boards.Root->AddPanel( OtherPanel );
    Boards.Root->MarkPackageDirty();

    Boards.Save();

    return OtherPanel;
}

/** Edition of the boards of a test, done without any editor. */
struct FTestBoardEdition
{
    /** Name of the edition, for the messages of the test. */
    const TCHAR* Name;

    /** Edit the boards; return what the edition returns: true if it is accepted. */
    TFunction<bool( FTestBoardAssets& )> Edit;

    /** What the edition must return: true if it must be accepted, false if it must be refused. */
    bool bIsAcceptedExpected { true };
};

/**
 * Test if editions modify the boards Root and Sub: each edition is
 * done on boards just created and saved (see
 * CreateBoardsWithNamedPanel()), which are deleted after it. Each
 * edition must return what it expects (see FTestBoardEdition::bIsAcceptedExpected).
 *
 * @param Test                  Test the results are reported to.
 * @param Editions              Editions to do, each one on its own boards.
 * @param bIsModifiedExpected   True if each edition must modify the root board,
 *                              false if each edition must leave the root board as it is saved.
 *                              The board Sub must be left as it is saved in both cases: no
 *                              edition is expected to change it.
 */
inline void
TestEditionsOfSavedBoards( FAutomationTestBase& Test, const TArray<FTestBoardEdition>& Editions, bool bIsModifiedExpected )
{
    for( const FTestBoardEdition& Edition : Editions )
    {
        FTestBoardAssets Boards;
        CreateBoardsWithNamedPanel( Boards );
        Test.TestFalse( FString::Printf( TEXT( "%s: the saved root board is not modified before the edition" ), Edition.Name ), IsModified( Boards.Root ) );
        Test.TestFalse( FString::Printf( TEXT( "%s: the saved sub-board is not modified before the edition" ), Edition.Name ), IsModified( Boards.Sub ) );

        const bool bIsAccepted = Edition.Edit( Boards );

        Test.TestEqual( FString::Printf( TEXT( "%s: the edition is accepted (true) or refused (false)" ), Edition.Name ), bIsAccepted, Edition.bIsAcceptedExpected );
        if( bIsModifiedExpected )
        {
            Test.TestTrue( FString::Printf( TEXT( "%s: the root board is modified by the edition" ), Edition.Name ), IsModified( Boards.Root ) );
        }
        else
        {
            Test.TestFalse( FString::Printf( TEXT( "%s: the root board is not modified" ), Edition.Name ), IsModified( Boards.Root ) );
        }
        Test.TestFalse( FString::Printf( TEXT( "%s: the sub-board is not modified" ), Edition.Name ), IsModified( Boards.Sub ) );
    }
}

/**
 * Create the widget of the node of a panel in the graph displayed by
 * a board editor, or return null without such a node.
 *
 * The widget is the one the graph panel moves while the user drags
 * the node: the tests call its MoveTo() like the graph panel does
 * (see SNodePanel::OnMouseMove() and SNodePanel::FinalizeNodeMovements()).
 */
static TSharedPtr<SInteractiveStoryboardBoardGraphNode>
CreatePanelNodeWidget( const FInteractiveStoryboardBoardEditorToolkit& Toolkit, const UInteractiveStoryboardPanel* Panel )
{
    const UInteractiveStoryboardBoardGraph* Graph = Toolkit.GetFocusedGraph();
    UEdGraphNode* Node = Graph ? Graph->FindPanelNode( Panel ) : nullptr;

    // The nodes of the graph of a board all have this widget
    return Node ? StaticCastSharedPtr<SInteractiveStoryboardBoardGraphNode>( Node->CreateVisualWidget() ) : nullptr;
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveWritesModifiedVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveWritesModifiedVisitedBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveWritesModifiedVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The board entered and edited is modified before the save" ), IsModified( Boards.Sub ) );

        FSavedPackagesRecorder Recorder;
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        TestTrue( TEXT( "The modified board visited from the root board is written in its file" ), Recorder.HasSaved( Boards.Sub ) );
        TestFalse( TEXT( "The visited board is not modified anymore" ), IsModified( Boards.Sub ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsEditionSavedByEditorIsLoadedAgainTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.EditionSavedByEditorIsLoadedAgain", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsEditionSavedByEditorIsLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        ExecuteSaveCommand( *Toolkit );

        const UInteractiveStoryboardBoard* ReloadedSub = Boards.Reload( Boards.Sub );

        if( TestNotNull( TEXT( "The visited board is loaded again from its file" ), ReloadedSub ) )
        {
            TestTrue( TEXT( "The board loaded from its file has the value added in the editor" ), ReloadedSub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveWritesUnmodifiedRootBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveWritesUnmodifiedRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveWritesUnmodifiedRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestFalse( TEXT( "The root board is not modified before the save" ), IsModified( Boards.Root ) );

        FSavedPackagesRecorder Recorder;
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        // The Save command of an asset editor saves its asset without checking if it is modified (see FAssetEditorToolkit::SaveAsset_Execute())
        TestTrue( TEXT( "The root board is written in its file, even if it is not modified" ), Recorder.HasSaved( Boards.Root ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveDoesNotWriteUnmodifiedVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveDoesNotWriteUnmodifiedVisitedBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveDoesNotWriteUnmodifiedVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    const UInteractiveStoryboardBoardPanel* OtherPanel = CreateOtherBoardPanel( Boards );
    const UInteractiveStoryboardBoard* Other = OtherPanel->GetBoard();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The board is entered before the save" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( OtherPanel ) ) );
        TestFalse( TEXT( "The entered board is not modified before the save" ), IsModified( Other ) );

        FSavedPackagesRecorder Recorder;
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        // Without it, a Save command writing nothing at all would pass this test
        TestTrue( TEXT( "The root board is written in its file by the same save" ), Recorder.HasSaved( Boards.Root ) );
        TestFalse( TEXT( "The board only entered, without edition, is not written in its file" ), Recorder.HasSaved( Other ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveWritesModifiedVisitedBoardLeftTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveWritesModifiedVisitedBoardLeft", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveWritesModifiedVisitedBoardLeftTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The edited board is left before the save: the root board is focused again" ), Toolkit->GetViewModel()->FocusDepth( 0 ) );
        TestTrue( TEXT( "The board entered, edited and left is modified before the save" ), IsModified( Boards.Sub ) );

        FSavedPackagesRecorder Recorder;
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        TestTrue( TEXT( "The modified board which is not focused anymore is written in its file" ), Recorder.HasSaved( Boards.Sub ) );
        TestFalse( TEXT( "The board which is not focused anymore is not modified anymore" ), IsModified( Boards.Sub ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveDoesNotWriteModifiedBoardNeverVisitedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveDoesNotWriteModifiedBoardNeverVisited", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveDoesNotWriteModifiedBoardNeverVisitedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();
    UInteractiveStoryboardBoard* Other = CreateOtherBoardPanel( Boards )->GetBoard();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // The board is played by a panel of the root board, but it is edited outside the editor, which never entered it
        FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( *Other, FIntPoint( 0, 0 ) );
        TestTrue( TEXT( "The board never entered is modified before the save" ), IsModified( Other ) );

        FSavedPackagesRecorder Recorder;
        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        // Without it, a Save command writing nothing at all would pass this test
        TestTrue( TEXT( "The root board is written in its file by the same save" ), Recorder.HasSaved( Boards.Root ) );
        TestFalse( TEXT( "The modified board the editor never entered is not written in its file" ), Recorder.HasSaved( Other ) );
        TestTrue( TEXT( "The board the editor never entered is still modified" ), IsModified( Other ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsRootBoardIsOnlySaveableObjectOfOpenedEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.RootBoardIsOnlySaveableObjectOfOpenedEditor", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsRootBoardIsOnlySaveableObjectOfOpenedEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TArray<UObject*> SaveableObjects;
        Toolkit->GetSaveableObjects( SaveableObjects );

        TestTrue( TEXT( "The root board, even if it is not modified, is the only object the editor saves" ), SaveableObjects == TArray<UObject*> { Boards.Root } );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUnmodifiedVisitedBoardIsNotSaveableTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UnmodifiedVisitedBoardIsNotSaveable", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUnmodifiedVisitedBoardIsNotSaveableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TArray<UObject*> SaveableObjects;
        Toolkit->GetSaveableObjects( SaveableObjects );

        TestFalse( TEXT( "The board only entered is not an object the editor saves" ), SaveableObjects.Contains( Boards.Sub ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsVisitedBoardModifiedByEditorIsSaveableTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.VisitedBoardModifiedByEditorIsSaveable", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsVisitedBoardModifiedByEditorIsSaveableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The editor added a value to the entered board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );

        TArray<UObject*> SaveableObjects;
        Toolkit->GetSaveableObjects( SaveableObjects );

        TestTrue( TEXT( "The entered board, once edited by the editor, is an object the editor saves" ), SaveableObjects.Contains( Boards.Sub ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsEditingVisitedBoardLeavesRootBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.EditingVisitedBoardLeavesRootBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsEditingVisitedBoardLeavesRootBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The entered board is modified by its edition" ), IsModified( Boards.Sub ) );

        TestFalse( TEXT( "The root board is not modified by the edition of a board entered from it" ), IsModified( Boards.Root ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsModifiedEnteredBoardHasStarInPathTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ModifiedEnteredBoardHasStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsModifiedEnteredBoardHasStarInPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        TestEqual( TEXT( "The name of the entered board has no star before its edition" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );

        Toolkit->AddInputValue();

        TestEqual( TEXT( "A star follows the name of the board modified by the editor" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsRootBoardHasNoStarInPathWhenOnlyEnteredBoardIsModifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.RootBoardHasNoStarInPathWhenOnlyEnteredBoardIsModified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsRootBoardHasNoStarInPathWhenOnlyEnteredBoardIsModifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestEqual( TEXT( "The entered board is the modified board" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );

        // The name of an asset of the tests ends with a unique suffix: it cannot be written here, and is asked to the asset
        TestEqual( TEXT( "No star follows the name of the root board, which is not modified" ), Toolkit->GetCrumbText( 0 ).ToString(), Boards.Root->GetName() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsModifiedRootBoardHasStarInPathTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ModifiedRootBoardHasStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsModifiedRootBoardHasStarInPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The editor added a value to the root board" ), Boards.Root->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Input" ) } );

        // The name of an asset of the tests ends with a unique suffix: it cannot be written here, and is asked to the asset
        TestEqual( TEXT( "A star follows the name of the root board modified by the editor" ), Toolkit->GetCrumbText( 0 ).ToString(), Boards.Root->GetName() + TEXT( "*" ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsStarInPathStaysAfterLeavingAndEnteringBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.StarInPathStaysAfterLeavingAndEnteringBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsStarInPathStaysAfterLeavingAndEnteringBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();

        TestTrue( TEXT( "The modified board is left" ), Toolkit->GetViewModel()->FocusDepth( 0 ) );
        TestTrue( TEXT( "The modified board is entered again" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestEqual( TEXT( "The star still follows the name of the modified board entered again" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSavedEnteredBoardHasNoStarInPathTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SavedEnteredBoardHasNoStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSavedEnteredBoardHasNoStarInPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestEqual( TEXT( "A star follows the name of the modified board before the save" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );

        TestTrue( TEXT( "The Save command of the editor is executed" ), ExecuteSaveCommand( *Toolkit ) );

        TestEqual( TEXT( "No star follows the name of the saved board" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveAllSavesModifiedBoardsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveAllSavesModifiedBoards", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveAllSavesModifiedBoardsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->AddInputValue();
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The root board is modified before the save" ), IsModified( Boards.Root ) );
        TestTrue( TEXT( "The board entered from the root board is modified before the save" ), IsModified( Boards.Sub ) );

        TestTrue( TEXT( "All the modified assets are saved" ), ExecuteSaveAll( Boards ) );

        TestFalse( TEXT( "The root board is not modified anymore" ), IsModified( Boards.Root ) );
        TestFalse( TEXT( "The board entered from the root board is not modified anymore" ), IsModified( Boards.Sub ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsSaveAllRemovesStarsInPathTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.SaveAllRemovesStarsInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsSaveAllRemovesStarsInPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->AddInputValue();
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestEqual( TEXT( "A star follows the name of the modified root board before the save" ), Toolkit->GetCrumbText( 0 ).ToString(), Boards.Root->GetName() + TEXT( "*" ) );
        TestEqual( TEXT( "A star follows the name of the modified entered board before the save" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );

        TestTrue( TEXT( "All the modified assets are saved" ), ExecuteSaveAll( Boards ) );

        // The name of an asset of the tests ends with a unique suffix: it cannot be written here, and is asked to the asset
        TestEqual( TEXT( "No star follows the name of the saved root board" ), Toolkit->GetCrumbText( 0 ).ToString(), Boards.Root->GetName() );
        TestEqual( TEXT( "No star follows the name of the saved entered board" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoOfOnlyEditionSinceSaveRemovesStarInPathTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoOfOnlyEditionSinceSaveRemovesStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoOfOnlyEditionSinceSaveRemovesStarInPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestEqual( TEXT( "A star follows the name of the modified board before the undo" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );

        TestTrue( TEXT( "The edition is undone" ), GEditor->UndoTransaction() );

        // A transaction remembers if the packages of its objects were modified, and the undo restores it,
        // as long as the packages are not saved in between (see FTransaction::SavePackage() and FTransaction::Apply())
        TestTrue( TEXT( "The undo removed the value added to the board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ) } );
        TestEqual( TEXT( "No star follows the name of the board, which is again as in its file" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoThenRedoOfOnlyEditionSinceSavePutsStarInPathBackTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoThenRedoOfOnlyEditionSinceSavePutsStarInPathBack", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoThenRedoOfOnlyEditionSinceSavePutsStarInPathBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The edition is undone" ), GEditor->UndoTransaction() );
        TestEqual( TEXT( "No star follows the name of the board after the undo" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );

        TestTrue( TEXT( "The edition is redone" ), GEditor->RedoTransaction() );

        TestTrue( TEXT( "The redo added the value to the board again" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        TestEqual( TEXT( "A star follows again the name of the board modified by the redo" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoOfEditionMadeBeforeSavePutsStarInPathBackTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoOfEditionMadeBeforeSavePutsStarInPathBack", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoOfEditionMadeBeforeSavePutsStarInPathBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        ExecuteSaveCommand( *Toolkit );
        TestEqual( TEXT( "No star follows the name of the saved board before the undo" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );

        TestTrue( TEXT( "The edition saved in the file is undone" ), GEditor->UndoTransaction() );

        // The board was saved since the transaction: the undo makes it differ from its file, so its package is modified
        TestTrue( TEXT( "The undo removed the value added to the board" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ) } );
        TestEqual( TEXT( "A star follows the name of the board, which is not as in its file anymore" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoThenRedoOfEditionMadeBeforeSaveRemovesStarInPathTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoThenRedoOfEditionMadeBeforeSaveRemovesStarInPath", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoThenRedoOfEditionMadeBeforeSaveRemovesStarInPathTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        ExecuteSaveCommand( *Toolkit );
        TestTrue( TEXT( "The edition saved in the file is undone" ), GEditor->UndoTransaction() );
        TestEqual( TEXT( "A star follows the name of the board after the undo" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro*" ) ) );

        TestTrue( TEXT( "The edition saved in the file is redone" ), GEditor->RedoTransaction() );

        // The undo remembered the package was not modified, and nothing was saved since: the redo restores it
        TestTrue( TEXT( "The redo added the value to the board again" ), Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ), TEXT( "Input" ) } );
        TestEqual( TEXT( "No star follows the name of the board, which is again as in its file" ), Toolkit->GetCrumbText( 1 ).ToString(), FString( TEXT( "Intro" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsOpeningEditorLeavesRootBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.OpeningEditorLeavesRootBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsOpeningEditorLeavesRootBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestNotNull( TEXT( "The graph of the root board is created" ), Toolkit->GetFocusedGraph() );

        TestFalse( TEXT( "The root board is not modified by the opening of its editor" ), IsModified( Boards.Root ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsEnteringAndLeavingBoardLeavesBoardsUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.EnteringAndLeavingBoardLeavesBoardsUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsEnteringAndLeavingBoardLeavesBoardsUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        TestTrue( TEXT( "The board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );
        TestTrue( TEXT( "The board is left" ), Toolkit->GetViewModel()->FocusDepth( 0 ) );

        TestFalse( TEXT( "The root board is not modified by the visit of a board" ), IsModified( Boards.Root ) );
        TestFalse( TEXT( "The board entered and left is not modified" ), IsModified( Boards.Sub ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsAutomaticLayoutStoresNoNodePositionTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.AutomaticLayoutStoresNoNodePosition", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsAutomaticLayoutStoresNoNodePositionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // The nodes of the boards were never placed: the graphs lay them out when they are created
        TestTrue( TEXT( "The board is entered" ), Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) ) );

        TestFalse( TEXT( "No position is stored for the node of a panel of the root board" ), Boards.A->GetEditorNodePosition().IsSet() );
        TestFalse( TEXT( "No position is stored for the node of the other panel of the root board" ), Boards.B->GetEditorNodePosition().IsSet() );
        TestFalse( TEXT( "No position is stored for the node of the input value of the root board" ), Boards.Root->GetInputValueNodePosition( TEXT( "Start" ) ).IsSet() );
        TestFalse( TEXT( "No position is stored for the node of the output value of the root board" ), Boards.Root->GetOutputValueNodePosition( TEXT( "End" ) ).IsSet() );
        TestFalse( TEXT( "No position is stored for the node of the input value of the entered board" ), Boards.Sub->GetInputValueNodePosition( TEXT( "In" ) ).IsSet() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCommittingSameValueNameLeavesBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CommittingSameValueNameLeavesBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCommittingSameValueNameLeavesBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->HandleListNodeRenamed( InputKey( TEXT( "Start" ) ), FText::FromString( TEXT( "Start" ) ) );

        TestFalse( TEXT( "The board is not modified by the name of a value committed without change" ), IsModified( Boards.Root ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCommittingSamePanelLabelLeavesBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CommittingSamePanelLabelLeavesBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCommittingSamePanelLabelLeavesBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    CreateBoardsWithNamedPanel( Boards );

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->HandleListNodeRenamed( PanelKey( Boards.A ), FText::FromString( TEXT( "Intro" ) ) );

        TestFalse( TEXT( "The board is not modified by the name of a panel committed without change" ), IsModified( Boards.Root ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsCommittingContentNameOfPanelWithoutLabelLeavesBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.CommittingContentNameOfPanelWithoutLabelLeavesBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsCommittingContentNameOfPanelWithoutLabelLeavesBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // A panel without label displays the name of its content: the name of the board it plays, which ends with a
        // unique suffix and is asked to the asset. It is the name edited in place, committed here without change
        Toolkit->HandleListNodeRenamed( PanelKey( Boards.B ), FText::FromString( Boards.Sub->GetName() ) );

        TestFalse( TEXT( "The board is not modified by the displayed name of a panel without label committed without change" ), IsModified( Boards.Root ) );
        TestEqual( TEXT( "The panel still displays the name of its content" ), Boards.B->GetDisplayName().ToString(), Boards.Sub->GetName() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsPanelEditionsModifyBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.PanelEditionsModifyBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsPanelEditionsModifyBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    const TArray<FTestBoardEdition> Editions = {
        { TEXT( "AddPanel" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddPanel( *Boards.Root, UInteractiveStoryboardBoardPanel::StaticClass(), FIntPoint( 0, 0 ) ) != nullptr; } },
        { TEXT( "RemovePanel" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Root, Boards.B ); } },
        { TEXT( "RenamePanel" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Outro" ) ) ); } },
        { TEXT( "DuplicatePanels" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::DuplicatePanels( *Boards.Root, { Boards.A }, FIntPoint( 40, 40 ) ).Num() == 1; } },
    };

    TestEditionsOfSavedBoards( *this, Editions, /* bIsModifiedExpected */ true );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsValueEditionsModifyBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.ValueEditionsModifyBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsValueEditionsModifyBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    const TArray<FTestBoardEdition> Editions = {
        { TEXT( "AddInputValue" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Boards.Root, TEXT( "Extra" ), FIntPoint( 0, 0 ) ); } },
        { TEXT( "AddOutputValue" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Root, TEXT( "Extra" ), FIntPoint( 0, 0 ) ); } },
        { TEXT( "RenameInputValue" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RenameInputValue( *Boards.Root, TEXT( "Start" ), TEXT( "Begin" ) ); } },
        { TEXT( "RenameOutputValue" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( *Boards.Root, TEXT( "End" ), TEXT( "Finish" ) ); } },
        { TEXT( "RemoveInputValue" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( *Boards.Root, TEXT( "Start" ) ); } },
        { TEXT( "RemoveOutputValue" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( *Boards.Root, TEXT( "End" ) ); } },
    };

    TestEditionsOfSavedBoards( *this, Editions, /* bIsModifiedExpected */ true );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsLinkEditionsModifyBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.LinkEditionsModifyBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsLinkEditionsModifyBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    const TArray<FTestBoardEdition> Editions = {
        { TEXT( "Link of a source without link" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::Link( *Boards.Root, PanelValue( Boards.B, TEXT( "OutB" ) ), BoardValue( TEXT( "End" ) ) ); } },
        { TEXT( "Link of a source to another target" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::Link( *Boards.Root, BoardValue( TEXT( "Start" ) ), PanelValue( Boards.B, TEXT( "In" ) ) ); } },
        { TEXT( "Unlink" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::Unlink( *Boards.Root, BoardValue( TEXT( "Start" ) ) ); } },
        { TEXT( "UnlinkTarget" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::UnlinkTarget( *Boards.Root, BoardValue( TEXT( "End" ) ) ); } },
    };

    TestEditionsOfSavedBoards( *this, Editions, /* bIsModifiedExpected */ true );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsNodePositionsModifyBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.NodePositionsModifyBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsNodePositionsModifyBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    const TArray<FTestBoardEdition> Editions = {
        { TEXT( "SetPanelNodePosition" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( *Boards.Root, Boards.A, FIntPoint( 10, 20 ) ); } },
        { TEXT( "SetInputValueNodePosition" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( *Boards.Root, TEXT( "Start" ), FIntPoint( 10, 20 ) ); } },
        { TEXT( "SetOutputValueNodePosition" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::SetOutputValueNodePosition( *Boards.Root, TEXT( "End" ), FIntPoint( 10, 20 ) ); } },
    };

    TestEditionsOfSavedBoards( *this, Editions, /* bIsModifiedExpected */ true );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsRefusedEditionsLeaveBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.RefusedEditionsLeaveBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsRefusedEditionsLeaveBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    // Editions which are refused, or which have nothing to change: each one tells what it must return.
    // The panel A is not a panel of the board Sub: RemovePanel is the only edition done on the board Sub
    const TArray<FTestBoardEdition> Editions = {
        { TEXT( "AddPanel of an abstract class" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddPanel( *Boards.Root, UInteractiveStoryboardPanel::StaticClass(), FIntPoint( 0, 0 ) ) != nullptr; }, false },
        { TEXT( "RemovePanel of a panel of another board" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RemovePanel( *Boards.Sub, Boards.A ); }, false },
        { TEXT( "RenamePanel with the same name" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) ); }, false },
        { TEXT( "DuplicatePanels without panel" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::DuplicatePanels( *Boards.Root, {}, FIntPoint( 40, 40 ) ).Num() > 0; }, false },
        { TEXT( "AddInputValue of an existing value" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Boards.Root, TEXT( "Start" ), FIntPoint( 0, 0 ) ); }, false },
        { TEXT( "AddOutputValue of an existing value" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Root, TEXT( "End" ), FIntPoint( 0, 0 ) ); }, false },
        { TEXT( "AddInputValue of None" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddInputValue( *Boards.Root, NAME_None, FIntPoint( 0, 0 ) ); }, false },
        { TEXT( "AddOutputValue of None" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::AddOutputValue( *Boards.Root, NAME_None, FIntPoint( 0, 0 ) ); }, false },
        { TEXT( "RenameInputValue with the same name" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RenameInputValue( *Boards.Root, TEXT( "Start" ), TEXT( "Start" ) ); }, false },
        { TEXT( "RenameOutputValue with the same name" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( *Boards.Root, TEXT( "End" ), TEXT( "End" ) ); }, false },
        { TEXT( "RenameInputValue to None" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RenameInputValue( *Boards.Root, TEXT( "Start" ), NAME_None ); }, false },
        { TEXT( "RemoveInputValue of an unknown value" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( *Boards.Root, TEXT( "Unknown" ) ); }, false },
        { TEXT( "RemoveOutputValue of an unknown value" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( *Boards.Root, TEXT( "Unknown" ) ); }, false },
        // The only edition of the list which is accepted: the link is valid, and already set, so nothing is edited
        { TEXT( "Link already set" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::Link( *Boards.Root, BoardValue( TEXT( "Start" ) ), PanelValue( Boards.A, TEXT( "In" ) ) ); }, true },
        { TEXT( "Link to an unknown value" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::Link( *Boards.Root, BoardValue( TEXT( "Start" ) ), BoardValue( TEXT( "Unknown" ) ) ); }, false },
        { TEXT( "Unlink of a source without link" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::Unlink( *Boards.Root, PanelValue( Boards.B, TEXT( "OutB" ) ) ); }, false },
        { TEXT( "UnlinkTarget of an unknown value" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::UnlinkTarget( *Boards.Root, BoardValue( TEXT( "Unknown" ) ) ); }, false },
        { TEXT( "SetInputValueNodePosition of an unknown value" ), []( FTestBoardAssets& Boards ) { return FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( *Boards.Root, TEXT( "Unknown" ), FIntPoint( 10, 20 ) ); }, false },
    };

    TestEditionsOfSavedBoards( *this, Editions, /* bIsModifiedExpected */ false );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsNodeMovedDuringDragLeavesBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.NodeMovedDuringDragLeavesBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsNodeMovedDuringDragLeavesBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        const TSharedPtr<SInteractiveStoryboardBoardGraphNode> NodeWidget = CreatePanelNodeWidget( *Toolkit, Boards.A );
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) )
        {
            // While the user drags a node, the graph panel moves it without marking it dirty
            SNodePanel::SNode::FNodeSet NodeFilter;
            NodeWidget->MoveTo( FVector2f( 450.f, 60.f ), NodeFilter, /* bMarkDirty */ false );

            TestFalse( TEXT( "No position is stored for the node of the panel" ), Boards.A->GetEditorNodePosition().IsSet() );
            TestFalse( TEXT( "The root board is not modified" ), IsModified( Boards.Root ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsNodeMovedAtEndOfDragStoresPositionInBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.NodeMovedAtEndOfDragStoresPositionInBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsNodeMovedAtEndOfDragStoresPositionInBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        const TSharedPtr<SInteractiveStoryboardBoardGraphNode> NodeWidget = CreatePanelNodeWidget( *Toolkit, Boards.A );
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) )
        {
            // When the drag of a node ends, the graph panel moves it for good, marking it dirty
            SNodePanel::SNode::FNodeSet NodeFilter;
            NodeWidget->MoveTo( FVector2f( 450.f, 60.f ), NodeFilter, /* bMarkDirty */ true );

            const TOptional<FIntPoint> StoredPosition = Boards.A->GetEditorNodePosition();
            TestTrue( TEXT( "The position of the node is stored in the panel" ), StoredPosition.IsSet() && StoredPosition.GetValue() == FIntPoint( 450, 60 ) );
            TestTrue( TEXT( "The root board is modified" ), IsModified( Boards.Root ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorAssetsUndoOfNodeDragLeavesBoardUnmodifiedTest, "Odyssey.InteractiveStoryboard.BoardEditor.Assets.UndoOfNodeDragLeavesBoardUnmodified", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorAssetsUndoOfNodeDragLeavesBoardUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        const TSharedPtr<SInteractiveStoryboardBoardGraphNode> NodeWidget = CreatePanelNodeWidget( *Toolkit, Boards.A );
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) )
        {
            // What the graph panel does for a drag of the node, laid out at (400, 0) since it was never placed:
            // it follows the mouse, then goes back to its first place, and is moved for good in the transaction of the drag
            SNodePanel::SNode::FNodeSet DragFilter;
            NodeWidget->MoveTo( FVector2f( 450.f, 60.f ), DragFilter, /* bMarkDirty */ false );
            SNodePanel::SNode::FNodeSet OriginalFilter;
            NodeWidget->MoveTo( FVector2f( 400.f, 0.f ), OriginalFilter, /* bMarkDirty */ false );
            {
                const FScopedTransaction Transaction( FText::FromString( TEXT( "Move Node" ) ) );
                SNodePanel::SNode::FNodeSet FinalFilter;
                NodeWidget->MoveTo( FVector2f( 450.f, 60.f ), FinalFilter, /* bMarkDirty */ true );
            }

            TestTrue( TEXT( "The drag is undone" ), GEditor->UndoTransaction() );

            TestFalse( TEXT( "No position is stored for the node of the panel, like before the drag" ), Boards.A->GetEditorNodePosition().IsSet() );
            TestFalse( TEXT( "The root board is not modified, like before the drag" ), IsModified( Boards.Root ) );
        }
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
