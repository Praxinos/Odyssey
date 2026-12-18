// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the commands of the board editor, like the user does
// with the keyboard and the mouse: the Save command (its shortcut and
// its button in the toolbar), the Save As command and its dialog, and
// the undo shortcut when two board editors are opened.
//
// The Save and Save As commands are driven on board assets saved on
// disk (see FTestBoardAssets).
//
// Unlike the other tests of the board editor, these tests need an
// editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.Commands.

#include "CoreGlobals.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/InputBindingManager.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Docking/TabManager.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Settings/EditorStyleSettings.h"
#include "SGraphNode.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Types/ISlateMetaData.h"
#include "UObject/Package.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"

#include "Graph/SInteractiveStoryboardBoardGraphNode.h"
#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorNodeKey.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardEditorViewModel.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "Tests/InteractiveStoryboardBoardEditorAssetTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorDrivenTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorTestUtils.h"
#include "Tests/InteractiveStoryboardBoardEditorUndoTestUtils.h"
#include "Widgets/SInteractiveStoryboardBoardNodeList.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

/**
 * The board assets of a test (see FTestBoardAssets) in a board editor
 * opened on the root board, shared by the steps of a test which lets
 * the editor draw between two steps.
 *
 * Unlike the boards of FDrivenTestEditor, these boards are real
 * assets, saved in files: the commands of the editor write them.
 */
struct FDrivenCommandsAssetEditor
{
    /** Create the board assets, saved, and open the board editor, in front of the other tabs. */
    bool Open()
    {
        Boards = MakeUnique<FTestBoardAssets>();
        Boards->Create();

        Toolkit = OpenTestBoardEditor( Boards->Root );
        if( !Toolkit )
            return false;

        Toolkit->FocusWindow();
        return true;
    }

    /** Close the board editor, and delete the board assets and their files. */
    void Close()
    {
        Toolkit = nullptr;
        // The editors of the boards are closed, and the transactions forgotten, by the boards
        Boards.Reset();
    }

    /** Board assets of the test, null before Open() and after Close(). */
    TUniquePtr<FTestBoardAssets> Boards;

    /** Board editor opened on the root board, or null. */
    FInteractiveStoryboardBoardEditorToolkit* Toolkit = nullptr;
};

/**
 * The test boards (see FTestBoards) and another root board playing
 * the same board Sub, each root board in its own board editor, shared
 * by the steps of a test which lets the editors draw between two
 * steps.
 *
 * The two editors visited the board Sub, and show their root board
 * again. The editor of the board Root, opened first, is brought in
 * front of the other one.
 */
struct FDrivenCommandsTwoEditors
{
    /** Create the boards, open the two board editors, and make each one visit the board Sub. */
    bool Open()
    {
        // The two editors must be tabs of the same window, whatever the preference of the user
        UEditorStyleSettings* StyleSettings = GetMutableDefault<UEditorStyleSettings>();
        PreviousOpenLocation = StyleSettings->AssetEditorOpenLocation;
        StyleSettings->AssetEditorOpenLocation = EAssetEditorOpenLocation::Default;

        Boards.Create();
        OtherRoot = CreateTestBoard();
        OtherPanel = NewObject<UInteractiveStoryboardBoardPanel>( OtherRoot );
        OtherPanel->SetBoard( Boards.Sub );
        OtherRoot->AddPanel( OtherPanel );

        Toolkit = OpenTestBoardEditor( Boards.Root );
        OtherToolkit = OpenTestBoardEditor( OtherRoot );
        if( !Toolkit || !OtherToolkit )
            return false;

        // An editor only follows an undo to a board it already visited
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->GetViewModel()->FocusDepth( 0 );
        OtherToolkit->GetViewModel()->FocusSubBoard( PanelKey( OtherPanel ) );
        OtherToolkit->GetViewModel()->FocusDepth( 0 );

        // The editor opened last is in front: the first one is brought in front of it
        Toolkit->FocusWindow();
        return true;
    }

    /** Close the two board editors and destroy the boards. */
    void Close()
    {
        Toolkit = nullptr;
        OtherToolkit = nullptr;
        DestroyTestBoard( OtherRoot );
        OtherRoot = nullptr;
        OtherPanel = nullptr;
        Boards.Destroy();
        ResetTestTransactions();

        // Not saved: the preference of the user is only changed during the test
        GetMutableDefault<UEditorStyleSettings>()->AssetEditorOpenLocation = PreviousOpenLocation;
    }

