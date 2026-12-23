// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "camera and animation": in a storyboard of two boards of two shots, the user gives a camera with its animation
// (the drawing plane) to the last shot, opens this shot, and adds a second animation to it.
//
// Modules crossed: EposTracksEditor (tools creating the camera, the camera cut and the animation), EposNamingConvention (folder of the animation asset),
// EposSequence (helpers finding the bindings of a shot, from the shot or from its board), EposTracks (single camera cut section) and EposSequenceEditor
// (spawn register and playback context of the Sequencer, customizations creating the default tracks of the new actors, Blueprint library, the search
// of the attached animations of the commands of the boards).
//
// Links guarded:
// - camera: the camera cut the tools give to the shot resolves, through the Blueprint library and from the opened shot, to the camera the spawn register
//   of the Epos sequence editor spawned in the world;
// - animation actor: the location the tools store relative to the camera, and the attach track they bind to the camera, give once evaluated
//   an actor in front of the view the camera was created at, attached to the spawned camera (what the storyboard viewport reads to find the camera
//   of an animation);
// - commands: the command detaching an animation of a board finds, at the time of the shot inside a board which is not the root one, the animation
//   the tools attached;
// - second animation: an animation created in the opened shot with the tool of the shots is found from the board playing the shot;
// - asset: the animation asset is created by the naming convention next to the sequences the tools of the boards created for the storyboard.
//
// Tests of the kind Assets: the tools are given no animation, like the commands of the editor, so they create a real animation asset through
// the asset tools and the naming convention, next to the sequences of the storyboard, which are real assets too. They are created in the sandbox folder
// of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted at the end of each test.
//
// The camera and its first animation are created from the board playing the shot (FTestIntegrationStoryboard::AddCameraWithAnimation), like the button
// of the section of the shot does; the shot is then opened (focused) in the Sequencer.

#include "AssetRegistry/AssetData.h"
#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Math/Vector.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "UObject/NameTypes.h"

#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tools/EposSequenceTools.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-040, EPOS-BUG-041, EPOS-BUG-042, EPOS-BUG-251: the names the naming convention gives to the cameras and to the animations
//   after the first ones (no name is asserted here);
// - EPOS-BUG-213: the order of the animation bindings of a shot (only their number is asserted);
// - EPOS-BUG-257: the location of a camera created while the Sequencer does not set the defaults of the new tracks (the test Sequencer sets them,
//   like the Epos sequence editor);
// - EPOS-BUG-265: a camera created while the time is outside the section of its shot;
// - EPOS-BUG-266: the scale of the animation actor and the size of the animation asset, which follow the crop preset of the project;
// - EPOS-BUG-274: the frame given to the tool creating an animation, which is not used;
// - EPOS-BUG-292: an actor moved from its camera through the library (the tool saves the settings of the Sequencer);
// - EPOS-BUG-351, EPOS-BUG-360, EPOS-BUG-362: the functions of the libraries called on the wrong focused sequence, or for a shot without camera;
// - EPOS-BUG-428, EPOS-BUG-432: the camera of a camera cut asked while its shot is not under the time (the camera is then not spawned).
// Not tested either:
// - the undo of the creation of a camera or of an animation: no test of the tools undoes them, and the integration storyboard has no proven Undo test;
// - the camera and the animation spawned again from the files of the storyboard (save, unload, reload): the unload of a storyboard holding
//   spawnable actors is not proven;
// - the name of a camera created in a second shot of the storyboard: it depends on the label kept by the template of a camera which is not spawned;
// - a camera and an animation which are not spawnable: the actors of the level created under a board are not proven to work without a window;
// - the view of the viewport driven by the camera of the shot: nothing is rendered, and the viewport of the tests has no widget;
// - the thumbnails of the section of the shot: nothing is rendered (the tests run with -nullrhi).

// Every frame below is a displayed frame of the storyboard, 1000 ticks each.
// The storyboard of the tests (FTestIntegrationStoryboard::BuildHierarchy):
//
//   Root:        [0, 48) Boards[0]                    [48, 96) Boards[1]
//   Boards[0]:   [0, 24) Shots[0]   [24, 48) Shots[1]
//   Boards[1]:   [0, 24) Shots[2]   [24, 48) Shots[3]
//
// The camera is created at the view of the test viewport: location (100, 200, 300), looking along +Y (yaw 90).

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Index, in the shots of the storyboard, of the shot given a camera: the last one, played by the second board over its frames 24 to 48. */
static constexpr int32 IntegrationCameraAndAnimationShotIndex = 3;

/** Index, in the boards of the storyboard, of the board playing the shot given a camera: the second one, which is not the root board. */
static constexpr int32 IntegrationCameraAndAnimationBoardIndex = 1;

