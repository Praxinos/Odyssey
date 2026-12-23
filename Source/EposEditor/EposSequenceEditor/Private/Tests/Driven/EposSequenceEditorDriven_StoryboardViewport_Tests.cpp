// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the storyboard viewport of the level editor
// (SStoryboardLevelViewport) while the real editor of the Epos
// sequences is opened on a test sequence: its playback controls, its
// actor controls and its tool bar, like the user does with the mouse
// and the keyboard.
//
// The storyboard viewport must exist when a test starts: the tests
// never switch the type of a level viewport (see
// FDrivenTestStoryboardViewport), and fail saying they cannot run
// otherwise.
//
// Unlike the other tests of the Epos sequence editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.
//
// Only what needs the mouse or the keyboard is here. What the widgets
// of the viewport do once they are told (time set while a shot of a
// board is focused, lock to the camera cuts, committed focal length,
// widgets following the display settings) is tested without driving,
// in Tests/Core/EposSequenceEditorCore_ViewportWidget_Tests.cpp, and
// the playback track alone (scrubbing, mouse capture, ends of the
// shown range) in Tests/Core/EposSequenceEditorCore_ViewportGeometry_Tests.cpp.
//
// The steps wait for the widget of their gesture to be drawn and under
// the mouse (see IsWidgetUnderMouseAtItsCenter()), never for a fixed
// time (see AddDrawWaitStep() and AddGestureWaitStep()):
// a test fails with the name of the awaited condition when it does
// not come. The steps typing a text keep a short fixed delay: the
// edition of a box starts, and takes the keys, on the tick after the
// click.

#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Containers/UnrealString.h"
#include "Editor.h"
#include "Framework/Commands/UICommandInfo.h"
#include "ISequencer.h"
#include "Math/Range.h"
#include "Math/UnrealMathUtility.h"
#include "Math/Vector2D.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "Templates/SharedPointer.h"
#include "UObject/NameTypes.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SWidget.h"

#include "EposSequenceEditorCommands.h"
#include "Shot/ShotSequence.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "StoryboardViewport/StoryboardViewportZoomController.h"
#include "Tests/EposSequenceEditorDrivenTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested:
// - a click on an entry of the menu 'Viewport Display Settings' of the tool bar: each one saves the settings of the user;
// - the editor closed while a text is typed in the time box: reported as a suspected defect (the time box then commits without Sequencer);
// - the row of the distance of an animation actor (distance box, fit button, pickers of the actor): it needs a selected animation actor attached
//   to a camera, and a change of the distance of a bound actor saves the settings of the Sequencer (EPOS-BUG-292);
// - the undo of a focal length typed in its box: the transaction of the edition was not always in the history of the editor
//   when the test ran after the tests of the tool bar of the Sequencer (cause not found);
// - the pan, the zoom and the rotation of the scene with a held key, and the scroll bars of the viewport;
// - the notes drawn over the scene, which let the mouse through.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Open the editor of the Epos sequences on a new shot of 48 frames,
 * for a test driving the storyboard viewport.
 *
 * @return  False if the test cannot run: the reason is added to the test as an error, and the fixture is closed.
 */
static bool
OpenStoryboardViewportOnShot( FAutomationTestBase& Test, FDrivenTestStoryboardViewport& Driven )
{
    UShotSequence* Shot = Driven.Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    FString Failure;
    if( !Driven.Open( Shot, Failure ) )
    {
        Test.AddError( Failure );
        Driven.Close();
        return false;
    }

    return true;
}

/** Return the widget of the storyboard viewport of a test with an Id, or null: SStoryboardLevelViewport::FSlateDriverId::<Role>. */
static TSharedPtr<SWidget>
FindStoryboardViewportWidget( const FDrivenTestStoryboardViewport& Driven, FName Id )
{
    return Driven.Viewport.IsValid() ? FindWidgetById( Driven.Viewport.ToSharedRef(), Id ) : nullptr;
}

