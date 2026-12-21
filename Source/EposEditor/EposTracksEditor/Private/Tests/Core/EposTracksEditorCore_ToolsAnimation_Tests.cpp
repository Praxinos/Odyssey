// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Components/SceneComponent.h"
#include "Containers/Array.h"
#include "Editor.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "LevelEditorViewport.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "Misc/Optional.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieScene3DAttachSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Selection.h"
#include "Tracks/MovieScene3DAttachTrack.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyAnimationTimelineSection.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerStack.h"
#include "ScalingComponent.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposTracksEditorTestAccess_CppOnly.h"
#include "Tests/Access/EposTracksEditorTestAccess_ShotSequenceTools.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Tests of the tools of the animations (Private/Tools/EposSequenceTools_Animation.cpp) and of the tools moving and scaling an actor
// in front of a camera (MoveAndScaleActor, FitActorToCameraView, SetCameraFocalLengthAndScaleActor, without Sequencer).
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-004: the scale of an actor with a safe margin (the margin also multiplies the Z of the scale): only the margin given to the actor is tested;
// - EPOS-BUG-137: several animations deleted by one call (one animation is deleted here);
// - EPOS-BUG-142, EPOS-BUG-143: a binding which resolves to no actor, an animation actor which is not spawned;
// - EPOS-BUG-148: the overloads of BoardSequenceTools taking a time instead of a section, on a nested board
//   (only CanCreateAnimation, which has the guard, is called with a time on a nested board);
// - EPOS-BUG-149, EPOS-BUG-150: the actor selected after a creation (it depends on the history of the selected actors, never emptied);
// - EPOS-BUG-153: an animation created on the location of the camera;
// - EPOS-BUG-213: the order of the animation bindings (each binding is found here by the animation of its actor);
// - EPOS-BUG-040, EPOS-BUG-041, EPOS-BUG-042: the names of the animations beyond the first two of a shot.
// Not tested either:
// - under a board, an animation holding a cell (not tested yet here: it crashed the editor run without rendering before the commit 2c604d41d, EPOS-BUG-343)
//   and a timeline section without animation (EPOS-BUG-193, fixed by the commit cb63ab42c): every animation given to the tools under a board is created without cell;
// - an animation created without camera: the tool raises an ensure, the editor never calls it without CanCreateAnimation;
// - IsAnimationInEditionMode: opening the editor of an animation needs a window, and without any opened editor the answer is false whatever is asked;
// - SetCameraFocalLengthAndScaleActor giving the focal length, scaling an actor on the axis and keeping its scale without scaling:
//   see the tests of the tools of the cameras (EposTracksEditorCore_ToolsCamera_Tests.cpp);
// - the clone of the animations of a shot (ShotSequenceTools::CloneInnerContent and CloneInnerAnimation): it creates assets, see the Assets tests of this category;
// - the search of a free location for an animation asked on the location of the camera (EPOS-BUG-153);
// - the order of the children of one binding given by the search of the sub-bindings (only "the children come before their parent" is tested);
// - the animation asset created by the tools when no animation is given: see the Assets tests of this category.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Location of the view of the test viewport when the cameras of these tests are created: the cameras are created there. */
static const FVector ToolsAnimationCoreViewLocation( 100., 200., 300. );

/** Rotation of the view of the test viewport when the cameras of these tests are created: the cameras look along +Y. */
static const FRotator ToolsAnimationCoreViewRotation( 0., 90., 0. );

/** Return the arguments creating a camera named by the naming convention. */
static FCameraArgs
MakeToolsAnimationCoreCameraArgs( bool bSpawnable )
{
    FCameraArgs CameraArgs;
    CameraArgs.mSpawnable = bSpawnable;

    return CameraArgs;
}

/** Return the arguments creating an animation actor named by the naming convention, displaying an animation of the test. */
static FAnimationArgs
MakeToolsAnimationCoreArgs( UOdysseyAnimation* Animation, bool bSpawnable )
{
    FAnimationArgs AnimationArgs;
    AnimationArgs.mAnimation = Animation;
    AnimationArgs.mSpawnable = bSpawnable;

    return AnimationArgs;
}

/** Create a test shot of 48 frames without any track. */
static UShotSequence*
CreateToolsAnimationCoreShot( FTestSequences& Sequences, ETestSequenceKind Kind )
{
    UShotSequence* Shot = Sequences.CreateShot( Kind );
    Shot->Resize( FramesToTicks( 48 ) );

    return Shot;
}

/**
 * Return the default location of the transform track of a binding of a shot: the location of its actor while the track has no key.
 *
 * @return  The default location, unset if the binding has no transform track with one section whose three location channels have a default value.
 */
static TOptional<FVector>
GetToolsAnimationCoreDefaultLocation( const UShotSequence* Shot, const FGuid& Binding )
{
    const UMovieSceneTrack* TransformTrack = Shot->GetMovieScene()->FindTrack<UMovieScene3DTransformTrack>( Binding );
    if( !TransformTrack )
    {
        return TOptional<FVector>();
    }

    const TArray<UMovieSceneSection*>& TransformSections = TransformTrack->GetAllSections();
    if( TransformSections.Num() != 1 )
    {
        return TOptional<FVector>();
    }

    // The first three double channels of a transform section are the location X, Y and Z
    const TArrayView<FMovieSceneDoubleChannel*> Channels = TransformSections[0]->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();
    if( Channels.Num() < 3 )
    {
        return TOptional<FVector>();
    }

    const TOptional<double> DefaultX = Channels[0]->GetDefault();
    const TOptional<double> DefaultY = Channels[1]->GetDefault();
    const TOptional<double> DefaultZ = Channels[2]->GetDefault();
    if( !DefaultX.IsSet() || !DefaultY.IsSet() || !DefaultZ.IsSet() )
    {
        return TOptional<FVector>();
    }

    return FVector( DefaultX.GetValue(), DefaultY.GetValue(), DefaultZ.GetValue() );
}

/**
 * Spawn a movable actor whose plane faces a camera looking along +X: the up vector of the actor is along +X.
 *
 * @param Actors    The fixture destroying the actor at the end of the test.
 * @param Location  The location of the actor.
 * @param Scale     The scale of the actor.
 * @return          The actor, or null if it is not spawned.
 */
static AStaticMeshActor*
SpawnToolsAnimationCoreFacingActor( FTestEditorActors& Actors, const FVector& Location, const FVector& Scale = FVector::OneVector )
{
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !Actor )
    {
        return nullptr;
    }

    Actor->SetMobility( EComponentMobility::Movable );
    Actor->SetActorLocationAndRotation( Location, FRotator( -90., 0., 0. ) );
    Actor->SetActorScale3D( Scale );

    return Actor;
}

/**
 * Empties the history of the actors selected by the user, which the tools keep for the whole session, and gives it back on destruction.
 *
 * The tools select the actors they create, and the customizations of the Epos sequences, active on the test Sequencer,
 * add each selected actor to this history: without this fixture, a test would leave its actors in the history read by the next tests.
 * The history is a protected static member of the tools of the shots: this fixture reaches it through the test access of the tools.
 * It is only emptied and given back: no test reads it.
 *
 * Declare it before the Sequencer of the test.
 */
class FTestToolsAnimationCoreSelectionHistory
{
public:
    FTestToolsAnimationCoreSelectionHistory()
        : PreviousHistory( ShotSequenceTools::FTest::GetSelectedHistory() )
    {
        ShotSequenceTools::FTest::ResetSelectedHistory();
    }

    ~FTestToolsAnimationCoreSelectionHistory()
    {
        ShotSequenceTools::FTest::GetSelectedHistory() = PreviousHistory;
    }

    FTestToolsAnimationCoreSelectionHistory( const FTestToolsAnimationCoreSelectionHistory& ) = delete;
    FTestToolsAnimationCoreSelectionHistory& operator=( const FTestToolsAnimationCoreSelectionHistory& ) = delete;

private:
    /** The history when the fixture was created. */
    TArray<ShotSequenceTools::FTest::FBindingAndActorClass> PreviousHistory;
};

/**
 * Add to a movie scene a binding which is the child of another binding, like the binding of a component under the binding of its actor.
 *
 * @param MovieScene        The movie scene receiving the binding.
 * @param Name              The name of the new binding.
 * @param ParentBinding     The binding the new one is the child of.
 * @return                  The new binding.
 */
static FGuid
AddToolsAnimationCoreChildBinding( UMovieScene* MovieScene, const TCHAR* Name, const FGuid& ParentBinding )
{
    const FGuid ChildBinding = MovieScene->AddPossessable( Name, USceneComponent::StaticClass() );
    MovieScene->FindPossessable( ChildBinding )->SetParent( ParentBinding, MovieScene );

    return ChildBinding;
}

/**
 * A test shot of 48 frames opened as the root sequence of a Sequencer, holding the camera and the first animation actor the tools create in it.
 *
 * The view of the viewport is at (100, 200, 300) and looks along +Y when the camera is created: the camera is created there,
 * and the first animation actor 200 units in front of it, at (100, 400, 300).
 * Once created, the camera gets the test lens (SetTestCameraLens()): horizontal field of view of 90 degrees, aspect ratio of 1.5,
 * so the animation actors created afterwards do not depend on the camera presets of the project.
 * The first animation displays an animation holding one raster layer and one cell.
 */
struct FTestToolsAnimationCoreShot
{
    /** @param bInSpawnable  Whether the camera and the animation actors are created as spawnables, or as actors of the level possessed by the shot. */
    explicit FTestToolsAnimationCoreShot( bool bInSpawnable )
        : Shot( CreateToolsAnimationCoreShot( Sequences, ETestSequenceKind::Transient ) )
        , Viewport( ToolsAnimationCoreViewLocation, ToolsAnimationCoreViewRotation )
        , TestSequencer( Shot )
        , bSpawnable( bInSpawnable )
        , FirstAnimation( Animations.Create() )
        , Camera( nullptr )
    {
        if( !FirstAnimation )
        {
            return;
        }

        ShotSequenceTools::CreateCameraWithAnimation( GetSequencer(), MakeToolsAnimationCoreCameraArgs( bSpawnable ), MakeToolsAnimationCoreArgs( FirstAnimation, bSpawnable ) );

        CameraBinding = ShotSequenceHelpers::GetCameraBinding( GetPlayer(), Shot, MovieSceneSequenceID::Root );
        Camera = ShotSequenceHelpers::GetCameraSpawned( GetPlayer(), Shot, MovieSceneSequenceID::Root, CameraBinding );
        if( Camera )
        {
            SetTestCameraLens( Camera->GetCineCameraComponent() );
        }

        FirstAnimationBinding = FindBinding( FirstAnimation );
    }

