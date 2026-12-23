// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the buttons the customizations of the boards and of
// the shots add to the tool bar of the Sequencer
// (FBoardSequenceCustomization::ExtendSequencerToolbar(),
// FShotSequenceCustomization::ExtendSequencerToolbar()) and their
// menus, like the user does with the mouse, and the entries they add
// to the menus of the Sequencer (menu of the actions, context menu of
// an object binding).
//
// The tool bar is the one of a real Sequencer widget, shown in a
// window of the test (see FDrivenTestSequencer). Only the tests of
// the menu of the actions drive the Sequencer of the real editor of
// the Epos sequences (see FDrivenTestStoryboardViewport).
//
// Unlike the other tests of the Epos sequence editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Editor.h"
#include "Engine/StaticMeshActor.h"
#include "Framework/Commands/UICommandInfo.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSequenceID.h"
#include "Templates/SharedPointer.h"
#include "Tracks/MovieScene3DAttachTrack.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Board/BoardSequence.h"
#include "Board/BoardSequenceCustomization.h"
#include "EposSequenceEditorCommands.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerStack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorDrivenTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-059: the tool bar of a BOARD whose shot under the time has several animations (the hidden buttons of the commands
//   still ask whether they can execute, which notifies the user each time): the swap of the buttons is driven on a shot.

// Not tested:
// - a click on an entry opening the settings of the editor (Settings viewer tab of the level editor);
// - the double click on the info bar, which opens the same tab;
// - a click on the entries 'Import...' and 'Export...' of the context menu of an object binding (file dialogs of the system);
// - the button and the menu of the lighttable (they need the Odyssey mode of the level editor, and have no stable tag);
// - the menus of the camera and of the animation options (settings of the module EposTracksEditor);
// - the button creating a camera: its command creates an animation asset next to the root sequence
//   (the command is tested in Tests/Assets/EposSequenceEditorAssets_Customizations_Tests.cpp).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * A driven Sequencer opened on a root shot of 48 frames holding a
 * spawnable camera and one or two spawnable animation actors attached
 * to it, created by the tools of the shots: the customization of the
 * shots is the active one.
 *
 * The animation actors are labelled 'FirstDrawing' and
 * 'SecondDrawing'. Each animation has one layer holding one cell of
 * 10 frames, [0, 9]. The time is on the frame 4, and no actor is
 * selected: the buttons of the tool bar then work on every animation
 * of the shot.
 *
 * The animations are given to the tools: no asset is created. The
 * world of the editor, the settings and the history of the selected
 * actors are given back at the end of the test.
 *
 * How to use it: create it with MakeShared, call Open(), give it to
 * each latent step, and call Driven.Close() in the last one.
 */
struct FDrivenTestSequencerToolbarShot
{
    FDrivenTestSequencerToolbarShot() = default;

    FDrivenTestSequencerToolbarShot( const FDrivenTestSequencerToolbarShot& ) = delete;
    FDrivenTestSequencerToolbarShot& operator=( const FDrivenTestSequencerToolbarShot& ) = delete;

    /**
     * Build the shot and open the Sequencer on it.
     *
     * @param AnimationCount    The number of animation actors of the shot: 1 or 2.
     * @return                  False if the shot is not built as described: the test cannot run.
     */
    bool Open( int32 AnimationCount )
    {
        FirstAnimation = Animations.CreateWithOneCell( 10 );
        SecondAnimation = AnimationCount > 1 ? Animations.CreateWithOneCell( 10 ) : nullptr;
        if( !FirstAnimation || ( AnimationCount > 1 && !SecondAnimation ) )
            return false;

        Shot = Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
        if( !Driven.Open( Shot ) )
            return false;

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs FirstAnimationArgs;
        FirstAnimationArgs.mName = TEXT( "FirstDrawing" );
        FirstAnimationArgs.mAnimation = FirstAnimation;
        FirstAnimationArgs.mSpawnable = true;
        ShotSequenceTools::CreateCameraWithAnimation( Driven.GetSequencer(), CameraArgs, FirstAnimationArgs );
        Driven.TestSequencer->Refresh();

        TArray<FGuid> AnimationBindings = GetAnimationBindings();
        if( AnimationBindings.Num() != 1 )
            return false;
        FirstAnimationBinding = AnimationBindings[0];

        if( AnimationCount > 1 )
        {
            FAnimationArgs SecondAnimationArgs;
            SecondAnimationArgs.mName = TEXT( "SecondDrawing" );
            SecondAnimationArgs.mAnimation = SecondAnimation;
            SecondAnimationArgs.mSpawnable = true;
            ShotSequenceTools::CreateAnimation( Driven.GetSequencer(), FrameToTick( 0 ), SecondAnimationArgs );
            Driven.TestSequencer->Refresh();

            AnimationBindings = GetAnimationBindings();
            AnimationBindings.Remove( FirstAnimationBinding );
            if( AnimationBindings.Num() != 1 )
                return false;
            SecondAnimationBinding = AnimationBindings[0];
        }

        Driven.TestSequencer->GoToFrame( 4 );

        // The tools select the actors they create, and the buttons then only work on the selected animation
        GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

        return IsAnimationAttached( FirstAnimationBinding ) && ( AnimationCount == 1 || IsAnimationAttached( SecondAnimationBinding ) );
    }

