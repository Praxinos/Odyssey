// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Framework/Docking/TabManager.h"
#include "Misc/AutomationTest.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Toolkits/IToolkit.h"
#include "Widgets/Docking/SDockTab.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorModule.h"
#include "InteractiveStoryboardBoardEditorTestUtils.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitDefaultTabsTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.DefaultTabs", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitDefaultTabsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::BoardEditorTests;

    UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem();
    if( !TestNotNull( TEXT( "The asset editor subsystem exists" ), AssetEditorSubsystem ) )
        return false;

    UInteractiveStoryboardBoard* Board = CreateTestBoard();
    TestTrue( TEXT( "The board editor opens" ), IInteractiveStoryboardBoardEditorModule::Get().OpenBoardEditor( EToolkitMode::Standalone, nullptr, Board ) );

    IAssetEditorInstance* AssetEditor = AssetEditorSubsystem->FindEditorForAsset( Board, /* bFocusIfOpen */ false );
    TSharedPtr<FTabManager> TabManager = AssetEditor ? AssetEditor->GetAssociatedTabManager() : nullptr;
    if( !TestTrue( TEXT( "The board is registered as edited by an editor with tabs" ), TabManager.IsValid() ) )
    {
        DestroyTestBoard( Board );
        return false;
    }

    /** A tab of the default layout. */
    struct FDefaultTab
    {
        const TCHAR* Description;
        FName TabId;
    };

    const TArray<FDefaultTab> DefaultTabs {
        { TEXT( "Preview" ), FInteractiveStoryboardBoardEditorToolkit::PreviewTabId },
        { TEXT( "Graph" ), FInteractiveStoryboardBoardEditorToolkit::GraphTabId },
        { TEXT( "Palette" ), FInteractiveStoryboardBoardEditorToolkit::PaletteTabId },
        { TEXT( "Board" ), FInteractiveStoryboardBoardEditorToolkit::BoardTabId },
        { TEXT( "Details" ), FInteractiveStoryboardBoardEditorToolkit::DetailsTabId },
    };

    for( const FDefaultTab& DefaultTab : DefaultTabs )
    {
        TestTrue( FString::Printf( TEXT( "The %s tab is opened by the default layout" ), DefaultTab.Description ), TabManager->FindExistingLiveTab( DefaultTab.TabId ).IsValid() );
    }

    DestroyTestBoard( Board );
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditorToolkitNullBoardTest, "Odyssey.InteractiveStoryboard.BoardEditor.Toolkit.NullBoard", Odyssey::InteractiveStoryboard::BoardEditorTests::TestFlags )

bool
FInteractiveStoryboardBoardEditorToolkitNullBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    TestFalse( TEXT( "No editor opens without a board" ), IInteractiveStoryboardBoardEditorModule::Get().OpenBoardEditor( EToolkitMode::Standalone, nullptr, nullptr ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