    FTestToolsAnimationCoreShot( const FTestToolsAnimationCoreShot& ) = delete;
    FTestToolsAnimationCoreShot& operator=( const FTestToolsAnimationCoreShot& ) = delete;

    /** Return the message of the error raised when the camera or the first animation of the shot is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The camera of the test shot, or its first animation actor, is not created or not bound: the test cannot run" );
    }

    /** Return true if the camera and the first animation actor are created and bound in the shot. */
    bool IsValid() const
    {
        return Camera && FirstAnimation && FirstAnimationBinding.IsValid();
    }

    /** Return the Sequencer playing the shot. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the Sequencer as the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer.GetPlayer();
    }

    /** Return the bindings of the animation actors of the shot. */
    TArray<FGuid> GetAnimationBindings() const
    {
        return ShotSequenceHelpers::GetAnimationBindings( GetPlayer(), Shot, MovieSceneSequenceID::Root );
    }

    /** Return the actor bound to an animation binding of the shot, or null if the binding has not exactly one actor. */
    AOdysseyAnimationActor* GetActor( const FGuid& Binding ) const
    {
        const TArray<AOdysseyAnimationActor*> AnimationActors = ShotSequenceHelpers::GetAnimationSpawned( GetPlayer(), Shot, MovieSceneSequenceID::Root, Binding );

        return AnimationActors.Num() == 1 ? AnimationActors[0] : nullptr;
    }

    /** Return the binding of the animation actor of the shot displaying an animation, or an invalid binding if there is none. */
    FGuid FindBinding( const UOdysseyAnimation* Animation ) const
    {
        const TArray<FGuid> AnimationBindings = GetAnimationBindings();
        for( const FGuid& Binding : AnimationBindings )
        {
            AOdysseyAnimationActor* AnimationActor = GetActor( Binding );
            if( AnimationActor && AnimationActor->GetAnimationComponent()->GetAnimation() == Animation )
            {
                return Binding;
            }
        }

        return FGuid();
    }

    /**
     * Create an animation actor in the shot with ShotSequenceTools::CreateAnimation, at the first frame.
     *
     * @param AnimationArgs     The arguments given to the tool; they must give the animation to display.
     * @return                  The binding of the created animation actor, or an invalid binding if it is not created.
     */
    FGuid CreateAnimation( const FAnimationArgs& AnimationArgs )
    {
        // Without animation, the tool would create an animation asset
        if( !AnimationArgs.mAnimation.IsValid() )
        {
            return FGuid();
        }

        ShotSequenceTools::CreateAnimation( GetSequencer(), FrameToTick( 0 ), AnimationArgs );
        TestSequencer.Refresh();

        return FindBinding( AnimationArgs.mAnimation.Get() );
    }

    /** Return the sections of the timeline of an animation binding of the shot. */
    TArray<TWeakObjectPtr<UOdysseyAnimationTimelineSection>> GetTimelineSections( const FGuid& Binding ) const
    {
        return ShotSequenceHelpers::FindTimelineTrackAndSections( GetPlayer(), Shot, MovieSceneSequenceID::Root, Binding ).mSections;
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;

    /** The shot, root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestToolsAnimationCoreSelectionHistory SelectionHistory;
    FTestSpawningSequencer TestSequencer;

    /** Whether the camera and the animation actors are created as spawnables. */
    bool bSpawnable;

    /** The animation displayed by the first animation actor. */
    UOdysseyAnimation* FirstAnimation;

    /** The camera of the shot, with the test lens; null if it is not created. */
    ACineCameraActor* Camera;

    /** The binding of the camera. */
    FGuid CameraBinding;

    /** The binding of the first animation actor, created with the camera. */
    FGuid FirstAnimationBinding;
};

/**
 * A test board opened as the root sequence of a Sequencer, whose only section plays, over the frames 0 to 48, a shot of 48 frames
 * holding the spawnable camera and the first spawnable animation actor the tools create in it.
 *
 * The animations of the animation actors have no cell: it was the only kind allowed under a board before the commit 2c604d41d (see FTestSpawningSequencer).
 */
struct FTestToolsAnimationCoreBoard
{
    FTestToolsAnimationCoreBoard()
        : Board( Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset ) )
        , Shot( CreateToolsAnimationCoreShot( Sequences, ETestSequenceKind::InMemoryAsset ) )
        , ShotSection( FTestSequences::AddSection( Board, Shot, 0, 48 ) )
        , Viewport( ToolsAnimationCoreViewLocation, ToolsAnimationCoreViewRotation )
        , TestSequencer( Board )
        , FirstAnimation( Animations.CreateWithoutCell() )
    {
        if( !ShotSection || !FirstAnimation )
        {
            return;
        }

        BoardSequenceTools::CreateCameraWithAnimation( GetSequencer(), *ShotSection, FrameToTick( 0 ), MakeToolsAnimationCoreCameraArgs( true ), MakeToolsAnimationCoreArgs( FirstAnimation, true ) );
        TestSequencer.Refresh();

        FirstAnimationBinding = FindBinding( FirstAnimation );
    }

    FTestToolsAnimationCoreBoard( const FTestToolsAnimationCoreBoard& ) = delete;
    FTestToolsAnimationCoreBoard& operator=( const FTestToolsAnimationCoreBoard& ) = delete;

    /** Return the message of the error raised when the section of the shot or its first animation is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The section of the shot of the test board, or the first animation actor of the shot, is not created or not bound: the test cannot run" );
    }

    /** Return true if the section of the shot is created and the first animation actor is bound in the shot. */
    bool IsValid() const
    {
        return ShotSection && FirstAnimation && FirstAnimationBinding.IsValid();
    }

    /** Return the Sequencer playing the board. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the Sequencer as the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return TestSequencer.GetPlayer();
    }

    /** Return the bindings of the animation actors of the shot of the section. */
    TArray<FGuid> GetAnimationBindings() const
    {
        return BoardSequenceHelpers::GetAnimationBindings( GetPlayer(), *ShotSection, MovieSceneSequenceID::Root );
    }

    /** Return the actor spawned for an animation binding of the shot of the section, or null if the binding has not exactly one actor. */
    AOdysseyAnimationActor* GetActor( const FGuid& Binding ) const
    {
        const TArray<AOdysseyAnimationActor*> AnimationActors = BoardSequenceHelpers::GetAnimationSpawned( GetPlayer(), *ShotSection, MovieSceneSequenceID::Root, Binding );

        return AnimationActors.Num() == 1 ? AnimationActors[0] : nullptr;
    }

    /** Return the binding of the animation actor of the shot displaying an animation, or an invalid binding if there is none. */
    FGuid FindBinding( const UOdysseyAnimation* Animation ) const
    {
        const TArray<FGuid> AnimationBindings = GetAnimationBindings();
        for( const FGuid& Binding : AnimationBindings )
        {
            AOdysseyAnimationActor* AnimationActor = GetActor( Binding );
            if( AnimationActor && AnimationActor->GetAnimationComponent()->GetAnimation() == Animation )
            {
                return Binding;
            }
        }

        return FGuid();
    }