    /** Where the editors of the assets open, as chosen by the user: set again by Close(). */
    EAssetEditorOpenLocation PreviousOpenLocation = EAssetEditorOpenLocation::Default;

    /** Boards of the test. */
    FTestBoards Boards;

    /** Other root board, with one panel playing the board Sub; null before Open() and after Close(). */
    UInteractiveStoryboardBoard* OtherRoot = nullptr;

    /** Panel of the other root board, playing the board Sub; null before Open() and after Close(). */
    UInteractiveStoryboardBoardPanel* OtherPanel = nullptr;

    /** Board editor opened on the board Root, brought in front, or null. */
    FInteractiveStoryboardBoardEditorToolkit* Toolkit = nullptr;

    /** Board editor opened on the other root board, or null. */
    FInteractiveStoryboardBoardEditorToolkit* OtherToolkit = nullptr;
};

/**
 * Return the tab of a board editor: the tab holding the whole editor,
 * which may share its window with the editors of other assets; or
 * null.
 */
inline TSharedPtr<SDockTab>
FindCommandsEditorTab( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<FTabManager> TabManager = Toolkit.GetTabManager();

    return TabManager.IsValid() ? TabManager->GetOwnerTab() : nullptr;
}

/**
 * Return the button of a command in the toolbar of a board editor,
 * or null.
 *
 * The toolbar is created by the engine (see FAssetEditorToolkit::GenerateToolbar()):
 * its buttons have no id. The engine tags the button of a command
 * with the name of the command, for its tutorials (see
 * FToolBarBuilder::AddToolBarButton() and SMultiBoxWidget::AddBlockWidget()):
 * the button is found by this tag.
 */
