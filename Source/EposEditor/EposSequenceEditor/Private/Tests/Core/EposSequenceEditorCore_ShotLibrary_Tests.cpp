// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of UShotSequenceEditorBlueprintLibrary (EposSequenceEditorBlueprintLibrary.h): the Blueprint library of the shots.
//
// The library only finds the current Sequencer, converts its parameters and calls the tools of the module EposTracksEditor
// (ShotSequenceTools, LighttableTools), which have their own tests: only the guard without Sequencer, the conversion of the parameters
// and one call through each function are tested here.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-016: an animation whose binding is a child of a binding which is not a possessable (the animation of the light table tests is a possessable);
// - EPOS-BUG-140: GetLighttableState when a timeline section has no animation;
// - EPOS-BUG-261: StepToNextShot / StepToPreviousShot when the neighbour section plays a board or no sequence, or when two sections start at the same frame;
// - EPOS-BUG-277: CreateAnimationCut on a frame where nothing is cut (first frame of a cell, frame outside the timeline section, unknown binding);
// - EPOS-BUG-319: CreateAnimationCut on an animation whose first cell does not start at the frame 0.
// Not tested either:
// - the functions returning nothing called without Sequencer (StepToNextShot, StepToPreviousShot, CreateCameraWithAnimation, CreateAnimation,
//   ActivateLighttable, DeactivateLighttable, CreateAnimationCut, RenameBinding): their guard returns before anything is done, and without it
//   the null Sequencer is dereferenced at once, in the library or in the tool: a removed guard crashes the run, no assertion can show it;
// - CreateCameraWithAnimation and CreateAnimation: they give no animation to the tools, which then create an animation asset
//   (see Tests/Assets/EposSequenceEditorAssets_ShotLibrary_Tests.cpp);
// - CreateAnimation in a shot without camera: the tool raises an ensure (no camera spawned).
//
// The animation of the light table tests has no cell and is displayed by no actor: nothing is rendered when the state of its light table changes.

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneBindingProxy.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceHelpers.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerCell.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLighttable.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * A root shot of 24 frames played by a Sequencer, holding the bindings of an animation actor, bound to no actor,
 * whose timeline plays over the whole shot an animation of one raster layer without cell.
 *
 * The animation is a transient object, destroyed with the fixture: no asset is created. It has no cell and is displayed by no actor:
 * nothing is rendered when the state of its light table changes.
 */