    /** Return whether an animation actor of the shot is attached: its binding has an attach track. */
    bool IsAnimationAttached( const FGuid& AnimationBinding ) const
    {
        return Shot->GetMovieScene()->FindTrack<UMovieScene3DAttachTrack>( AnimationBinding ) != nullptr;
    }

    /** Return the number of cells of the layer of an animation of the test. */
    static int32 GetCellCount( UOdysseyAnimation* Animation )
    {
        return Animation->GetLayerStack()->GetCurrentLayer()->GetCells().Num();
    }

private:
    TArray<FGuid> GetAnimationBindings() const
    {
        return ShotSequenceHelpers::GetAnimationBindings( Driven.TestSequencer->GetPlayer(), Shot, MovieSceneSequenceID::Root );
    }

public:
    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSelectionHistory SelectionHistory;

    /** The animations given to the tools: destroyed after the Sequencer is closed. */
    FTestAnimations Animations;

    /** Restores the world of the editor: destroyed after the Sequencer is closed. */
    FTestEditorWorldScope WorldScope;

    /** The current viewport of the editor during the test: the tools read its view to place the camera. */
    FTestLevelViewportClient Viewport;

    /** The Sequencer, its window and the shot: closed first. */
    FDrivenTestSequencer Driven;

    /** The shot shown by the Sequencer. */
    UShotSequence* Shot = nullptr;

    /** The animation of the actor labelled 'FirstDrawing'. */
    UOdysseyAnimation* FirstAnimation = nullptr;

    /** The animation of the actor labelled 'SecondDrawing', null with one animation. */
    UOdysseyAnimation* SecondAnimation = nullptr;

    /** The binding of the animation actor labelled 'FirstDrawing'. */
    FGuid FirstAnimationBinding;

    /** The binding of the animation actor labelled 'SecondDrawing', invalid with one animation. */
    FGuid SecondAnimationBinding;
};

/**
 * A driven Sequencer for the tests of the menu of the settings: the
 * world of the editor gets back its selection, which a board and a
 * shot change each time their time moves, and first when their
 * Sequencer is opened.
 *
 * How to use it: create it with MakeShared, give it to each latent
 * step, open Driven on a sequence of Driven.Sequences, and call
 * Driven.Close() in the last latent step.
 */
struct FDrivenTestSequencerToolbarSettings
{
    /** Restores the world of the editor: destroyed last. */
    FTestEditorWorldScope WorldScope;

    /** The Sequencer and its window: closed first. */
    FDrivenTestSequencer Driven;
};

/**
 * A driven Sequencer for the tests of the info bar of a board: the
 * settings of the Epos sequence editor have their default values (the
 * pattern of the info bar), and the world of the editor gets back its
 * selection, which a board changes each time its time moves.
 *
 * How to use it: create it with MakeShared, give it to each latent
 * step, open Driven on a board of Driven.Sequences, and call
 * Driven.Close() in the last latent step.
 */
struct FDrivenTestSequencerToolbarInfoBar
{
    /** The default pattern of the info bar, of 3 lines joined by " - ". */
    FTestSequenceEditorSettings SequenceEditorSettings;

    /** Restores the world of the editor: destroyed last. */
    FTestEditorWorldScope WorldScope;

    /** The Sequencer and its window: closed first. */
    FDrivenTestSequencer Driven;
};

/**
 * A driven Sequencer for the tests of the context menu of an object
 * binding: the world of the editor gets back its actors, its
 * selection and its modified state at the end of the test.
 *
 * How to use it: create it with MakeShared, give it to each latent
 * step, spawn the actor with Actors, bind it to a sequence of
 * Driven.Sequences, open Driven on it, and call Driven.Close() in the
 * last latent step.
 */
struct FDrivenTestSequencerToolbarBinding
{
    /** Restores the world of the editor: destroyed last. */
    FTestEditorWorldScope WorldScope;

    /** The actors of the level spawned by the test. */
    FTestEditorActors Actors;

    /** The Sequencer and its window: closed first. */
    FDrivenTestSequencer Driven;

    /** The binding of the actor of the test in the opened sequence. */
    FGuid ActorBinding;
};

