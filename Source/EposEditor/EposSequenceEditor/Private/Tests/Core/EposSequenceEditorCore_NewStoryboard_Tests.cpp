// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "Containers/UnrealString.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Internationalization/Text.h"
#include "Layout/Geometry.h"
#include "Layout/Visibility.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameRate.h"
#include "Templates/SharedPointer.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#include "Settings/EposSequenceEditorSettings.h"
#include "Settings/NamingConventionSettings.h"
#include "StoryboardCreationDialog/StoryboardSettings.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// The widget of the dialog (SNewStoryboardSettings) is defined in NewStoryboardDialog.cpp: it is created and read through the access of the tests
// (Tests/Access/EposSequenceEditorTestAccess_CppOnly.h). Only the creation dialog can be created; its window is never shown.
//
// The widgets of the dialog (the lines under its settings, its 'Create Storyboard' button) read what they show from the dialog when its window is laid
// out: the tests ask for this layout pass (SlatePrepass), which needs no rendering. The dialog has no id (its class is in a .cpp): the button is found by
// its type, a line by the start of its text in the language of the code.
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
// - the tabs other than the first one, which are picked by a click only: see the driven tests (Tests/Driven/EposSequenceEditorDriven_NewStoryboardDialog_Tests.cpp);
// - the import dialog (EPOS-BUG-114, EPOS-BUG-117).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Return the first text block of the creation dialog whose text, in
 * the language of the code, starts with a prefix, or null: the lines
 * under the settings of the dialog (full path, error, warning) have
 * no id, and are told apart by the start of their text.
 *
 * A line reads its text when the window of the dialog is laid out
 * (SlatePrepass), and only while it is not collapsed.
 */
static TSharedPtr<STextBlock>
FindNewStoryboardLineStartingWith( const FTestNewStoryboardCreationDialog& Dialog, const FString& Prefix )
{
    return StaticCastSharedPtr<STextBlock>( FindWidget( AsWidget( Dialog.Widget ), [&Prefix]( const TSharedRef<SWidget>& Widget )
    {
        return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().BuildSourceString().StartsWith( Prefix, ESearchCase::CaseSensitive );
    } ) );
}

