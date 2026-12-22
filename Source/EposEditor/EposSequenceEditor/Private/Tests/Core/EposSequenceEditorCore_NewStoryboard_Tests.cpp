// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "Containers/UnrealString.h"
#include "Internationalization/Text.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameRate.h"
#include "Templates/SharedPointer.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SWindow.h"

#include "Settings/EposSequenceEditorSettings.h"
#include "Settings/NamingConventionSettings.h"
#include "StoryboardCreationDialog/StoryboardSettings.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// The widget of the dialog (SNewStoryboardSettings) is defined in NewStoryboardDialog.cpp: it is created and read through the access of the tests
// (Tests/Access/EposSequenceEditorTestAccess_CppOnly.h). Only the creation dialog can be created; its window is never shown.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-495: the errors 'Storyboard Exists' and 'Level Exists';
// - EPOS-BUG-496: the error shown when a storyboard exists and its name or path is empty (order of the checks);
// - EPOS-BUG-118: the creation in a new level or in a new sublevel.
//
// Not tested either:
// - the creation of the storyboard (OnCreateStoryboard): UAssetEditorSubsystem::OpenEditorForAsset writes the opened asset to the list of the
//   recent assets of the user (EditorPerProjectUserSettings.ini);
// - the sanitizing of the names and paths (StoryboardSettingsChanged), which saves the settings of the user;
// - the tabs other than the first one, which are picked by a click only;
// - the import dialog (EPOS-BUG-114, EPOS-BUG-117).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * The widget of the creation dialog of a storyboard, in a window which is never shown, with settings which do not depend on the user.
 *
 * The widget reads the settings objects of the editor each time it is asked for a text: change a value through the guards, after the creation as well.
 * The values of the user are restored on destruction; nothing is saved to the configuration file.
 *
 * The values:
 * - storyboard "NewStoryboardTestBoard" in "/Game/EposSequenceEditorTestsMissingFolder", in the current level;
 * - level "NewStoryboardTestLevel" in "/Game/EposSequenceEditorTestsMissingFolder" (a folder which does not exist: no such storyboard, no such level);
 * - naming convention: those of FTestNamingConventionSettings (studio "GlobalStudio" (GS), production "GlobalProduction" (GP));
 * - new boards and new shots: those of FTestSequenceEditorSettings (24000 ticks per second).
 */
struct FTestNewStoryboardCreationDialog
{
    FTestNewStoryboardCreationDialog()
        : Window( SNew( SWindow ) )
        , Widget( MakeNewStoryboardCreationSettings( Window ) )
    {
        Storyboard.Settings->StoryboardName = TEXT( "NewStoryboardTestBoard" );
        Storyboard.Settings->StoryboardPath.Path = TEXT( "/Game/EposSequenceEditorTestsMissingFolder" );
        Storyboard.Settings->LevelName = TEXT( "NewStoryboardTestLevel" );
        Storyboard.Settings->LevelPath.Path = TEXT( "/Game/EposSequenceEditorTestsMissingFolder" );
    }

    FTestNewStoryboardCreationDialog( const FTestNewStoryboardCreationDialog& ) = delete;
    FTestNewStoryboardCreationDialog& operator=( const FTestNewStoryboardCreationDialog& ) = delete;

    /** Return the text of the error line of the dialog, in the language of the code. */
    FString GetErrorString() const
    {
        return CallNewStoryboardSettingsGetErrorText( Widget.Get() ).BuildSourceString();
    }

    /** Return the text of the warning line of the dialog, in the language of the code. */
    FString GetWarningString() const
    {
        return CallNewStoryboardSettingsGetWarningText( Widget.Get() ).BuildSourceString();
    }

    /** Return whether the button creating the storyboard is enabled. */
    bool CanCreate() const
    {
        return CallNewStoryboardSettingsCanCreateStoryboard( Widget.Get() );
    }

    /** The settings of the creation of a storyboard. */
    FTestStoryboardSettings Storyboard;

    /** The naming convention settings. */
    FTestNamingConventionSettings Naming;

    /** The settings of the Epos sequence editor. */
    FTestSequenceEditorSettings SequenceEditor;

    /** The window given to the widget, never shown. */
    TSharedRef<SWindow> Window;

    /** The widget of the dialog: destroyed before the settings are restored. */
    TSharedRef<SNewStoryboardSettings> Widget;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardCreationDialogStartsOnItsFirstTabTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.CreationDialogStartsOnItsFirstTab", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardCreationDialogStartsOnItsFirstTabTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;

