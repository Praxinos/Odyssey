// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Animation/SkeletalMeshActor.h"
#include "CineCameraActor.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Filters/Filters/SequencerTrackFilters.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneBindingReferences.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Templates/SubclassOf.h"
#include "Tracks/MovieScene3DAttachTrack.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneAudioTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Tracks/MovieSceneFadeTrack.h"
#include "Tracks/MovieSceneLevelVisibilityTrack.h"
#include "Tracks/MovieSceneSkeletalAnimationTrack.h"
#include "Tracks/MovieSceneSpawnTrack.h"
#include "Tracks/MovieSceneVisibilityTrack.h"
#include "UObject/AssetRegistryTagsContext.h"
#include "UObject/Package.h"
#include "UniversalObjectLocatorResolveParams.h"

#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Filters/CinematicBoardSequencerFilters.h"
#include "Filters/NoteSequencerFilters.h"
#include "Filters/SingleCameraCutSequencerFilters.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "PlaneActor.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-008: PostLoad of a shot holding several legacy binding references (the whole migration of PostLoad is left out of this file).
// - EPOS-BUG-010: the values of the Animations and Actors asset registry tags of a shot holding bindings.
// - EPOS-BUG-011: GetDisplayName of a shot created while no naming formatter is registered.
// - EPOS-BUG-022: the asset registry tags of a shot holding binding references without movie scene.
// - EPOS-BUG-023: Resize of a shot whose single camera cut track holds two sections.
// - EPOS-BUG-012, EPOS-BUG-013, EPOS-BUG-014: SectionResized and SectionAddedOrRemoved of a shot used by several boards,
//   of a board never initialized, or with sections not sorted by time.
// - EPOS-BUG-027, EPOS-BUG-028: a locked camera cut section, and a camera cut added after the end of the playback range.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Create a transient shot on which Initialize is not called: it has no movie scene. */
static UShotSequence*
CreateShotSequenceWithoutMovieScene()
{
    return NewObject<UShotSequence>( GetTransientPackage(), NAME_None, RF_Transient );
}

/** Possess an object with a shot, like the Sequencer does, and return the binding of the object (invalid if it is not possessed). */
static FGuid
CreateShotSequencePossessable( UShotSequence* Shot, UObject* ObjectToPossess )
{
    // CreatePossessable is protected in the shot, and public in the engine base class
    UMovieSceneSequence* Sequence = Shot;

    return Sequence->CreatePossessable( ObjectToPossess );
}

/** Return true if a shot holds at least one reference to an object for a binding. */
static bool
HasShotSequenceBindingReference( const UShotSequence* Shot, const FGuid& BindingId )
{
    const FMovieSceneBindingReferences* References = Shot->GetBindingReferences();

    return References->HasBinding( BindingId );
}

/** Return the objects a binding of a shot gives in a context (a world, or the owner of a component). */
static TArray<UObject*>
ResolveShotSequenceBinding( const UShotSequence* Shot, const FGuid& BindingId, UObject* Context )
{
    const FMovieSceneBindingReferences* References = Shot->GetBindingReferences();

    TArray<UObject*, TInlineAllocator<1>> BoundObjects;
    References->ResolveBinding( BindingId, UE::UniversalObjectLocator::FResolveParams( Context ), BoundObjects );

    TArray<UObject*> Result;
    Result.Append( BoundObjects );

    return Result;
}

/**
 * Give a shot a playback range starting at frame 0 and a single camera cut covering it, like the editor of the shots does.
 *
 * @param Shot              The shot receiving the camera cut.
 * @param DurationInFrames  The duration of the playback range and of the camera cut, in displayed frames.
 * @return                  The section of the camera cut, or null if it is not created.
 */
static UMovieSceneSection*
AddShotSequenceCameraCut( UShotSequence* Shot, int32 DurationInFrames )
{
    UMovieScene* MovieScene = Shot->GetMovieScene();
    MovieScene->SetPlaybackRange( FramesToRange( 0, DurationInFrames ) );

    UMovieSceneSingleCameraCutTrack* CameraCutTrack = Cast<UMovieSceneSingleCameraCutTrack>( MovieScene->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() ) );
    if( !CameraCutTrack )
    {
        return nullptr;
    }

    return CameraCutTrack->AddNewSingleCameraCut( FMovieSceneObjectBindingID(), FrameToTick( 0 ) );
}