/** Return the reset button of the tool bar of the storyboard viewport of a test, or null. */
static TSharedPtr<SWidget>
FindStoryboardViewportResetButton( const FDrivenTestStoryboardViewport& Driven )
{
    return Driven.Viewport.IsValid() ? FindToolBarButtonOfCommand( Driven.Viewport.ToSharedRef(), FEposSequenceEditorCommands::Get().StoryboardViewportResetPanZoomRotate->GetCommandName() ) : nullptr;
}

/** Return whether the focused sequence of the Sequencer of the editor shows its first second: what the playback track of the viewport shows. */
static bool
IsStoryboardViewportShowingTheFirstSecond( const FDrivenTestStoryboardViewport& Driven )
{
    const FMovieSceneEditorData& EditorData = Driven.GetSequencer()->GetFocusedMovieSceneSequence()->GetMovieScene()->GetEditorData();

    return EditorData.ViewStart == 0. && EditorData.ViewEnd == 1.;
}

/**
 * Add the latent steps typing a text in a box of the storyboard
 * viewport, like the user does: once the box is drawn, a click on
 * it, which starts the edition of its text with the whole text
 * selected, then the text, then Enter.
 *
 * @param Steps             State shared by the steps of the test: bIsGestureDone is false after these steps if the box did not come, or was not clicked.
 * @param bIsFirstGesture   True if the click on the box is the first gesture of the test: the steps wait for the editor to draw the viewport.
 *                          Otherwise, they wait for the effect of the gesture of the step before them, which shows the box.
 * @param FindBox           Return the box, or null while it does not exist: called on each tick until the box can be clicked, it holds the fixture of the test.
 * @param BoxName           What the box is, for the messages of the test.
 * @param TypedText         The text typed: a whole number (the editor shows the decimal numbers in the language of the host).
 */
static void
AddStoryboardViewportTypingSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, bool bIsFirstGesture, const TFunction<TSharedPtr<SWidget>()>& FindBox, const TCHAR* BoxName, const TCHAR* TypedText )
{
    const FString ConditionName = FString::Printf( TEXT( "%s can be clicked" ), BoxName );
    const TFunction<bool()> CanClickOnBox = [FindBox]()
    {
        return IsWidgetUnderMouseAtItsCenter( FindBox() );
    };
    if( bIsFirstGesture )
    {
        AddDrawWaitStep( Test, Steps, *ConditionName, CanClickOnBox );
    }
    else
    {
        AddGestureWaitStep( Test, Steps, *ConditionName, CanClickOnBox );
    }

    Test.AddCommand( new FDelayedFunctionLatentCommand( [&Test, Steps, FindBox, BoxName]()
    {
        if( !Steps->bIsGestureDone )
            return;

        // The click starts the edition of the text of the box, on the next tick
        Steps->bIsGestureDone = ClickOnWidget( Test, FindBox(), BoxName );
    }, NoDelay ) );

    AddTypingThenEnterSteps( Test, Steps, FString( TypedText ) );
}

/**
 * The storyboard viewport with the editor of the Epos sequences
 * opened on a shot of 48 frames, its view being neither zoomed,
 * turned nor moved: the zoom, the rotation and the pan the user left
 * in the viewport are given back by Close().
 *
 * How to use it: create it with MakeShared, call Open(), give it to
 * each latent step, and call Close() in the last one.
 */
struct FDrivenTestStoryboardViewportView
{
    FDrivenTestStoryboardViewportView() = default;

    ~FDrivenTestStoryboardViewportView()
    {
        Close();
    }

    FDrivenTestStoryboardViewportView( const FDrivenTestStoryboardViewportView& ) = delete;
    FDrivenTestStoryboardViewportView& operator=( const FDrivenTestStoryboardViewportView& ) = delete;