    TestEqual( TEXT( "The creation dialog, which has no tab of images, starts on the first tab of its switcher: the naming convention" ), CallNewStoryboardSettingsGetActiveTabIndex( Dialog.Widget.Get() ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardFullPathIsThePathThenTheNameThenTheAssetExtensionTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.FullPathIsThePathThenTheNameThenTheAssetExtension", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardFullPathIsThePathThenTheNameThenTheAssetExtensionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;

    TestEqual( TEXT( "The full path shown for the storyboard NewStoryboardTestBoard in /Game/EposSequenceEditorTestsMissingFolder" ), CallNewStoryboardSettingsGetFullPath( Dialog.Widget.Get() ).BuildSourceString(), FString( TEXT( "/Game/EposSequenceEditorTestsMissingFolder/NewStoryboardTestBoard.uasset" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardNoErrorForValidSettingsInTheCurrentLevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.NoErrorForValidSettingsInTheCurrentLevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardNoErrorForValidSettingsInTheCurrentLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;

    TestEqual( TEXT( "The error shown for a new storyboard with a name, a path, a studio and a production, in the current level" ), Dialog.GetErrorString(), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardNoErrorForValidSettingsInANewLevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.NoErrorForValidSettingsInANewLevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardNoErrorForValidSettingsInANewLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->LevelDestination = ELevelDestination::NewLevel;

    TestEqual( TEXT( "The error shown for a new storyboard in a new level which has a name and a path, and does not exist" ), Dialog.GetErrorString(), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyStoryboardNameIsAnErrorTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyStoryboardNameIsAnError", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyStoryboardNameIsAnErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->StoryboardName = FString();

    TestEqual( TEXT( "The error shown for a storyboard without name" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Storyboard Name" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyStoryboardPathIsAnErrorTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyStoryboardPathIsAnError", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyStoryboardPathIsAnErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->StoryboardPath.Path = FString();

    TestEqual( TEXT( "The error shown for a storyboard without path" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Storyboard Path" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyLevelNameIsAnErrorForANewLevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyLevelNameIsAnErrorForANewLevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyLevelNameIsAnErrorForANewLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->LevelDestination = ELevelDestination::NewLevel;
    Dialog.Storyboard.Settings->LevelName = FString();

    TestEqual( TEXT( "The error shown for a storyboard in a new level without name" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Level Name" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyLevelNameIsAnErrorForANewSublevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyLevelNameIsAnErrorForANewSublevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyLevelNameIsAnErrorForANewSublevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->LevelDestination = ELevelDestination::NewSublevel;
    Dialog.Storyboard.Settings->LevelName = FString();

    TestEqual( TEXT( "The error shown for a storyboard in a new sublevel without name" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Level Name" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyLevelPathIsAnErrorForANewLevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyLevelPathIsAnErrorForANewLevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyLevelPathIsAnErrorForANewLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->LevelDestination = ELevelDestination::NewLevel;
    Dialog.Storyboard.Settings->LevelPath.Path = FString();

    TestEqual( TEXT( "The error shown for a storyboard in a new level without path" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Level Path" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyLevelPathIsAnErrorForANewSublevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyLevelPathIsAnErrorForANewSublevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyLevelPathIsAnErrorForANewSublevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->LevelDestination = ELevelDestination::NewSublevel;
    Dialog.Storyboard.Settings->LevelPath.Path = FString();

    TestEqual( TEXT( "The error shown for a storyboard in a new sublevel without path" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Level Path" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyLevelNameIsNotAnErrorForTheCurrentLevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyLevelNameIsNotAnErrorForTheCurrentLevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyLevelNameIsNotAnErrorForTheCurrentLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->LevelDestination = ELevelDestination::CurrentLevel;
    Dialog.Storyboard.Settings->LevelName = FString();

    TestEqual( TEXT( "The error shown for a storyboard in the current level, while the name of the new level is empty" ), Dialog.GetErrorString(), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyLevelPathIsNotAnErrorForTheCurrentLevelTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyLevelPathIsNotAnErrorForTheCurrentLevel", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyLevelPathIsNotAnErrorForTheCurrentLevelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->LevelDestination = ELevelDestination::CurrentLevel;
    Dialog.Storyboard.Settings->LevelPath.Path = FString();

    TestEqual( TEXT( "The error shown for a storyboard in the current level, while the path of the new level is empty" ), Dialog.GetErrorString(), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyStudioNameIsAnErrorTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyStudioNameIsAnError", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyStudioNameIsAnErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Naming.Settings->GlobalNaming.StudioName = FString();

    TestEqual( TEXT( "The error shown while the naming convention has no studio name" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Studio Name or Acronym" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyStudioAcronymIsAnErrorTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyStudioAcronymIsAnError", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyStudioAcronymIsAnErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Naming.Settings->GlobalNaming.StudioAcronym = FString();

    TestEqual( TEXT( "The error shown while the naming convention has no studio acronym" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Studio Name or Acronym" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyProductionNameIsAnErrorTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyProductionNameIsAnError", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyProductionNameIsAnErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Naming.Settings->GlobalNaming.ProductionName = FString();

    TestEqual( TEXT( "The error shown while the naming convention has no production name" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Production Name or Acronym" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEmptyProductionAcronymIsAnErrorTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EmptyProductionAcronymIsAnError", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEmptyProductionAcronymIsAnErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Naming.Settings->GlobalNaming.ProductionAcronym = FString();

    TestEqual( TEXT( "The error shown while the naming convention has no production acronym" ), Dialog.GetErrorString(), FString( TEXT( "Error: Empty Production Name or Acronym" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardNoWarningForTickRatesOfAThousandTicksPerSecondTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.NoWarningForTickRatesOfAThousandTicksPerSecond", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardNoWarningForTickRatesOfAThousandTicksPerSecondTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.SequenceEditor.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 1000, 1 );
    Dialog.SequenceEditor.Settings->ShotSettings.DefaultTickFrameRate = FFrameRate( 1000, 1 );

    TestEqual( TEXT( "The warning shown while the new boards and the new shots tick 1000 times per second, the lowest accepted rate" ), Dialog.GetWarningString(), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardBoardTickRateBelowAThousandGivesAWarningTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.BoardTickRateBelowAThousandGivesAWarning", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardBoardTickRateBelowAThousandGivesAWarningTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.SequenceEditor.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 999, 1 );

    TestEqual( TEXT( "The warning shown while the new boards tick 999 times per second and the new shots 24000 times" ), Dialog.GetWarningString(), FString( TEXT( "Warning: 'Default Tick Framerate' seems to be too low.\n'Default Tick Framerate' should be 'Default Display Framerate' * 1000\ne.g. 'Default Display Framerate' = 12fps -> 'Default Tick Framerate' = 12000fps" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardShotTickRateBelowAThousandGivesAWarningTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.ShotTickRateBelowAThousandGivesAWarning", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardShotTickRateBelowAThousandGivesAWarningTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.SequenceEditor.Settings->ShotSettings.DefaultTickFrameRate = FFrameRate( 999, 1 );

    TestEqual( TEXT( "The warning shown while the new shots tick 999 times per second and the new boards 24000 times" ), Dialog.GetWarningString(), FString( TEXT( "Warning: 'Default Tick Framerate' seems to be too low.\n'Default Tick Framerate' should be 'Default Display Framerate' * 1000\ne.g. 'Default Display Framerate' = 12fps -> 'Default Tick Framerate' = 12000fps" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardCreateIsEnabledForValidSettingsTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.CreateIsEnabledForValidSettings", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardCreateIsEnabledForValidSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;

    TestTrue( TEXT( "The storyboard can be created while no error is shown" ), Dialog.CanCreate() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardCreateIsDisabledWhileAnErrorIsShownTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.CreateIsDisabledWhileAnErrorIsShown", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardCreateIsDisabledWhileAnErrorIsShownTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    // Shown as the error 'Empty Studio Name or Acronym'
    Dialog.Naming.Settings->GlobalNaming.StudioName = FString();

    TestFalse( TEXT( "The storyboard cannot be created while the naming convention has no studio name" ), Dialog.CanCreate() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardCreateStaysEnabledWhileTheTickRateWarningIsShownTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.CreateStaysEnabledWhileTheTickRateWarningIsShown", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardCreateStaysEnabledWhileTheTickRateWarningIsShownTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    // Shown as the warning about the tick rate
    Dialog.SequenceEditor.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 999, 1 );

    TestTrue( TEXT( "The storyboard can be created while the new boards tick 999 times per second: the warning does not block" ), Dialog.CanCreate() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