/** Error of a test whose storyboard is not built, or whose shot is not given its camera or not opened. */
static const TCHAR* const IntegrationCameraAndAnimationNotOpenedMessage = TEXT( "The storyboard is not built, or its last shot is not given a camera with its animation, or is not opened: the test cannot run" );

/**
 * Build the storyboard of a test in a bare Sequencer, give a spawnable camera with its animation to its last shot with the tool of the boards,
 * then open (focus) this shot, at its first frame.
 *
 * @return  Whether the shot has its camera and is the focused sequence.
 */
static bool
OpenIntegrationCameraAndAnimationShot( FTestIntegrationStoryboard& Storyboard )
{
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        return false;
    }

    if( !Storyboard.AddCameraWithAnimation( IntegrationCameraAndAnimationShotIndex ) || !Storyboard.FocusShot( IntegrationCameraAndAnimationShotIndex ) )
    {
        return false;
    }

    Storyboard.GoToFrame( 0 );

    return true;
}

/** Return the camera spawned in the world of the editor since the storyboard of a test exists, or null if there is not exactly one. */
static ACineCameraActor*
FindIntegrationCameraAndAnimationWorldCamera( const FTestIntegrationStoryboard& Storyboard )
{
    const TArray<ACineCameraActor*> Cameras = Storyboard.WorldScope.GetNewActorsOfClass<ACineCameraActor>();

    return Cameras.Num() == 1 ? Cameras[0] : nullptr;
}

/** Return the section of the single camera cut of a shot, or null if its camera cut track does not hold exactly one section of this class. */
static const UMovieSceneSingleCameraCutSection*
FindIntegrationCameraAndAnimationCameraCut( const UShotSequence& Shot )
{
    const UMovieSceneTrack* CameraCutTrack = Shot.GetMovieScene()->GetCameraCutTrack();
    if( !CameraCutTrack )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& CameraCutSections = CameraCutTrack->GetAllSections();

    return CameraCutSections.Num() == 1 ? Cast<UMovieSceneSingleCameraCutSection>( CameraCutSections[0] ) : nullptr;
}

/**
 * Return the animation actor the helpers of the sequences find spawned in the opened shot of a test,
 * or null if the shot has not exactly one animation binding with exactly one spawned actor.
 *
 * The shot given a camera must be the focused sequence.
 */
static AOdysseyAnimationActor*
FindIntegrationCameraAndAnimationShotAnimationActor( const FTestIntegrationStoryboard& Storyboard )
{
    ISequencer* Sequencer = Storyboard.GetSequencer();
    UShotSequence* Shot = Storyboard.Shots[IntegrationCameraAndAnimationShotIndex];
    const FMovieSceneSequenceID ShotID = Sequencer->GetFocusedTemplateID();

    const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( *Sequencer, Shot, ShotID );
    if( AnimationBindings.Num() != 1 )
    {
        return nullptr;
    }

    const TArray<AOdysseyAnimationActor*> AnimationActors = ShotSequenceHelpers::GetAnimationSpawned( *Sequencer, Shot, ShotID, AnimationBindings[0] );

    return AnimationActors.Num() == 1 ? AnimationActors[0] : nullptr;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Camera
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCameraAndAnimationAssetsCameraCutOfTheOpenedShotShowsTheCameraSpawnedInTheWorldTest, "Odyssey.Epos.Integration.CameraAndAnimation.Assets.CameraCutOfTheOpenedShotShowsTheCameraSpawnedInTheWorld", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCameraAndAnimationAssetsCameraCutOfTheOpenedShotShowsTheCameraSpawnedInTheWorldTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !OpenIntegrationCameraAndAnimationShot( Storyboard ) )
    {
        AddError( IntegrationCameraAndAnimationNotOpenedMessage );
        return true;
    }

    const ACineCameraActor* WorldCamera = FindIntegrationCameraAndAnimationWorldCamera( Storyboard );
    if( !WorldCamera )
    {
        AddError( TEXT( "The world of the editor does not hold exactly 1 new camera while the time is in the shot given a camera: the test cannot run" ) );
        return true;
    }

    const UMovieSceneSingleCameraCutSection* CameraCutSection = FindIntegrationCameraAndAnimationCameraCut( *Storyboard.Shots[IntegrationCameraAndAnimationShotIndex] );

    if( TestNotNull( TEXT( "The shot given a camera by the tool of the boards has a single camera cut track holding 1 camera cut" ), CameraCutSection ) )
    {
        // The library resolves the binding from the focused sequence: the shot, two boards below the storyboard
        const TArray<UObject*> ShownObjects = UEposSequenceEditorBlueprintLibrary::GetBoundObjects( CameraCutSection->GetCameraBindingID() );

        if( TestEqual( TEXT( "The camera cut of the opened shot shows 1 object" ), ShownObjects.Num(), 1 ) )
        {
            TestTrue( TEXT( "The object shown by the camera cut of the opened shot is the camera spawned in the world of the editor" ), ShownObjects[0] == WorldCamera );
        }
    }

    return true;
}