    /** Open the editor: false if the test cannot run, the reason being added to the test as an error. */
    bool Open( FAutomationTestBase& Test )
    {
        if( !OpenStoryboardViewportOnShot( Test, Driven ) )
            return false;

        Client = Driven.Viewport->GetViewportClient();
        PreviousRotation = GetZoomController().GetRotation();
        PreviousZoom = GetZoomController().GetZoom();
        PreviousPan = GetZoomController().GetPan();
        GetZoomController().Reset();

        return true;
    }

    /** Give the view of the user back to the viewport, and close the editor. */
    void Close()
    {
        if( Client.IsValid() )
        {
            // The pan last: the rotation and the zoom move it
            GetZoomController().SetRotation( PreviousRotation );
            GetZoomController().SetZoom( PreviousZoom );
            GetZoomController().SetPan( PreviousPan );
            Client.Reset();
        }

        Driven.Close();
    }

    /** Return the zoom, the rotation and the pan of the viewport: only between Open() and Close(). */
    FStoryboardViewportZoomController& GetZoomController() const
    {
        return Client->GetZoomController();
    }

    FDrivenTestStoryboardViewport Driven;

private:
    /** The client of the storyboard viewport, which holds its view: set from Open() to Close(). */
    TSharedPtr<FStoryboardLevelViewportClient> Client;

    /** The view of the viewport when Open() was called. */
    float PreviousRotation = 0.f;
    float PreviousZoom = 1.f;
    FVector2D PreviousPan = FVector2D::ZeroVector;
};

/**
 * The storyboard viewport with the editor of the Epos sequences
 * opened on a shot of 48 frames, a cine camera of the world of the
 * editor being the only actor selected: the viewport then shows the
 * row of the focal length under the scene, with the button locking
 * the viewport to the camera view.
 *
 * The camera has the test lens (see SetTestCameraLens(): focal
 * length 18 mm, inside a lens from 4 to 1000 mm) and is not bound to
 * the shot. The viewports are not locked to the camera cuts.
 *
 * How to use it: create it with MakeShared, call Open(), give it to
 * each latent step, add the steps selecting the camera with
 * AddStoryboardViewportCameraSelectionSteps(), and call
 * Driven.Close() in the last step.
 */
struct FDrivenTestStoryboardViewportCamera
{
    FDrivenTestStoryboardViewportCamera() = default;

    FDrivenTestStoryboardViewportCamera( const FDrivenTestStoryboardViewportCamera& ) = delete;
    FDrivenTestStoryboardViewportCamera& operator=( const FDrivenTestStoryboardViewportCamera& ) = delete;

    /** Spawn the camera and open the editor: false if the test cannot run, the reason being added to the test as an error. */
    bool Open( FAutomationTestBase& Test )
    {
        // Before the editor is opened: the fixture of the editor destroys the actors created after
        Camera = SpawnTestCineCamera( Actors );
        if( !Camera.IsValid() )
        {
            Test.AddError( TEXT( "The test cannot run: the camera is not spawned in the world of the editor" ) );
            return false;
        }

        if( !OpenStoryboardViewportOnShot( Test, Driven ) )
            return false;

        Driven.GetSequencer()->SetPerspectiveViewportCameraCutEnabled( false );

        return true;
    }

    /**
     * Select the camera only: to call once the viewport is drawn (a
     * selection made right after the editor is opened does not last
     * until then). The viewport shows the row of the focal length on
     * the next tick. The selection of the user is given back by the
     * fixture of the editor.
     */
    void SelectCamera()
    {
        GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );
        GEditor->SelectActor( Camera.Get(), /* bInSelected */ true, /* bNotify */ false, /* bSelectEvenIfHidden */ true );
    }

    /** Destroys the camera: after the editor is closed. */
    FTestEditorActors Actors;

    /** The selected camera. */
    TWeakObjectPtr<ACineCameraActor> Camera;

    /** Closed first. */
    FDrivenTestStoryboardViewport Driven;
};