struct FTestShotLibraryLighttableShot
{
    /**
     * @param bLighttableOn     Whether the light table of the layer of the animation is on when the Sequencer is opened.
     */
    explicit FTestShotLibraryLighttableShot( bool bLighttableOn )
        : bExpectedLighttableOn( bLighttableOn )
    {
        const FString PackageName = FString::Printf( TEXT( "/Temp/EposSequenceEditorTests/ShotLibraryAnimation_%s" ), *FGuid::NewGuid().ToString() );
        UPackage* Package = CreatePackage( *PackageName );
        Package->SetFlags( RF_Transient );

        Animation = NewObject<UOdysseyAnimation>( Package, TEXT( "TestAnimation" ), RF_Public | RF_Standalone | RF_Transient | RF_Transactional );
        Animation->Init( 48, 32, EOdysseyAnimationFormat::BGRA8, 24.f );
        UOdysseyLayerStack* LayerStack = Animation->GetLayerStack();
        Layer = LayerStack->AddLayer( UOdysseyAnimationLayerImageRaster::StaticClass() );
        if( !Layer )
        {
            return;
        }
        LayerStack->SetCurrentLayer( Layer );

        FOdysseyLighttable Lighttable = Layer->GetLighttable();
        Lighttable.bIsActivated = bLighttableOn;
        Layer->SetLighttable( Lighttable );

        Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
        UMovieScene* MovieScene = Shot->GetMovieScene();

        // The timeline track is held by the binding of the component of the animation actor
        AnimationGuid = MovieScene->AddPossessable( FString( TEXT( "Animation" ) ), AOdysseyAnimationActor::StaticClass() );
        const FGuid ComponentGuid = MovieScene->AddPossessable( FString( TEXT( "AnimationComponent" ) ), UOdysseyAnimationComponent::StaticClass() );
        MovieScene->FindPossessable( ComponentGuid )->SetParent( AnimationGuid, MovieScene );

        UMovieSceneTrack* TimelineTrack = MovieScene->AddTrack<UOdysseyAnimationTimelineTrack>( ComponentGuid );
        UOdysseyAnimationTimelineSection* TimelineSection = TimelineTrack ? Cast<UOdysseyAnimationTimelineSection>( TimelineTrack->CreateNewSection() ) : nullptr;
        if( !TimelineSection )
        {
            return;
        }
        TimelineSection->SetRange( FramesToRange( 0, 24 ) );
        TimelineSection->SetAnimation( Animation );
        TimelineTrack->AddSection( *TimelineSection );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );
    }

    ~FTestShotLibraryLighttableShot()
    {
        // The Sequencer is closed before the animation it plays is destroyed
        TestSequencer.Reset();

        Animation->ClearFlags( RF_Public | RF_Standalone );
        Animation->MarkAsGarbage();
    }

    FTestShotLibraryLighttableShot( const FTestShotLibraryLighttableShot& ) = delete;
    FTestShotLibraryLighttableShot& operator=( const FTestShotLibraryLighttableShot& ) = delete;

    /**
     * Return whether the animation has its layer, the shot its timeline section, the Sequencer is opened,
     * and the light table of the layer is still in the asked state once the Sequencer is opened.
     *
     * Without the last check, a test expecting the light table off would pass with a light table which was never on.
     */
    bool IsBuilt() const
    {
        if( !Layer || !TestSequencer.IsValid() || !TestSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        return Layer->GetLighttable().bIsActivated == bExpectedLighttableOn;
    }

    /** Return the message of the error raised when the fixture is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The shot holding an animation with a light table is not built, or its light table is not in the asked state once the Sequencer is opened: the test cannot run" );
    }

    /** Return the binding of the animation actor, as the Blueprint library takes it. */
    FMovieSceneBindingProxy GetAnimationBinding() const
    {
        return FMovieSceneBindingProxy( AnimationGuid, Shot );
    }

    /** Return whether the light table of the layer of the animation is on. */
    bool IsLighttableOn() const
    {
        return Layer->GetLighttable().bIsActivated;
    }

    FTestSequences Sequences;

    /** The animation played by the timeline section of the shot. */
    UOdysseyAnimation* Animation = nullptr;

    /** The only layer of the animation, or null if it is not created. */
    UOdysseyLayer* Layer = nullptr;

    UShotSequence* Shot = nullptr;

    /** The binding of the animation actor. */
    FGuid AnimationGuid;

    /** Whether the light table of the layer was asked on when the fixture was created. */
    bool bExpectedLighttableOn = false;

    /** Declared last: the Sequencer is closed before the sequences are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A root shot of 48 frames played by a Sequencer, holding a spawnable camera and one spawnable animation actor
 * created by ShotSequenceTools::CreateCameraWithAnimation with a given animation (no asset is created).
 *
 * The animation runs at 24 frames per second, like the shot: the frame N of the animation is the frame N of the shot.
 * Its timeline section covers the whole shot: [0, 48). Its layer has one cell of 10 frames: [0, 9].
 * The cell is set before the animation is given to the tool: the timeline section then starts at the first frame of the animation without offset.
 *
 * The tool opens transactions, forgotten when the fixture is destroyed.
 */
struct FTestShotLibraryAnimationCutShot
{
    FTestShotLibraryAnimationCutShot()
    {
        Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        Layer = Animation->GetLayerStack()->GetCurrentLayer();
        if( !Layer || Layer->GetCells().Num() != 1 )
        {
            return;
        }
        Layer->GetCells()[0]->SetExposure( 10 );

        Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        ShotSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), CameraArgs, AnimationArgs );

        const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), Shot, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            AnimationGuid = AnimationBindings[0];
        }
    }

    FTestShotLibraryAnimationCutShot( const FTestShotLibraryAnimationCutShot& ) = delete;
    FTestShotLibraryAnimationCutShot& operator=( const FTestShotLibraryAnimationCutShot& ) = delete;

    /** Return whether the shot has its animation binding, the layer its cell of 10 frames, and the timeline of the animation its cut on the frame 10. */
    bool IsBuilt() const
    {
        if( !TestSequencer.IsValid() || !AnimationGuid.IsValid() )
        {
            return false;
        }

        const TArray<UOdysseyLayerCell*>& Cells = Layer->GetCells();
        if( Cells.Num() != 1 || Cells[0]->GetExposure() != 10 )
        {
            return false;
        }

        // Without the cuts of the timeline section, the tool finds and cuts nothing
        const TArray<FFrameNumber> CutTimes = ShotSequenceHelpers::GetAllAnimationCutTimes( TestSequencer->GetPlayer(), Shot, MovieSceneSequenceID::Root );

        return CutTimes.Contains( FrameToTick( 10 ) );
    }

    /** Return the binding of the animation actor, as the Blueprint library takes it. */
    FMovieSceneBindingProxy GetAnimationBinding() const
    {
        return FMovieSceneBindingProxy( AnimationGuid, Shot );
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;

    /** The only layer of the animation, or null if it is not found. */
    UOdysseyLayer* Layer = nullptr;

    UShotSequence* Shot = nullptr;

    /** The binding of the animation actor of the shot, invalid if it is not created. */
    FGuid AnimationGuid;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// GetRootShotSequence, GetFocusedShotSequence
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetRootShotSequenceIsTheOpenedShotTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetRootShotSequenceIsTheShotOpenedInTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetRootShotSequenceIsTheOpenedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    FTestSpawningSequencer TestSequencer( Shot );

    TestTrue( TEXT( "The root shot is the shot the Sequencer is opened on" ), UShotSequenceEditorBlueprintLibrary::GetRootShotSequence() == Shot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetRootShotSequenceIsNullUnderABoardTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetRootShotSequenceIsNullWhenTheRootSequenceIsABoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetRootShotSequenceIsNullUnderABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    // A shot is focused: the root sequence is still the board
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 1 board is not focused: the test cannot run" ) );
        return true;
    }
    // Without it, the test would pass with a library which does not know the Sequencer of the hierarchy
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().Get() != Hierarchy.GetSequencer() )
    {
        AddError( TEXT( "The current Sequencer of the Epos library is not the Sequencer of the hierarchy of 1 board: the test cannot run" ) );
        return true;
    }

    TestNull( TEXT( "There is no root shot while a shot is focused under a root board" ), UShotSequenceEditorBlueprintLibrary::GetRootShotSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetRootShotSequenceIsNullOnceClosedTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetRootShotSequenceIsNullOnceTheSequencerIsClosed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetRootShotSequenceIsNullOnceClosedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    FTestSpawningSequencer TestSequencer( Shot );

    // Without it, the test would pass with a library which never knows any Sequencer
    if( UShotSequenceEditorBlueprintLibrary::GetRootShotSequence() != Shot )
    {
        AddError( TEXT( "The root shot of the library is not the opened shot before the Sequencer is closed: the test cannot run" ) );
        return true;
    }

    TestSequencer.Close();

    TestNull( TEXT( "There is no root shot once the Sequencer opened on a shot is closed" ), UShotSequenceEditorBlueprintLibrary::GetRootShotSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetFocusedShotSequenceIsTheFocusedShotTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetFocusedShotSequenceIsTheShotFocusedUnderABoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetFocusedShotSequenceIsTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 1 board is not focused: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The focused shot is the leaf shot once its section of the root board is focused" ), UShotSequenceEditorBlueprintLibrary::GetFocusedShotSequence() == Hierarchy.LeafShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetFocusedShotSequenceIsNullOnABoardTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetFocusedShotSequenceIsNullWhenTheFocusedSequenceIsABoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetFocusedShotSequenceIsNullOnABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    // Without it, the test would pass with a library which does not know the Sequencer of the hierarchy
    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().Get() != Hierarchy.GetSequencer() )
    {
        AddError( TEXT( "The current Sequencer of the Epos library is not the Sequencer of the hierarchy of 1 board: the test cannot run" ) );
        return true;
    }

    TestNull( TEXT( "There is no focused shot while the root board, which plays two shots, is the focused sequence" ), UShotSequenceEditorBlueprintLibrary::GetFocusedShotSequence() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetFocusedShotSequenceIsNullOnceClosedTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetFocusedShotSequenceIsNullOnceTheSequencerIsClosed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetFocusedShotSequenceIsNullOnceClosedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    FTestSpawningSequencer TestSequencer( Shot );

    // Without it, the test would pass with a library which never knows any Sequencer
    if( UShotSequenceEditorBlueprintLibrary::GetFocusedShotSequence() != Shot )
    {
        AddError( TEXT( "The focused shot of the library is not the opened shot before the Sequencer is closed: the test cannot run" ) );
        return true;
    }

    TestSequencer.Close();

    TestNull( TEXT( "There is no focused shot once the Sequencer opened on a shot is closed" ), UShotSequenceEditorBlueprintLibrary::GetFocusedShotSequence() );

    return true;
}

//---
// StepToNextShot, StepToPreviousShot
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryStepToNextShotFocusesTheNextShotTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.StepToNextShotFocusesTheShotOfTheNextSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryStepToNextShotFocusesTheNextShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays the leaf shot over [0, 24), then the side shot over [24, 48)
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The leaf shot of the hierarchy of 1 board is not focused: the test cannot run" ) );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::StepToNextShot();

    TestTrue( TEXT( "The side shot, played after the leaf shot, is the focused sequence after a step to the next shot from the leaf shot" ), Hierarchy.GetSequencer()->GetFocusedMovieSceneSequence() == Hierarchy.SideShot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryStepToPreviousShotFocusesThePreviousShotTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.StepToPreviousShotFocusesTheShotOfThePreviousSection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryStepToPreviousShotFocusesThePreviousShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The root board plays the leaf shot over [0, 24), then the side shot over [24, 48)
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.TestSequencer->Focus( *Hierarchy.SideShotSection ) )
    {
        AddError( TEXT( "The side shot of the hierarchy of 1 board is not focused: the test cannot run" ) );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::StepToPreviousShot();

    TestTrue( TEXT( "The leaf shot, played before the side shot, is the focused sequence after a step to the previous shot from the side shot" ), Hierarchy.GetSequencer()->GetFocusedMovieSceneSequence() == Hierarchy.LeafShot );

    return true;
}

//---
// ActivateLighttable, DeactivateLighttable, GetLighttableState
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryActivateLighttableTurnsOnTheLightTableTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.ActivateLighttableTurnsOnTheLightTableOfTheAnimationOfTheBinding", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryActivateLighttableTurnsOnTheLightTableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryLighttableShot TestShot( /* bLighttableOn */ false );
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestShotLibraryLighttableShot::GetNotBuiltMessage() );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::ActivateLighttable( TestShot.GetAnimationBinding() );

    TestTrue( TEXT( "The light table of the animation of the binding, which was off, is on once activated" ), TestShot.IsLighttableOn() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryDeactivateLighttableTurnsOffTheLightTableTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.DeactivateLighttableTurnsOffTheLightTableOfTheAnimationOfTheBinding", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryDeactivateLighttableTurnsOffTheLightTableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryLighttableShot TestShot( /* bLighttableOn */ true );
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestShotLibraryLighttableShot::GetNotBuiltMessage() );
        return true;
    }

    UShotSequenceEditorBlueprintLibrary::DeactivateLighttable( TestShot.GetAnimationBinding() );

    TestFalse( TEXT( "The light table of the animation of the binding, which was on, is off once deactivated" ), TestShot.IsLighttableOn() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetLighttableStateIsOneWhenOnTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetLighttableStateIsOneWhenTheLightTableOfTheAnimationOfTheBindingIsOn", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetLighttableStateIsOneWhenOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryLighttableShot TestShot( /* bLighttableOn */ true );
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestShotLibraryLighttableShot::GetNotBuiltMessage() );
        return true;
    }

    const int32 State = UShotSequenceEditorBlueprintLibrary::GetLighttableState( TestShot.GetAnimationBinding() );

    TestEqual( TEXT( "The state of the binding of an animation whose only light table is on is 1" ), State, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryGetLighttableStateIsMinusOneOnceClosedTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.GetLighttableStateIsMinusOneOnceTheSequencerIsClosed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryGetLighttableStateIsMinusOneOnceClosedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryLighttableShot TestShot( /* bLighttableOn */ true );
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestShotLibraryLighttableShot::GetNotBuiltMessage() );
        return true;
    }
    // Without it, the test would pass with a library which never knows any Sequencer
    if( UShotSequenceEditorBlueprintLibrary::GetLighttableState( TestShot.GetAnimationBinding() ) != 1 )
    {
        AddError( TEXT( "The state of the binding whose light table is on is not 1 before the Sequencer is closed: the test cannot run" ) );
        return true;
    }

    TestShot.TestSequencer->Close();

    const int32 State = UShotSequenceEditorBlueprintLibrary::GetLighttableState( TestShot.GetAnimationBinding() );

    TestEqual( TEXT( "The state of a binding whose light table is on is -1, undetermined, once the Sequencer is closed" ), State, -1 );

    return true;
}