//---
// Animation actor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCameraAndAnimationAssetsAnimationOfTheOpenedShotIsSpawned200UnitsInFrontOfTheViewTest, "Odyssey.Epos.Integration.CameraAndAnimation.Assets.AnimationOfTheOpenedShotIsSpawned200UnitsInFrontOfTheView", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCameraAndAnimationAssetsAnimationOfTheOpenedShotIsSpawned200UnitsInFrontOfTheViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !OpenIntegrationCameraAndAnimationShot( Storyboard ) )
    {
        AddError( IntegrationCameraAndAnimationNotOpenedMessage );
        return true;
    }

    const AOdysseyAnimationActor* AnimationActor = FindIntegrationCameraAndAnimationShotAnimationActor( Storyboard );

    if( TestNotNull( TEXT( "The opened shot has 1 animation binding, with 1 animation actor spawned in the world of the editor" ), AnimationActor ) )
    {
        // The camera is created at the view, (100, 200, 300) looking along +Y; the tool puts the animation 200 units in front of it,
        // and stores this location relative to the camera the animation is attached to: (200, 0, 0)
        TestEqual( TEXT( "The animation actor of the opened shot, once the shot is evaluated, is 200 units in front of the view the camera was created at" ), AnimationActor->GetActorLocation(), FVector( 100., 400., 300. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCameraAndAnimationAssetsAnimationOfTheOpenedShotIsAttachedToTheSpawnedCameraTest, "Odyssey.Epos.Integration.CameraAndAnimation.Assets.AnimationOfTheOpenedShotIsAttachedToTheSpawnedCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCameraAndAnimationAssetsAnimationOfTheOpenedShotIsAttachedToTheSpawnedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !OpenIntegrationCameraAndAnimationShot( Storyboard ) )
    {
        AddError( IntegrationCameraAndAnimationNotOpenedMessage );
        return true;
    }

    const ACineCameraActor* WorldCamera = FindIntegrationCameraAndAnimationWorldCamera( Storyboard );
    if( !WorldCamera )
    {
        AddError( TEXT( "The world of the editor does not hold exactly 1 new camera while the time is in the shot given a camera: the test cannot run" ) );
        return true;
    }

    const AOdysseyAnimationActor* AnimationActor = FindIntegrationCameraAndAnimationShotAnimationActor( Storyboard );

    if( TestNotNull( TEXT( "The opened shot has 1 animation binding, with 1 animation actor spawned in the world of the editor" ), AnimationActor ) )
    {
        // The attach track the tool gives to the animation is bound to the camera of the shot: the storyboard viewport reads this parent
        // to find the camera of an animation
        TestTrue( TEXT( "The animation actor of the opened shot, once the shot is evaluated, is attached to the camera spawned in the world of the editor" ), AnimationActor->GetAttachParentActor() == WorldCamera );
    }

    return true;
}

//---
// Commands
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCameraAndAnimationAssetsBoardFindsTheAttachedAnimationOfTheShotUnderTheTimeTest, "Odyssey.Epos.Integration.CameraAndAnimation.Assets.BoardFindsTheAttachedAnimationOfTheShotUnderTheTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCameraAndAnimationAssetsBoardFindsTheAttachedAnimationOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const TSharedPtr<ISequencer> Sequencer = Storyboard.TestSequencer->Sequencer;

    // The frame 30 of the second board is inside its section [24, 48), which plays the last shot
    if( !Storyboard.FocusBoard( IntegrationCameraAndAnimationBoardIndex ) )
    {
        AddError( TEXT( "The second board of the storyboard is not focused: the test cannot run" ) );
        return true;
    }
    Storyboard.GoToFrame( 30 );
    if( CallBoardGetSelectedOrAllAttachedAnimationBindings( Sequencer ).Num() != 0 )
    {
        AddError( TEXT( "The shot under the time already has an attached animation before its camera is created: the test cannot run" ) );
        return true;
    }

    if( !Storyboard.AddCameraWithAnimation( IntegrationCameraAndAnimationShotIndex ) || !Storyboard.FocusBoard( IntegrationCameraAndAnimationBoardIndex ) )
    {
        AddError( TEXT( "The last shot of the storyboard is not given a camera with its animation, or its board is not focused again: the test cannot run" ) );
        return true;
    }
    Storyboard.GoToFrame( 30 );

    // What the command detaching an animation of a board works on
    const TArray<FGuid> AttachedAnimationBindings = CallBoardGetSelectedOrAllAttachedAnimationBindings( Sequencer );

    TestEqual( TEXT( "The command detaching an animation of the focused board has 1 attached animation to work on once the shot under the time is given a camera with its animation" ), AttachedAnimationBindings.Num(), 1 );

    return true;
}

//---
// Second animation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCameraAndAnimationAssetsAnimationCreatedInTheOpenedShotIsFoundFromItsBoardTest, "Odyssey.Epos.Integration.CameraAndAnimation.Assets.AnimationCreatedInTheOpenedShotIsFoundFromItsBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCameraAndAnimationAssetsAnimationCreatedInTheOpenedShotIsFoundFromItsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !OpenIntegrationCameraAndAnimationShot( Storyboard ) )
    {
        AddError( IntegrationCameraAndAnimationNotOpenedMessage );
        return true;
    }

    ISequencer* Sequencer = Storyboard.GetSequencer();
    UShotSequence* Shot = Storyboard.Shots[IntegrationCameraAndAnimationShotIndex];
    const FMovieSceneSequenceID ShotID = Sequencer->GetFocusedTemplateID();
    const FGuid CameraBinding = ShotSequenceHelpers::GetCameraBinding( *Sequencer, Shot, ShotID );

    // The tool raises an ensure when the camera of the shot is not spawned
    if( !ShotSequenceHelpers::GetCameraSpawned( *Sequencer, Shot, ShotID, CameraBinding ) || ShotSequenceHelpers::GetAnimationBindings( *Sequencer, Shot, ShotID ).Num() != 1 )
    {
        AddError( TEXT( "The camera of the opened shot is not spawned, or the shot has not exactly 1 animation: the test cannot run" ) );
        return true;
    }

    // The tool of the shots works on the focused sequence: the opened shot
    FAnimationArgs AnimationArgs;
    AnimationArgs.mSpawnable = true;
    ShotSequenceTools::CreateAnimation( Sequencer, FrameToTick( 0 ), AnimationArgs );
    Storyboard.Refresh();

    // The user comes back to the board playing the shot: its section shows the animations of the shot
    if( !Storyboard.FocusBoard( IntegrationCameraAndAnimationBoardIndex ) )
    {
        AddError( TEXT( "The board playing the opened shot is not focused again: the test cannot run" ) );
        return true;
    }
    const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( *Sequencer, *Storyboard.ShotSections[IntegrationCameraAndAnimationShotIndex], Sequencer->GetFocusedTemplateID() );

    TestEqual( TEXT( "The section of the shot, which had 1 animation, has 2 animations once an animation is created in the opened shot" ), AnimationBindings.Num(), 2 );

    return true;
}

