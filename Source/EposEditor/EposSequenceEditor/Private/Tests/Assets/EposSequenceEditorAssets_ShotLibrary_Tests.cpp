// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of UShotSequenceEditorBlueprintLibrary::CreateCameraWithAnimation and CreateAnimation (EposSequenceEditorBlueprintLibrary.h).
//
// Tests of the kind Assets: these two functions give no animation to the tools of the shots, which then create a real animation asset
// through the asset tools and the naming convention, next to the root sequence. The root sequence is a real shot asset of the sandbox folder
// of the module (Saved/Automation/Tmp/EposSequenceEditorTests), so that the created assets land in it and are deleted with it.
// The folder is emptied at the start and deleted at the end of each test.
//
// Only the call of the tools through the library is tested: the folder, the size and the frame rate of the created animation asset
// are tested with the tools, in the module EposTracksEditor.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-274: the frame given by CreateAnimation to the tool, which is not used;
// - EPOS-BUG-275: CreateAnimation when the animation asset is not created, or without current level viewport.
// Not tested either:
// - the two functions called without current Sequencer: their guard returns before anything is created, and without it the null Sequencer
//   is dereferenced at once: a removed guard crashes the run, no assertion can show it;
// - the parameter iSpawnable given as false (possessable camera and animation actor attached in the level): this path of the tools has no test
//   in the module EposTracksEditor, and could not be run when these tests were written;
// - the time moved to the start of the shot by CreateAnimation before it calls the tool: the tool moves the time to the start of the shot itself
//   once the animation is created, the two cannot be told apart;
// - CreateAnimation in a shot without camera: the tool raises an ensure (no camera spawned).

#include "CineCameraActor.h"
#include "Containers/Array.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"

#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorAssetTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * An empty shot asset of 48 frames of the folder of the test, opened as the root sequence of a Sequencer.
 *
 * The settings of the tracks editor and of the naming convention have known values, the world of the editor is restored on destruction,
 * and a level viewport client without viewport is the current one: the tools of the cameras spawn their actors at its view.
 */
struct FTestShotLibraryAssetsShot
{
    FTestShotLibraryAssetsShot()
        : Shot( Storyboard.CreateShot( TEXT( "Shot" ), 48 ) )
        , TestSequencer( Shot )
    {
    }

    FTestShotLibraryAssetsShot( const FTestShotLibraryAssetsShot& ) = delete;
    FTestShotLibraryAssetsShot& operator=( const FTestShotLibraryAssetsShot& ) = delete;

    /** Return whether the shot has a camera binding. */
    bool HasCameraBinding() const
    {
        return ShotSequenceHelpers::GetCameraBinding( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root ).IsValid();
    }

    /** Return the number of bindings of animation actors of the shot. */
    int32 GetAnimationBindingCount() const
    {
        return ShotSequenceHelpers::GetAnimationBindings( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root ).Num();
    }

    /** Return the number of animation assets known by the asset registry in the folder of the test, saved or not. */
    int32 GetAnimationAssetCount() const
    {
        return Storyboard.FindAssets( UOdysseyAnimation::StaticClass() ).Num();
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestStoryboardSandbox Storyboard;

    /** The shot asset, root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    FTestSpawningSequencer TestSequencer;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryAssetsCreateCameraWithAnimationCreatesTheCameraTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.Assets.CreateCameraWithAnimationCreatesTheCameraOfTheOpenedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryAssetsCreateCameraWithAnimationCreatesTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryAssetsShot TestShot;
    if( TestShot.HasCameraBinding() || TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num() != 0 )
    {
        AddError( TEXT( "The empty shot of the test already has a camera: the test cannot run" ) );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::CreateCameraWithAnimation( /* iSpawnable */ true );
    TestShot.TestSequencer.Refresh();

    TestTrue( TEXT( "The opened shot, which had no camera, has a camera binding once a camera is created" ), TestShot.HasCameraBinding() );
    TestEqual( TEXT( "The world holds 1 new camera once a camera is created in the opened shot" ), TestShot.WorldScope.GetNewActorsOfClass<ACineCameraActor>().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryAssetsCreateCameraWithAnimationCreatesAnAnimationAssetTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.Assets.CreateCameraWithAnimationCreatesAnAnimationWithItsAsset", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryAssetsCreateCameraWithAnimationCreatesAnAnimationAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryAssetsShot TestShot;
    if( TestShot.GetAnimationBindingCount() != 0 || TestShot.GetAnimationAssetCount() != 0 )
    {
        AddError( TEXT( "The empty shot of the test already has an animation, or the folder of the test already holds an animation asset: the test cannot run" ) );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::CreateCameraWithAnimation( /* iSpawnable */ true );
    TestShot.TestSequencer.Refresh();

    TestEqual( TEXT( "The opened shot, which had no animation, has 1 animation binding once a camera is created with its animation" ), TestShot.GetAnimationBindingCount(), 1 );
    TestEqual( TEXT( "The folder of the test, which held no animation asset, holds 1 once a camera is created with its animation" ), TestShot.GetAnimationAssetCount(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryAssetsCreateAnimationAddsAnAnimationTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.Assets.CreateAnimationAddsAnAnimationWithItsAssetToTheOpenedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryAssetsCreateAnimationAddsAnAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryAssetsShot TestShot;

    // An animation is created in front of the camera of the shot
    UShotSequenceEditorBlueprintLibrary::CreateCameraWithAnimation( /* iSpawnable */ true );
    TestShot.TestSequencer.Refresh();
    if( !TestShot.HasCameraBinding() || TestShot.GetAnimationBindingCount() != 1 || TestShot.GetAnimationAssetCount() != 1 )
    {
        AddError( TEXT( "The camera of the test shot, or its first animation with its asset, is not created: the test cannot run" ) );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::CreateAnimation( /* iSpawnable */ true );
    TestShot.TestSequencer.Refresh();

    TestEqual( TEXT( "The opened shot, which had 1 animation, has 2 animation bindings once an animation is created" ), TestShot.GetAnimationBindingCount(), 2 );
    TestEqual( TEXT( "The folder of the test, which held 1 animation asset, holds 2 once an animation is created" ), TestShot.GetAnimationAssetCount(), 2 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