//---
// CreateAnimationCut
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryCreateAnimationCutSplitsTheCellAtTheDisplayedFrameTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.CreateAnimationCutSplitsTheCellAtTheDisplayedFrame", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryCreateAnimationCutSplitsTheCellAtTheDisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestShotLibraryAnimationCutShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( TEXT( "The shot holding a camera and an animation with a cell of 10 frames is not built: the test cannot run" ) );
        return true;
    }

    // The displayed frame 4 (tick 4000 of the shot) is inside the cell [0, 9]; taken as a tick, 4 would be on the first frame of the cell, where nothing is cut
    UShotSequenceEditorBlueprintLibrary::CreateAnimationCut( TestShot.GetAnimationBinding(), 4 );

    const TArray<UOdysseyLayerCell*>& Cells = TestShot.Layer->GetCells();
    if( TestEqual( TEXT( "The layer has 2 cells once its cell of 10 frames is cut on the displayed frame 4" ), Cells.Num(), 2 ) )
    {
        TestEqual( TEXT( "The cell before a cut on the displayed frame 4 lasts the 4 frames before the cut" ), Cells[0]->GetExposure(), 4 );
        TestEqual( TEXT( "The cell after a cut on the displayed frame 4 lasts the 6 frames left" ), Cells[1]->GetExposure(), 6 );
    }

    return true;
}

//---
// RenameBinding
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorShotLibraryRenameBindingGivesTheNewNameToTheBindingTest, "Odyssey.Epos.SequenceEditor.ShotLibrary.RenameBindingGivesTheNewNameToTheBindingOfTheOpenedShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorShotLibraryRenameBindingGivesTheNewNameToTheBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid Binding = MovieScene->AddPossessable( FString( TEXT( "OldName" ) ), AActor::StaticClass() );
    // The tool opens a transaction, forgotten by this fixture
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    UShotSequenceEditorBlueprintLibrary::RenameBinding( FMovieSceneBindingProxy( Binding, Shot ), TEXT( "NewName" ) );

    const FMovieScenePossessable* Possessable = MovieScene->FindPossessable( Binding );
    if( TestNotNull( TEXT( "The renamed binding is still a binding of the shot" ), Possessable ) )
    {
        TestEqual( TEXT( "The binding of the opened shot has the new name" ), Possessable->GetName(), FString( TEXT( "NewName" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