/** Return the 'Create Storyboard' button of the creation dialog, its only primary button, or null. */
static TSharedPtr<SWidget>
FindNewStoryboardCreateButton( const FTestNewStoryboardCreationDialog& Dialog )
{
    return FindWidgetOfType( AsWidget( Dialog.Widget ), FName( TEXT( "SPrimaryButton" ) ) );
}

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

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardFullPathLineShowsTheAssetFileOfTheStoryboardToCreateTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.FullPathLineShowsTheAssetFileOfTheStoryboardToCreate", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardFullPathLineShowsTheAssetFileOfTheStoryboardToCreateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;

    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );

    const TSharedPtr<STextBlock> FullPathLine = FindNewStoryboardLineStartingWith( Dialog, TEXT( "/Game/" ) );
    if( TestTrue( TEXT( "The creation dialog has a line starting with '/Game/' for a storyboard created in a folder of /Game" ), FullPathLine.IsValid() ) )
    {
        TestEqual( TEXT( "The line of the creation dialog for the storyboard NewStoryboardTestBoard in /Game/EposSequenceEditorTestsMissingFolder" ), FullPathLine->GetText().BuildSourceString(), FString( TEXT( "/Game/EposSequenceEditorTestsMissingFolder/NewStoryboardTestBoard.uasset" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardErrorLineIsShownWhileTheStoryboardNameIsEmptyTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.ErrorLineIsShownWhileTheStoryboardNameIsEmpty", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardErrorLineIsShownWhileTheStoryboardNameIsEmptyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->StoryboardName = FString();

    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );

    const TSharedPtr<STextBlock> ErrorLine = FindNewStoryboardLineStartingWith( Dialog, TEXT( "Error:" ) );
    if( TestTrue( TEXT( "The creation dialog has a line starting with 'Error:' while the storyboard has no name" ), ErrorLine.IsValid() ) )
    {
        TestEqual( TEXT( "The error line of the creation dialog while the storyboard has no name" ), ErrorLine->GetText().BuildSourceString(), FString( TEXT( "Error: Empty Storyboard Name" ) ) );
        TestTrue( TEXT( "The error line of the creation dialog is visible while the storyboard has no name" ), ErrorLine->GetVisibility() == EVisibility::Visible );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardErrorLineIsCollapsedOnceTheSettingsAreValidTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.ErrorLineIsCollapsedOnceTheSettingsAreValid", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardErrorLineIsCollapsedOnceTheSettingsAreValidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->StoryboardName = FString();

    // The line is only told apart from the other texts of the dialog while it shows an error
    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );
    const TSharedPtr<STextBlock> ErrorLine = FindNewStoryboardLineStartingWith( Dialog, TEXT( "Error:" ) );
    if( !TestTrue( TEXT( "The creation dialog has a line starting with 'Error:' while the storyboard has no name" ), ErrorLine.IsValid() ) )
        return false;

    Dialog.Storyboard.Settings->StoryboardName = TEXT( "NewStoryboardTestBoard" );
    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );

    TestTrue( TEXT( "The error line of the creation dialog is collapsed once the storyboard has a name" ), ErrorLine->GetVisibility() == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardWarningLineIsShownWhileTheTickRateOfTheBoardsIsTooLowTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.WarningLineIsShownWhileTheTickRateOfTheBoardsIsTooLow", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardWarningLineIsShownWhileTheTickRateOfTheBoardsIsTooLowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.SequenceEditor.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 24, 1 );

    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );

    const TSharedPtr<STextBlock> WarningLine = FindNewStoryboardLineStartingWith( Dialog, TEXT( "Warning:" ) );
    if( TestTrue( TEXT( "The creation dialog has a line starting with 'Warning:' while the new boards tick 24 times per second" ), WarningLine.IsValid() ) )
    {
        TestEqual( TEXT( "The warning line of the creation dialog while the new boards tick 24 times per second" ), WarningLine->GetText().BuildSourceString(), FString( TEXT( "Warning: 'Default Tick Framerate' seems to be too low.\n'Default Tick Framerate' should be 'Default Display Framerate' * 1000\ne.g. 'Default Display Framerate' = 12fps -> 'Default Tick Framerate' = 12000fps" ) ) );
        TestTrue( TEXT( "The warning line of the creation dialog is visible while the new boards tick 24 times per second" ), WarningLine->GetVisibility() == EVisibility::Visible );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardWarningLineIsCollapsedOnceTheTickRatesAreHighEnoughTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.WarningLineIsCollapsedOnceTheTickRatesAreHighEnough", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardWarningLineIsCollapsedOnceTheTickRatesAreHighEnoughTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.SequenceEditor.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 24, 1 );

    // The line is only told apart from the other texts of the dialog while it shows a warning
    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );
    const TSharedPtr<STextBlock> WarningLine = FindNewStoryboardLineStartingWith( Dialog, TEXT( "Warning:" ) );
    if( !TestTrue( TEXT( "The creation dialog has a line starting with 'Warning:' while the new boards tick 24 times per second" ), WarningLine.IsValid() ) )
        return false;

    Dialog.SequenceEditor.Settings->BoardSettings.DefaultTickFrameRate = FFrameRate( 24000, 1 );
    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );

    TestTrue( TEXT( "The warning line of the creation dialog is collapsed once the new boards tick 24000 times per second, like the new shots" ), WarningLine->GetVisibility() == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardCreateButtonIsEnabledWithValidSettingsTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.CreateButtonIsEnabledWithValidSettings", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardCreateButtonIsEnabledWithValidSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->StoryboardName = FString();

    // The button is disabled first: it must come back
    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );
    Dialog.Storyboard.Settings->StoryboardName = TEXT( "NewStoryboardTestBoard" );
    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );

    const TSharedPtr<SWidget> CreateButton = FindNewStoryboardCreateButton( Dialog );
    if( TestTrue( TEXT( "The 'Create Storyboard' button of the creation dialog is found" ), CreateButton.IsValid() ) )
    {
        TestTrue( TEXT( "The 'Create Storyboard' button is enabled once the storyboard has a name and a path which does not exist yet, a studio and a production" ), CreateButton->IsEnabled() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardCreateButtonIsDisabledWhileTheStoryboardNameIsEmptyTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.CreateButtonIsDisabledWhileTheStoryboardNameIsEmpty", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardCreateButtonIsDisabledWhileTheStoryboardNameIsEmptyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Storyboard.Settings->StoryboardName = FString();

    AsWidget( Dialog.Widget )->SlatePrepass( 1.f );

    const TSharedPtr<SWidget> CreateButton = FindNewStoryboardCreateButton( Dialog );
    if( TestTrue( TEXT( "The 'Create Storyboard' button of the creation dialog is found" ), CreateButton.IsValid() ) )
    {
        TestFalse( TEXT( "The 'Create Storyboard' button is enabled while the storyboard has no name" ), CreateButton->IsEnabled() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEscapeKeyRequestsTheDestructionOfTheWindowTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EscapeKeyRequestsTheDestructionOfTheWindow", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEscapeKeyRequestsTheDestructionOfTheWindowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    bool bIsDestroyRequested = false;

    FTestNewStoryboardCreationDialog Dialog;
    // The window is not opened: its request is only recorded
    Dialog.Window->SetRequestDestroyWindowOverride( FRequestDestroyWindowOverride::CreateLambda( [&bIsDestroyRequested]( const TSharedRef<SWindow>& ) { bIsDestroyRequested = true; } ) );

    AsWidget( Dialog.Widget )->OnKeyDown( FGeometry(), FKeyEvent( EKeys::Escape, FModifierKeysState(), 0, false, 0, 0 ) );

    TestTrue( TEXT( "The destruction of the window of the creation dialog is requested once the dialog gets the Escape key" ), bIsDestroyRequested );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardEscapeKeyIsHandledTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.EscapeKeyIsHandled", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardEscapeKeyIsHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestNewStoryboardCreationDialog Dialog;
    // The window is not opened: its request is ignored
    Dialog.Window->SetRequestDestroyWindowOverride( FRequestDestroyWindowOverride::CreateLambda( []( const TSharedRef<SWindow>& ) {} ) );

    const FReply Reply = AsWidget( Dialog.Widget )->OnKeyDown( FGeometry(), FKeyEvent( EKeys::Escape, FModifierKeysState(), 0, false, 0, 0 ) );

    TestTrue( TEXT( "The Escape key is handled by the creation dialog: no widget above it gets the key" ), Reply.IsEventHandled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorNewStoryboardAnotherKeyDoesNotRequestTheDestructionOfTheWindowTest, "Odyssey.Epos.SequenceEditor.NewStoryboard.AnotherKeyDoesNotRequestTheDestructionOfTheWindow", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorNewStoryboardAnotherKeyDoesNotRequestTheDestructionOfTheWindowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    bool bIsDestroyRequested = false;

    FTestNewStoryboardCreationDialog Dialog;
    Dialog.Window->SetRequestDestroyWindowOverride( FRequestDestroyWindowOverride::CreateLambda( [&bIsDestroyRequested]( const TSharedRef<SWindow>& ) { bIsDestroyRequested = true; } ) );

    AsWidget( Dialog.Widget )->OnKeyDown( FGeometry(), FKeyEvent( EKeys::A, FModifierKeysState(), 0, false, 0, 0 ) );

    TestFalse( TEXT( "The destruction of the window of the creation dialog is requested once the dialog gets the A key" ), bIsDestroyRequested );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
