// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests driving the camera cut track of a shot in the Sequencer, like
// the user does with the mouse: in the outliner, the lock button of
// its row, its 'Camera' button and the menu of this button; in the
// track area, the context menu of its camera cut.
//
// Unlike the other tests of the Epos tracks editor, these tests need
// an editor which renders: they do nothing with -nullrhi, and are run
// with -RenderOffScreen. Their names start with Driven.
//
// The handlers behind the entries of these menus are tested alone by
// the Core tests of SingleCameraCutTrackEditor and
// SingleCameraCutSection, like the list of the cameras of the context
// menu of a camera cut: the tests here prove what the menu of the
// 'Camera' button shows, and that the entries of both menus reach
// these handlers.
//
// The cameras of these tests always have a binding in the shot before
// a menu is used: the engine pilots the level viewport of the user
// with a camera which gets its binding.

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneTrack.h"
#include "Templates/SharedPointer.h"
#include "Widgets/SWidget.h"

#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "SingleCameraCutTrack/SingleCameraCutTrackEditor.h"
#include "Tests/EposTracksEditorDrivenTestUtils.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A shot of 48 frames with an empty single camera cut track, shown by
 * a driven Sequencer, and actors of the world of the editor with
 * known labels.
 *
 * The world of the editor is kept as it is: on destruction, after
 * the Sequencer is closed, the actors of the test are deselected then
 * destroyed, and the selection of the user is selected again.
 *
 * How to use it: create it with MakeShared, spawn the actors and add
 * the bindings and the camera cut (PossessTestActor(),
 * AddTestSingleCameraCut()), call Driven.Open( Shot ), give it
 * to each latent step, and call Driven.Close() in the last one.
 */
struct FSingleCameraCutDrivenTestScene
{
    FSingleCameraCutDrivenTestScene()
    {
        Shot = Driven.Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 48 ) );
        Track = Cast<UMovieSceneSingleCameraCutTrack>( Shot->GetMovieScene()->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() ) );
    }

    FSingleCameraCutDrivenTestScene( const FSingleCameraCutDrivenTestScene& ) = delete;
    FSingleCameraCutDrivenTestScene& operator=( const FSingleCameraCutDrivenTestScene& ) = delete;

    /** Spawn a cine camera with a label in the world of the editor, or return null if it is not spawned. */
    ACineCameraActor* SpawnCamera( const TCHAR* Label )
    {
        return SpawnTestLabelledCineCamera( Actors, Label );
    }

    /** Spawn an actor without camera, with a label, in the world of the editor, or return null if it is not spawned. */
    AActor* SpawnActorWithoutCamera( const TCHAR* Label )
    {
        AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
        if( Actor )
        {
            Actor->SetActorLabel( Label, /* bMarkDirty */ false );
        }

        return Actor;
    }

    /** Spawns the actors of the test. */
    FTestEditorActors Actors;

    /** Keeps the world of the editor and the selection of the user: it deselects the actors of the test before it destroys them. */
    FTestEditorWorldScope WorldScope;

    /** The Sequencer, its window and the shot: closed first. */
    FDrivenTestSequencer Driven;

    /** The shot shown by the Sequencer. */
    UShotSequence* Shot = nullptr;

    /** The single camera cut track of the shot, null if the shot refuses it. */
    UMovieSceneSingleCameraCutTrack* Track = nullptr;
};

/** Return a widget of the row of the camera cut track of a scene in the outliner, found by its id, or null. */
static TSharedPtr<SWidget>
FindSingleCameraCutRowWidget( const FSingleCameraCutDrivenTestScene& Scene, FName Id )
{
    // The row of the camera cut track: the row of a board track has buttons of its own
    const TSharedPtr<SWidget> CameraCutRow = FindOutlinerRowOfTrack( *Scene.Driven.GetSequencer(), *Scene.Track );

    return CameraCutRow.IsValid() ? FindWidgetById( CameraCutRow.ToSharedRef(), Id ) : nullptr;
}

/**
 * Open the scene of a test on its shot, the whole shot being shown in the track area.
 *
 * @param Test  Test of the scene: it fails if the camera cut track or the Sequencer is not created. The scene is then closed.
 * @return      True if the Sequencer is opened.
 */
