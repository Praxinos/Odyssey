// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the options of the film overlays of the storyboard
// viewport (SFilmOverlayOptions): its button, and the menu of the
// composition overlays and of the frames, like the user does with
// the mouse and the keyboard.
//
// The options widget is shown in a window of the test, with the
// overlay widget (SFilmOverlay) it controls: the same pair a
// storyboard viewport owns. The film overlays registered in the
// editor are given back at the end of each test.
//
// Unlike the other tests of the Epos sequence editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Containers/UnrealString.h"
#include "Layout/Children.h"
#include "Math/Vector2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/Optional.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "UObject/NameTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "FilmOverlayToolkit2.h"
#include "IFilmOverlay.h"
#include "StoryboardViewport/FilmOverlays.h"
#include "StoryboardViewport/StoryboardViewportCommands.h"
#include "Tests/EposSequenceEditorDrivenTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-132: the menu of the composition overlays built with one or two primary overlays registered.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * The options of the film overlays, built as a combo button or as
 * their menu alone, and the overlay widget they control, shown in a
 * window of the test.
 *
 * The default overlays are registered; every frame overlay is
 * disabled and no composition overlay is picked when the test
 * starts. The default frames may have been registered, and changed,
 * before the test: Open() gives them known values, the size 95 to
 * the action safe frame, 90 to the title safe frame, 85 to the
 * custom safe frame, and the ratio 2.35:1 to the letterbox. The
 * overlays of the editor, their states, sizes and ratio, and the
 * commands of the storyboard viewport are given back by Close().
 *
 * How to use it: create it with MakeShared, give it to each latent
 * step, call Open(), then Close() in the last latent step.
 */
struct FDrivenTestFilmOverlayOptions
{
    FDrivenTestFilmOverlayOptions() = default;

    ~FDrivenTestFilmOverlayOptions()
    {
        Close();
    }

    FDrivenTestFilmOverlayOptions( const FDrivenTestFilmOverlayOptions& ) = delete;
    FDrivenTestFilmOverlayOptions& operator=( const FDrivenTestFilmOverlayOptions& ) = delete;

    /**
     * Show the options above the overlay widget.
     *
     * @param bIsComboButton    True for a button opening the menu of the options, false for the menu itself, like the tool bar of the viewport shows it.
     */
    void Open( bool bIsComboButton = true )
    {
        // The tool tips of the default overlays read the commands of the storyboard viewport
        bIsOpened = true;
        bWereCommandsRegistered = FStoryboardViewportCommands::IsRegistered();
        FStoryboardViewportCommands::Register();

        Registry = MakeUnique<FTestFilmOverlaysRegistry>();
        SFilmOverlayOptions::RegisterDefaultOverlays();

        // The default frames registered before the test keep the values the user or a script gave them
        UE::EposSequenceEditor::FilmOverlays::SetSafeFrameSize( FName( TEXT( "ActionSafe" ) ), 95 );
        UE::EposSequenceEditor::FilmOverlays::SetSafeFrameSize( FName( TEXT( "TitleSafe" ) ), 90 );
        UE::EposSequenceEditor::FilmOverlays::SetSafeFrameSize( FName( TEXT( "CustomSafe" ) ), 85 );
        UE::EposSequenceEditor::FilmOverlays::SetLetterboxAspectRatio( 2.35f, 1.f );

        Overlay = SNew( SFilmOverlay );
        Options = SNew( SFilmOverlayOptions, Overlay )
            .IsComboButton( bIsComboButton );

        TestWindow.Open(
            SNew( SVerticalBox )
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign( HAlign_Left )
            [
                Options.ToSharedRef()
            ]
            + SVerticalBox::Slot()
            .FillHeight( 1.f )
            [
                Overlay.ToSharedRef()
            ] );
    }

    void Close()
    {
        TestWindow.Close();
        Options.Reset();
        Overlay.Reset();
        Registry.Reset();

        if( bIsOpened && !bWereCommandsRegistered )
        {
            FStoryboardViewportCommands::Unregister();
        }
        bIsOpened = false;
    }

    /** The window showing the options button above the overlay widget. */
    FDrivenTestWindow TestWindow;

    /** Gives back the overlays of the editor and their states. */
    TUniquePtr<FTestFilmOverlaysRegistry> Registry;

    /** The overlay widget the options control. */
    TSharedPtr<SFilmOverlay> Overlay;

    /** The options widget. */
    TSharedPtr<SFilmOverlayOptions> Options;