/**
 * Add the first latent steps of a test on the camera row of the
 * storyboard viewport: once the viewport is drawn, the camera of the
 * test is selected. The row of the focal length, with the lock
 * button, comes on a next tick: the next step waits for its widget
 * with AddGestureWaitStep().
 *
 * @param Steps State shared by the steps of the test: bIsGestureDone is false after these steps if the viewport was not drawn.
 */
static void
AddStoryboardViewportCameraSelectionSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestStoryboardViewportCamera>& CameraViewport, const TSharedRef<FDrivenTestSteps>& Steps )
{
    AddDrawWaitStep( Test, Steps, TEXT( "the storyboard viewport is drawn: its time box can be clicked" ), [CameraViewport]()
    {
        return IsWidgetUnderMouseAtItsCenter( FindStoryboardViewportWidget( CameraViewport->Driven, SStoryboardLevelViewport::FSlateDriverId::TimeBox ) );
    } );

    Test.AddCommand( new FDelayedFunctionLatentCommand( [CameraViewport, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            CameraViewport->SelectCamera();
        }
    }, NoDelay ) );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenStoryboardViewportFrameTypedInTheTimeBoxMovesTheTimeOfTheSequencerTest, "Odyssey.Epos.SequenceEditor.Driven.StoryboardViewport.FrameTypedInTheTimeBoxMovesTheTimeOfTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenStoryboardViewportFrameTypedInTheTimeBoxMovesTheTimeOfTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewport> Driven = MakeShared<FDrivenTestStoryboardViewport>();
    if( !OpenStoryboardViewportOnShot( *this, *Driven ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddStoryboardViewportTypingSteps( *this, Steps, /* bIsFirstGesture */ true, [Driven]() { return FindStoryboardViewportWidget( *Driven, SStoryboardLevelViewport::FSlateDriverId::TimeBox ); }, TEXT( "The time box of the storyboard viewport" ), TEXT( "12" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // 1000 ticks per displayed frame
            TestEqual( TEXT( "The time of the Sequencer, in ticks of the shot, once the frame 12 is typed in the time box of the storyboard viewport" ), Driven->GetSequencer()->GetLocalTime().Time.FrameNumber.Value, 12000 );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenStoryboardViewportZoomTypedInTheZoomBoxSetsTheZoomOfTheViewportTest, "Odyssey.Epos.SequenceEditor.Driven.StoryboardViewport.ZoomTypedInTheZoomBoxSetsTheZoomOfTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenStoryboardViewportZoomTypedInTheZoomBoxSetsTheZoomOfTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewportView> View = MakeShared<FDrivenTestStoryboardViewportView>();
    if( !View->Open( *this ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddStoryboardViewportTypingSteps( *this, Steps, /* bIsFirstGesture */ true, [View]() { return FindStoryboardViewportWidget( View->Driven, SStoryboardLevelViewport::FSlateDriverId::ZoomBox ); }, TEXT( "The zoom box of the tool bar of the storyboard viewport" ), TEXT( "200" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, View, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The box counts in percent
            TestEqual( TEXT( "The zoom of the storyboard viewport once 200 is typed in the zoom box of its tool bar" ), View->GetZoomController().GetZoom(), 2.f );
        }

        View->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenStoryboardViewportRotationTypedInTheRotationBoxSetsTheRotationOfTheViewportTest, "Odyssey.Epos.SequenceEditor.Driven.StoryboardViewport.RotationTypedInTheRotationBoxSetsTheRotationOfTheViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenStoryboardViewportRotationTypedInTheRotationBoxSetsTheRotationOfTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewportView> View = MakeShared<FDrivenTestStoryboardViewportView>();
    if( !View->Open( *this ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddStoryboardViewportTypingSteps( *this, Steps, /* bIsFirstGesture */ true, [View]() { return FindStoryboardViewportWidget( View->Driven, SStoryboardLevelViewport::FSlateDriverId::RotationBox ); }, TEXT( "The rotation box of the tool bar of the storyboard viewport" ), TEXT( "45" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, View, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The rotation of the storyboard viewport, in degrees, once 45 is typed in the rotation box of its tool bar" ), View->GetZoomController().GetRotation(), 45.f );
        }

        View->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenStoryboardViewportClickOnResetButtonOfTheToolBarGivesBackTheViewNeitherZoomedNorTurnedTest, "Odyssey.Epos.SequenceEditor.Driven.StoryboardViewport.ClickOnResetButtonOfTheToolBarGivesBackTheViewNeitherZoomedNorTurned", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenStoryboardViewportClickOnResetButtonOfTheToolBarGivesBackTheViewNeitherZoomedNorTurnedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewportView> View = MakeShared<FDrivenTestStoryboardViewportView>();
    if( !View->Open( *this ) )
        return false;

    View->GetZoomController().SetZoom( 2.f );
    View->GetZoomController().SetRotation( 45.f );

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the reset button of the tool bar of the storyboard viewport can be clicked" ), [View]()
    {
        return CanClickOnWidget( FindStoryboardViewportResetButton( View->Driven ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, View, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = ClickOnWidget( *this, FindStoryboardViewportResetButton( View->Driven ), TEXT( "The reset button of the tool bar of the storyboard viewport" ) );
    }, NoDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, View, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestEqual( TEXT( "The zoom of the storyboard viewport, which was 2, once the reset button of its tool bar is clicked" ), View->GetZoomController().GetZoom(), 1.f );
            TestEqual( TEXT( "The rotation of the storyboard viewport, which was 45 degrees, once the reset button of its tool bar is clicked" ), View->GetZoomController().GetRotation(), 0.f );
        }

        View->Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenStoryboardViewportClickOnThePlaybackTrackMovesTheTimeUnderTheMouseTest, "Odyssey.Epos.SequenceEditor.Driven.StoryboardViewport.ClickOnThePlaybackTrackMovesTheTimeUnderTheMouse", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenStoryboardViewportClickOnThePlaybackTrackMovesTheTimeUnderTheMouseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewport> Driven = MakeShared<FDrivenTestStoryboardViewport>();
    if( !OpenStoryboardViewportOnShot( *this, *Driven ) )
        return false;

    // The playback track shows the first second of the shot: the frames 0 to 24
    Driven->GetSequencer()->SetViewRange( TRange<double>( 0., 1. ), EViewRangeInterpolation::Immediate );

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddDrawWaitStep( *this, Steps, TEXT( "the playback track of the storyboard viewport can be clicked" ), [Driven]()
    {
        return IsWidgetUnderMouseAtItsCenter( FindStoryboardViewportWidget( *Driven, SStoryboardLevelViewport::FSlateDriverId::TransportRange ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        Steps->bIsGestureDone = TestTrue( TEXT( "The playback track still shows the first second of the shot once drawn" ), IsStoryboardViewportShowingTheFirstSecond( *Driven ) )
            && ClickOnWidget( *this, FindStoryboardViewportWidget( *Driven, SStoryboardLevelViewport::FSlateDriverId::TransportRange ), TEXT( "The playback track of the storyboard viewport" ) );
    }, NoDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The middle of the frames 0 to 24. The click is on a whole pixel, which is far less than a frame: the time is rounded to the frame
            TestEqual( TEXT( "The displayed frame of the time of the Sequencer once the middle of the playback track, which shows the frames 0 to 24, is clicked" ), FMath::RoundToInt32( Driven->GetSequencer()->GetLocalTime().Time.AsDecimal() / 1000. ), 12 );
        }

        Driven->Close();
    }, GestureDelay ) );

    return true;
}

//---

// What the lock button does once checked or unchecked is tested without driving (ViewportWidget.LockCameraViewChecked... and
// ...Unchecked... in Tests/Core/EposSequenceEditorCore_ViewportWidget_Tests.cpp): here, only that the button of the row of
// the selected camera is the one which does it.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenStoryboardViewportClickOnCameraLockButtonLocksTheViewportsToTheCameraCutsTest, "Odyssey.Epos.SequenceEditor.Driven.StoryboardViewport.ClickOnCameraLockButtonLocksTheViewportsToTheCameraCuts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenStoryboardViewportClickOnCameraLockButtonLocksTheViewportsToTheCameraCutsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewportCamera> CameraViewport = MakeShared<FDrivenTestStoryboardViewportCamera>();
    if( !CameraViewport->Open( *this ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddStoryboardViewportCameraSelectionSteps( *this, CameraViewport, Steps );

    AddGestureWaitStep( *this, Steps, TEXT( "the button locking the storyboard viewport to the camera view can be clicked once a camera is selected" ), [CameraViewport]()
    {
        return IsWidgetUnderMouseAtItsCenter( FindStoryboardViewportWidget( CameraViewport->Driven, SStoryboardLevelViewport::FSlateDriverId::CameraViewLockCheckBox ) );
    } );

    AddCommand( new FDelayedFunctionLatentCommand( [this, CameraViewport, Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        const TSharedPtr<SWidget> LockButton = FindStoryboardViewportWidget( CameraViewport->Driven, SStoryboardLevelViewport::FSlateDriverId::CameraViewLockCheckBox );
        Steps->bIsGestureDone = ClickOnWidget( *this, LockButton, TEXT( "The button locking the storyboard viewport to the camera view" ) );
    }, NoDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, CameraViewport, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The Sequencer, which did not lock the viewports to the camera cuts, locks them once the lock button of the storyboard viewport is clicked" ), CameraViewport->Driven.GetSequencer()->IsPerspectiveViewportCameraCutEnabled() );
        }

        CameraViewport->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

// A value typed then validated in the box goes through its two handlers: the committed one, which sets the focal length in a
// transaction and tells the Sequencer, then the interactive one. Each alone gives the typed focal length to the camera: this
// test tells that the box of the row of the selected camera is the one of this camera, not which handler did it. The committed
// handler is tested without driving (ViewportWidget.FocalLengthCommittedSetsTheFocalLengthOfTheOnlySelectedCamera in
// Tests/Core/EposSequenceEditorCore_ViewportWidget_Tests.cpp).

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorDrivenStoryboardViewportFocalLengthTypedInItsBoxSetsTheFocalLengthOfTheSelectedCameraTest, "Odyssey.Epos.SequenceEditor.Driven.StoryboardViewport.FocalLengthTypedInItsBoxSetsTheFocalLengthOfTheSelectedCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorDrivenStoryboardViewportFocalLengthTypedInItsBoxSetsTheFocalLengthOfTheSelectedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestStoryboardViewportCamera> CameraViewport = MakeShared<FDrivenTestStoryboardViewportCamera>();
    if( !CameraViewport->Open( *this ) )
        return false;

    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddStoryboardViewportCameraSelectionSteps( *this, CameraViewport, Steps );

    AddStoryboardViewportTypingSteps( *this, Steps, /* bIsFirstGesture */ false, [CameraViewport]() { return FindStoryboardViewportWidget( CameraViewport->Driven, SStoryboardLevelViewport::FSlateDriverId::FocalLengthBox ); }, TEXT( "The focal length box of the storyboard viewport" ), TEXT( "50" ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, CameraViewport, Steps]()
    {
        if( Steps->bIsGestureDone && TestTrue( TEXT( "The selected camera still exists" ), CameraViewport->Camera.IsValid() ) )
        {
            TestEqual( TEXT( "The focal length of the selected camera, which was 18 mm, once 50 is typed in the focal length box of the storyboard viewport" ), CameraViewport->Camera->GetCineCameraComponent()->CurrentFocalLength, 50.f );
        }

        CameraViewport->Driven.Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