    /**
     * Create a spawnable animation actor, displaying a new animation without cell, in the shot of the section
     * with BoardSequenceTools::CreateAnimation, at a frame of the board.
     *
     * @param Frame     The displayed frame of the board given to the tool.
     * @return          The binding of the created animation actor, or an invalid binding if it is not created.
     */
    FGuid CreateAnimation( int32 Frame )
    {
        UOdysseyAnimation* Animation = Animations.CreateWithoutCell();
        if( !Animation )
        {
            return FGuid();
        }

        BoardSequenceTools::CreateAnimation( GetSequencer(), *ShotSection, FrameToTick( Frame ), MakeToolsAnimationCoreArgs( Animation, true ) );
        TestSequencer.Refresh();

        return FindBinding( Animation );
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;

    /** The board, root sequence of the Sequencer. */
    UBoardSequence* Board;

    /** The shot played by the section of the board. */
    UShotSequence* Shot;

    /** The section of the board playing the shot over the frames 0 to 48; null if it is not created. */
    UMovieSceneSubSection* ShotSection;

    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestToolsAnimationCoreSelectionHistory SelectionHistory;
    FTestSpawningSequencer TestSequencer;

    /** The animation, without cell, displayed by the first animation actor. */
    UOdysseyAnimation* FirstAnimation;

    /** The binding of the first animation actor, created with the camera. */
    FGuid FirstAnimationBinding;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// CanCreateAnimation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationShotCannotCreateWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.ShotCanCreateAnimationIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationShotCannotCreateWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = CreateToolsAnimationCoreShot( Sequences, ETestSequenceKind::Transient );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Shot );

    const bool bCanCreate = ShotSequenceTools::CanCreateAnimation( TestSequencer.Sequencer.Get(), FrameToTick( 0 ) );

    TestFalse( TEXT( "An animation cannot be created in a shot without camera" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationShotCanCreateWithCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.ShotCanCreateAnimationIsTrueWithCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationShotCanCreateWithCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ true );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const bool bCanCreate = ShotSequenceTools::CanCreateAnimation( TestShot.GetSequencer(), FrameToTick( 0 ) );

    TestTrue( TEXT( "An animation can be created in a shot holding a camera" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCanCreateOnShotWithCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCanCreateAnimationIsTrueOnFrameOfShotWithCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCanCreateOnShotWithCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }

    // Frame 10 is in the section of the shot, which covers the frames 0 to 48 of the board
    const bool bCanCreate = BoardSequenceTools::CanCreateAnimation( TestBoard.GetSequencer(), FrameToTick( 10 ) );

    TestTrue( TEXT( "An animation can be created on a frame of the board played by a shot holding a camera" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCannotCreateOnShotWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCanCreateAnimationIsFalseOnFrameOfShotWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCannotCreateOnShotWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = CreateToolsAnimationCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    FTestSequences::AddSection( Board, Shot, 0, 48 );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( Board );

    const bool bCanCreate = BoardSequenceTools::CanCreateAnimation( TestSequencer.Sequencer.Get(), FrameToTick( 10 ) );

    TestFalse( TEXT( "An animation cannot be created on a frame of the board played by a shot without camera" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCannotCreateOnFrameWithoutSectionTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCanCreateAnimationIsFalseOnFrameWithoutSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCannotCreateOnFrameWithoutSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }

    // Frame 60 is after the only section of the board, which covers the frames 0 to 48
    const bool bCanCreate = BoardSequenceTools::CanCreateAnimation( TestBoard.GetSequencer(), FrameToTick( 60 ) );

    TestFalse( TEXT( "An animation cannot be created on a frame of the board without section" ), bCanCreate );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCannotCreateOnFrameOfBoardTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCanCreateAnimationIsFalseOnFrameOfNestedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCannotCreateOnFrameOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* NestedBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* NestedShot = CreateToolsAnimationCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    FTestSequences::AddSection( RootBoard, NestedBoard, 0, 48 );
    FTestSequences::AddSection( NestedBoard, NestedShot, 0, 48 );
    FTestEditorWorldScope WorldScope;
    FTestSpawningSequencer TestSequencer( RootBoard );

    const bool bCanCreate = BoardSequenceTools::CanCreateAnimation( TestSequencer.Sequencer.Get(), FrameToTick( 10 ) );

    TestFalse( TEXT( "An animation cannot be created on a frame of the board played by another board" ), bCanCreate );

    return true;
}

//---
// CreateAnimation: the actor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFirstAnimationIsInFrontOfTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.AnimationCreatedWithCameraIsPlaced200UnitsInFrontOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFirstAnimationIsInFrontOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const AOdysseyAnimationActor* FirstActor = TestShot.GetActor( TestShot.FirstAnimationBinding );

    // The camera is at (100, 200, 300) and looks along +Y
    if( TestNotNull( TEXT( "The animation actor created with the camera is bound in the shot" ), FirstActor ) )
    {
        TestEqual( TEXT( "The animation actor created with the camera is 200 units in front of the camera" ), FirstActor->GetActorLocation(), FVector( 100., 400., 300. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateAddsABindingTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationAddsAnAnimationBindingToTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateAddsABindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    if( !TestEqual( TEXT( "The shot has 1 animation binding before the creation" ), TestShot.GetAnimationBindings().Num(), 1 ) )
    {
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    TestTrue( TEXT( "An actor displaying the given animation is bound in the shot" ), SecondBinding.IsValid() );
    TestEqual( TEXT( "The shot has 2 animation bindings once an animation is created" ), TestShot.GetAnimationBindings().Num(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateMovesTheActorOffAnExistingOneTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationPlacesTheActorCloserToTheCameraThanTheOneAlreadyInFrontOfIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateMovesTheActorOffAnExistingOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    // The first animation actor is 200 units in front of the camera, at (100, 400, 300):
    // the new one is moved 0.01 unit towards the camera, which is at (100, 200, 300)
    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        TestEqual( TEXT( "The created animation actor is 0.01 unit closer to the camera than the first animation actor" ), SecondActor->GetActorLocation(), FVector( 100., 399.99, 300. ), 0.001f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateScalesTheActorToTheCameraViewTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationScalesTheActorToTheViewOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateScalesTheActorToTheCameraViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    // Field of view of 90 degrees and aspect ratio of 1.5: at 200 units, the view is 2 * 200 wide and 400 / 1.5 high.
    // The settings of the test give no safe margin and a relative scaling of 100 percent
    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        TestEqual( TEXT( "The scale of the created animation actor is the size of the view of the camera at 200 units" ), SecondActor->GetActorScale3D(), FVector( 400., 266.6667, 1. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateAppliesTheRelativeScalingTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationAppliesTheRelativeScalingOfTheSettings", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateAppliesTheRelativeScalingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    TestShot.TracksEditorSettings.Settings->AnimationActorSettings.RelativeScaling = FVector2D( 50., 80. );

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    // The view of the camera at 200 units is 400 wide and 266.6667 high: 50 percent of the width, 80 percent of the height
    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        TestEqual( TEXT( "The scale of the created animation actor is the size of the view of the camera multiplied by the relative scaling of the settings" ), SecondActor->GetActorScale3D(), FVector( 200., 213.3333, 1. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateGivesTheMarginOfTheSettingsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationGivesTheSafeMarginOfTheSettingsToTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateGivesTheMarginOfTheSettingsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    TestShot.TracksEditorSettings.Settings->AnimationActorSettings.SafeMargin = 10.f;

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        const UScalingComponent* ScalingComponent = SecondActor->FindComponentByClass<UScalingComponent>();
        if( TestNotNull( TEXT( "The created animation actor has a scaling component" ), ScalingComponent ) )
        {
            TestEqual( TEXT( "The safe margin of the created animation actor is the one of the settings" ), ScalingComponent->GetSafeMargin(), 10.f );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateGivesTheMarginOfTheArgumentsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationGivesTheSafeMarginOfTheArgumentsToTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateGivesTheMarginOfTheArgumentsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    TestShot.TracksEditorSettings.Settings->AnimationActorSettings.SafeMargin = 10.f;
    FAnimationArgs AnimationArgs = MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false );
    AnimationArgs.mMargin = 25.f;

    const FGuid SecondBinding = TestShot.CreateAnimation( AnimationArgs );

    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        const UScalingComponent* ScalingComponent = SecondActor->FindComponentByClass<UScalingComponent>();
        if( TestNotNull( TEXT( "The created animation actor has a scaling component" ), ScalingComponent ) )
        {
            TestEqual( TEXT( "The safe margin of the created animation actor is the one of the arguments, not the one of the settings" ), ScalingComponent->GetSafeMargin(), 25.f );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateTurnsThePlaneToTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationTurnsThePlaneOfTheActorToTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateTurnsThePlaneToTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    // The camera, at y = 200, looks along +Y at the actor, near y = 400, and the up vector of an animation actor is the normal of its plane:
    // the plane faces the camera when its normal is along -Y, towards the camera
    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        TestEqual( TEXT( "The normal of the plane of the created animation actor points to the camera" ), SecondActor->GetActorUpVector(), FVector( 0., -1., 0. ), 0.001f );
    }

    return true;
}

//---
// CreateAnimation: the names
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateLabelsTheActorByTheNamingConventionTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationLabelsTheActorByTheNamingConvention", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateLabelsTheActorByTheNamingConventionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    // Pattern "ta_{animation-index}", first index 2, by steps of 3, on 2 digits: the first animation of the shot is "ta_02"
    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        TestEqual( TEXT( "The label of the second animation actor of the shot follows the pattern of the naming convention" ), SecondActor->GetActorLabel(), FString( TEXT( "ta_05" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateLabelsTheActorByTheArgumentsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationLabelsTheActorWithTheNameOfTheArguments", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateLabelsTheActorByTheArgumentsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    FAnimationArgs AnimationArgs = MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false );
    AnimationArgs.mName = TEXT( "GivenAnimationName" );

    const FGuid SecondBinding = TestShot.CreateAnimation( AnimationArgs );

    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        TestEqual( TEXT( "The label of the created animation actor is the name given in the arguments" ), SecondActor->GetActorLabel(), FString( TEXT( "GivenAnimationName" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateNamesTheBindingLikeTheActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationNamesTheBindingLikeTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateNamesTheBindingLikeTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    FAnimationArgs AnimationArgs = MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false );
    AnimationArgs.mName = TEXT( "GivenAnimationName" );

    const FGuid SecondBinding = TestShot.CreateAnimation( AnimationArgs );

    const FMovieScenePossessable* Possessable = TestShot.Shot->GetMovieScene()->FindPossessable( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor has a binding in the shot" ), Possessable ) )
    {
        TestEqual( TEXT( "The name of the binding of the created animation actor is the label of the actor" ), Possessable->GetName(), FString( TEXT( "GivenAnimationName" ) ) );
    }

    return true;
}

//---
// CreateAnimation: the attachment to the camera
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreatePossessableParentsTheActorToTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationParentsAPossessedActorToTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreatePossessableParentsTheActorToTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    const AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The created animation actor is bound in the shot" ), SecondActor ) )
    {
        TestTrue( TEXT( "The animation actor created as an actor of the level is attached to the camera" ), SecondActor->GetAttachParentActor() == TestShot.Camera );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreatePossessableAddsNoAttachTrackTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationAddsNoAttachTrackToAPossessedActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreatePossessableAddsNoAttachTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    if( TestTrue( TEXT( "The created animation actor is bound in the shot" ), SecondBinding.IsValid() ) )
    {
        TestNull( TEXT( "The binding of an animation actor created as an actor of the level has no attach track" ), TestShot.Shot->GetMovieScene()->FindTrack<UMovieScene3DAttachTrack>( SecondBinding ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateSpawnableAttachesToTheCameraBindingTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationAttachesASpawnableActorToTheBindingOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateSpawnableAttachesToTheCameraBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ true );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), true ) );
    if( !TestTrue( TEXT( "The created spawnable animation actor is bound in the shot" ), SecondBinding.IsValid() ) )
    {
        return true;
    }

    const ShotSequenceHelpers::FFindOrCreateAnimationAttachResult AttachResult = ShotSequenceHelpers::FindAnimationAttachTrackAndSections( TestShot.GetPlayer(), TestShot.Shot, MovieSceneSequenceID::Root, SecondBinding );
    if( TestEqual( TEXT( "The binding of the spawnable animation actor has an attach track with 1 section" ), AttachResult.mSections.Num(), 1 )
        && TestTrue( TEXT( "The section of the attach track is an attach section" ), AttachResult.mSections[0].IsValid() ) )
    {
        TestTrue( TEXT( "The attach section of the spawnable animation actor attaches it to the binding of the camera" ), AttachResult.mSections[0]->GetConstraintBindingID().GetGuid() == TestShot.CameraBinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateSpawnableAttachesOverTheWholeTimeTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationAttachesASpawnableActorOverTheWholeTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateSpawnableAttachesOverTheWholeTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ true );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), true ) );
    if( !TestTrue( TEXT( "The created spawnable animation actor is bound in the shot" ), SecondBinding.IsValid() ) )
    {
        return true;
    }

    const ShotSequenceHelpers::FFindOrCreateAnimationAttachResult AttachResult = ShotSequenceHelpers::FindAnimationAttachTrackAndSections( TestShot.GetPlayer(), TestShot.Shot, MovieSceneSequenceID::Root, SecondBinding );
    if( TestEqual( TEXT( "The binding of the spawnable animation actor has an attach track with 1 section" ), AttachResult.mSections.Num(), 1 )
        && TestTrue( TEXT( "The section of the attach track is an attach section" ), AttachResult.mSections[0].IsValid() ) )
    {
        TestTrue( TEXT( "The attach section of the spawnable animation actor has no start and no end" ), AttachResult.mSections[0]->GetRange() == TRange<FFrameNumber>::All() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSpawnableLocationIsRelativeToTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SpawnableAnimationCreatedWithCameraStoresItsLocationRelativeToTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSpawnableLocationIsRelativeToTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ true );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const TOptional<FVector> DefaultLocation = GetToolsAnimationCoreDefaultLocation( TestShot.Shot, TestShot.FirstAnimationBinding );

    // The actor is attached to the camera by its attach track, 200 units in front of it: along the X axis of the camera
    if( TestTrue( TEXT( "The transform track of the spawnable animation actor has a default location" ), DefaultLocation.IsSet() ) )
    {
        TestEqual( TEXT( "The default location of the transform track of the spawnable animation actor is its location relative to the camera" ), DefaultLocation.GetValue(), FVector( 200., 0., 0. ), 0.01f );
    }

    return true;
}

//---
// CreateAnimation: the timeline
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateTimelinePlaysTheGivenAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationAddsATimelineSectionPlayingTheGivenAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateTimelinePlaysTheGivenAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    UOdysseyAnimation* SecondAnimation = TestShot.Animations.Create();

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( SecondAnimation, false ) );

    const TArray<TWeakObjectPtr<UOdysseyAnimationTimelineSection>> TimelineSections = TestShot.GetTimelineSections( SecondBinding );
    if( TestEqual( TEXT( "The created animation actor has a timeline with 1 section" ), TimelineSections.Num(), 1 )
        && TestTrue( TEXT( "The section of the timeline is a timeline section" ), TimelineSections[0].IsValid() ) )
    {
        TestTrue( TEXT( "The timeline section of the created animation actor plays the animation given to the tool" ), TimelineSections[0]->GetAnimation() == SecondAnimation );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateTimelineCoversThePlaybackRangeTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationGivesThePlaybackRangeOfTheShotToTheTimelineSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateTimelineCoversThePlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    // The shot plays the frames 0 to 48
    const TArray<TWeakObjectPtr<UOdysseyAnimationTimelineSection>> TimelineSections = TestShot.GetTimelineSections( SecondBinding );
    if( TestEqual( TEXT( "The created animation actor has a timeline with 1 section" ), TimelineSections.Num(), 1 )
        && TestTrue( TEXT( "The section of the timeline is a timeline section" ), TimelineSections[0].IsValid() ) )
    {
        TestTrue( TEXT( "The timeline section of the created animation actor covers the frames 0 to 48 of the shot" ), TimelineSections[0]->GetRange() == FramesToRange( 0, 48 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateTimelineHoldsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationMakesTheTimelineSectionHoldOutsideTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateTimelineHoldsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );

    // A new timeline section loops by default
    const TArray<TWeakObjectPtr<UOdysseyAnimationTimelineSection>> TimelineSections = TestShot.GetTimelineSections( SecondBinding );
    if( TestEqual( TEXT( "The created animation actor has a timeline with 1 section" ), TimelineSections.Num(), 1 )
        && TestTrue( TEXT( "The section of the timeline is a timeline section" ), TimelineSections[0].IsValid() ) )
    {
        TestTrue( TEXT( "The timeline section of the created animation actor holds the first image before the animation" ), TimelineSections[0]->GetPreBehaviour() == EOdysseyAnimationPlayerPostBehaviour::Hold );
        TestTrue( TEXT( "The timeline section of the created animation actor holds the last image after the animation" ), TimelineSections[0]->GetPostBehaviour() == EOdysseyAnimationPlayerPostBehaviour::Hold );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCreateMakesTheLayersHoldTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CreateAnimationMakesTheLayersOfTheAnimationHoldTheirLastImage", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCreateMakesTheLayersHoldTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    UOdysseyAnimation* SecondAnimation = TestShot.Animations.Create();
    if( !TestNotNull( TEXT( "The animation given to the tool is created" ), SecondAnimation ) )
    {
        return true;
    }

    TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( SecondAnimation, false ) );

    // A new layer has no behavior after its last image by default
    const TArray<UOdysseyLayer*> Layers = SecondAnimation->GetLayerStack()->GetLayers();
    if( TestEqual( TEXT( "The animation given to the tool has 1 layer" ), Layers.Num(), 1 ) )
    {
        TestTrue( TEXT( "The layer of the animation given to the tool holds its last image" ), Layers[0]->GetPostBehaviour() == EOdysseyLayerImagePostBehaviour::Hold );
    }

    return true;
}

//---
// CreateAnimation in a board
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCreateAddsABindingToTheShotTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCreateAnimationAddsAnAnimationBindingToTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCreateAddsABindingToTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }

    // Frame 10 is in the section of the shot, which covers the frames 0 to 48 of the board
    const FGuid SecondBinding = TestBoard.CreateAnimation( 10 );

    TestTrue( TEXT( "An actor displaying the given animation is bound in the shot of the section" ), SecondBinding.IsValid() );
    TestEqual( TEXT( "The shot of the section has 2 animation bindings once an animation is created in the section" ), TestBoard.GetAnimationBindings().Num(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCreateDoesNothingOutsideTheSectionTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCreateAnimationDoesNothingOnFrameOutsideTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCreateDoesNothingOutsideTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }

    // Frame 60 is after the section of the shot, which covers the frames 0 to 48 of the board
    TestBoard.CreateAnimation( 60 );

    TestEqual( TEXT( "The shot of the section still has 1 animation binding when the frame given with the section is outside the section" ), TestBoard.GetAnimationBindings().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCreateDoesNothingInSectionOfBoardTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCreateAnimationDoesNothingInSectionPlayingABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCreateDoesNothingInSectionOfBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    UOdysseyAnimation* Animation = Animations.CreateWithoutCell();
    UBoardSequence* RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UBoardSequence* NestedBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* NestedShot = CreateToolsAnimationCoreShot( Sequences, ETestSequenceKind::InMemoryAsset );
    const UMovieSceneSubSection* NestedBoardSection = FTestSequences::AddSection( RootBoard, NestedBoard, 0, 48 );
    FTestSequences::AddSection( NestedBoard, NestedShot, 0, 48 );
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport( ToolsAnimationCoreViewLocation, ToolsAnimationCoreViewRotation );
    FTestSpawningSequencer TestSequencer( RootBoard );
    if( !TestNotNull( TEXT( "The section playing the nested board is created" ), NestedBoardSection ) || !TestNotNull( TEXT( "The animation given to the tool is created" ), Animation ) )
    {
        return true;
    }

    BoardSequenceTools::CreateAnimation( TestSequencer.Sequencer.Get(), *NestedBoardSection, FrameToTick( 10 ), MakeToolsAnimationCoreArgs( Animation, true ) );

    TestEqual( TEXT( "No animation actor is created in the world for a section playing a board" ), WorldScope.GetNewActorsOfClass<AOdysseyAnimationActor>().Num(), 0 );

    return true;
}

//---
// CanDetachAnimation, DetachAnimation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCanDetachSpawnableTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanDetachAnimationIsTrueForAnimationAttachedByAnAttachTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCanDetachSpawnableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ true );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const bool bCanDetach = ShotSequenceTools::CanDetachAnimation( TestShot.GetSequencer(), TestShot.FirstAnimationBinding );

    TestTrue( TEXT( "A spawnable animation actor, attached to the camera by its attach track, can be detached" ), bCanDetach );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCanDetachPossessableTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanDetachAnimationIsTrueForAnimationParentedToTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCanDetachPossessableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const bool bCanDetach = ShotSequenceTools::CanDetachAnimation( TestShot.GetSequencer(), TestShot.FirstAnimationBinding );

    TestTrue( TEXT( "An animation actor of the level, attached to the camera in the level, can be detached" ), bCanDetach );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCannotDetachUnknownBindingTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanDetachAnimationIsFalseForBindingNotInTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCannotDetachUnknownBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const bool bCanDetach = ShotSequenceTools::CanDetachAnimation( TestShot.GetSequencer(), FGuid( 1, 2, 3, 4 ) );

    TestFalse( TEXT( "A binding which is not in the shot cannot be detached" ), bCanDetach );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationDetachPossessableDetachesTheActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.DetachAnimationDetachesAPossessedActorFromTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationDetachPossessableDetachesTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    const AOdysseyAnimationActor* FirstActor = TestShot.GetActor( TestShot.FirstAnimationBinding );
    if( !TestNotNull( TEXT( "The first animation actor is bound in the shot" ), FirstActor )
        || !TestTrue( TEXT( "The first animation actor is attached to the camera before it is detached" ), FirstActor->GetAttachParentActor() == TestShot.Camera ) )
    {
        return true;
    }

    ShotSequenceTools::DetachAnimation( TestShot.GetSequencer(), TArray<FGuid>( { TestShot.FirstAnimationBinding } ) );

    TestNull( TEXT( "The detached animation actor is attached to no actor" ), FirstActor->GetAttachParentActor() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCannotDetachOnceDetachedTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanDetachAnimationIsFalseOnceTheAnimationIsDetached", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCannotDetachOnceDetachedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    ShotSequenceTools::DetachAnimation( TestShot.GetSequencer(), TArray<FGuid>( { TestShot.FirstAnimationBinding } ) );

    const bool bCanDetach = ShotSequenceTools::CanDetachAnimation( TestShot.GetSequencer(), TestShot.FirstAnimationBinding );

    TestFalse( TEXT( "An animation actor of the level which is already detached cannot be detached" ), bCanDetach );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationDetachPossessableStoresTheWorldLocationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.DetachAnimationStoresTheLocationOfTheActorInTheWorld", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationDetachPossessableStoresTheWorldLocationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    ShotSequenceTools::DetachAnimation( TestShot.GetSequencer(), TArray<FGuid>( { TestShot.FirstAnimationBinding } ) );

    // The first animation actor is 200 units in front of the camera, which is at (100, 200, 300) and looks along +Y
    const TOptional<FVector> DefaultLocation = GetToolsAnimationCoreDefaultLocation( TestShot.Shot, TestShot.FirstAnimationBinding );
    if( TestTrue( TEXT( "The transform track of the detached animation actor has a default location" ), DefaultLocation.IsSet() ) )
    {
        TestEqual( TEXT( "The default location of the transform track of the detached animation actor is its location in the world" ), DefaultLocation.GetValue(), FVector( 100., 400., 300. ), 0.01f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationDetachSpawnableRemovesTheAttachTrackTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.DetachAnimationRemovesTheAttachTrackOfASpawnableActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationDetachSpawnableRemovesTheAttachTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ true );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    const UMovieScene* MovieScene = TestShot.Shot->GetMovieScene();
    if( !TestNotNull( TEXT( "The binding of the spawnable animation actor has an attach track before it is detached" ), MovieScene->FindTrack<UMovieScene3DAttachTrack>( TestShot.FirstAnimationBinding ) ) )
    {
        return true;
    }

    ShotSequenceTools::DetachAnimation( TestShot.GetSequencer(), TArray<FGuid>( { TestShot.FirstAnimationBinding } ) );

    TestNull( TEXT( "The binding of the detached spawnable animation actor has no attach track" ), MovieScene->FindTrack<UMovieScene3DAttachTrack>( TestShot.FirstAnimationBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardCanDetachInSectionOfShotTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardCanDetachAnimationIsTrueForAttachedAnimationOfTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardCanDetachInSectionOfShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }

    const bool bCanDetach = BoardSequenceTools::CanDetachAnimation( TestBoard.GetSequencer(), *TestBoard.ShotSection, TArray<FGuid>( { TestBoard.FirstAnimationBinding } ) );

    TestTrue( TEXT( "A spawnable animation actor of the shot of the section, attached to the camera by its attach track, can be detached" ), bCanDetach );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationBoardDetachRemovesTheAttachTrackTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.BoardDetachAnimationRemovesTheAttachTrackInTheShotOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationBoardDetachRemovesTheAttachTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }
    const UMovieScene* ShotMovieScene = TestBoard.Shot->GetMovieScene();
    if( !TestNotNull( TEXT( "The binding of the spawnable animation actor has an attach track in the shot before it is detached" ), ShotMovieScene->FindTrack<UMovieScene3DAttachTrack>( TestBoard.FirstAnimationBinding ) ) )
    {
        return true;
    }

    BoardSequenceTools::DetachAnimation( TestBoard.GetSequencer(), *TestBoard.ShotSection, TArray<FGuid>( { TestBoard.FirstAnimationBinding } ) );

    TestNull( TEXT( "The binding of the animation actor detached through the section has no attach track in the shot" ), ShotMovieScene->FindTrack<UMovieScene3DAttachTrack>( TestBoard.FirstAnimationBinding ) );

    return true;
}

//---
// DeleteAnimation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationDeleteRemovesTheBindingTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.DeleteAnimationRemovesTheBindingOfTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationDeleteRemovesTheBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );
    if( !TestTrue( TEXT( "The second animation actor is bound in the shot before it is deleted" ), SecondBinding.IsValid() ) )
    {
        return true;
    }

    ShotSequenceTools::DeleteAnimation( TestShot.GetSequencer(), TArray<FGuid>( { SecondBinding } ) );

    TestNull( TEXT( "The binding of the deleted animation is not in the shot anymore" ), TestShot.Shot->GetMovieScene()->FindPossessable( SecondBinding ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationDeleteRemovesTheComponentBindingTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.DeleteAnimationRemovesTheBindingOfTheComponentOfTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationDeleteRemovesTheComponentBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );
    if( !TestTrue( TEXT( "The second animation actor is bound in the shot before it is deleted" ), SecondBinding.IsValid() ) )
    {
        return true;
    }
    const UMovieScene* MovieScene = TestShot.Shot->GetMovieScene();
    const int32 BindingCountBefore = MovieScene->GetPossessableCount();

    ShotSequenceTools::DeleteAnimation( TestShot.GetSequencer(), TArray<FGuid>( { SecondBinding } ) );

    // An animation has two bindings: the one of its actor, and under it the one of its animation component, which holds the timeline
    TestEqual( TEXT( "The shot has 2 bindings less once an animation is deleted: the one of its actor and the one of its component" ), BindingCountBefore - MovieScene->GetPossessableCount(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationDeleteKeepsTheOtherAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.DeleteAnimationKeepsTheBindingOfTheOtherAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationDeleteKeepsTheOtherAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );
    if( !TestTrue( TEXT( "The second animation actor is bound in the shot before it is deleted" ), SecondBinding.IsValid() ) )
    {
        return true;
    }

    ShotSequenceTools::DeleteAnimation( TestShot.GetSequencer(), TArray<FGuid>( { SecondBinding } ) );

    const TArray<FGuid> AnimationBindings = TestShot.GetAnimationBindings();
    if( TestEqual( TEXT( "The shot has 1 animation binding once the second animation is deleted" ), AnimationBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The animation binding left in the shot is the one of the first animation" ), AnimationBindings[0] == TestShot.FirstAnimationBinding );
    }

    return true;
}

//---
// IsAnimationVisible, ToggleAnimationVisibility
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationNewAnimationIsVisibleTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.IsAnimationVisibleIsTrueForNewAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationNewAnimationIsVisibleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }

    const bool bVisible = ShotSequenceTools::IsAnimationVisible( TestShot.GetSequencer(), TestShot.FirstAnimationBinding );

    TestTrue( TEXT( "A new animation is visible" ), bVisible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationHiddenAnimationIsNotVisibleTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.IsAnimationVisibleIsFalseForAnimationWhoseActorIsHidden", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationHiddenAnimationIsNotVisibleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    AOdysseyAnimationActor* FirstActor = TestShot.GetActor( TestShot.FirstAnimationBinding );
    if( !TestNotNull( TEXT( "The first animation actor is bound in the shot" ), FirstActor ) )
    {
        return true;
    }
    FirstActor->GetRootComponent()->SetVisibility( false );

    const bool bVisible = ShotSequenceTools::IsAnimationVisible( TestShot.GetSequencer(), TestShot.FirstAnimationBinding );

    TestFalse( TEXT( "An animation whose actor is hidden is not visible" ), bVisible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationToggleHidesAVisibleAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.ToggleAnimationVisibilityHidesAVisibleAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationToggleHidesAVisibleAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    const AOdysseyAnimationActor* FirstActor = TestShot.GetActor( TestShot.FirstAnimationBinding );
    if( !TestNotNull( TEXT( "The first animation actor is bound in the shot" ), FirstActor )
        || !TestTrue( TEXT( "The first animation actor is visible before the toggle" ), FirstActor->GetRootComponent()->IsVisible() ) )
    {
        return true;
    }

    ShotSequenceTools::ToggleAnimationVisibility( TestShot.GetSequencer(), TArray<FGuid>( { TestShot.FirstAnimationBinding } ) );

    TestFalse( TEXT( "The actor of a visible animation is hidden once its visibility is toggled" ), FirstActor->GetRootComponent()->IsVisible() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationToggleShowsAHiddenAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.ToggleAnimationVisibilityShowsAHiddenAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationToggleShowsAHiddenAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    AOdysseyAnimationActor* FirstActor = TestShot.GetActor( TestShot.FirstAnimationBinding );
    if( !TestNotNull( TEXT( "The first animation actor is bound in the shot" ), FirstActor ) )
    {
        return true;
    }
    FirstActor->GetRootComponent()->SetVisibility( false );

    ShotSequenceTools::ToggleAnimationVisibility( TestShot.GetSequencer(), TArray<FGuid>( { TestShot.FirstAnimationBinding } ) );

    TestTrue( TEXT( "The actor of a hidden animation is visible once its visibility is toggled" ), FirstActor->GetRootComponent()->IsVisible() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationToggleWithReferenceGivesTheSameVisibilityTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.ToggleAnimationVisibilityWithReferenceGivesTheOppositeOfTheReferenceToEachAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationToggleWithReferenceGivesTheSameVisibilityTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestShot.CreateAnimation( MakeToolsAnimationCoreArgs( TestShot.Animations.Create(), false ) );
    const AOdysseyAnimationActor* FirstActor = TestShot.GetActor( TestShot.FirstAnimationBinding );
    AOdysseyAnimationActor* SecondActor = TestShot.GetActor( SecondBinding );
    if( !TestNotNull( TEXT( "The first animation actor is bound in the shot" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is bound in the shot" ), SecondActor ) )
    {
        return true;
    }
    // The first animation, the reference, is visible; the second one is hidden
    SecondActor->GetRootComponent()->SetVisibility( false );

    ShotSequenceTools::ToggleAnimationVisibility( TestShot.GetSequencer(), TArray<FGuid>( { TestShot.FirstAnimationBinding, SecondBinding } ), TOptional<FGuid>( TestShot.FirstAnimationBinding ) );

    TestFalse( TEXT( "The visible reference animation is hidden" ), FirstActor->GetRootComponent()->IsVisible() );
    TestFalse( TEXT( "The hidden animation stays hidden, like the reference animation, instead of being shown" ), SecondActor->GetRootComponent()->IsVisible() );

    return true;
}

//---
// SelectSingleAnimation, SelectMultiAnimation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSelectSingleSelectsTheActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SelectSingleAnimationSelectsTheActorOfTheAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSelectSingleSelectsTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }

    BoardSequenceTools::SelectSingleAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, TestBoard.FirstAnimationBinding );

    const AOdysseyAnimationActor* FirstActor = TestBoard.GetActor( TestBoard.FirstAnimationBinding );
    if( TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) )
    {
        TestTrue( TEXT( "The actor of the animation is selected" ), GEditor->GetSelectedActors()->IsSelected( FirstActor ) );
        TestEqual( TEXT( "1 actor is selected" ), GEditor->GetSelectedActors()->Num(), 1 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSelectSingleUnselectsTheOtherAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SelectSingleAnimationUnselectsTheOtherAnimation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSelectSingleUnselectsTheOtherAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestBoard.CreateAnimation( 0 );
    if( !TestTrue( TEXT( "The second animation actor is bound in the shot of the section" ), SecondBinding.IsValid() ) )
    {
        return true;
    }
    BoardSequenceTools::SelectSingleAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, TestBoard.FirstAnimationBinding );

    BoardSequenceTools::SelectSingleAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, SecondBinding );

    const AOdysseyAnimationActor* FirstActor = TestBoard.GetActor( TestBoard.FirstAnimationBinding );
    if( TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) )
    {
        TestFalse( TEXT( "The actor of the animation selected before is not selected anymore" ), GEditor->GetSelectedActors()->IsSelected( FirstActor ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSelectMultiAddsTheAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SelectMultiAnimationAddsTheActorOfTheAnimationToTheSelection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSelectMultiAddsTheAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestBoard.CreateAnimation( 0 );
    if( !TestTrue( TEXT( "The second animation actor is bound in the shot of the section" ), SecondBinding.IsValid() ) )
    {
        return true;
    }
    BoardSequenceTools::SelectSingleAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, TestBoard.FirstAnimationBinding );

    BoardSequenceTools::SelectMultiAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, SecondBinding );

    const AOdysseyAnimationActor* SecondActor = TestBoard.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) )
    {
        TestTrue( TEXT( "The actor of the animation is selected" ), GEditor->GetSelectedActors()->IsSelected( SecondActor ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSelectMultiKeepsTheSelectedAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SelectMultiAnimationKeepsTheAnimationAlreadySelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSelectMultiKeepsTheSelectedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestBoard.CreateAnimation( 0 );
    if( !TestTrue( TEXT( "The second animation actor is bound in the shot of the section" ), SecondBinding.IsValid() ) )
    {
        return true;
    }
    BoardSequenceTools::SelectSingleAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, TestBoard.FirstAnimationBinding );

    BoardSequenceTools::SelectMultiAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, SecondBinding );

    const AOdysseyAnimationActor* FirstActor = TestBoard.GetActor( TestBoard.FirstAnimationBinding );
    if( TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) )
    {
        TestTrue( TEXT( "The actor of the animation selected before is still selected" ), GEditor->GetSelectedActors()->IsSelected( FirstActor ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSelectMultiRemovesTheSelectedAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SelectMultiAnimationRemovesTheActorOfAnAnimationAlreadySelectedFromTheSelection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSelectMultiRemovesTheSelectedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreBoard TestBoard;
    if( !TestBoard.IsValid() )
    {
        AddError( FTestToolsAnimationCoreBoard::GetNotCreatedMessage() );
        return true;
    }
    const FGuid SecondBinding = TestBoard.CreateAnimation( 0 );
    if( !TestTrue( TEXT( "The second animation actor is bound in the shot of the section" ), SecondBinding.IsValid() ) )
    {
        return true;
    }
    BoardSequenceTools::SelectSingleAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, TestBoard.FirstAnimationBinding );
    BoardSequenceTools::SelectMultiAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, SecondBinding );

    BoardSequenceTools::SelectMultiAnimation( TestBoard.GetSequencer(), TestBoard.ShotSection, SecondBinding );

    const AOdysseyAnimationActor* SecondActor = TestBoard.GetActor( SecondBinding );
    if( TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) )
    {
        TestFalse( TEXT( "The actor of the animation which was selected is not selected anymore" ), GEditor->GetSelectedActors()->IsSelected( SecondActor ) );
    }

    return true;
}

//---
// FilterSelectedAnimations, FilterSelectedAnimationsOrAllAnimations
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFilterKeepsTheSelectedActorsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FilterSelectedAnimationsKeepsTheSelectedActorsInTheirOrder", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFilterKeepsTheSelectedActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* ThirdActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) || !TestNotNull( TEXT( "The third animation actor is spawned" ), ThirdActor ) )
    {
        return true;
    }
    GEditor->SelectActor( FirstActor, /* bInSelected */ true, /* bNotify */ false );
    GEditor->SelectActor( ThirdActor, /* bInSelected */ true, /* bNotify */ false );

    TArray<AOdysseyAnimationActor*> SelectedActors;
    ShotSequenceTools::FilterSelectedAnimations( { FirstActor, SecondActor, ThirdActor }, &SelectedActors );

    if( TestEqual( TEXT( "2 of the 3 given actors are kept" ), SelectedActors.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first kept actor is the first selected actor" ), SelectedActors[0] == FirstActor );
        TestTrue( TEXT( "The second kept actor is the second selected actor" ), SelectedActors[1] == ThirdActor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFilterCountsTheSelectedActorsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FilterSelectedAnimationsReturnsTheNumberOfSelectedActorsWithoutOutput", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFilterCountsTheSelectedActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* ThirdActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) || !TestNotNull( TEXT( "The third animation actor is spawned" ), ThirdActor ) )
    {
        return true;
    }
    GEditor->SelectActor( FirstActor, /* bInSelected */ true, /* bNotify */ false );
    GEditor->SelectActor( ThirdActor, /* bInSelected */ true, /* bNotify */ false );

    const int32 SelectedCount = ShotSequenceTools::FilterSelectedAnimations( { FirstActor, SecondActor, ThirdActor }, nullptr );

    TestEqual( TEXT( "2 of the 3 given actors are counted as selected when no output array is given" ), SelectedCount, 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFilterEmptiesTheOutputTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FilterSelectedAnimationsEmptiesTheOutputWhenNoGivenActorIsSelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFilterEmptiesTheOutputTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) )
    {
        return true;
    }

    TArray<AOdysseyAnimationActor*> SelectedActors = { SecondActor };
    ShotSequenceTools::FilterSelectedAnimations( { FirstActor, SecondActor }, &SelectedActors );

    TestEqual( TEXT( "The output array, which held an actor, is empty when no given actor is selected" ), SelectedActors.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFilterKeepsTheBindingsOfTheSelectedActorsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FilterSelectedAnimationsKeepsTheBindingsOfTheSelectedActors", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFilterKeepsTheBindingsOfTheSelectedActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* ThirdActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) || !TestNotNull( TEXT( "The third animation actor is spawned" ), ThirdActor ) )
    {
        return true;
    }
    GEditor->SelectActor( SecondActor, /* bInSelected */ true, /* bNotify */ false );

    TArray<AOdysseyAnimationActor*> SelectedActors;
    TArray<FGuid> SelectedBindings;
    ShotSequenceTools::FilterSelectedAnimations( { FirstActor, SecondActor, ThirdActor }, { FGuid( 1, 0, 0, 0 ), FGuid( 2, 0, 0, 0 ), FGuid( 3, 0, 0, 0 ) }, &SelectedActors, &SelectedBindings );

    if( TestEqual( TEXT( "1 of the 3 given bindings is kept" ), SelectedBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The kept binding is the one given at the index of the selected actor" ), SelectedBindings[0] == FGuid( 2, 0, 0, 0 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFilterOrAllKeepsAllWithoutSelectionTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FilterSelectedAnimationsOrAllAnimationsKeepsEveryActorWhenNoneIsSelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFilterOrAllKeepsAllWithoutSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* ThirdActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) || !TestNotNull( TEXT( "The third animation actor is spawned" ), ThirdActor ) )
    {
        return true;
    }

    TArray<AOdysseyAnimationActor*> KeptActors;
    const int32 KeptCount = ShotSequenceTools::FilterSelectedAnimationsOrAllAnimations( { FirstActor, SecondActor, ThirdActor }, &KeptActors );

    TestEqual( TEXT( "The 3 given actors are counted when none of them is selected" ), KeptCount, 3 );
    if( TestEqual( TEXT( "The 3 given actors are kept when none of them is selected" ), KeptActors.Num(), 3 ) )
    {
        TestTrue( TEXT( "The first kept actor is the first given actor" ), KeptActors[0] == FirstActor );
        TestTrue( TEXT( "The second kept actor is the second given actor" ), KeptActors[1] == SecondActor );
        TestTrue( TEXT( "The third kept actor is the third given actor" ), KeptActors[2] == ThirdActor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFilterOrAllKeepsTheSelectionTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FilterSelectedAnimationsOrAllAnimationsKeepsOnlyTheSelectedActorsWhenOneIsSelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFilterOrAllKeepsTheSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* ThirdActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) || !TestNotNull( TEXT( "The third animation actor is spawned" ), ThirdActor ) )
    {
        return true;
    }
    GEditor->SelectActor( SecondActor, /* bInSelected */ true, /* bNotify */ false );

    TArray<AOdysseyAnimationActor*> KeptActors;
    ShotSequenceTools::FilterSelectedAnimationsOrAllAnimations( { FirstActor, SecondActor, ThirdActor }, &KeptActors );

    if( TestEqual( TEXT( "1 of the 3 given actors is kept when one of them is selected" ), KeptActors.Num(), 1 ) )
    {
        TestTrue( TEXT( "The kept actor is the selected actor" ), KeptActors[0] == SecondActor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFilterOrAllKeepsAllBindingsWithoutSelectionTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FilterSelectedAnimationsOrAllAnimationsKeepsEveryBindingWhenNoActorIsSelected", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFilterOrAllKeepsAllBindingsWithoutSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorActors Actors;
    FTestEditorWorldScope WorldScope;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) )
    {
        return true;
    }

    TArray<AOdysseyAnimationActor*> KeptActors;
    TArray<FGuid> KeptBindings;
    ShotSequenceTools::FilterSelectedAnimationsOrAllAnimations( { FirstActor, SecondActor }, { FGuid( 1, 0, 0, 0 ), FGuid( 2, 0, 0, 0 ) }, &KeptActors, &KeptBindings );

    if( TestEqual( TEXT( "The 2 given bindings are kept when no given actor is selected" ), KeptBindings.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first kept binding is the first given binding" ), KeptBindings[0] == FGuid( 1, 0, 0, 0 ) );
        TestTrue( TEXT( "The second kept binding is the second given binding" ), KeptBindings[1] == FGuid( 2, 0, 0, 0 ) );
    }

    return true;
}

//---
// CanMoveAndScaleActor
//
// In the tests below, the camera is at (10, 20, 30) and looks along +X, with the test lens:
// at a distance D, its view is 2 * D wide and 2 * D / 1.5 high.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCannotMoveWithoutActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanMoveAndScaleActorIsFalseWithoutActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCannotMoveWithoutActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) )
    {
        return true;
    }

    TestFalse( TEXT( "No actor cannot be moved in front of a camera" ), ShotSequenceTools::CanMoveAndScaleActor( nullptr, Camera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCannotMoveWithoutCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanMoveAndScaleActorIsFalseWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCannotMoveWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ) );
    if( !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    TestFalse( TEXT( "An actor cannot be moved in front of no camera" ), ShotSequenceTools::CanMoveAndScaleActor( Actor, nullptr ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCanMoveActorInFrontOfTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanMoveAndScaleActorIsTrueForActorFacingTheCameraInFrontOfIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCanMoveActorInFrontOfTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    const AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    TestTrue( TEXT( "An actor on the axis of the camera, in front of it, whose plane faces the camera, can be moved" ), ShotSequenceTools::CanMoveAndScaleActor( Actor, Camera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCanMoveActorBehindTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanMoveAndScaleActorIsTrueForActorFacingTheCameraBehindIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCanMoveActorBehindTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    const AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( -90., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    TestTrue( TEXT( "An actor on the axis of the camera, behind it, whose plane is orthogonal to the axis, can be moved" ), ShotSequenceTools::CanMoveAndScaleActor( Actor, Camera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCannotMoveActorNotFacingTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanMoveAndScaleActorIsFalseForActorWhosePlaneIsNotOrthogonalToTheAxisOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCannotMoveActorNotFacingTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }
    // Without rotation, the up vector of the actor is along +Z: orthogonal to the view direction of the camera
    Actor->SetActorRotation( FRotator::ZeroRotator );

    TestFalse( TEXT( "An actor on the axis of the camera whose plane holds the axis cannot be moved" ), ShotSequenceTools::CanMoveAndScaleActor( Actor, Camera ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationCannotMoveActorOffTheAxisTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.CanMoveAndScaleActorIsFalseForActorOffTheAxisOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationCannotMoveActorOffTheAxisTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    // 50 units aside from the axis of the camera
    const AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 70., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    TestFalse( TEXT( "An actor whose plane is orthogonal to the axis of the camera, but whose center is not on the axis, cannot be moved" ), ShotSequenceTools::CanMoveAndScaleActor( Actor, Camera ) );

    return true;
}

//---
// MoveAndScaleActor
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationMoveRefusesAnActorNotFacingTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.MoveAndScaleActorDoesNotMoveAnActorOffTheAxisOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationMoveRefusesAnActorNotFacingTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 70., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    const bool bMoved = ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kNo, nullptr );

    TestFalse( TEXT( "The move of an actor which is not on the axis of the camera is refused" ), bMoved );
    TestEqual( TEXT( "An actor which is not on the axis of the camera stays where it is" ), Actor->GetActorLocation(), FVector( 110., 70., 30. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationMoveRefusesANullDistanceTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.MoveAndScaleActorDoesNotMoveAnActorToTheLocationOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationMoveRefusesANullDistanceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    const bool bMoved = ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 0.f, EScaleActor::kNo, nullptr );

    TestFalse( TEXT( "The move of an actor to a distance of 0 from the camera is refused" ), bMoved );
    TestEqual( TEXT( "An actor asked to move to a distance of 0 from the camera stays where it is" ), Actor->GetActorLocation(), FVector( 110., 20., 30. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationMovePutsTheActorAtTheDistanceTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.MoveAndScaleActorPutsTheActorAtTheGivenDistanceOnTheAxisOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationMovePutsTheActorAtTheDistanceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    const bool bMoved = ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kNo, nullptr );

    // The camera is at (10, 20, 30) and looks along +X
    TestTrue( TEXT( "The actor facing the camera is moved" ), bMoved );
    TestEqual( TEXT( "The moved actor is 250 units in front of the camera" ), Actor->GetActorLocation(), FVector( 260., 20., 30. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationMoveKeepsTheActorBehindTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.MoveAndScaleActorKeepsBehindTheCameraAnActorWhichIsBehindIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationMoveKeepsTheActorBehindTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( -90., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kNo, nullptr );

    // The camera is at (10, 20, 30) and looks along +X: the actor is 100 units behind it
    TestEqual( TEXT( "The moved actor is 250 units behind the camera" ), Actor->GetActorLocation(), FVector( -240., 20., 30. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationMoveWithoutScalingKeepsTheScaleTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.MoveAndScaleActorWithoutScalingKeepsTheScaleOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationMoveWithoutScalingKeepsTheScaleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kNo, nullptr );

    TestEqual( TEXT( "The scale of an actor moved without scaling does not change" ), Actor->GetActorScale3D(), FVector( 2., 3., 1. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationMoveWithRelativeScaleKeepsTheApparentSizeTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.MoveAndScaleActorWithRelativeScaleScalesTheActorLikeTheViewOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationMoveWithRelativeScaleKeepsTheApparentSizeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kRelativeScale, nullptr );

    // From 100 to 250 units, the view of the camera is 2.5 times wider and 2.5 times higher
    TestEqual( TEXT( "The scale of an actor moved from 100 to 250 units with a relative scale is multiplied by 2.5 in the plane of the view" ), Actor->GetActorScale3D(), FVector( 5., 7.5, 1. ), 0.001f );

    return true;
}

//---
// FitActorToCameraView
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFitScalesTheActorToTheViewTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FitActorToCameraViewScalesTheActorToTheViewOfTheCameraAtItsDistance", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFitScalesTheActorToTheViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    const bool bFitted = ShotSequenceTools::FitActorToCameraView( Actor, Camera, nullptr );

    // At 100 units, the view of the camera is 2 * 100 wide and 200 / 1.5 high
    TestTrue( TEXT( "The actor facing the camera is fitted" ), bFitted );
    TestEqual( TEXT( "The scale of the fitted actor is the size of the view of the camera at 100 units" ), Actor->GetActorScale3D(), FVector( 200., 133.3333, 1. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFitAppliesTheRelativeScalingOfTheActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FitActorToCameraViewAppliesTheRelativeScalingOfTheScalingComponentOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFitAppliesTheRelativeScalingOfTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }
    // No safe margin; 50 percent of the width of the view, 100 percent of its height
    UScalingComponent* ScalingComponent = NewObject<UScalingComponent>( Actor );
    ScalingComponent->SetRelativeScaling( FVector2D( 50., 100. ) );

    ShotSequenceTools::FitActorToCameraView( Actor, Camera, nullptr );

    // At 100 units, the view of the camera is 200 wide and 133.3333 high
    TestEqual( TEXT( "The scale of the fitted actor is the size of the view of the camera multiplied by the relative scaling of its scaling component" ), Actor->GetActorScale3D(), FVector( 100., 133.3333, 1. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFitRefusesAnActorNotFacingTheCameraTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FitActorToCameraViewDoesNotScaleAnActorOffTheAxisOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFitRefusesAnActorNotFacingTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 70., 30. ), FVector( 2., 3., 1. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    const bool bFitted = ShotSequenceTools::FitActorToCameraView( Actor, Camera, nullptr );

    TestFalse( TEXT( "The fit of an actor which is not on the axis of the camera is refused" ), bFitted );
    TestEqual( TEXT( "The scale of an actor which is not on the axis of the camera does not change" ), Actor->GetActorScale3D(), FVector( 2., 3., 1. ), 0.001f );

    return true;
}

//---
// SetCameraFocalLengthAndScaleActor
//
// The focal length of the test camera goes from 18 to 36 mm on a sensor 36 mm wide: its horizontal field of view goes
// from 2 * atan( 36 / ( 2 * 18 ) ) = 90 degrees to 2 * atan( 36 / ( 2 * 36 ) ), so its view at a distance D goes from 2 * D to D wide: half the size.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFocalLengthKeepsTheScaleOfAnActorOffTheAxisTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SetCameraFocalLengthAndScaleActorKeepsTheScaleOfAnActorOffTheAxisOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFocalLengthKeepsTheScaleOfAnActorOffTheAxisTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    // 50 units aside from the axis of the camera
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 70., 30. ), FVector( 2., 3., 1. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    ShotSequenceTools::SetCameraFocalLengthAndScaleActor( { TWeakObjectPtr<AActor>( Actor ) }, Camera, 36.f, EScaleActor::kRelativeScale, nullptr );

    TestEqual( TEXT( "The scale of an actor which is not on the axis of the camera does not change with the focal length" ), Actor->GetActorScale3D(), FVector( 2., 3., 1. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFocalLengthSkipsAnActorWhichDoesNotExistTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SetCameraFocalLengthAndScaleActorScalesTheActorsFollowingAnActorWhichDoesNotExistAnymore", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFocalLengthSkipsAnActorWhichDoesNotExistTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationCoreFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }

    // The first entry points to no actor, like the entry of an actor destroyed since the list was built
    ShotSequenceTools::SetCameraFocalLengthAndScaleActor( { TWeakObjectPtr<AActor>(), TWeakObjectPtr<AActor>( Actor ) }, Camera, 36.f, EScaleActor::kRelativeScale, nullptr );

    TestEqual( TEXT( "The actor given after an entry without actor is scaled" ), Actor->GetActorScale3D(), FVector( 1., 1.5, 1. ), 0.001f );

    return true;
}

//---
// FindNextFreeAnimationLocation
//
// In the tests below, the location asked for the animation is (5110, -7020, 9030) and the camera is 100 units above it, at (5110, -7020, 9130):
// the direction from the animation to the camera is +Z.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFreeLocationIsTheAskedOneWithoutAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FindNextFreeAnimationLocationReturnsTheAskedLocationWhenNoAnimationActorIsOnIt", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFreeLocationIsTheAskedOneWithoutAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;

    const FVector FreeLocation = CallFindNextFreeAnimationLocation( WorldScope.World, FVector( 5110., -7020., 9030. ), FVector( 5110., -7020., 9130. ) );

    TestEqual( TEXT( "The free location is the asked one when no animation actor is on it" ), FreeLocation, FVector( 5110., -7020., 9030. ), 0.0001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFreeLocationIsCloserToTheCameraThanAnAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FindNextFreeAnimationLocationMovesTowardsTheCameraFromAnAnimationActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFreeLocationIsCloserToTheCameraThanAnAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    AOdysseyAnimationActor* ExistingActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The animation actor is spawned" ), ExistingActor ) )
    {
        return true;
    }
    ExistingActor->SetActorLocation( FVector( 5110., -7020., 9030. ) );

    const FVector FreeLocation = CallFindNextFreeAnimationLocation( WorldScope.World, FVector( 5110., -7020., 9030. ), FVector( 5110., -7020., 9130. ) );

    TestEqual( TEXT( "The free location is 0.01 unit closer to the camera than the animation actor which is on the asked location" ), FreeLocation, FVector( 5110., -7020., 9030.01 ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFreeLocationSkipsEveryStackedAnimationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FindNextFreeAnimationLocationMovesTowardsTheCameraUntilNoAnimationActorIsOnTheLocation", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFreeLocationSkipsEveryStackedAnimationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    AOdysseyAnimationActor* FirstActor = Actors.Spawn<AOdysseyAnimationActor>();
    AOdysseyAnimationActor* SecondActor = Actors.Spawn<AOdysseyAnimationActor>();
    if( !TestNotNull( TEXT( "The first animation actor is spawned" ), FirstActor ) || !TestNotNull( TEXT( "The second animation actor is spawned" ), SecondActor ) )
    {
        return true;
    }
    // The second actor is where the first step from the first actor leads: 0.01 unit closer to the camera
    FirstActor->SetActorLocation( FVector( 5110., -7020., 9030. ) );
    SecondActor->SetActorLocation( FVector( 5110., -7020., 9030.01 ) );

    const FVector FreeLocation = CallFindNextFreeAnimationLocation( WorldScope.World, FVector( 5110., -7020., 9030. ), FVector( 5110., -7020., 9130. ) );

    TestEqual( TEXT( "The free location is 0.02 unit closer to the camera than the asked location, in front of the two stacked animation actors" ), FreeLocation, FVector( 5110., -7020., 9030.02 ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationFreeLocationIgnoresTheOtherActorsTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.FindNextFreeAnimationLocationIgnoresAnActorWhichIsNotAnAnimationActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationFreeLocationIgnoresTheOtherActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    AStaticMeshActor* OtherActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor which is not an animation actor is spawned" ), OtherActor ) )
    {
        return true;
    }
    OtherActor->SetMobility( EComponentMobility::Movable );
    OtherActor->SetActorLocation( FVector( 5110., -7020., 9030. ) );

    const FVector FreeLocation = CallFindNextFreeAnimationLocation( WorldScope.World, FVector( 5110., -7020., 9030. ), FVector( 5110., -7020., 9130. ) );

    TestEqual( TEXT( "The free location is the asked one when the actor on it is not an animation actor" ), FreeLocation, FVector( 5110., -7020., 9030. ), 0.0001f );

    return true;
}

//---
// GetSubBindings
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSubBindingsOfBindingWithoutChildTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.GetSubBindingsReturnsOnlyTheBindingWhenItHasNoChild", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSubBindingsOfBindingWithoutChildTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieScene* MovieScene = Sequences.CreateShot()->GetMovieScene();
    const FGuid ActorBinding = MovieScene->AddPossessable( TEXT( "Actor" ), AActor::StaticClass() );

    const TArray<FGuid> SubBindings = CallGetSubBindings( MovieScene, ActorBinding );

    if( TestEqual( TEXT( "1 binding is returned for a binding without child" ), SubBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The returned binding is the given one" ), SubBindings[0] == ActorBinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSubBindingsStartWithTheDeepestChildTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.GetSubBindingsReturnsEachChildBeforeItsParent", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSubBindingsStartWithTheDeepestChildTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieScene* MovieScene = Sequences.CreateShot()->GetMovieScene();
    // Actor > Component > SubComponent
    const FGuid ActorBinding = MovieScene->AddPossessable( TEXT( "Actor" ), AActor::StaticClass() );
    const FGuid ComponentBinding = AddToolsAnimationCoreChildBinding( MovieScene, TEXT( "Component" ), ActorBinding );
    const FGuid SubComponentBinding = AddToolsAnimationCoreChildBinding( MovieScene, TEXT( "SubComponent" ), ComponentBinding );

    const TArray<FGuid> SubBindings = CallGetSubBindings( MovieScene, ActorBinding );

    if( TestEqual( TEXT( "3 bindings are returned for a binding with a child which has a child" ), SubBindings.Num(), 3 ) )
    {
        TestTrue( TEXT( "The first returned binding is the child of the child" ), SubBindings[0] == SubComponentBinding );
        TestTrue( TEXT( "The second returned binding is the child" ), SubBindings[1] == ComponentBinding );
        TestTrue( TEXT( "The last returned binding is the given one" ), SubBindings[2] == ActorBinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSubBindingsHoldEveryChildTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.GetSubBindingsReturnsEveryChildOfTheBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSubBindingsHoldEveryChildTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieScene* MovieScene = Sequences.CreateShot()->GetMovieScene();
    const FGuid ActorBinding = MovieScene->AddPossessable( TEXT( "Actor" ), AActor::StaticClass() );
    const FGuid FirstComponentBinding = AddToolsAnimationCoreChildBinding( MovieScene, TEXT( "FirstComponent" ), ActorBinding );
    const FGuid SecondComponentBinding = AddToolsAnimationCoreChildBinding( MovieScene, TEXT( "SecondComponent" ), ActorBinding );

    const TArray<FGuid> SubBindings = CallGetSubBindings( MovieScene, ActorBinding );

    // The order of the two children is not asserted: both come before their parent
    if( TestEqual( TEXT( "3 bindings are returned for a binding with two children" ), SubBindings.Num(), 3 ) )
    {
        TestTrue( TEXT( "The first child is returned" ), SubBindings.Contains( FirstComponentBinding ) );
        TestTrue( TEXT( "The second child is returned" ), SubBindings.Contains( SecondComponentBinding ) );
        TestTrue( TEXT( "The last returned binding is the given one" ), SubBindings[2] == ActorBinding );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSubBindingsLeaveOutTheOtherChildrenTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.GetSubBindingsLeavesOutTheChildrenOfAnotherBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSubBindingsLeaveOutTheOtherChildrenTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UMovieScene* MovieScene = Sequences.CreateShot()->GetMovieScene();
    const FGuid FirstActorBinding = MovieScene->AddPossessable( TEXT( "FirstActor" ), AActor::StaticClass() );
    const FGuid SecondActorBinding = MovieScene->AddPossessable( TEXT( "SecondActor" ), AActor::StaticClass() );
    const FGuid FirstComponentBinding = AddToolsAnimationCoreChildBinding( MovieScene, TEXT( "FirstComponent" ), FirstActorBinding );
    AddToolsAnimationCoreChildBinding( MovieScene, TEXT( "SecondComponent" ), SecondActorBinding );

    const TArray<FGuid> SubBindings = CallGetSubBindings( MovieScene, FirstActorBinding );

    if( TestEqual( TEXT( "2 of the 4 bindings of the movie scene are returned" ), SubBindings.Num(), 2 ) )
    {
        TestTrue( TEXT( "The first returned binding is the child of the given binding" ), SubBindings[0] == FirstComponentBinding );
        TestTrue( TEXT( "The last returned binding is the given one" ), SubBindings[1] == FirstActorBinding );
    }

    return true;
}

//---
// SpawnAnimation
//
// In the tests below, the camera is at (10, 20, 30) and looks along +X, with the test lens:
// at a distance D, its view is 2 * D wide and 2 * D / 1.5 high.
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSpawnPutsTheActorAtTheFocusDistanceTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SpawnAnimationPlacesTheActorAtTheGivenDistanceInFrontOfTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSpawnPutsTheActorAtTheFocusDistanceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) )
    {
        return true;
    }

    // No safe margin, relative scaling of 100 percent
    const AOdysseyAnimationActor* AnimationActor = ShotSequenceTools::FTest::SpawnAnimation( WorldScope.World, Camera, 250.f, 0.f, FVector2D( 100., 100. ) );

    if( TestNotNull( TEXT( "The animation actor is spawned" ), AnimationActor ) )
    {
        TestEqual( TEXT( "The spawned animation actor is 250 units in front of the camera" ), AnimationActor->GetActorLocation(), FVector( 260., 20., 30. ), 0.001f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSpawnScalesTheActorToTheViewAtTheFocusDistanceTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SpawnAnimationScalesTheActorToTheViewOfTheCameraAtTheGivenDistance", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSpawnScalesTheActorToTheViewAtTheFocusDistanceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) )
    {
        return true;
    }

    // No safe margin, relative scaling of 100 percent
    const AOdysseyAnimationActor* AnimationActor = ShotSequenceTools::FTest::SpawnAnimation( WorldScope.World, Camera, 250.f, 0.f, FVector2D( 100., 100. ) );

    // At 250 units, the view of the camera is 2 * 250 wide and 500 / 1.5 high
    if( TestNotNull( TEXT( "The animation actor is spawned" ), AnimationActor ) )
    {
        TestEqual( TEXT( "The scale of the spawned animation actor is the size of the view of the camera at 250 units" ), AnimationActor->GetActorScale3D(), FVector( 500., 333.3333, 1. ), 0.01f );
    }

    return true;
}

//---
// SpawnAndBindAnimation
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSpawnAndBindNeedsALevelViewportTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SpawnAndBindAnimationCreatesNoAnimationWithoutLevelViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSpawnAndBindNeedsALevelViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    UOdysseyAnimation* SecondAnimation = TestShot.Animations.Create();
    if( !TestNotNull( TEXT( "The animation given to the tool is created" ), SecondAnimation ) )
    {
        return true;
    }

    const AOdysseyAnimationActor* CreatedActor = nullptr;
    {
        // No level viewport is the current one during the call; the one of the test shot is given back at the end of the scope
        const TGuardValue<FLevelEditorViewportClient*> NoViewportGuard( GCurrentLevelEditingViewportClient, nullptr );

        CreatedActor = ShotSequenceTools::FTest::SpawnAndBindAnimation( *TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, TestShot.CameraBinding, TestShot.Camera, FrameToTick( 0 ), MakeToolsAnimationCoreArgs( SecondAnimation, false ), nullptr );
    }

    TestNull( TEXT( "No animation actor is returned without level viewport" ), CreatedActor );
    TestEqual( TEXT( "The shot still has 1 animation binding" ), TestShot.GetAnimationBindings().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSpawnAndBindGivesTheBindingOfThePossessedActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SpawnAndBindAnimationGivesTheBindingOfTheReturnedPossessedActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSpawnAndBindGivesTheBindingOfThePossessedActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ false );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    UOdysseyAnimation* SecondAnimation = TestShot.Animations.Create();
    if( !TestNotNull( TEXT( "The animation given to the tool is created" ), SecondAnimation ) )
    {
        return true;
    }

    FGuid CreatedBinding;
    const AOdysseyAnimationActor* CreatedActor = ShotSequenceTools::FTest::SpawnAndBindAnimation( *TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, TestShot.CameraBinding, TestShot.Camera, FrameToTick( 0 ), MakeToolsAnimationCoreArgs( SecondAnimation, false ), &CreatedBinding );
    TestShot.TestSequencer.Refresh();

    if( TestNotNull( TEXT( "An animation actor is returned" ), CreatedActor ) )
    {
        TestTrue( TEXT( "The binding given back is the one of the returned actor of the level" ), TestShot.GetActor( CreatedBinding ) == CreatedActor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationSpawnAndBindGivesTheBindingOfTheSpawnedActorTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.SpawnAndBindAnimationGivesTheBindingOfTheReturnedSpawnableActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationSpawnAndBindGivesTheBindingOfTheSpawnedActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsAnimationCoreShot TestShot( /* bSpawnable */ true );
    if( !TestShot.IsValid() )
    {
        AddError( FTestToolsAnimationCoreShot::GetNotCreatedMessage() );
        return true;
    }
    UOdysseyAnimation* SecondAnimation = TestShot.Animations.Create();
    if( !TestNotNull( TEXT( "The animation given to the tool is created" ), SecondAnimation ) )
    {
        return true;
    }

    FGuid CreatedBinding;
    const AOdysseyAnimationActor* CreatedActor = ShotSequenceTools::FTest::SpawnAndBindAnimation( *TestShot.GetSequencer(), TestShot.Shot, MovieSceneSequenceID::Root, TestShot.CameraBinding, TestShot.Camera, FrameToTick( 0 ), MakeToolsAnimationCoreArgs( SecondAnimation, true ), &CreatedBinding );
    TestShot.TestSequencer.Refresh();

    // The actor spawned in the level is replaced by the one the Sequencer spawns for the binding: this one is returned
    if( TestNotNull( TEXT( "An animation actor is returned" ), CreatedActor ) )
    {
        TestTrue( TEXT( "The binding given back is the one of the returned actor, spawned by the Sequencer" ), TestShot.GetActor( CreatedBinding ) == CreatedActor );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