/**
 * Add to a shot a possessable holding one track with one section.
 *
 * @param Shot        The shot receiving the possessable.
 * @param TrackClass  The class of the track of the possessable.
 * @param StartFrame  The first displayed frame of the section.
 * @param EndFrame    The displayed frame following the last one of the section.
 * @return            The section, or null if the track is not created.
 */
static UMovieSceneSection*
AddShotSequenceBoundSection( UShotSequence* Shot, TSubclassOf<UMovieSceneTrack> TrackClass, int32 StartFrame, int32 EndFrame )
{
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid BindingId = MovieScene->AddPossessable( TEXT( "TestActor" ), AActor::StaticClass() );

    UMovieSceneTrack* Track = MovieScene->AddTrack( TrackClass, BindingId );
    if( !Track )
    {
        return nullptr;
    }

    UMovieSceneSection* Section = Track->CreateNewSection();
    Section->SetRange( FramesToRange( StartFrame, EndFrame ) );
    Track->AddSection( *Section );

    return Section;
}

/** Return the value of an asset registry tag of a shot, or an empty string if the shot does not give this tag. */
static FString
GetShotSequenceAssetRegistryTag( const UShotSequence* Shot, FName TagName )
{
    FAssetRegistryTagsContextData ContextData( Shot );
    Shot->GetAssetRegistryTags( FAssetRegistryTagsContext( ContextData ) );

    const UObject::FAssetRegistryTag* Tag = ContextData.Tags.Find( TagName );

    return Tag ? Tag->Value : FString();
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceInitializeSetsFrameRatesTest, "Odyssey.Epos.Sequence.ShotSequence.InitializeSetsFrameRates", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceInitializeSetsFrameRatesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UShotSequence* Shot = CreateShotSequenceWithoutMovieScene();

    Shot->Initialize( FFrameRate( 60000, 1 ), FFrameRate( 30, 1 ) );

    const UMovieScene* MovieScene = Shot->GetMovieScene();
    if( !TestNotNull( TEXT( "An initialized shot has a movie scene" ), MovieScene ) )
        return true;

    TestTrue( TEXT( "The tick resolution of the movie scene is the tick rate given to the shot" ), MovieScene->GetTickResolution() == FFrameRate( 60000, 1 ) );
    TestTrue( TEXT( "The display rate of the movie scene is the display rate given to the shot" ), MovieScene->GetDisplayRate() == FFrameRate( 30, 1 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceInitializeLocksPlaybackRangeTest, "Odyssey.Epos.Sequence.ShotSequence.InitializeLocksPlaybackRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceInitializeLocksPlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UShotSequence* Shot = CreateShotSequenceWithoutMovieScene();

    Shot->Initialize( FFrameRate( 60000, 1 ), FFrameRate( 30, 1 ) );

    const UMovieScene* MovieScene = Shot->GetMovieScene();
    if( !TestNotNull( TEXT( "An initialized shot has a movie scene" ), MovieScene ) )
        return true;

    TestTrue( TEXT( "The playback range of a new shot is locked: only its camera cut gives its duration" ), MovieScene->IsPlaybackRangeLocked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCanPossessObjectAcceptsStoryboardActorsTest, "Odyssey.Epos.Sequence.ShotSequence.CanPossessObjectAcceptsStoryboardActors", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCanPossessObjectAcceptsStoryboardActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot can possess a camera" ), Shot->CanPossessObject( *GetMutableDefault<ACineCameraActor>(), nullptr ) );
    TestTrue( TEXT( "A shot can possess a plane" ), Shot->CanPossessObject( *GetMutableDefault<APlaneActor>(), nullptr ) );
    TestTrue( TEXT( "A shot can possess a 2D animation" ), Shot->CanPossessObject( *GetMutableDefault<AOdysseyAnimationActor>(), nullptr ) );
    TestTrue( TEXT( "A shot can possess a static mesh" ), Shot->CanPossessObject( *GetMutableDefault<AStaticMeshActor>(), nullptr ) );
    TestTrue( TEXT( "A shot can possess a skeletal mesh" ), Shot->CanPossessObject( *GetMutableDefault<ASkeletalMeshActor>(), nullptr ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCanPossessObjectAcceptsComponentTest, "Odyssey.Epos.Sequence.ShotSequence.CanPossessObjectAcceptsComponent", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCanPossessObjectAcceptsComponentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot can possess a component" ), Shot->CanPossessObject( *GetMutableDefault<USceneComponent>(), nullptr ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCanPossessObjectAcceptsPlainActorTest, "Odyssey.Epos.Sequence.ShotSequence.CanPossessObjectAcceptsPlainActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCanPossessObjectAcceptsPlainActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot can possess an empty actor: an object whose class is exactly the base class of the actors" ), Shot->CanPossessObject( *GetMutableDefault<AActor>(), nullptr ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCanPossessObjectRejectsOtherActorClassTest, "Odyssey.Epos.Sequence.ShotSequence.CanPossessObjectRejectsOtherActorClass", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCanPossessObjectRejectsOtherActorClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestFalse( TEXT( "A shot cannot possess an actor of a class which is not one of the classes of the storyboard, like a target point" ), Shot->CanPossessObject( *GetMutableDefault<ATargetPoint>(), nullptr ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCanRebindPossessableAcceptsRootPossessableTest, "Odyssey.Epos.Sequence.ShotSequence.CanRebindPossessableAcceptsRootPossessable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCanRebindPossessableAcceptsRootPossessableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid ActorBindingId = MovieScene->AddPossessable( TEXT( "TestActor" ), AActor::StaticClass() );

    const FMovieScenePossessable* ActorPossessable = MovieScene->FindPossessable( ActorBindingId );
    if( !TestNotNull( TEXT( "The possessable of the actor is in the movie scene" ), ActorPossessable ) )
        return true;

    TestTrue( TEXT( "A possessable without parent can be bound to another object" ), Shot->CanRebindPossessable( *ActorPossessable ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCanRebindPossessableRejectsChildPossessableTest, "Odyssey.Epos.Sequence.ShotSequence.CanRebindPossessableRejectsChildPossessable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCanRebindPossessableRejectsChildPossessableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const FGuid ActorBindingId = MovieScene->AddPossessable( TEXT( "TestActor" ), AActor::StaticClass() );
    const FGuid ComponentBindingId = MovieScene->AddPossessable( TEXT( "TestComponent" ), USceneComponent::StaticClass() );

    FMovieScenePossessable* ComponentPossessable = MovieScene->FindPossessable( ComponentBindingId );
    if( !TestNotNull( TEXT( "The possessable of the component is in the movie scene" ), ComponentPossessable ) )
        return true;

    ComponentPossessable->SetParent( ActorBindingId, MovieScene );

    TestFalse( TEXT( "A possessable with a parent, like the one of a component, cannot be bound to another object" ), Shot->CanRebindPossessable( *ComponentPossessable ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableNamesBindingAfterActorLabelTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableNamesBindingAfterActorLabel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableNamesBindingAfterActorLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    MeshActor->SetActorLabel( TEXT( "TestMesh" ), /* bMarkDirty */ false );

    const FGuid BindingId = CreateShotSequencePossessable( Shot, MeshActor );

    const FMovieScenePossessable* Possessable = Shot->GetMovieScene()->FindPossessable( BindingId );
    if( !TestNotNull( TEXT( "Possessing an actor of the world adds a possessable to the movie scene of the shot" ), Possessable ) )
        return true;

    TestEqual( TEXT( "The possessable has the label of the actor, not the name of its object" ), Possessable->GetName(), FString( TEXT( "TestMesh" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableBindsActorTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableBindsActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableBindsActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    const FGuid BindingId = CreateShotSequencePossessable( Shot, MeshActor );

    const TArray<UObject*> BoundObjects = ResolveShotSequenceBinding( Shot, BindingId, FTestEditorActors::GetWorld() );
    if( TestEqual( TEXT( "The binding of a possessed actor gives 1 object in the world of the actor" ), BoundObjects.Num(), 1 ) )
    {
        TestTrue( TEXT( "The binding of a possessed actor gives this actor" ), BoundObjects[0] == MeshActor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableReusesBindingOfActorTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableReusesBindingOfActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableReusesBindingOfActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    const FGuid FirstBindingId = CreateShotSequencePossessable( Shot, MeshActor );
    if( !TestTrue( TEXT( "The actor is possessed the first time" ), FirstBindingId.IsValid() ) )
        return true;

    const FGuid SecondBindingId = CreateShotSequencePossessable( Shot, MeshActor );

    TestTrue( TEXT( "Possessing again an actor gives the binding it already has" ), SecondBindingId == FirstBindingId );
    TestEqual( TEXT( "Possessing again an actor adds no possessable" ), Shot->GetMovieScene()->GetPossessableCount(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableBindsOwnerOfComponentTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableBindsOwnerOfComponent", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableBindsOwnerOfComponentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    MeshActor->SetActorLabel( TEXT( "TestMesh" ), /* bMarkDirty */ false );
    USceneComponent* MeshComponent = MeshActor->GetRootComponent();
    if( !TestNotNull( TEXT( "The static mesh actor has a root component" ), MeshComponent ) )
        return true;

    const FGuid ComponentBindingId = CreateShotSequencePossessable( Shot, MeshComponent );

    UMovieScene* MovieScene = Shot->GetMovieScene();
    TestEqual( TEXT( "Possessing only a component adds 2 possessables: its owner and itself" ), MovieScene->GetPossessableCount(), 2 );

    const FMovieScenePossessable* ComponentPossessable = MovieScene->FindPossessable( ComponentBindingId );
    if( !TestNotNull( TEXT( "The possessable of the component is in the movie scene" ), ComponentPossessable ) )
        return true;

    const FMovieScenePossessable* OwnerPossessable = MovieScene->FindPossessable( ComponentPossessable->GetParent() );
    if( !TestNotNull( TEXT( "The possessable of the component has a parent possessable" ), OwnerPossessable ) )
        return true;

    TestEqual( TEXT( "The parent of the possessable of the component is the possessable of its owner" ), OwnerPossessable->GetName(), FString( TEXT( "TestMesh" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableRejectsObjectWithoutWorldTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableRejectsObjectWithoutWorld", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableRejectsObjectWithoutWorldTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();

    // The default object of a class a shot can possess: it is in no world
    const FGuid BindingId = CreateShotSequencePossessable( Shot, GetMutableDefault<AStaticMeshActor>() );

    TestFalse( TEXT( "An actor which is in no world gets no binding" ), BindingId.IsValid() );
    TestEqual( TEXT( "An actor which is in no world adds no possessable" ), Shot->GetMovieScene()->GetPossessableCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableRejectsUnsupportedActorTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableRejectsUnsupportedActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableRejectsUnsupportedActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    ATargetPoint* TargetPoint = Actors.Spawn<ATargetPoint>();
    if( !TestNotNull( TEXT( "The target point is spawned in the world of the editor" ), TargetPoint ) )
        return true;

    const FGuid BindingId = CreateShotSequencePossessable( Shot, TargetPoint );

    TestFalse( TEXT( "An actor of a class a shot cannot possess gets no binding" ), BindingId.IsValid() );
    TestEqual( TEXT( "An actor of a class a shot cannot possess adds no possessable" ), Shot->GetMovieScene()->GetPossessableCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableRejectsComponentOfUnsupportedActorTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableRejectsComponentOfUnsupportedActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableRejectsComponentOfUnsupportedActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    ATargetPoint* TargetPoint = Actors.Spawn<ATargetPoint>();
    if( !TestNotNull( TEXT( "The target point is spawned in the world of the editor" ), TargetPoint ) )
        return true;

    USceneComponent* TargetComponent = TargetPoint->GetRootComponent();
    if( !TestNotNull( TEXT( "The target point has a root component" ), TargetComponent ) )
        return true;

    const FGuid BindingId = CreateShotSequencePossessable( Shot, TargetComponent );

    TestFalse( TEXT( "A component whose owner cannot be possessed gets no binding, although a shot can possess a component" ), BindingId.IsValid() );
    TestEqual( TEXT( "A component whose owner cannot be possessed adds no possessable" ), Shot->GetMovieScene()->GetPossessableCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceCreatePossessableFailsWithoutMovieSceneTest, "Odyssey.Epos.Sequence.ShotSequence.CreatePossessableFailsWithoutMovieScene", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceCreatePossessableFailsWithoutMovieSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UShotSequence* Shot = CreateShotSequenceWithoutMovieScene();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    // The shot says why it does not possess the actor
    AddExpectedError( TEXT( "has no movie scene" ), EAutomationExpectedErrorFlags::Contains, 1 );

    const FGuid BindingId = CreateShotSequencePossessable( Shot, MeshActor );

    TestFalse( TEXT( "An actor gets no binding from a shot without movie scene" ), BindingId.IsValid() );
    TestEqual( TEXT( "A shot without movie scene keeps no reference to the actor" ), Shot->GetBindingReferences()->GetAllReferences().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceBindPossessableObjectIgnoresNullContextTest, "Odyssey.Epos.Sequence.ShotSequence.BindPossessableObjectIgnoresNullContext", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceBindPossessableObjectIgnoresNullContextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    const FGuid BindingId = FGuid::NewGuid();

    Shot->BindPossessableObject( BindingId, *MeshActor, nullptr );

    TestFalse( TEXT( "Binding an object without context adds no reference to the shot" ), HasShotSequenceBindingReference( Shot, BindingId ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceUnbindPossessableObjectsRemovesBindingTest, "Odyssey.Epos.Sequence.ShotSequence.UnbindPossessableObjectsRemovesBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceUnbindPossessableObjectsRemovesBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    const FGuid BindingId = CreateShotSequencePossessable( Shot, MeshActor );
    if( !TestTrue( TEXT( "The shot holds a reference to the possessed actor" ), HasShotSequenceBindingReference( Shot, BindingId ) ) )
        return true;

    Shot->UnbindPossessableObjects( BindingId );

    TestFalse( TEXT( "The shot holds no more reference for an unbound binding" ), HasShotSequenceBindingReference( Shot, BindingId ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceUnbindObjectsRemovesGivenObjectTest, "Odyssey.Epos.Sequence.ShotSequence.UnbindObjectsRemovesGivenObject", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceUnbindObjectsRemovesGivenObjectTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* FirstActor = Actors.Spawn<AStaticMeshActor>();
    AStaticMeshActor* SecondActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The first static mesh actor is spawned in the world of the editor" ), FirstActor ) )
        return true;
    if( !TestNotNull( TEXT( "The second static mesh actor is spawned in the world of the editor" ), SecondActor ) )
        return true;

    // One binding for both actors
    UWorld* World = FTestEditorActors::GetWorld();
    const FGuid BindingId = CreateShotSequencePossessable( Shot, FirstActor );
    Shot->BindPossessableObject( BindingId, *SecondActor, World );

    TArray<UObject*> ObjectsToUnbind;
    ObjectsToUnbind.Add( FirstActor );
    Shot->UnbindObjects( BindingId, ObjectsToUnbind, World );

    const TArray<UObject*> BoundObjects = ResolveShotSequenceBinding( Shot, BindingId, World );
    if( TestEqual( TEXT( "A binding of 2 actors gives 1 object once one actor is unbound" ), BoundObjects.Num(), 1 ) )
    {
        TestTrue( TEXT( "The binding still gives the actor which is not unbound" ), BoundObjects[0] == SecondActor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsTrackSupportedAcceptsSingleCameraCutTrackTest, "Odyssey.Epos.Sequence.ShotSequence.IsTrackSupportedAcceptsSingleCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsTrackSupportedAcceptsSingleCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot supports the single camera cut track" ), Shot->IsTrackSupportedImpl( UMovieSceneSingleCameraCutTrack::StaticClass() ) == ETrackSupport::Supported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsTrackSupportedAcceptsNoteTrackTest, "Odyssey.Epos.Sequence.ShotSequence.IsTrackSupportedAcceptsNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsTrackSupportedAcceptsNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot supports the note track" ), Shot->IsTrackSupportedImpl( UMovieSceneNoteTrack::StaticClass() ) == ETrackSupport::Supported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsTrackSupportedAcceptsCommonEngineTracksTest, "Odyssey.Epos.Sequence.ShotSequence.IsTrackSupportedAcceptsCommonEngineTracks", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsTrackSupportedAcceptsCommonEngineTracksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot supports the audio track" ), Shot->IsTrackSupportedImpl( UMovieSceneAudioTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A shot supports the fade track" ), Shot->IsTrackSupportedImpl( UMovieSceneFadeTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A shot supports the level visibility track" ), Shot->IsTrackSupportedImpl( UMovieSceneLevelVisibilityTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A shot supports the skeletal animation track" ), Shot->IsTrackSupportedImpl( UMovieSceneSkeletalAnimationTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A shot supports the spawn track" ), Shot->IsTrackSupportedImpl( UMovieSceneSpawnTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A shot supports the attach track" ), Shot->IsTrackSupportedImpl( UMovieScene3DAttachTrack::StaticClass() ) == ETrackSupport::Supported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsTrackSupportedRejectsBoardTrackTest, "Odyssey.Epos.Sequence.ShotSequence.IsTrackSupportedRejectsBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsTrackSupportedRejectsBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot does not support the board track: a shot is the last level of the storyboard" ), Shot->IsTrackSupportedImpl( UMovieSceneCinematicBoardTrack::StaticClass() ) == ETrackSupport::NotSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsTrackSupportedRejectsEngineCameraCutTrackTest, "Odyssey.Epos.Sequence.ShotSequence.IsTrackSupportedRejectsEngineCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsTrackSupportedRejectsEngineCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot does not support the camera cut track of the engine: it has its own single camera cut track" ), Shot->IsTrackSupportedImpl( UMovieSceneCameraCutTrack::StaticClass() ) == ETrackSupport::NotSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsFilterSupportedAcceptsSingleCameraCutFilterTest, "Odyssey.Epos.Sequence.ShotSequence.IsFilterSupportedAcceptsSingleCameraCutFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsFilterSupportedAcceptsSingleCameraCutFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot supports the filter of the single camera cut tracks, under the name this filter really has" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_SingleCameraCut::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsFilterSupportedAcceptsNoteFilterTest, "Odyssey.Epos.Sequence.ShotSequence.IsFilterSupportedAcceptsNoteFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsFilterSupportedAcceptsNoteFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot supports the filter of the note tracks, under the name this filter really has" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_Note::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsFilterSupportedAcceptsCameraFilterTest, "Odyssey.Epos.Sequence.ShotSequence.IsFilterSupportedAcceptsCameraFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsFilterSupportedAcceptsCameraFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot supports the filter of the cameras of the engine" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_Camera::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsFilterSupportedAcceptsCommonEngineFiltersTest, "Odyssey.Epos.Sequence.ShotSequence.IsFilterSupportedAcceptsCommonEngineFilters", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsFilterSupportedAcceptsCommonEngineFiltersTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestTrue( TEXT( "A shot supports the filter of the audio tracks" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_Audio::StaticName() ) );
    TestTrue( TEXT( "A shot supports the filter of the level visibility tracks" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_LevelVisibility::StaticName() ) );
    TestTrue( TEXT( "A shot supports the filter of the fade tracks" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_Fade::StaticName() ) );
    TestTrue( TEXT( "A shot supports the filter of the skeletal meshes" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_SkeletalMesh::StaticName() ) );
    TestTrue( TEXT( "A shot supports the filter of the folders" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_Folder::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsFilterSupportedRejectsCinematicBoardFilterTest, "Odyssey.Epos.Sequence.ShotSequence.IsFilterSupportedRejectsCinematicBoardFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsFilterSupportedRejectsCinematicBoardFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestFalse( TEXT( "A shot does not support the filter of the board tracks: a shot holds no board track" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_CinematicBoard::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceIsFilterSupportedRejectsOtherEngineFilterTest, "Odyssey.Epos.Sequence.ShotSequence.IsFilterSupportedRejectsOtherEngineFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceIsFilterSupportedRejectsOtherEngineFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestFalse( TEXT( "A shot does not support a filter of the engine which is not in its list, like the one of the camera cut tracks" ), Shot->IsFilterSupportedImpl( FSequencerTrackFilter_CameraCut::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceResizeSetsPlaybackRangeTest, "Odyssey.Epos.Sequence.ShotSequence.ResizeSetsPlaybackRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceResizeSetsPlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();

    Shot->Resize( FramesToTicks( 48 ) );

    TestTrue( TEXT( "A shot without camera cut resized to 48 frames plays the frames [0, 48)" ), Shot->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceResizeStretchesCameraCutTest, "Odyssey.Epos.Sequence.ShotSequence.ResizeStretchesCameraCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceResizeStretchesCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    const UMovieSceneSection* CameraCutSection = AddShotSequenceCameraCut( Shot, 48 );
    if( !TestNotNull( TEXT( "The camera cut is added to the shot" ), CameraCutSection ) )
        return true;

    Shot->Resize( FramesToTicks( 72 ) );

    TestTrue( TEXT( "The camera cut of a shot of 48 frames resized to 72 frames covers the frames [0, 72)" ), CameraCutSection->GetTrueRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceResizeStretchesVisibilitySectionCoveringShotTest, "Odyssey.Epos.Sequence.ShotSequence.ResizeStretchesVisibilitySectionCoveringShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceResizeStretchesVisibilitySectionCoveringShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );
    const UMovieSceneSection* VisibilitySection = AddShotSequenceBoundSection( Shot, UMovieSceneVisibilityTrack::StaticClass(), 0, 48 );
    if( !TestNotNull( TEXT( "The visibility section is added to the shot" ), VisibilitySection ) )
        return true;

    Shot->Resize( FramesToTicks( 72 ) );

    TestTrue( TEXT( "A visibility section covering the 48 frames of a shot covers the frames [0, 72) once the shot is resized to 72 frames" ), VisibilitySection->GetTrueRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceResizeStretchesTimelineSectionCoveringShotTest, "Odyssey.Epos.Sequence.ShotSequence.ResizeStretchesTimelineSectionCoveringShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceResizeStretchesTimelineSectionCoveringShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );
    const UMovieSceneSection* TimelineSection = AddShotSequenceBoundSection( Shot, UOdysseyAnimationTimelineTrack::StaticClass(), 0, 48 );
    if( !TestNotNull( TEXT( "The section of the timeline of a 2D animation is added to the shot" ), TimelineSection ) )
        return true;

    Shot->Resize( FramesToTicks( 72 ) );

    TestTrue( TEXT( "A section of the timeline of a 2D animation covering the 48 frames of a shot covers the frames [0, 72) once the shot is resized to 72 frames" ), TimelineSection->GetTrueRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceResizeKeepsShorterSectionTest, "Odyssey.Epos.Sequence.ShotSequence.ResizeKeepsShorterSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceResizeKeepsShorterSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );
    const UMovieSceneSection* VisibilitySection = AddShotSequenceBoundSection( Shot, UMovieSceneVisibilityTrack::StaticClass(), 0, 24 );
    if( !TestNotNull( TEXT( "The visibility section is added to the shot" ), VisibilitySection ) )
        return true;

    Shot->Resize( FramesToTicks( 72 ) );

    TestTrue( TEXT( "A visibility section covering only the first 24 frames of a shot of 48 frames keeps its range once the shot is resized" ), VisibilitySection->GetTrueRange() == FramesToRange( 0, 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceResizeKeepsSectionOfOtherTrackTest, "Odyssey.Epos.Sequence.ShotSequence.ResizeKeepsSectionOfOtherTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceResizeKeepsSectionOfOtherTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );
    const UMovieSceneSection* TransformSection = AddShotSequenceBoundSection( Shot, UMovieScene3DTransformTrack::StaticClass(), 0, 48 );
    if( !TestNotNull( TEXT( "The transform section is added to the shot" ), TransformSection ) )
        return true;

    Shot->Resize( FramesToTicks( 72 ) );

    TestTrue( TEXT( "A transform section covering the 48 frames of a shot keeps its range once the shot is resized: only the visibility and 2D animation sections follow the shot" ), TransformSection->GetTrueRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceSectionResizedFitsShotToCameraCutTest, "Odyssey.Epos.Sequence.ShotSequence.SectionResizedFitsShotToCameraCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceSectionResizedFitsShotToCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* CameraCutSection = AddShotSequenceCameraCut( Shot, 48 );
    if( !TestNotNull( TEXT( "The camera cut is added to the shot" ), CameraCutSection ) )
        return true;

    CameraCutSection->SetRange( FramesToRange( 0, 72 ) );
    Shot->SectionResized( CameraCutSection );

    TestTrue( TEXT( "A shot of 48 frames told that its camera cut now covers 72 frames plays the frames [0, 72)" ), Shot->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceSectionAddedOrRemovedFitsShotToCameraCutTest, "Odyssey.Epos.Sequence.ShotSequence.SectionAddedOrRemovedFitsShotToCameraCut", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceSectionAddedOrRemovedFitsShotToCameraCutTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieSceneSection* CameraCutSection = AddShotSequenceCameraCut( Shot, 48 );
    if( !TestNotNull( TEXT( "The camera cut is added to the shot" ), CameraCutSection ) )
        return true;

    CameraCutSection->SetRange( FramesToRange( 0, 72 ) );
    Shot->SectionAddedOrRemoved( nullptr );

    TestTrue( TEXT( "A shot of 48 frames told that its sections changed, while its camera cut covers 72 frames, plays the frames [0, 72)" ), Shot->GetMovieScene()->GetPlaybackRange() == FramesToRange( 0, 72 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceAssetRegistryTagsSayNothingWithoutBindingTest, "Odyssey.Epos.Sequence.ShotSequence.AssetRegistryTagsSayNothingWithoutBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceAssetRegistryTagsSayNothingWithoutBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UShotSequence* Shot = Sequences.CreateShot();

    TestEqual( TEXT( "The camera tag of a shot without binding says there is nothing" ), GetShotSequenceAssetRegistryTag( Shot, TEXT( "Camera" ) ), FString( TEXT( "(Nothing)" ) ) );
    TestEqual( TEXT( "The animations tag of a shot without binding says there is nothing" ), GetShotSequenceAssetRegistryTag( Shot, TEXT( "Animations" ) ), FString( TEXT( "(Nothing)" ) ) );
    TestEqual( TEXT( "The actors tag of a shot without binding says there is nothing" ), GetShotSequenceAssetRegistryTag( Shot, TEXT( "Actors" ) ), FString( TEXT( "(Nothing)" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceAssetRegistryTagsCameraIsNoneWithoutCameraTest, "Odyssey.Epos.Sequence.ShotSequence.AssetRegistryTagsCameraIsNoneWithoutCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceAssetRegistryTagsCameraIsNoneWithoutCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    AStaticMeshActor* MeshActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The static mesh actor is spawned in the world of the editor" ), MeshActor ) )
        return true;

    const FGuid BindingId = CreateShotSequencePossessable( Shot, MeshActor );
    if( !TestTrue( TEXT( "The static mesh actor is possessed by the shot" ), BindingId.IsValid() ) )
        return true;

    TestEqual( TEXT( "The camera tag of a shot whose only binding is a static mesh says there is no camera" ), GetShotSequenceAssetRegistryTag( Shot, TEXT( "Camera" ) ), FString( TEXT( "(None)" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposShotSequenceAssetRegistryTagsCameraIsNameOfCameraBindingTest, "Odyssey.Epos.Sequence.ShotSequence.AssetRegistryTagsCameraIsNameOfCameraBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposShotSequenceAssetRegistryTagsCameraIsNameOfCameraBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestEditorActors Actors;
    ACineCameraActor* CameraActor = Actors.Spawn<ACineCameraActor>();
    if( !TestNotNull( TEXT( "The camera is spawned in the world of the editor" ), CameraActor ) )
        return true;

    CameraActor->SetActorLabel( TEXT( "TestCamera" ), /* bMarkDirty */ false );

    const FGuid BindingId = CreateShotSequencePossessable( Shot, CameraActor );
    if( !TestTrue( TEXT( "The camera is possessed by the shot" ), BindingId.IsValid() ) )
        return true;

    TestEqual( TEXT( "The camera tag of a shot is the name of the binding of its camera" ), GetShotSequenceAssetRegistryTag( Shot, TEXT( "Camera" ) ), FString( TEXT( "TestCamera" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