/** Return the 'Settings' button of the tool bar of a driven Sequencer, which the customizations of the boards and of the shots always show, or null. */
static TSharedPtr<SWidget>
FindSequencerToolbarSettingsButton( const FDrivenTestSequencer& Driven )
{
    return Driven.TestWindow.Window.IsValid() ? FindToolBarComboButtonWithLabel( Driven.TestWindow.Window.ToSharedRef(), TEXT( "Settings" ) ) : nullptr;
}

/** Return the button of a command in the tool bar of a driven Sequencer, or null. */
static TSharedPtr<SWidget>
FindSequencerToolbarButtonOfCommand( const FDrivenTestSequencer& Driven, const TSharedPtr<FUICommandInfo>& Command )
{
    return Driven.TestWindow.Window.IsValid() ? FindToolBarButtonOfCommand( Driven.TestWindow.Window.ToSharedRef(), Command->GetCommandName() ) : nullptr;
}

/** Return the combo button of the tool bar of a driven Sequencer with a label, or null. */
static TSharedPtr<SWidget>
FindSequencerToolbarComboButton( const FDrivenTestSequencer& Driven, const TCHAR* Label )
{
    return Driven.TestWindow.Window.IsValid() ? FindToolBarComboButtonWithLabel( Driven.TestWindow.Window.ToSharedRef(), Label ) : nullptr;
}

/** Return the 'Actions' button of the tool bar of the Sequencer of the real editor, or null. */
static TSharedPtr<SWidget>
FindSequencerToolbarActionsButton( const FDrivenTestStoryboardViewport& Driven )
{
    const TSharedPtr<ISequencer> Sequencer = Driven.GetSequencer();

    return Sequencer.IsValid() ? FindToolBarComboButtonWithLabel( Sequencer->GetSequencerWidget(), TEXT( "Actions" ) ) : nullptr;
}

/** Return whether the tool bar of a driven Sequencer is drawn: its 'Settings' button, which is always shown, can be clicked. */
static bool
IsSequencerToolbarDrawn( const FDrivenTestSequencer& Driven )
{
    return CanClickOnWidget( FindSequencerToolbarSettingsButton( Driven ) );
}

/** Return whether a widget of the tool bar takes place in it: a hidden button keeps its widget, which takes no place. */
static bool
IsSequencerToolbarWidgetShown( const TSharedRef<SWidget>& Widget )
{
    FVector2D WidgetCenter;

    return GetWidgetCenterOnScreen( Widget, WidgetCenter );
}

/**
 * Give the text shown by the info bar of the tool bar of a driven Sequencer.
 *
 * @return  False if the info bar is not found, or not shown.
 */
static bool
GetSequencerToolbarInfoBarText( const FDrivenTestSequencer& Driven, FString& OutText )
{
    const TSharedPtr<SWidget> InfoBar = FindSequencerWidgetById( Driven, FBoardSequenceCustomization::FSlateDriverId::InfoBar );
    const TSharedPtr<SWidget> InfoText = InfoBar.IsValid() ? FindWidgetOfType( InfoBar.ToSharedRef(), FName( TEXT( "STextBlock" ) ) ) : nullptr;
    if( !InfoText.IsValid() || !IsSequencerToolbarWidgetShown( InfoText.ToSharedRef() ) )
        return false;

    OutText = StaticCastSharedPtr<STextBlock>( InfoText )->GetText().ToString();

    return true;
}

/** Return the row of the actor of a test in the outliner of its Sequencer, or null. */
static TSharedPtr<SWidget>
FindSequencerToolbarBindingRow( const FDrivenTestSequencerToolbarBinding& Binding )
{
    const ISequencer* Sequencer = Binding.Driven.GetSequencer();

    return Sequencer ? FindOutlinerRowOfObjectBinding( *Sequencer, Binding.ActorBinding ) : nullptr;
}

/**
 * Click with the right button of the mouse on the row of the actor of
 * a test in the outliner of its Sequencer.
 *
 * @param Test  Test doing the click: it fails if the row is not found, or not shown.
 * @return      True if the click is done.
 */