static bool
OpenSingleCameraCutScene( FAutomationTestBase& Test, FSingleCameraCutDrivenTestScene& Scene )
{
    if( !Test.TestNotNull( TEXT( "The camera cut track of the shot is created" ), Scene.Track ) || !Test.TestTrue( TEXT( "The Sequencer opens on the shot" ), Scene.Driven.Open( Scene.Shot ) ) )
    {
        Scene.Driven.Close();
        return false;
    }
    Scene.Driven.ShowFrames( -12, 60 );

    return true;
}

/**
 * Click with the right button of the mouse on the camera cut of a scene, in the track area.
 *
 * The widget of a section is created by the engine, without id: the
 * camera cut is the only section of the shot.
 *
 * @param Test  Test doing the click: it fails if the camera cut is not found, or not shown.
 * @return      True if the click is done.
 */
static bool
RightClickOnSingleCameraCut( FAutomationTestBase& Test, const FSingleCameraCutDrivenTestScene& Scene )
{
    const TSharedPtr<SWidget> CutWidget = Scene.Driven.Window.IsValid() ? FindWidgetOfType( Scene.Driven.Window.ToSharedRef(), FName( TEXT( "SSequencerSection" ) ) ) : nullptr;
    FVector2D CutPoint;
    if( !Test.TestTrue( TEXT( "The camera cut is found in the track area" ), CutWidget.IsValid() ) || !Test.TestTrue( TEXT( "The camera cut is shown in the track area" ), GetWidgetPointOnScreen( CutWidget.ToSharedRef(), FVector2f( 0.5f, 0.5f ), CutPoint ) ) )
        return false;

    SimulateClickWith( CutPoint, EKeys::RightMouseButton, MakeNoModifierKeys() );

    return true;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutClickOnLockButtonLocksTheViewportToTheCameraCutsTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.ClickOnLockButtonLocksTheViewportToTheCameraCuts", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutClickOnLockButtonLocksTheViewportToTheCameraCutsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FDrivenTestSequencer> Driven = MakeShared<FDrivenTestSequencer>();
    UShotSequence* Shot = Driven->Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    // Without any camera cut, the lock changes no viewport of the editor
    const UMovieSceneTrack* CameraCutTrack = Shot->GetMovieScene()->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() );
    if( !TestNotNull( TEXT( "The camera cut track of the shot is created" ), CameraCutTrack ) || !TestTrue( TEXT( "The Sequencer opens on the shot" ), Driven->Open( Shot ) ) )
    {
        Driven->Close();
        return false;
    }
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    Driven->GetSequencer()->SetPerspectiveViewportCameraCutEnabled( false );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Driven, CameraCutTrack]()
    {
        // The lock button of the row of the camera cut track: a board track has a lock button of its own
        const TSharedPtr<SWidget> CameraCutRow = FindOutlinerRowOfTrack( *Driven->GetSequencer(), *CameraCutTrack );
        const TSharedPtr<SWidget> LockButton = CameraCutRow.IsValid() ? FindWidgetById( CameraCutRow.ToSharedRef(), FSingleCameraCutTrackEditor::FSlateDriverId::LockButton ) : nullptr;
        if( ClickOnWidget( *this, LockButton, TEXT( "The lock button of the camera cut track" ) ) )
        {
            TestTrue( TEXT( "The Sequencer cuts the perspective viewports to its cameras once the lock button of the camera cut track is clicked" ), Driven->GetSequencer()->IsPerspectiveViewportCameraCutEnabled() );
        }

        Driven->Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutClickOnCheckedLockButtonUnlocksTheViewportTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.ClickOnCheckedLockButtonUnlocksTheViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutClickOnCheckedLockButtonUnlocksTheViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    // Without any camera cut, the lock changes no viewport of the editor
    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    if( !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    // The viewport is locked before the click, so a click which does nothing fails the test.
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    Scene->Driven.GetSequencer()->SetPerspectiveViewportCameraCutEnabled( true );

    // The button is drawn checked once the editor has drawn
    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene]()
    {
        if( ClickOnWidget( *this, FindSingleCameraCutRowWidget( *Scene, FSingleCameraCutTrackEditor::FSlateDriverId::LockButton ), TEXT( "The checked lock button of the camera cut track" ) ) )
        {
            TestFalse( TEXT( "The Sequencer does not cut the perspective viewports to its cameras anymore once the checked lock button of the camera cut track is clicked" ), Scene->Driven.GetSequencer()->IsPerspectiveViewportCameraCutEnabled() );
        }

        Scene->Driven.Close();
    }, DrawDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutAddButtonMenuWithoutBindingStartsWithNewBindingSectionTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.AddButtonMenuWithoutBindingStartsWithNewBindingSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutAddButtonMenuWithoutBindingStartsWithNewBindingSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    if( !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindSingleCameraCutRowWidget( *Scene, FSingleCameraCutTrackEditor::FSlateDriverId::AddButton ), TEXT( "The 'Camera' button of the camera cut track" ) );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The title of a section of a menu is shown in upper case; the cameras of the world follow it
            const TArray<FString> MenuTexts = GetMenuTexts();
            if( TestTrue( TEXT( "The menu of the 'Camera' button of a shot without binding shows texts" ), MenuTexts.Num() > 0 ) )
            {
                TestEqual( TEXT( "The first text of the menu of the 'Camera' button of a shot without binding" ), MenuTexts[0], FString( TEXT( "NEW BINDING" ) ) );
            }
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutAddButtonMenuWithBindingShowsNewBindingEntryThenTheBindingsOfTheShotTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.AddButtonMenuWithBindingShowsNewBindingEntryThenTheBindingsOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutAddButtonMenuWithBindingShowsNewBindingEntryThenTheBindingsOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    // A binding bound to no object
    Scene->Shot->GetMovieScene()->AddPossessable( FString( TEXT( "Epos Driven Binding" ) ), ACineCameraActor::StaticClass() );
    if( !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindSingleCameraCutRowWidget( *Scene, FSingleCameraCutTrackEditor::FSlateDriverId::AddButton ), TEXT( "The 'Camera' button of the camera cut track" ) );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            // The title of a section of a menu is shown in upper case
            const FString MenuTexts = FString::Join( GetMenuTexts(), TEXT( " | " ) );
            TestEqual( TEXT( "The texts of the menu of the 'Camera' button of a shot with one binding" ), MenuTexts, FString( TEXT( "New Binding | EXISTING BINDING | Epos Driven Binding" ) ) );
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutClickOnExistingBindingEntryAddsACameraCutOfThatBindingTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.ClickOnExistingBindingEntryAddsACameraCutOfThatBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutClickOnExistingBindingEntryAddsACameraCutOfThatBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    // Two bindings bound to no object: the clicked one is the second one of the shot, and the first one of the menu
    Scene->Shot->GetMovieScene()->AddPossessable( FString( TEXT( "Epos Driven Other Binding" ) ), ACineCameraActor::StaticClass() );
    const FGuid BindingGuid = Scene->Shot->GetMovieScene()->AddPossessable( FString( TEXT( "Epos Driven Binding" ) ), ACineCameraActor::StaticClass() );
    if( !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindSingleCameraCutRowWidget( *Scene, FSingleCameraCutTrackEditor::FSlateDriverId::AddButton ), TEXT( "The 'Camera' button of the camera cut track" ) );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        Steps->bIsGestureDone = Steps->bIsGestureDone && ClickOnMenuEntry( *this, TEXT( "Epos Driven Binding" ) );
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps, BindingGuid]()
    {
        if( Steps->bIsGestureDone )
        {
            const UMovieSceneSingleCameraCutSection* Cut = GetOnlySingleCameraCut( *Scene->Track );
            if( TestNotNull( TEXT( "The shot has one camera cut once a binding of the menu of the 'Camera' button is clicked" ), Cut ) )
            {
                TestTrue( TEXT( "The camera cut added by a click on a binding of the menu of the 'Camera' button shows the clicked binding" ), Cut->GetCameraBindingID().GetGuid() == BindingGuid );
            }
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutAddButtonMenuListsTheCamerasOfTheWorldTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.AddButtonMenuListsTheCamerasOfTheWorld", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutAddButtonMenuListsTheCamerasOfTheWorldTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    if( !TestNotNull( TEXT( "The camera of the test is spawned" ), Scene->SpawnCamera( TEXT( "Epos Driven Camera" ) ) ) || !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindSingleCameraCutRowWidget( *Scene, FSingleCameraCutTrackEditor::FSlateDriverId::AddButton ), TEXT( "The 'Camera' button of the camera cut track" ) );
    }, DrawDelay ) );

    // The menu is opened, and its list of actors filled, on next ticks
    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The menu of the 'Camera' button shows the label of a camera of the world" ), GetMenuTexts().Contains( FString( TEXT( "Epos Driven Camera" ) ) ) );
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutAddButtonMenuLeavesOutActorsWithoutCameraTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.AddButtonMenuLeavesOutActorsWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutAddButtonMenuLeavesOutActorsWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    // The camera tells that the list of actors of the menu is filled when it is read
    const bool bAreActorsSpawned = Scene->SpawnCamera( TEXT( "Epos Driven Camera" ) ) && Scene->SpawnActorWithoutCamera( TEXT( "Epos Driven Mesh" ) );
    if( !TestTrue( TEXT( "The actors of the test are spawned" ), bAreActorsSpawned ) || !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindSingleCameraCutRowWidget( *Scene, FSingleCameraCutTrackEditor::FSlateDriverId::AddButton ), TEXT( "The 'Camera' button of the camera cut track" ) );
    }, DrawDelay ) );

    // The menu is opened, and its list of actors filled, on next ticks
    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            const TArray<FString> MenuTexts = GetMenuTexts();
            if( TestTrue( TEXT( "The list of actors of the menu of the 'Camera' button is filled: it shows the camera of the test" ), MenuTexts.Contains( FString( TEXT( "Epos Driven Camera" ) ) ) ) )
            {
                TestFalse( TEXT( "The menu of the 'Camera' button shows the label of an actor of the world without camera" ), MenuTexts.Contains( FString( TEXT( "Epos Driven Mesh" ) ) ) );
            }
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutClickOnCameraOfNewBindingMenuAddsACameraCutOfThatCameraTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.ClickOnCameraOfNewBindingMenuAddsACameraCutOfThatCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutClickOnCameraOfNewBindingMenuAddsACameraCutOfThatCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    // Two cameras with a binding in the shot: the clicked one is the second one
    ACineCameraActor* OtherCamera = Scene->SpawnCamera( TEXT( "Epos Driven Other Camera" ) );
    ACineCameraActor* Camera = Scene->SpawnCamera( TEXT( "Epos Driven Camera" ) );
    if( !TestNotNull( TEXT( "The first camera of the test is spawned" ), OtherCamera ) || !TestNotNull( TEXT( "The second camera of the test is spawned" ), Camera ) )
        return false;
    PossessTestActor( *Scene->Shot, *OtherCamera );
    const FGuid CameraGuid = PossessTestActor( *Scene->Shot, *Camera );
    if( !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = ClickOnWidget( *this, FindSingleCameraCutRowWidget( *Scene, FSingleCameraCutTrackEditor::FSlateDriverId::AddButton ), TEXT( "The 'Camera' button of the camera cut track" ) );
    }, DrawDelay ) );

    // The menu is opened on a next tick. In a shot with bindings, the cameras of the world are in a sub-menu
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        Steps->bIsGestureDone = Steps->bIsGestureDone && ClickOnMenuEntry( *this, TEXT( "New Binding" ) );
    }, GestureDelay ) );

    // The sub-menu is opened, and its list of actors filled, on next ticks
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        Steps->bIsGestureDone = Steps->bIsGestureDone && ClickOnMenuEntry( *this, TEXT( "Epos Driven Camera" ) );
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps, CameraGuid]()
    {
        if( Steps->bIsGestureDone )
        {
            const UMovieSceneSingleCameraCutSection* Cut = GetOnlySingleCameraCut( *Scene->Track );
            if( TestNotNull( TEXT( "The shot has one camera cut once a camera of the 'New Binding' menu of the 'Camera' button is clicked" ), Cut ) )
            {
                TestTrue( TEXT( "The camera cut added by a click on a camera of the 'New Binding' menu shows the binding of the clicked camera" ), Cut->GetCameraBindingID().GetGuid() == CameraGuid );
            }
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutClickOnChangeCameraEntryMakesItTheCameraOfTheCutTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.ClickOnChangeCameraEntryMakesItTheCameraOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutClickOnChangeCameraEntryMakesItTheCameraOfTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    ACineCameraActor* CutCamera = Scene->SpawnCamera( TEXT( "Epos Driven Cut Camera" ) );
    // Three cameras with a binding in the shot: the clicked one is neither the first nor the last one
    ACineCameraActor* OtherCamera = Scene->SpawnCamera( TEXT( "Epos Driven Other Camera" ) );
    ACineCameraActor* LastCamera = Scene->SpawnCamera( TEXT( "Epos Driven Last Camera" ) );
    if( !TestNotNull( TEXT( "The camera of the camera cut is spawned" ), CutCamera ) || !TestNotNull( TEXT( "The camera of the clicked entry is spawned" ), OtherCamera ) || !TestNotNull( TEXT( "The last camera of the test is spawned" ), LastCamera ) )
        return false;
    const UMovieSceneSingleCameraCutSection* Cut = AddTestSingleCameraCut( *Scene->Track, PossessTestActor( *Scene->Shot, *CutCamera ) );
    const FGuid OtherCameraGuid = PossessTestActor( *Scene->Shot, *OtherCamera );
    PossessTestActor( *Scene->Shot, *LastCamera );
    if( !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = RightClickOnSingleCameraCut( *this, *Scene );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps]()
    {
        Steps->bIsGestureDone = Steps->bIsGestureDone && ClickOnMenuEntry( *this, TEXT( "Epos Driven Other Camera" ) );
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps, Cut, OtherCameraGuid]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "A camera cut shows the binding of the camera clicked in the 'Change Camera' part of its context menu" ), Cut->GetCameraBindingID().GetGuid() == OtherCameraGuid );
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorDrivenSingleCameraCutClickOnSelectCameraEntrySelectsTheCameraOfTheCutTest, "Odyssey.Epos.TracksEditor.Driven.SingleCameraCut.ClickOnSelectCameraEntrySelectsTheCameraOfTheCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorDrivenSingleCameraCutClickOnSelectCameraEntrySelectsTheCameraOfTheCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    if( SkipIfCannotDriveInterface( *this ) )
        return true;

    // The selection of the user is selected again when the scene is destroyed
    const TSharedRef<FSingleCameraCutDrivenTestScene> Scene = MakeShared<FSingleCameraCutDrivenTestScene>();
    ACineCameraActor* CutCamera = Scene->SpawnCamera( TEXT( "Epos Driven Cut Camera" ) );
    if( !TestNotNull( TEXT( "The camera of the camera cut is spawned" ), CutCamera ) )
        return false;
    AddTestSingleCameraCut( *Scene->Track, PossessTestActor( *Scene->Shot, *CutCamera ) );
    if( !OpenSingleCameraCutScene( *this, *Scene ) )
        return false;
    const TSharedRef<FDrivenTestSteps> Steps = MakeShared<FDrivenTestSteps>();

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps]()
    {
        Steps->bIsGestureDone = RightClickOnSingleCameraCut( *this, *Scene );
    }, DrawDelay ) );

    // The menu is opened on a next tick
    AddCommand( new FDelayedFunctionLatentCommand( [this, Steps, CutCamera]()
    {
        // The right click on the camera cut must not be what selects the camera
        Steps->bIsGestureDone = Steps->bIsGestureDone && TestFalse( TEXT( "The camera of the camera cut is selected before the 'Select' entry is clicked" ), GEditor->GetSelectedActors()->IsSelected( CutCamera ) ) && ClickOnMenuEntry( *this, TEXT( "Select Epos Driven Cut Camera" ) );
    }, GestureDelay ) );

    AddCommand( new FDelayedFunctionLatentCommand( [this, Scene, Steps, CutCamera]()
    {
        if( Steps->bIsGestureDone )
        {
            TestTrue( TEXT( "The camera of a camera cut is selected in the editor once the 'Select' entry of the context menu of the cut is clicked" ), GEditor->GetSelectedActors()->IsSelected( CutCamera ) );
        }

        Scene->Driven.Close();
    }, GestureDelay ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