//---
// Animation asset
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationCameraAndAnimationAssetsAnimationAssetOfTheShotIsCreatedInThePrivateFolderOfTheStoryboardTest, "Odyssey.Epos.Integration.CameraAndAnimation.Assets.AnimationAssetOfTheShotIsCreatedInThePrivateFolderOfTheStoryboard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationCameraAndAnimationAssetsAnimationAssetOfTheShotIsCreatedInThePrivateFolderOfTheStoryboardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }
    if( Storyboard.Sandbox.FindAssets( UOdysseyAnimation::StaticClass() ).Num() != 0 )
    {
        AddError( TEXT( "The sandbox folder already holds an animation asset: the test cannot run" ) );
        return true;
    }

    if( !Storyboard.AddCameraWithAnimation( IntegrationCameraAndAnimationShotIndex ) )
    {
        AddError( TEXT( "The last shot of the storyboard is not given a camera with its animation: the test cannot run" ) );
        return true;
    }

    const TArray<FAssetData> AnimationAssets = Storyboard.Sandbox.FindAssets( UOdysseyAnimation::StaticClass() );

    if( TestEqual( TEXT( "The sandbox folder holds 1 animation asset once a camera with its animation is created in a shot" ), AnimationAssets.Num(), 1 ) )
    {
        // The storyboard has no animation yet: the naming convention puts the first one in the folder of the sequences the storyboard plays,
        // which the tools of the boards created in the folder named after the storyboard asset
        TestEqual( TEXT( "The first animation asset of the storyboard 'IntegrationStoryboard' is created in the folder 'IntegrationStoryboard_Private', next to its boards and shots" ), AnimationAssets[0].PackagePath.ToString(), FString( TEXT( "/Automation/EposSequenceEditorTests/IntegrationStoryboard_Private" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