static bool
RightClickOnSequencerToolbarBindingRow( FAutomationTestBase& Test, const FDrivenTestSequencerToolbarBinding& Binding )
{
    const TSharedPtr<SWidget> Row = FindSequencerToolbarBindingRow( Binding );
    FVector2D RowCenter;
    if( !Test.TestTrue( TEXT( "The row of the bound actor is found in the outliner of the Sequencer" ), Row.IsValid() ) || !Test.TestTrue( TEXT( "The row of the bound actor is shown in the outliner of the Sequencer" ), GetWidgetCenterOnScreen( Row.ToSharedRef(), RowCenter ) ) )
        return false;

    SimulateClickWith( RowCenter, EKeys::RightMouseButton, MakeNoModifierKeys() );

    return true;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

// The steps of these tests wait for a condition, never for a fixed time (see AddDrawWaitStep() and AddGestureWaitStep()):
// the widgets of the test are drawn, a menu is opened, a text changed. A test fails with the name of the awaited condition
// when it does not come.

//---
// Menu of the settings
//---

// The entries of the menu are the ones of EposSequenceToolbarHelpers::MakeSettingsEntries(), tested in
// Tests/Core/EposSequenceEditorCore_Customizations_Tests.cpp: here, only that the button opens this menu.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarClickOnSettingsButtonOfABoardOpensTheMenuOfTheSettingsCommandsTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.ClickOnSettingsButtonOfABoardOpensTheMenuOfTheSettingsCommands", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarClickOnSettingsButtonOfABoardOpensTheMenuOfTheSettingsCommandsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarSettings> Settings = MakeShared<FDrivenTestSequencerToolbarSettings>();
    UBoardSequence* Board = Settings->Driven.Sequences.CreateBoard();
    UShotSequence* Shot = Settings->Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    FTestSequences::AddSection( Board, Shot, 0, 24 );
    Board->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), Settings->Driven.Open( Board ) ) )
    {
        Settings->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the 'Settings' button of the tool bar of the Sequencer of the board can be clicked" ), [Settings]()
    {
        return CanClickOnWidget( FindSequencerToolbarSettingsButton( Settings->Driven ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Settings, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindSequencerToolbarSettingsButton( Settings->Driven ), TEXT( "The 'Settings' button of the tool bar of the Sequencer of the board" ) );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "a menu is opened by the click on the 'Settings' button of the tool bar of the Sequencer of the board" ), []()
    {
        return !GetMenuWindows().IsEmpty();
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Settings, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The menu opened by the 'Settings' button of a board has the entry of the command opening the settings of the sequence editor" ), FindMenuEntryOfCommand( FEposSequenceEditorCommands::Get().OpenSequenceEditorSettings->GetCommandName() ).IsValid() );
        }

        Settings->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarClickOnSettingsButtonOfAShotOpensTheMenuOfTheSettingsCommandsTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.ClickOnSettingsButtonOfAShotOpensTheMenuOfTheSettingsCommands", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarClickOnSettingsButtonOfAShotOpensTheMenuOfTheSettingsCommandsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarSettings> Settings = MakeShared<FDrivenTestSequencerToolbarSettings>();
    UShotSequence* Shot = Settings->Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    if( !TestTrue( TEXT( "The Sequencer opens on the shot" ), Settings->Driven.Open( Shot ) ) )
    {
        Settings->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the 'Settings' button of the tool bar of the Sequencer of the shot can be clicked" ), [Settings]()
    {
        return CanClickOnWidget( FindSequencerToolbarSettingsButton( Settings->Driven ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Settings, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindSequencerToolbarSettingsButton( Settings->Driven ), TEXT( "The 'Settings' button of the tool bar of the Sequencer of the shot" ) );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "a menu is opened by the click on the 'Settings' button of the tool bar of the Sequencer of the shot" ), []()
    {
        return !GetMenuWindows().IsEmpty();
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Settings, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The menu opened by the 'Settings' button of a shot has the entry of the command opening the settings of the sequence editor" ), FindMenuEntryOfCommand( FEposSequenceEditorCommands::Get().OpenSequenceEditorSettings->GetCommandName() ).IsValid() );
        }

        Settings->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---
// Menu of the actions of the Sequencer
//---

// The entry of the customizations is added to the section of the bindings of the menu of the engine, which only
// exists in a Sequencer edited within the level editor: these tests drive the real editor of the Epos sequences,
// and need a level viewport of the type 'Storyboard' (see FDrivenTestStoryboardViewport). The editor of the test
// (FTestSequenceEditorToolkit) gives back the selection of the world of the editor.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarClickOnAdvancedEntryOfTheActionsMenuOfABoardShowsTheFixActorReferencesEntryTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.ClickOnAdvancedEntryOfTheActionsMenuOfABoardShowsTheFixActorReferencesEntry", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarClickOnAdvancedEntryOfTheActionsMenuOfABoardShowsTheFixActorReferencesEntryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewport> Driven = MakeShared<FDrivenTestStoryboardViewport>();
    UBoardSequence* Board = Driven->Sequences.CreateBoard();
    Board->Resize( FramesToTicks( 48 ) );
    FString Failure;
    if( !Driven->Open( Board, Failure ) )
    {
        AddError( Failure );
        Driven->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the 'Actions' button of the tool bar of the Sequencer of the editor opened on the board can be clicked" ), [Driven]()
    {
        return CanClickOnWidget( FindSequencerToolbarActionsButton( *Driven ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindSequencerToolbarActionsButton( *Driven ), TEXT( "The 'Actions' button of the tool bar of the Sequencer of the editor opened on the board" ) );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "the entry 'Advanced' of the menu of the actions of the board can be clicked" ), []()
    {
        return CanClickOnWidget( FindMenuEntry( TEXT( "Advanced" ) ) );
    } );

    // A sub-menu opens by a click on its entry
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Advanced" ) );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "the sub-menu 'Advanced' of the menu of the actions of the board is opened" ), []()
    {
        return GetMenuWindows().Num() == 2;
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The sub-menu 'Advanced' of the menu of the actions of a board has the entry of the command fixing the actor references" ), FindMenuEntryOfCommand( FEposSequenceEditorCommands::Get().FixActorReferences->GetCommandName() ).IsValid() );
        }

        Driven->Close();
    }, NoDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarClickOnAdvancedEntryOfTheActionsMenuOfAShotShowsTheFixActorReferencesEntryTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.ClickOnAdvancedEntryOfTheActionsMenuOfAShotShowsTheFixActorReferencesEntry", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarClickOnAdvancedEntryOfTheActionsMenuOfAShotShowsTheFixActorReferencesEntryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewport> Driven = MakeShared<FDrivenTestStoryboardViewport>();
    UShotSequence* Shot = Driven->Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    FString Failure;
    if( !Driven->Open( Shot, Failure ) )
    {
        AddError( Failure );
        Driven->Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the 'Actions' button of the tool bar of the Sequencer of the editor opened on the shot can be clicked" ), [Driven]()
    {
        return CanClickOnWidget( FindSequencerToolbarActionsButton( *Driven ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindSequencerToolbarActionsButton( *Driven ), TEXT( "The 'Actions' button of the tool bar of the Sequencer of the editor opened on the shot" ) );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "the entry 'Advanced' of the menu of the actions of the shot can be clicked" ), []()
    {
        return CanClickOnWidget( FindMenuEntry( TEXT( "Advanced" ) ) );
    } );

    // A sub-menu opens by a click on its entry
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnMenuEntry( *this, TEXT( "Advanced" ) );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "the sub-menu 'Advanced' of the menu of the actions of the shot is opened" ), []()
    {
        return GetMenuWindows().Num() == 2;
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The sub-menu 'Advanced' of the menu of the actions of a shot has the entry of the command fixing the actor references" ), FindMenuEntryOfCommand( FEposSequenceEditorCommands::Get().FixActorReferences->GetCommandName() ).IsValid() );
        }

        Driven->Close();
    }, NoDelay ) );

    return true;
}