    /** Whether the commands of the storyboard viewport were registered before Open(). */
    bool bWereCommandsRegistered = false;

    /** Whether Open() was called and Close() not yet. */
    bool bIsOpened = false;
};

/** Return the frame overlay registered under a name, like ActionSafe, or null. */
static TSharedPtr<IFilmOverlay>
FindFilmOverlayOptionsFrame( FName FrameName )
{
    return UFilmOverlayToolkit2::GetToggleableFilmOverlays().FindRef( FrameName );
}

/**
 * Enable a frame overlay, like its shortcut does, before the menu of the options is opened.
 *
 * @param Test  Test enabling the frame: it fails if the frame is not registered.
 * @return      True if the frame is enabled.
 */
static bool
EnableFilmOverlayOptionsFrame( FAutomationTestBase& Test, FName FrameName )
{
    const TSharedPtr<IFilmOverlay> Frame = FindFilmOverlayOptionsFrame( FrameName );
    if( !Test.TestTrue( FString::Printf( TEXT( "The frame overlay '%s' is registered" ), *FrameName.ToString() ), Frame.IsValid() ) )
        return false;

    Frame->SetEnabled( true );

    return true;
}

/** Return true if a frame overlay is registered under a name, and enabled. */
static bool
IsFilmOverlayOptionsFrameEnabled( FName FrameName )
{
    const TSharedPtr<IFilmOverlay> Frame = FindFilmOverlayOptionsFrame( FrameName );

    return Frame.IsValid() && Frame->IsEnabled();
}

/** Return the settings widget of a frame overlay in the opened menu of the options (its size or its ratio, and its color), or null. */
static TSharedPtr<SWidget>
FindFilmOverlayOptionsFrameSettings( FName FrameName )
{
    const TSharedPtr<SWidget> SettingsBox = FindWidgetInMenusById( SFilmOverlayOptions::FSlateDriverId::ToggleableOverlaySettings( TEXT( "Overlay" ), FrameName ) );
    FChildren* Children = SettingsBox.IsValid() ? SettingsBox->GetChildren() : nullptr;

    return Children && Children->Num() > 0 ? TSharedPtr<SWidget>( Children->GetChildAt( 0 ) ) : nullptr;
}

/**
 * Return a number box of the settings of a frame overlay in the
 * opened menu of the options, or null: the size of a safe frame
 * (index 0), the width (index 0) or the height (index 1) of the
 * ratio of the letterbox.
 *
 * The boxes are spin boxes of the engine, without id: they are found
 * by their type, in the order they are shown.
 */
static TSharedPtr<SWidget>
FindFilmOverlayOptionsFrameNumberBox( FName FrameName, int32 BoxIndex )
{
    const TSharedPtr<SWidget> Settings = FindFilmOverlayOptionsFrameSettings( FrameName );
    if( !Settings.IsValid() )
        return nullptr;

    int32 VisitedBoxCount = 0;

    return FindWidget( Settings.ToSharedRef(), [BoxIndex, &VisitedBoxCount]( const TSharedRef<SWidget>& Widget )
    {
        return Widget->GetType().ToString().StartsWith( TEXT( "SSpinBox" ) ) && VisitedBoxCount++ == BoxIndex;
    } );
}

/** Add to a test the step opening the menu of the options: a click on their button, once the window is drawn. */
static void
AddFilmOverlayOptionsMenuStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestFilmOverlayOptions>& FilmOverlayOptions, const TSharedRef<FDrivenTestSteps>& Steps )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, FilmOverlayOptions, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( Test, FindWidgetById( FilmOverlayOptions->TestWindow.Window.ToSharedRef(), SFilmOverlayOptions::FSlateDriverId::ComboButton ), TEXT( "The button of the film overlay options" ) );
    }, DrawDelay ) );
}

/** Add to a test the step clicking the button of a composition overlay in the opened menu of the options. */
static void
AddFilmOverlayOptionsCompositionOverlayClickStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, FName OverlayName )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Steps, OverlayName]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( Test, FindWidgetInMenusById( SFilmOverlayOptions::FSlateDriverId::PrimaryOverlayButton( TEXT( "Overlay" ), OverlayName ) ), TEXT( "The button of the composition overlay in the menu of the film overlay options" ) );
    }, GestureDelay ) );
}