inline TSharedPtr<SWidget>
FindCommandsToolbarButton( FInteractiveStoryboardBoardEditorToolkit& Toolkit, const TSharedPtr<FUICommandInfo>& Command )
{
    const TSharedPtr<SDockTab> EditorTab = FindCommandsEditorTab( Toolkit );
    if( !EditorTab.IsValid() || !Command.IsValid() )
        return nullptr;

    // The tag is the name of the command, after the name of the toolbar and a dot if the toolbar has one
    const FString CommandName = Command->GetCommandName().ToString();
    const FString CommandNameEnd = TEXT( "." ) + CommandName;

    return FindWidget( EditorTab->GetContent(), [&CommandName, &CommandNameEnd]( const TSharedRef<SWidget>& Widget )
    {
        if( Widget->GetType() != FName( TEXT( "SToolBarButtonBlock" ) ) )
            return false;

        // The tag is on the button, and on its content
        return FindWidget( Widget, [&CommandName, &CommandNameEnd]( const TSharedRef<SWidget>& TaggedWidget )
        {
            const TArray<TSharedRef<FTagMetaData>> WidgetTags = TaggedWidget->GetAllMetaData<FTagMetaData>();
            return WidgetTags.ContainsByPredicate( [&CommandName, &CommandNameEnd]( const TSharedRef<FTagMetaData>& WidgetTag )
            {
                const FString Tag = WidgetTag->Tag.ToString();
                return Tag == CommandName || Tag.EndsWith( CommandNameEnd );
            } );
        } ).IsValid();
    } );
}

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenCommandsControlSKeyInGraphTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Commands.ControlSKeyInGraphSavesModifiedRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenCommandsControlSKeyInGraphTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenCommandsAssetEditor> Editor = MakeShared<FDrivenCommandsAssetEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    // The root board is edited before the editor is drawn: an edition creates the widgets of the graph again, on a next tick
    Editor->Toolkit->AddInputValue();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const FTestBoardAssets& Boards = *Editor->Boards;
        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editor->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Boards.B->GetId() ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel has a widget" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            // The click gives the keyboard to the graph
            SimulateClick( NodePoint );
            TestTrue( TEXT( "The root board is modified before the save" ), IsModified( Boards.Root ) );

            FSavedPackagesRecorder Recorder;
            {
                // The editor of the automation tests runs unattended, and then refuses to save:
                // the key is pressed while the editor saves like a script does, without asking anything
                TGuardValue<bool> UnattendedScriptGuard( GIsRunningUnattendedScript, true );
                SimulateKeyWith( EKeys::S, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );
            }

            TestTrue( TEXT( "The S key with the Control key down, the keyboard being in the graph, writes the root board in its file" ), Recorder.HasSaved( Boards.Root ) );
            TestFalse( TEXT( "The saved root board is not modified anymore" ), IsModified( Boards.Root ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenCommandsControlSKeyInBoardTabTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Commands.ControlSKeyInBoardTabSavesModifiedRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenCommandsControlSKeyInBoardTabTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenCommandsAssetEditor> Editor = MakeShared<FDrivenCommandsAssetEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    // The root board is edited before the editor is drawn: an edition creates the rows of the list again, on a next tick
    Editor->Toolkit->AddInputValue();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const FTestBoardAssets& Boards = *Editor->Boards;
        const TSharedPtr<SWidget> BoardTabContent = FindBoardTabContent( *Editor->Toolkit );
        const TSharedPtr<SWidget> Row = BoardTabContent.IsValid() ? FindWidgetById( BoardTabContent.ToSharedRef(), SInteractiveStoryboardBoardNodeList::FSlateDriverId::Row( TEXT( "Output" ), TEXT( "End" ) ) ) : nullptr;
        FVector2D RowPoint;
        if( TestTrue( TEXT( "The list of the Board tab has a row for the output value" ), Row.IsValid() ) && TestTrue( TEXT( "The row is shown" ), GetWidgetPointOnScreen( Row.ToSharedRef(), FVector2f( 0.5f, 0.5f ), RowPoint ) ) )
        {
            // The click gives the keyboard to the list of the Board tab
            SimulateClick( RowPoint );
            TestTrue( TEXT( "The root board is modified before the save" ), IsModified( Boards.Root ) );

            FSavedPackagesRecorder Recorder;
            {
                // The editor of the automation tests runs unattended, and then refuses to save:
                // the key is pressed while the editor saves like a script does, without asking anything
                TGuardValue<bool> UnattendedScriptGuard( GIsRunningUnattendedScript, true );
                SimulateKeyWith( EKeys::S, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );
            }

            TestTrue( TEXT( "The S key with the Control key down, the keyboard being in the Board tab, writes the root board in its file" ), Recorder.HasSaved( Boards.Root ) );
            TestFalse( TEXT( "The saved root board is not modified anymore" ), IsModified( Boards.Root ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenCommandsClickOnSaveButtonTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Commands.ClickOnSaveButtonOfToolbarSavesModifiedRootBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenCommandsClickOnSaveButtonTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    const TSharedRef<FDrivenCommandsAssetEditor> Editor = MakeShared<FDrivenCommandsAssetEditor>();
    if( !TestTrue( TEXT( "The board editor opens" ), Editor->Open() ) )
    {
        Editor->Close();
        return false;
    }

    // The root board is edited before the editor is drawn, like in the tests of the shortcut
    Editor->Toolkit->AddInputValue();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editor]()
    {
        const FTestBoardAssets& Boards = *Editor->Boards;
        // The button of the toolbar is created by the engine, for its Save command
        const TSharedPtr<FUICommandInfo> SaveCommand = FInputBindingManager::Get().FindCommandInContext( TEXT( "AssetEditor" ), TEXT( "SaveAsset" ) );
        const TSharedPtr<SWidget> SaveButton = FindCommandsToolbarButton( *Editor->Toolkit, SaveCommand );
        FVector2D ButtonCenter;
        if( TestTrue( TEXT( "The toolbar of the editor has a button for the Save command" ), SaveButton.IsValid() ) && TestTrue( TEXT( "The button is shown" ), GetWidgetPointOnScreen( SaveButton.ToSharedRef(), FVector2f( 0.5f, 0.5f ), ButtonCenter ) ) )
        {
            TestTrue( TEXT( "The root board is modified before the save" ), IsModified( Boards.Root ) );

            FSavedPackagesRecorder Recorder;
            {
                // The editor of the automation tests runs unattended, and then refuses to save:
                // the button is clicked while the editor saves like a script does, without asking anything
                TGuardValue<bool> UnattendedScriptGuard( GIsRunningUnattendedScript, true );
                SimulateClick( ButtonCenter );
            }

            TestTrue( TEXT( "A click on the Save button of the toolbar writes the root board in its file" ), Recorder.HasSaved( Boards.Root ) );
            TestFalse( TEXT( "The saved root board is not modified anymore" ), IsModified( Boards.Root ) );
        }

        Editor->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenCommandsSaveAsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Commands.SaveAsCopiesRootBoardUnderTypedName", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenCommandsSaveAsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        // The folder of the test is emptied before and after the test: the name is free
        const FString NewName = TEXT( "BRD_SavedAs" );
        const FString NewBoardPath = Boards.Sandbox.Folder() / NewName + TEXT( "." ) + NewName;

        FSaveAsDialogResult Dialog;
        TestTrue( TEXT( "The Save As command of the editor is executed" ), ExecuteSaveAsCommand( *Toolkit, Boards.Root->GetName(), NewName, Dialog ) );
        // The editor of the saved board is closed by the command
        Toolkit = nullptr;

        TestTrue( TEXT( "The command opens the dialog asking for the name of the new asset" ), Dialog.bIsDialogFound );
        TestTrue( TEXT( "The name is typed in the dialog" ), Dialog.bIsNameSet );
        TestTrue( TEXT( "The Save button of the dialog is clicked" ), Dialog.bIsConfirmed );
        TestFalse( TEXT( "The dialog closes by itself" ), Dialog.bIsClosedByForce );

        UInteractiveStoryboardBoard* Copy = FindObject<UInteractiveStoryboardBoard>( nullptr, *NewBoardPath );
        if( TestNotNull( TEXT( "A board is created under the typed name, in the folder of the saved board" ), Copy ) )
        {
            TestTrue( TEXT( "The new board is written in a file" ), FPackageName::DoesPackageExist( Copy->GetPackage()->GetName() ) );
            TestFalse( TEXT( "The new board is not modified" ), IsModified( Copy ) );
            TestNotNull( TEXT( "A board editor is opened on the new board" ), FindTestBoardEditor( Copy ) );
            TestNull( TEXT( "The editor of the saved board is closed" ), GetAssetEditorSubsystem()->FindEditorForAsset( Boards.Root, /* bFocusIfOpen */ false ) );

            // The new board is not a board of the fixture: its editor is closed here, its file is deleted with the folder
            GetAssetEditorSubsystem()->CloseAllEditorsForAsset( Copy );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenCommandsSaveAsLeavesVisitedBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Commands.SaveAsLeavesModifiedVisitedBoardUnsaved", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenCommandsSaveAsLeavesVisitedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    FTestBoardAssets Boards;
    Boards.Create();

    FInteractiveStoryboardBoardEditorToolkit* Toolkit = OpenTestBoardEditor( Boards.Root );
    if( TestNotNull( TEXT( "The board editor opens" ), Toolkit ) )
    {
        Toolkit->GetViewModel()->FocusSubBoard( PanelKey( Boards.A ) );
        Toolkit->AddInputValue();
        TestTrue( TEXT( "The board entered and edited is modified before the command" ), IsModified( Boards.Sub ) );

        // The folder of the test is emptied before and after the test: the name is free
        const FString NewName = TEXT( "BRD_SavedAsWithVisit" );
        const FString NewBoardPath = Boards.Sandbox.Folder() / NewName + TEXT( "." ) + NewName;

        FSavedPackagesRecorder Recorder;
        FSaveAsDialogResult Dialog;
        TestTrue( TEXT( "The Save As command of the editor is executed" ), ExecuteSaveAsCommand( *Toolkit, Boards.Root->GetName(), NewName, Dialog ) );
        // The editor of the saved board is closed by the command
        Toolkit = nullptr;

        UInteractiveStoryboardBoard* Copy = FindObject<UInteractiveStoryboardBoard>( nullptr, *NewBoardPath );
        if( TestNotNull( TEXT( "The root board is copied under the typed name" ), Copy ) )
        {
            // Without it, a Save As command writing nothing at all would pass this test
            TestTrue( TEXT( "The copy of the root board is written in its file by the command" ), Recorder.HasSaved( Copy ) );
            TestFalse( TEXT( "The modified board visited from the root board is not written in its file by the Save As command" ), Recorder.HasSaved( Boards.Sub ) );
            TestTrue( TEXT( "The visited board is still modified after the Save As command" ), IsModified( Boards.Sub ) );

            // The new board is not a board of the fixture: its editor is closed here, its file is deleted with the folder
            GetAssetEditorSubsystem()->CloseAllEditorsForAsset( Copy );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorDrivenCommandsControlZKeyInFrontEditorTest, "Odyssey.InteractiveStoryboard.BoardEditor.Driven.Commands.ControlZKeyInFrontEditorIsFollowedByThatEditorOnly", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorDrivenCommandsControlZKeyInFrontEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    if( !CanDriveInterface() )
    {
        AddInfo( TEXT( "Skipped: the interface is only driven in an editor which renders (-RenderOffScreen)" ) );
        return true;
    }

    ResetTestTransactions();
    const TSharedRef<FDrivenCommandsTwoEditors> Editors = MakeShared<FDrivenCommandsTwoEditors>();
    if( !TestTrue( TEXT( "The two board editors open" ), Editors->Open() ) )
    {
        Editors->Close();
        return false;
    }

    AddCommand( new FDelayedFunctionLatentCommand( [this, Editors]()
    {
        // Where the editor of an asset opens is a setting of the editor of Unreal: by default, beside the last one opened
        const TSharedPtr<SDockTab> EditorTab = FindCommandsEditorTab( *Editors->Toolkit );
        const TSharedPtr<SDockTab> OtherEditorTab = FindCommandsEditorTab( *Editors->OtherToolkit );
        const TSharedPtr<SWindow> EditorWindow = EditorTab.IsValid() ? EditorTab->GetParentWindow() : nullptr;
        const TSharedPtr<SWindow> OtherEditorWindow = OtherEditorTab.IsValid() ? OtherEditorTab->GetParentWindow() : nullptr;
        TestTrue( TEXT( "The two editors are tabs of the same window" ), EditorWindow.IsValid() && EditorWindow == OtherEditorWindow );
        TestTrue( TEXT( "The tab of the first editor is in front" ), EditorTab.IsValid() && EditorTab->IsForeground() );
        TestTrue( TEXT( "The tab of the other editor is behind" ), OtherEditorTab.IsValid() && !OtherEditorTab->IsForeground() );

        const TSharedPtr<SGraphNode> NodeWidget = FindNodeWidget( *Editors->Toolkit, SInteractiveStoryboardBoardGraphNode::FSlateDriverId::Node( TEXT( "Panel" ), Editors->Boards.B->GetId() ) );
        FVector2D NodePoint;
        if( TestTrue( TEXT( "The node of the panel has a widget in the editor in front" ), NodeWidget.IsValid() ) && TestTrue( TEXT( "The node is shown" ), GetWidgetPointOnScreen( NodeWidget.ToSharedRef(), FVector2f( 0.5f, 0.12f ), NodePoint ) ) )
        {
            // The click gives the keyboard to the graph of the editor in front: its window is then the one the user works in
            SimulateClick( NodePoint );
            TestTrue( TEXT( "The window of the editor in front is the window the user works in" ), EditorWindow.IsValid() && FSlateApplication::Get().GetActiveTopLevelRegularWindow() == EditorWindow );

            // The board visited by the two editors is edited: none of them shows it
            AddInputValueInTransaction( *Editors->Boards.Sub );
            TestTrue( TEXT( "The first editor shows its root board before the undo" ), Editors->Toolkit->GetViewModel()->GetFocusedBoard() == Editors->Boards.Root );
            TestTrue( TEXT( "The other editor shows its root board before the undo" ), Editors->OtherToolkit->GetViewModel()->GetFocusedBoard() == Editors->OtherRoot );

            SimulateKeyWith( EKeys::Z, MakeModifierKeys( /* bIsControlDown */ true, /* bIsShiftDown */ false, /* bIsAltDown */ false ) );

            TestTrue( TEXT( "The Z key with the Control key down undoes the edition of the board visited by the two editors" ), Editors->Boards.Sub->GetInputValues() == TArray<FName> { TEXT( "In" ) } );
            TestTrue( TEXT( "The editor in front, the one the user works in, focuses the board changed by the undo" ), Editors->Toolkit->GetViewModel()->GetFocusedBoard() == Editors->Boards.Sub );
            TestTrue( TEXT( "The other editor, behind, keeps its root board focused" ), Editors->OtherToolkit->GetViewModel()->GetFocusedBoard() == Editors->OtherRoot );
        }

        Editors->Close();
    }, DrawDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
