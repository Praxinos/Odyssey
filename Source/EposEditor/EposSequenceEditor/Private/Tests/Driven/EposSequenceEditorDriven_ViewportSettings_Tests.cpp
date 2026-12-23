// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Test driving the settings button of the storyboard viewport
// (SStoryboardViewportSettings), like the user does with the mouse.
//
// The widget is shown in a window of the test. Its menu is only
// opened and read: a click on any of its entries saves the settings
// of the user (UEposSequenceEditorSettings::SaveConfig()), so no
// entry is ever clicked.
//
// Only the button is driven here. What its menu holds (its entries,
// their check marks, the box of the shade of the camera bounds) needs
// no window: it is tested on the widget
// SStoryboardViewportSettings::GetMenuContent() returns, in
// Tests/Core/EposSequenceEditorCore_ViewportWidget_Tests.cpp
// (Odyssey.Epos.SequenceEditor.ViewportSettings).
//
// Unlike the other tests of the Epos sequence editor, this test needs
// an editor which renders: it does nothing with -nullrhi, and is run
// with -RenderOffScreen. Its name starts with Driven.

#include "Misc/AutomationTest.h"
#include "Styling/SlateTypes.h"
#include "Templates/SharedPointer.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SBoxPanel.h"

#include "StoryboardViewport/SStoryboardViewportSettings.h"
#include "Tests/EposSequenceEditorDrivenTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested:
// - a click on an entry of the menu, and a color picked for the shade of the camera bounds: both save the settings of the user.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * The settings button of the storyboard viewport, shown in a window
 * of the test, with known settings of the Epos sequence editor
 * (see FTestSequenceEditorSettings: everything is shown), given back
 * to the user at the end.
 *
 * How to use it: create it with MakeShared, give it to each latent
 * step, call Open(), then Close() in the last latent step.
 */
struct FDrivenTestViewportSettings
{
    void Open()
    {
        TestWindow.Open(
            SNew( SVerticalBox )
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign( HAlign_Left )
            [
                SNew( SStoryboardViewportSettings )
            ] );
    }

    void Close()
    {
        TestWindow.Close();
    }

    /** Known settings of the Epos sequence editor: the ones of the user are restored at the end. */
    FTestSequenceEditorSettings SequenceEditorSettings;

    /** The window showing the settings button: closed first. */
    FDrivenTestWindow TestWindow;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenViewportSettingsClickOnTheButtonOpensTheMenuTest, "Odyssey.Epos.SequenceEditor.Driven.ViewportSettings.ClickOnTheButtonOpensTheMenuOfTheDisplaySettings", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenViewportSettingsClickOnTheButtonOpensTheMenuTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestViewportSettings> ViewportSettings = MakeShared<FDrivenTestViewportSettings>();
    ViewportSettings->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, ViewportSettings, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindWidgetById( ViewportSettings->TestWindow.Window.ToSharedRef(), SStoryboardViewportSettings::FSlateDriverId::ComboButton ), TEXT( "The settings button of the storyboard viewport" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, ViewportSettings, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The first entry of the menu of the display settings: no other menu of the editor has it
            TestTrue( TEXT( "A menu with the entry 'Sequence Infos' and its check box is opened by the click on the settings button" ), FindMenuEntryCheckBox( TEXT( "Sequence Infos" ) ).IsValid() );
        }

        ViewportSettings->Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