//---
// Info bar of a board
//---

// The content of the text is tested through FBoardSequenceCustomization::FTest::CreateInfoText()
// (Tests/Core/EposSequenceEditorCore_Customizations_Tests.cpp): here, only that the info bar shows it, and follows it.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarInfoBarOfABoardFollowsTheTimeOfTheSequencerTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.InfoBarOfABoardFollowsTheTimeOfTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarInfoBarOfABoardFollowsTheTimeOfTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarInfoBar> InfoBar = MakeShared<FDrivenTestSequencerToolbarInfoBar>();
    UBoardSequence* Board = InfoBar->Driven.Sequences.CreateBoard();
    UShotSequence* Shot = InfoBar->Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    FTestSequences::AddSection( Board, Shot, 0, 24 );
    Board->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), InfoBar->Driven.Open( Board ) ) )
    {
        InfoBar->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the tool bar of the Sequencer of the board is drawn" ), [InfoBar]()
    {
        return IsSequencerToolbarDrawn( InfoBar->Driven );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, InfoBar, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        // Default pattern: the frame in the storyboard, the board and its frame, the sequence under the time, its frame and its first and last frames.
        // Without it, the test would pass with an info bar which already shows the frame 10
        FString InfoText;
        Steps->bIsGestureDone = TestTrue( TEXT( "The info bar of the tool bar of the Sequencer of the board is shown" ), GetSequencerToolbarInfoBarText( InfoBar->Driven, InfoText ) )
                                && TestEqual( TEXT( "The text of the info bar of a board playing a shot over its frames 0 to 23, the time being on the frame 0" ), InfoText, FString( TEXT( "0000 - TestBoard (0000) - TestShot (0000) [0000-0023]" ) ) );
        if( !Steps->bIsGestureDone )
            return;

        InfoBar->Driven.TestSequencer->GoToFrame( 10 );
    }, NoDelay ) );

    // The info bar asks its text again the next time it is drawn
    AddGestureWaitStep( *this, Steps, TEXT( "the text of the info bar of the board changes once the time moved to the frame 10" ), [InfoBar]()
    {
        FString InfoText;

        return GetSequencerToolbarInfoBarText( InfoBar->Driven, InfoText ) && InfoText != TEXT( "0000 - TestBoard (0000) - TestShot (0000) [0000-0023]" );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, InfoBar, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            FString InfoText;
            if( TestTrue( TEXT( "The info bar of the tool bar is still shown once the time moved" ), GetSequencerToolbarInfoBarText( InfoBar->Driven, InfoText ) ) )
            {
                TestEqual( TEXT( "The text of the info bar of the board once the time moved to the frame 10" ), InfoText, FString( TEXT( "0010 - TestBoard (0010) - TestShot (0010) [0000-0023]" ) ) );
            }
        }

        InfoBar->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---
// Buttons detaching an animation
//---

// A button hidden by its action keeps its widget in the tool bar, where it takes no place:
// it is asserted found, then not shown, so that a button which is not found never reads as a hidden one.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarDetachAnimationButtonIsShownWithOneAttachedAnimationTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.DetachAnimationButtonIsShownWithOneAttachedAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarDetachAnimationButtonIsShownWithOneAttachedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarShot> ToolbarShot = MakeShared<FDrivenTestSequencerToolbarShot>();
    if( !TestTrue( TEXT( "The Sequencer opens on a shot holding a camera and 1 attached animation" ), ToolbarShot->Open( 1 ) ) )
    {
        ToolbarShot->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the tool bar of the Sequencer of the shot holding 1 attached animation is drawn" ), [ToolbarShot]()
    {
        return IsSequencerToolbarDrawn( ToolbarShot->Driven );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, ToolbarShot, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SWidget> Button = FindSequencerToolbarButtonOfCommand( ToolbarShot->Driven, FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
            const TSharedPtr<SWidget> MenuButton = FindSequencerToolbarComboButton( ToolbarShot->Driven, TEXT( "Detach Animation" ) );
            if( TestTrue( TEXT( "The button detaching the animation is found in the tool bar of a shot with one attached animation" ), Button.IsValid() ) )
            {
                TestTrue( TEXT( "The button detaching the animation is shown while the shot has one attached animation" ), IsSequencerToolbarWidgetShown( Button.ToSharedRef() ) );
            }
            if( TestTrue( TEXT( "The menu button listing the animations to detach is found in the tool bar of a shot with one attached animation" ), MenuButton.IsValid() ) )
            {
                TestFalse( TEXT( "The menu button listing the animations to detach is shown while the shot has one attached animation" ), IsSequencerToolbarWidgetShown( MenuButton.ToSharedRef() ) );
            }
        }

        ToolbarShot->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarDetachAnimationMenuButtonReplacesTheButtonWhileSeveralAnimationsAreAttachedTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.DetachAnimationMenuButtonReplacesTheButtonWhileSeveralAnimationsAreAttached", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarDetachAnimationMenuButtonReplacesTheButtonWhileSeveralAnimationsAreAttachedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarShot> ToolbarShot = MakeShared<FDrivenTestSequencerToolbarShot>();
    if( !TestTrue( TEXT( "The Sequencer opens on a shot holding a camera and 2 attached animations" ), ToolbarShot->Open( 2 ) ) )
    {
        ToolbarShot->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the tool bar of the Sequencer of the shot holding 2 attached animations is drawn" ), [ToolbarShot]()
    {
        return IsSequencerToolbarDrawn( ToolbarShot->Driven );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, ToolbarShot, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SWidget> Button = FindSequencerToolbarButtonOfCommand( ToolbarShot->Driven, FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
            const TSharedPtr<SWidget> MenuButton = FindSequencerToolbarComboButton( ToolbarShot->Driven, TEXT( "Detach Animation" ) );
            if( TestTrue( TEXT( "The button detaching the animation is found in the tool bar of a shot with two attached animations" ), Button.IsValid() ) )
            {
                TestFalse( TEXT( "The button detaching the animation is shown while the shot has two attached animations and none is selected" ), IsSequencerToolbarWidgetShown( Button.ToSharedRef() ) );
            }
            if( TestTrue( TEXT( "The menu button listing the animations to detach is found in the tool bar of a shot with two attached animations" ), MenuButton.IsValid() ) )
            {
                TestTrue( TEXT( "The menu button listing the animations to detach is shown while the shot has two attached animations and none is selected" ), IsSequencerToolbarWidgetShown( MenuButton.ToSharedRef() ) );
            }
        }

        ToolbarShot->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarClickOnDetachAnimationButtonDetachesTheOnlyAnimationOfTheShotTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.ClickOnDetachAnimationButtonDetachesTheOnlyAnimationOfTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarClickOnDetachAnimationButtonDetachesTheOnlyAnimationOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarShot> ToolbarShot = MakeShared<FDrivenTestSequencerToolbarShot>();
    if( !TestTrue( TEXT( "The Sequencer opens on a shot holding a camera and 1 attached animation" ), ToolbarShot->Open( 1 ) ) )
    {
        ToolbarShot->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the button detaching the animation, in the tool bar of the Sequencer of the shot, can be clicked" ), [ToolbarShot]()
    {
        return CanClickOnWidget( FindSequencerToolbarButtonOfCommand( ToolbarShot->Driven, FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime ) );
    } );

    // The click executes the command at once: nothing to wait for
    AddCommand( new FDelayedFunctionLatentCommand( [this, ToolbarShot, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TSharedPtr<SWidget> Button = FindSequencerToolbarButtonOfCommand( ToolbarShot->Driven, FEposSequenceEditorCommands::Get().DetachAnimationAtCurrentTime );
            if( ClickOnWidget( *this, Button, TEXT( "The button detaching the animation, in the tool bar of the Sequencer of the shot" ) ) )
            {
                TestFalse( TEXT( "The only animation of the shot is attached once the button detaching the animation is clicked" ), ToolbarShot->IsAnimationAttached( ToolbarShot->FirstAnimationBinding ) );
            }
        }

        ToolbarShot->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarClickOnAnAnimationOfTheDetachMenuDetachesThatAnimationTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.ClickOnAnAnimationOfTheDetachMenuDetachesThatAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarClickOnAnAnimationOfTheDetachMenuDetachesThatAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarShot> ToolbarShot = MakeShared<FDrivenTestSequencerToolbarShot>();
    if( !TestTrue( TEXT( "The Sequencer opens on a shot holding a camera and 2 attached animations" ), ToolbarShot->Open( 2 ) ) )
    {
        ToolbarShot->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the menu button listing the animations to detach, in the tool bar of the Sequencer of the shot, can be clicked" ), [ToolbarShot]()
    {
        return CanClickOnWidget( FindSequencerToolbarComboButton( ToolbarShot->Driven, TEXT( "Detach Animation" ) ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, ToolbarShot, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindSequencerToolbarComboButton( ToolbarShot->Driven, TEXT( "Detach Animation" ) ), TEXT( "The menu button listing the animations to detach, in the tool bar of the Sequencer of the shot" ) );
    }, NoDelay ) );

    // The menu has one entry by attached animation, named after its actor
    AddGestureWaitStep( *this, Steps, TEXT( "the entry 'SecondDrawing' of the menu listing the animations to detach can be clicked" ), []()
    {
        return CanClickOnWidget( FindMenuEntry( TEXT( "SecondDrawing" ) ) );
    } );

    // The click executes the action of the entry at once: nothing to wait for
    AddCommand( new FDelayedFunctionLatentCommand( [this, ToolbarShot, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnMenuEntry( *this, TEXT( "SecondDrawing" ) ) )
        {
            TestFalse( TEXT( "The animation 'SecondDrawing' is attached once its entry of the menu detaching an animation is clicked" ), ToolbarShot->IsAnimationAttached( ToolbarShot->SecondAnimationBinding ) );
            TestTrue( TEXT( "The animation 'FirstDrawing' is still attached once the entry of the animation 'SecondDrawing' of the menu detaching an animation is clicked" ), ToolbarShot->IsAnimationAttached( ToolbarShot->FirstAnimationBinding ) );
        }

        ToolbarShot->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---
// Menu creating an animation cut
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarClickOnAnAnimationOfTheAnimationCutMenuCutsThatAnimationTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.ClickOnAnAnimationOfTheAnimationCutMenuCutsThatAnimation", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarClickOnAnAnimationOfTheAnimationCutMenuCutsThatAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarShot> ToolbarShot = MakeShared<FDrivenTestSequencerToolbarShot>();
    if( !TestTrue( TEXT( "The Sequencer opens on a shot holding a camera and 2 animations" ), ToolbarShot->Open( 2 ) ) )
    {
        ToolbarShot->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the menu button listing the animations to cut, in the tool bar of the Sequencer of the shot, can be clicked" ), [ToolbarShot]()
    {
        return CanClickOnWidget( FindSequencerToolbarComboButton( ToolbarShot->Driven, TEXT( "Create Animation Cut" ) ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, ToolbarShot, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindSequencerToolbarComboButton( ToolbarShot->Driven, TEXT( "Create Animation Cut" ) ), TEXT( "The menu button listing the animations to cut, in the tool bar of the Sequencer of the shot" ) );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "the entry 'SecondDrawing' of the menu listing the animations to cut can be clicked" ), []()
    {
        return CanClickOnWidget( FindMenuEntry( TEXT( "SecondDrawing" ) ) );
    } );

    // The click executes the action of the entry at once: nothing to wait for
    AddCommand( new FDelayedFunctionLatentCommand( [this, ToolbarShot, Steps]()
    {
        if( Steps->bIsGestureDone && ClickOnMenuEntry( *this, TEXT( "SecondDrawing" ) ) )
        {
            // The time is on the frame 4, inside the only cell of each animation, [0, 9]: a cut splits the cell
            TestEqual( TEXT( "The number of cells of the animation 'SecondDrawing' once its entry of the menu creating an animation cut is clicked" ), FDrivenTestSequencerToolbarShot::GetCellCount( ToolbarShot->SecondAnimation ), 2 );
            TestEqual( TEXT( "The number of cells of the animation 'FirstDrawing' once the entry of the animation 'SecondDrawing' of the menu creating an animation cut is clicked" ), FDrivenTestSequencerToolbarShot::GetCellCount( ToolbarShot->FirstAnimation ), 1 );
        }

        ToolbarShot->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---
// Context menu of an object binding
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarRightClickOnABindingOfABoardShowsTheImportAndExportEntriesTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.RightClickOnABindingOfABoardShowsTheImportAndExportEntries", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarRightClickOnABindingOfABoardShowsTheImportAndExportEntriesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarBinding> Binding = MakeShared<FDrivenTestSequencerToolbarBinding>();
    UBoardSequence* Board = Binding->Driven.Sequences.CreateBoard();
    Board->Resize( FramesToTicks( 48 ) );
    AStaticMeshActor* MeshActor = Binding->Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor of the level is spawned" ), MeshActor ) )
    {
        return false;
    }
    Binding->ActorBinding = PossessTestActor( *Board, *MeshActor );
    if( !TestTrue( TEXT( "The Sequencer opens on the board" ), Binding->Driven.Open( Board ) ) )
    {
        Binding->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the row of the actor bound to the board, in the outliner of the Sequencer, can be clicked" ), [Binding]()
    {
        return CanClickOnWidget( FindSequencerToolbarBindingRow( *Binding ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Binding, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = RightClickOnSequencerToolbarBindingRow( *this, *Binding );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "a menu is opened by the right click on the row of the actor bound to the board" ), []()
    {
        return !GetMenuWindows().IsEmpty();
    } );

    // The context menu is the one of the engine: the customization adds its section, before the actions of the binding
    AddCommand( new FDelayedFunctionLatentCommand( [this, Binding, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TArray<FString> MenuTexts = GetMenuTexts();
            TestTrue( TEXT( "The context menu of an actor bound to a board shows the entry 'Import...'" ), MenuTexts.Contains( TEXT( "Import..." ) ) );
            TestTrue( TEXT( "The context menu of an actor bound to a board shows the entry 'Export...'" ), MenuTexts.Contains( TEXT( "Export..." ) ) );
        }

        Binding->Driven.Close();
    }, NoDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenSequencerToolbarRightClickOnABindingOfAShotShowsTheImportAndExportEntriesTest, "Odyssey.Epos.SequenceEditor.Driven.SequencerToolbar.RightClickOnABindingOfAShotShowsTheImportAndExportEntries", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenSequencerToolbarRightClickOnABindingOfAShotShowsTheImportAndExportEntriesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencerToolbarBinding> Binding = MakeShared<FDrivenTestSequencerToolbarBinding>();
    UShotSequence* Shot = Binding->Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    AStaticMeshActor* MeshActor = Binding->Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor of the level is spawned" ), MeshActor ) )
    {
        return false;
    }
    Binding->ActorBinding = PossessTestActor( *Shot, *MeshActor );
    if( !TestTrue( TEXT( "The Sequencer opens on the shot" ), Binding->Driven.Open( Shot ) ) )
    {
        Binding->Driven.Close();
        return false;
    }

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the row of the actor bound to the shot, in the outliner of the Sequencer, can be clicked" ), [Binding]()
    {
        return CanClickOnWidget( FindSequencerToolbarBindingRow( *Binding ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Binding, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = RightClickOnSequencerToolbarBindingRow( *this, *Binding );
    }, NoDelay ) );

    AddGestureWaitStep( *this, Steps, TEXT( "a menu is opened by the right click on the row of the actor bound to the shot" ), []()
    {
        return !GetMenuWindows().IsEmpty();
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Binding, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TArray<FString> MenuTexts = GetMenuTexts();
            TestTrue( TEXT( "The context menu of an actor bound to a shot shows the entry 'Import...'" ), MenuTexts.Contains( TEXT( "Import..." ) ) );
            TestTrue( TEXT( "The context menu of an actor bound to a shot shows the entry 'Export...'" ), MenuTexts.Contains( TEXT( "Export..." ) ) );
        }

        Binding->Driven.Close();
    }, NoDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