/** Add to a test the step clicking the check box of a frame overlay in the opened menu of the options. */
static void
AddFilmOverlayOptionsFrameCheckBoxClickStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, FName FrameName )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Steps, FrameName]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( Test, FindWidgetInMenusById( SFilmOverlayOptions::FSlateDriverId::ToggleableOverlayCheckBox( TEXT( "Overlay" ), FrameName ) ), TEXT( "The check box of the frame in the menu of the film overlay options" ) );
    }, GestureDelay ) );
}

/**
 * Add to a test the steps typing a number in a number box of the
 * settings of a frame overlay, in the opened menu of the options:
 * a click on the box, the text, then the Enter key.
 *
 * @param BoxIndex  Index of the box in the settings of the frame (see FindFilmOverlayOptionsFrameNumberBox()).
 * @param Text      Typed text: a whole number, the decimal separator being the one of the language of the editor.
 */
static void
AddFilmOverlayOptionsFrameNumberTypingSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, FName FrameName, int32 BoxIndex, const FString& Text )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Steps, FrameName, BoxIndex]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( Test, FindFilmOverlayOptionsFrameNumberBox( FrameName, BoxIndex ), TEXT( "The number box of the settings of the frame in the menu of the film overlay options" ) );
    }, GestureDelay ) );

    AddTypingThenEnterSteps( Test, Steps, Text );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsClickOnCompositionOverlayOfTheMenuPicksItForTheViewportTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.ClickOnCompositionOverlayOfTheMenuPicksItForTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsClickOnCompositionOverlayOfTheMenuPicksItForTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsCompositionOverlayClickStep( *this, Steps, FName( TEXT( "Grid3x3" ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The composition overlay of the overlay widget once the 3x3 grid is clicked in the menu of its options" ), FilmOverlayOptions->Overlay->GetPrimaryFilmOverlay(), FName( TEXT( "Grid3x3" ) ) );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsClickOnDisabledOverlayOfTheMenuClearsTheCompositionOverlayTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.ClickOnDisabledOverlayOfTheMenuClearsTheCompositionOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsClickOnDisabledOverlayOfTheMenuClearsTheCompositionOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    FilmOverlayOptions->Overlay->SetPrimaryFilmOverlay( FName( TEXT( "Grid2x2" ) ) );

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsCompositionOverlayClickStep( *this, Steps, FName( NAME_None ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The composition overlay of an overlay widget showing the 2x2 grid, once 'Disabled' is clicked in the menu of its options" ), FilmOverlayOptions->Overlay->GetPrimaryFilmOverlay(), FName( NAME_None ) );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsClickOnFrameCheckBoxEnablesTheFrameOverlayTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.ClickOnFrameCheckBoxEnablesTheFrameOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsClickOnFrameCheckBoxEnablesTheFrameOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameCheckBoxClickStep( *this, Steps, FName( TEXT( "ActionSafe" ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The action safe frame is enabled once its check box is clicked in the menu of the film overlay options" ), IsFilmOverlayOptionsFrameEnabled( FName( TEXT( "ActionSafe" ) ) ) );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsSecondClickOnFrameCheckBoxDisablesTheFrameOverlayTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.SecondClickOnFrameCheckBoxDisablesTheFrameOverlay", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsSecondClickOnFrameCheckBoxDisablesTheFrameOverlayTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    if( !EnableFilmOverlayOptionsFrame( *this, FName( TEXT( "TitleSafe" ) ) ) )
    {
        FilmOverlayOptions->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameCheckBoxClickStep( *this, Steps, FName( TEXT( "TitleSafe" ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestFalse( TEXT( "The enabled title safe frame is still enabled once its check box is clicked in the menu of the film overlay options" ), IsFilmOverlayOptionsFrameEnabled( FName( TEXT( "TitleSafe" ) ) ) );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsClickOnOneFrameCheckBoxLeavesTheOtherFramesDisabledTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.ClickOnOneFrameCheckBoxLeavesTheOtherFramesDisabled", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsClickOnOneFrameCheckBoxLeavesTheOtherFramesDisabledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameCheckBoxClickStep( *this, Steps, FName( TEXT( "ActionSafe" ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        // The other frames are disabled from the start: they only tell something if the click reached the check box
        if( Steps->bIsGestureDone && TestTrue( TEXT( "The action safe frame is enabled by the click on its check box in the menu of the film overlay options" ), IsFilmOverlayOptionsFrameEnabled( FName( TEXT( "ActionSafe" ) ) ) ) )
        {
            TestFalse( TEXT( "The title safe frame is enabled once the check box of the action safe frame is clicked in the menu of the film overlay options" ), IsFilmOverlayOptionsFrameEnabled( FName( TEXT( "TitleSafe" ) ) ) );
            TestFalse( TEXT( "The custom safe frame is enabled once the check box of the action safe frame is clicked in the menu of the film overlay options" ), IsFilmOverlayOptionsFrameEnabled( FName( TEXT( "CustomSafe" ) ) ) );
            TestFalse( TEXT( "The letterbox is enabled once the check box of the action safe frame is clicked in the menu of the film overlay options" ), IsFilmOverlayOptionsFrameEnabled( FName( TEXT( "LetterBox" ) ) ) );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsSettingsOfADisabledFrameAreDisabledTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.SettingsOfADisabledFrameAreDisabled", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsSettingsOfADisabledFrameAreDisabledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SWidget> Settings = FindFilmOverlayOptionsFrameSettings( FName( TEXT( "CustomSafe" ) ) );
            if( TestTrue( TEXT( "The settings of the custom safe frame are found in the menu of the film overlay options" ), Settings.IsValid() ) )
            {
                TestFalse( TEXT( "The settings of the custom safe frame, which is disabled, can be edited in the menu of the film overlay options" ), Settings->IsEnabled() );
            }
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsClickOnFrameCheckBoxEnablesTheSettingsOfTheFrameTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.ClickOnFrameCheckBoxEnablesTheSettingsOfTheFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsClickOnFrameCheckBoxEnablesTheSettingsOfTheFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameCheckBoxClickStep( *this, Steps, FName( TEXT( "CustomSafe" ) ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SWidget> Settings = FindFilmOverlayOptionsFrameSettings( FName( TEXT( "CustomSafe" ) ) );
            if( TestTrue( TEXT( "The settings of the custom safe frame are found in the menu of the film overlay options" ), Settings.IsValid() ) )
            {
                TestTrue( TEXT( "The settings of the custom safe frame can be edited once its check box is clicked in the menu of the film overlay options" ), Settings->IsEnabled() );
            }
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsSizeBoxOfASafeFrameShowsItsSizeWithAPercentSignTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.SizeBoxOfASafeFrameShowsItsSizeWithAPercentSign", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsSizeBoxOfASafeFrameShowsItsSizeWithAPercentSignTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    if( !TestTrue( TEXT( "The size of the action safe frame is set" ), UE::EposSequenceEditor::FilmOverlays::SetSafeFrameSize( FName( TEXT( "ActionSafe" ) ), 42 ) ) )
    {
        FilmOverlayOptions->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SWidget> SizeBox = FindFilmOverlayOptionsFrameNumberBox( FName( TEXT( "ActionSafe" ) ), 0 );
            const TSharedPtr<SWidget> SizeText = SizeBox.IsValid() ? FindWidgetOfType( SizeBox.ToSharedRef(), FName( TEXT( "STextBlock" ) ) ) : nullptr;
            if( TestTrue( TEXT( "The text of the size box of the action safe frame is found in the menu of the film overlay options" ), SizeText.IsValid() ) )
            {
                TestEqual( TEXT( "The text of the size box of the action safe frame, whose size is 42" ), StaticCastSharedPtr<STextBlock>( SizeText )->GetText().ToString(), FString( TEXT( "42%" ) ) );
            }
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsSizeTypedInTheBoxOfAnEnabledSafeFrameSetsItsSizeTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.SizeTypedInTheBoxOfAnEnabledSafeFrameSetsItsSize", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsSizeTypedInTheBoxOfAnEnabledSafeFrameSetsItsSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    if( !EnableFilmOverlayOptionsFrame( *this, FName( TEXT( "ActionSafe" ) ) ) )
    {
        FilmOverlayOptions->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameNumberTypingSteps( *this, Steps, FName( TEXT( "ActionSafe" ) ), 0, TEXT( "80" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The size of the action safe frame, 95 at first, once 80 is typed in its size box" ), UE::EposSequenceEditor::FilmOverlays::GetSafeFrameSize( FName( TEXT( "ActionSafe" ) ) ).Get( INDEX_NONE ), 80 );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsSizeTypedWithAPercentSignIsAcceptedTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.SizeTypedWithAPercentSignIsAccepted", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsSizeTypedWithAPercentSignIsAcceptedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    if( !EnableFilmOverlayOptionsFrame( *this, FName( TEXT( "TitleSafe" ) ) ) )
    {
        FilmOverlayOptions->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameNumberTypingSteps( *this, Steps, FName( TEXT( "TitleSafe" ) ), 0, TEXT( "70%" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The size of the title safe frame, 90 at first, once 70% is typed in its size box" ), UE::EposSequenceEditor::FilmOverlays::GetSafeFrameSize( FName( TEXT( "TitleSafe" ) ) ).Get( INDEX_NONE ), 70 );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsSizeTypedAboveTheLargestSizeIsBroughtBackTo99Test, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.SizeTypedAboveTheLargestSizeIsBroughtBackTo99", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsSizeTypedAboveTheLargestSizeIsBroughtBackTo99Test::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    if( !EnableFilmOverlayOptionsFrame( *this, FName( TEXT( "CustomSafe" ) ) ) )
    {
        FilmOverlayOptions->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameNumberTypingSteps( *this, Steps, FName( TEXT( "CustomSafe" ) ), 0, TEXT( "150" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The size of the custom safe frame, 85 at first, once 150 is typed in its size box" ), UE::EposSequenceEditor::FilmOverlays::GetSafeFrameSize( FName( TEXT( "CustomSafe" ) ) ).Get( INDEX_NONE ), 99 );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsWidthTypedInTheFirstBoxOfTheLetterboxSetsItsRatioWidthTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.WidthTypedInTheFirstBoxOfTheLetterboxSetsItsRatioWidth", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsWidthTypedInTheFirstBoxOfTheLetterboxSetsItsRatioWidthTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    if( !EnableFilmOverlayOptionsFrame( *this, FName( TEXT( "LetterBox" ) ) ) )
    {
        FilmOverlayOptions->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameNumberTypingSteps( *this, Steps, FName( TEXT( "LetterBox" ) ), 0, TEXT( "2" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TOptional<FVector2D> Ratio = UE::EposSequenceEditor::FilmOverlays::GetLetterboxAspectRatio();
            if( TestTrue( TEXT( "The ratio of the letterbox is given" ), Ratio.IsSet() ) )
            {
                TestEqual( TEXT( "The ratio of the letterbox, 2.35:1 at first, once 2 is typed in the first box of its settings" ), Ratio.GetValue(), FVector2D( 2., 1. ) );
            }
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsHeightTypedInTheSecondBoxOfTheLetterboxSetsItsRatioHeightTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.HeightTypedInTheSecondBoxOfTheLetterboxSetsItsRatioHeight", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsHeightTypedInTheSecondBoxOfTheLetterboxSetsItsRatioHeightTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open();

    if( !EnableFilmOverlayOptionsFrame( *this, FName( TEXT( "LetterBox" ) ) ) )
    {
        FilmOverlayOptions->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddFilmOverlayOptionsMenuStep( *this, FilmOverlayOptions, Steps );
    AddFilmOverlayOptionsFrameNumberTypingSteps( *this, Steps, FName( TEXT( "LetterBox" ) ), 1, TEXT( "3" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TOptional<FVector2D> Ratio = UE::EposSequenceEditor::FilmOverlays::GetLetterboxAspectRatio();
            if( TestTrue( TEXT( "The ratio of the letterbox is given" ), Ratio.IsSet() ) )
            {
                TestEqual( TEXT( "The height of the ratio of the letterbox, 2.35:1 at first, once 3 is typed in the second box of its settings" ), Ratio.GetValue().Y, 3. );
            }
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenFilmOverlayOptionsClickOnCompositionOverlayOfTheMenuOnlyFormPicksItForTheViewportTest, "Odyssey.Epos.SequenceEditor.Driven.FilmOverlayOptions.ClickOnCompositionOverlayOfTheMenuOnlyFormPicksItForTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenFilmOverlayOptionsClickOnCompositionOverlayOfTheMenuOnlyFormPicksItForTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestFilmOverlayOptions> FilmOverlayOptions = MakeShared<FDrivenTestFilmOverlayOptions>();
    FilmOverlayOptions->Open( /* bIsComboButton */ false );

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindWidgetById( FilmOverlayOptions->TestWindow.Window.ToSharedRef(), SFilmOverlayOptions::FSlateDriverId::PrimaryOverlayButton( TEXT( "Overlay" ), FName( TEXT( "Grid2x2" ) ) ) ), TEXT( "The button of the 2x2 grid in the film overlay options shown as a menu" ) );
    }, DrawDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, FilmOverlayOptions, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The composition overlay of the overlay widget once the 2x2 grid is clicked in its options shown as a menu" ), FilmOverlayOptions->Overlay->GetPrimaryFilmOverlay(), FName( TEXT( "Grid2x2" ) ) );
        }

        FilmOverlayOptions->Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
