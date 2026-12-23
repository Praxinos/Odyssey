// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the creation dialog of a storyboard (the content of
// the window opened by NewStoryboardDialog::OpenCreationDialog()),
// like the user does with the mouse: only its tabs, which are picked
// by a click and by nothing else.
//
// The real dialog is modal: here its content widget is shown in a
// window which is not, so the steps of a test run while it is opened
// (see FDrivenTestNewStoryboardDialog).
//
// The tabs are found by their label in the language of the code (the
// source of their LOCTEXT), whatever the language of the editor.
//
// Unlike the other tests of the Epos sequence editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Containers/UnrealString.h"
#include "Misc/AutomationTest.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SWidget.h"

#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorDrivenTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tested without driving the interface (Tests/Core/EposSequenceEditorCore_NewStoryboard_Tests.cpp):
// - the lines under the settings (full path, error, warning) and the state of the 'Create Storyboard' button, which a layout pass of the dialog updates;
// - the Escape key, which the dialog gets through its OnKeyDown().
//
// Not tested:
// - an edition of the name, the path or the level of the storyboard: the dialog then saves the settings of the user (StoryboardSettingsChanged);
// - a click on 'Create Storyboard': the editor of the new board is opened, which writes the list of the recent assets of the user;
// - the import dialog (EPOS-BUG-114, EPOS-BUG-117).

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenNewStoryboardDialogClickOnSequenceTabShowsTheSequenceSettingsTest, "Odyssey.Epos.SequenceEditor.Driven.NewStoryboardDialog.ClickOnSequenceTabShowsTheSequenceSettings", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenNewStoryboardDialogClickOnSequenceTabShowsTheSequenceSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestNewStoryboardDialog> Dialog = MakeShared<FDrivenTestNewStoryboardDialog>();
    Dialog->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindCheckBoxWithText( Dialog->TestWindow.Window.ToSharedRef(), TEXT( "Sequence" ) ), TEXT( "The 'Sequence' tab of the creation dialog" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The creation dialog has no tab of images: the settings of the sequences are the second widget of its switcher
            TestEqual( TEXT( "The index of the settings shown by the creation dialog once its 'Sequence' tab is clicked" ), CallNewStoryboardSettingsGetActiveTabIndex( Dialog->GetWidget() ), 1 );
        }

        Dialog->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenNewStoryboardDialogClickOnSequencerTabShowsTheSequencerSettingsTest, "Odyssey.Epos.SequenceEditor.Driven.NewStoryboardDialog.ClickOnSequencerTabShowsTheSequencerSettings", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenNewStoryboardDialogClickOnSequencerTabShowsTheSequencerSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestNewStoryboardDialog> Dialog = MakeShared<FDrivenTestNewStoryboardDialog>();
    Dialog->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindCheckBoxWithText( Dialog->TestWindow.Window.ToSharedRef(), TEXT( "Sequencer" ) ), TEXT( "The 'Sequencer' tab of the creation dialog" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The creation dialog has no tab of images: the settings of the Sequencer are the third widget of its switcher
            TestEqual( TEXT( "The index of the settings shown by the creation dialog once its 'Sequencer' tab is clicked" ), CallNewStoryboardSettingsGetActiveTabIndex( Dialog->GetWidget() ), 2 );
        }

        Dialog->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenNewStoryboardDialogClickOnNamingConventionTabAfterAnotherTabShowsTheNamingConventionAgainTest, "Odyssey.Epos.SequenceEditor.Driven.NewStoryboardDialog.ClickOnNamingConventionTabAfterAnotherTabShowsTheNamingConventionAgain", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenNewStoryboardDialogClickOnNamingConventionTabAfterAnotherTabShowsTheNamingConventionAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestNewStoryboardDialog> Dialog = MakeShared<FDrivenTestNewStoryboardDialog>();
    Dialog->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindCheckBoxWithText( Dialog->TestWindow.Window.ToSharedRef(), TEXT( "Sequence" ) ), TEXT( "The 'Sequence' tab of the creation dialog" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindCheckBoxWithText( Dialog->TestWindow.Window.ToSharedRef(), TEXT( "Naming Convention" ) ), TEXT( "The 'Naming Convention' tab of the creation dialog" ) );
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The index of the settings shown by the creation dialog once its 'Sequence' tab then its 'Naming Convention' tab are clicked" ), CallNewStoryboardSettingsGetActiveTabIndex( Dialog->GetWidget() ), 0 );
        }

        Dialog->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenNewStoryboardDialogClickedTabIsTheOnlyCheckedTabTest, "Odyssey.Epos.SequenceEditor.Driven.NewStoryboardDialog.ClickedTabIsTheOnlyCheckedTab", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenNewStoryboardDialogClickedTabIsTheOnlyCheckedTabTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestNewStoryboardDialog> Dialog = MakeShared<FDrivenTestNewStoryboardDialog>();
    Dialog->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindCheckBoxWithText( Dialog->TestWindow.Window.ToSharedRef(), TEXT( "Sequence" ) ), TEXT( "The 'Sequence' tab of the creation dialog" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Dialog, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedRef<SWidget> Window = Dialog->TestWindow.Window.ToSharedRef();
            const TSharedPtr<SCheckBox> NamingConventionTab = FindCheckBoxWithText( Window, TEXT( "Naming Convention" ) );
            const TSharedPtr<SCheckBox> SequenceTab = FindCheckBoxWithText( Window, TEXT( "Sequence" ) );
            const TSharedPtr<SCheckBox> SequencerTab = FindCheckBoxWithText( Window, TEXT( "Sequencer" ) );

            if( TestTrue( TEXT( "The three tabs of the creation dialog are found" ), NamingConventionTab.IsValid() && SequenceTab.IsValid() && SequencerTab.IsValid() ) )
            {
                TestFalse( TEXT( "The 'Naming Convention' tab is checked once the 'Sequence' tab is clicked" ), NamingConventionTab->IsChecked() );
                TestTrue( TEXT( "The 'Sequence' tab is checked once it is clicked" ), SequenceTab->IsChecked() );
                TestFalse( TEXT( "The 'Sequencer' tab is checked once the 'Sequence' tab is clicked" ), SequencerTab->IsChecked() );
            }
        }

        Dialog->Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
