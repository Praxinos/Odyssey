// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Animation/SkeletalMeshActor.h"
#include "CineCameraActor.h"
#include "Components/SceneComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Filters/Filters/SequencerTrackFilters.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "LevelSequenceBindingReference.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneBindingReferences.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SubclassOf.h"
#include "Tracks/MovieScene3DAttachTrack.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneAudioTrack.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Tracks/MovieSceneCinematicShotTrack.h"
#include "Tracks/MovieSceneEventTrack.h"
#include "Tracks/MovieSceneFadeTrack.h"
#include "Tracks/MovieSceneLevelVisibilityTrack.h"
#include "Tracks/MovieSceneSkeletalAnimationTrack.h"
#include "Tracks/MovieSceneSpawnTrack.h"
#include "Tracks/MovieSceneSubTrack.h"
#include "UniversalObjectLocatorResolveParams.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UObjectGlobals.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "OdysseyAnimationActor.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-011: the display name of a board (formatter captured in the constructor, used without null check);
// - EPOS-BUG-012 and EPOS-BUG-013: the search of the parent of a board never initialized, used by several boards or contained by itself;
// - EPOS-BUG-014: the duration of a board whose sections are not stored in the order of their times.
// Not tested either, to decide first: whether a board must accept a plane actor (it does today, as a plane actor is a static mesh actor).

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Create a transient board which was never initialized: it has no movie scene. */
static UBoardSequence*
CreateBoardSequenceTestBoardWithoutMovieScene()
{
    return NewObject<UBoardSequence>( GetTransientPackage(), NAME_None, RF_Transient );
}

/**
 * Find a class of a module the tests do not link with.
 *
 * @param Test       The running test, which receives an error when the class is not found.
 * @param ClassPath  The path of the class, such as "/Script/Niagara.NiagaraActor".
 * @return           The class, or null if it is not loaded.
 */
static UClass*
FindBoardSequenceTestClass( FAutomationTestBase& Test, const TCHAR* ClassPath )
{
    UClass* Class = FindObject<UClass>( nullptr, ClassPath );
    if( !Class )
    {
        Test.AddError( FString::Printf( TEXT( "The class '%s' is not loaded, so the test cannot check it" ), ClassPath ) );
    }

    return Class;
}

/** Return the objects a board resolves for a binding in a context, without any Sequencer. */
static TArray<UObject*>
ResolveBoardSequenceTestBinding( const UBoardSequence* Board, const FGuid& BindingId, UObject* Context )
{
    TArray<UObject*, TInlineAllocator<1>> ResolvedObjects;
    const FMovieSceneBindingReferences* References = Board->GetBindingReferences();
    References->ResolveBinding( BindingId, UE::UniversalObjectLocator::FResolveParams( Context ), ResolvedObjects );

    TArray<UObject*> Objects;
    Objects.Append( ResolvedObjects );

    return Objects;
}

/** Tell whether a board says a class is among the ones it can possess. */
static bool
CanBoardSequenceTestPossessDefaultObject( const UBoardSequence* Board, UClass* Class )
{
    return Board->CanPossessObject( *Class->GetDefaultObject(), nullptr );
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardInitializeAppliesTheRatesTest, "Odyssey.Epos.Sequence.Board.Initialize.AppliesTheRates", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardInitializeAppliesTheRatesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UBoardSequence* Board = CreateBoardSequenceTestBoardWithoutMovieScene();

    Board->Initialize( FFrameRate( 60000, 1 ), FFrameRate( 30, 1 ) );

    const UMovieScene* MovieScene = Board->GetMovieScene();
    if( TestNotNull( TEXT( "An initialized board has a movie scene" ), MovieScene ) )
    {
        TestTrue( TEXT( "The tick resolution of the board is the tick rate given at its initialization" ), MovieScene->GetTickResolution() == FFrameRate( 60000, 1 ) );
        TestTrue( TEXT( "The display rate of the board is the display rate given at its initialization" ), MovieScene->GetDisplayRate() == FFrameRate( 30, 1 ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardInitializeLocksThePlaybackRangeTest, "Odyssey.Epos.Sequence.Board.Initialize.LocksThePlaybackRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardInitializeLocksThePlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UBoardSequence* Board = CreateBoardSequenceTestBoardWithoutMovieScene();

    Board->Initialize( FFrameRate( 24000, 1 ), FFrameRate( 24, 1 ) );

    const UMovieScene* MovieScene = Board->GetMovieScene();
    if( TestNotNull( TEXT( "An initialized board has a movie scene" ), MovieScene ) )
    {
        TestTrue( TEXT( "The playback range of a new board is locked: only its sections give its duration" ), MovieScene->IsPlaybackRangeLocked() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardInitializeEvaluatesWithSubFramesTest, "Odyssey.Epos.Sequence.Board.Initialize.EvaluatesWithSubFrames", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardInitializeEvaluatesWithSubFramesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UBoardSequence* Board = CreateBoardSequenceTestBoardWithoutMovieScene();

    Board->Initialize( FFrameRate( 24000, 1 ), FFrameRate( 24, 1 ) );

    const UMovieScene* MovieScene = Board->GetMovieScene();
    if( TestNotNull( TEXT( "An initialized board has a movie scene" ), MovieScene ) )
    {
        TestTrue( TEXT( "A new board is evaluated with sub frames" ), MovieScene->GetEvaluationType() == EMovieSceneEvaluationType::WithSubFrames );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCanPossessObjectAcceptsTheSceneActorsTest, "Odyssey.Epos.Sequence.Board.CanPossessObject.AcceptsTheSceneActors", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCanPossessObjectAcceptsTheSceneActorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();
    UClass* NiagaraActorClass = FindBoardSequenceTestClass( *this, TEXT( "/Script/Niagara.NiagaraActor" ) );
    UClass* FlipbookActorClass = FindBoardSequenceTestClass( *this, TEXT( "/Script/Paper2D.PaperFlipbookActor" ) );
    UClass* MediaPlateClass = FindBoardSequenceTestClass( *this, TEXT( "/Script/MediaPlate.MediaPlate" ) );
    if( !NiagaraActorClass || !FlipbookActorClass || !MediaPlateClass )
    {
        return false;
    }

    TestTrue( TEXT( "A board can possess a static mesh actor" ), CanBoardSequenceTestPossessDefaultObject( Board, AStaticMeshActor::StaticClass() ) );
    TestTrue( TEXT( "A board can possess a skeletal mesh actor" ), CanBoardSequenceTestPossessDefaultObject( Board, ASkeletalMeshActor::StaticClass() ) );
    TestTrue( TEXT( "A board can possess a Niagara actor" ), CanBoardSequenceTestPossessDefaultObject( Board, NiagaraActorClass ) );
    TestTrue( TEXT( "A board can possess a flipbook actor" ), CanBoardSequenceTestPossessDefaultObject( Board, FlipbookActorClass ) );
    TestTrue( TEXT( "A board can possess a media plate" ), CanBoardSequenceTestPossessDefaultObject( Board, MediaPlateClass ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCanPossessObjectAcceptsAComponentTest, "Odyssey.Epos.Sequence.Board.CanPossessObject.AcceptsAComponent", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCanPossessObjectAcceptsAComponentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board can possess a component of an actor" ), CanBoardSequenceTestPossessDefaultObject( Board, USceneComponent::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCanPossessObjectAcceptsAnEmptyActorTest, "Odyssey.Epos.Sequence.Board.CanPossessObject.AcceptsAnEmptyActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCanPossessObjectAcceptsAnEmptyActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board can possess an actor whose class is exactly the base class of the actors" ), CanBoardSequenceTestPossessDefaultObject( Board, AActor::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCanPossessObjectRefusesAnotherActorClassTest, "Odyssey.Epos.Sequence.Board.CanPossessObject.RefusesAnotherActorClass", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCanPossessObjectRefusesAnotherActorClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestFalse( TEXT( "A board cannot possess an actor of a class which is not in its list, such as a light" ), CanBoardSequenceTestPossessDefaultObject( Board, APointLight::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCanPossessObjectRefusesTheActorsOfTheShotsTest, "Odyssey.Epos.Sequence.Board.CanPossessObject.RefusesTheActorsOfTheShots", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCanPossessObjectRefusesTheActorsOfTheShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestFalse( TEXT( "A board cannot possess a camera: cameras belong to the shots" ), CanBoardSequenceTestPossessDefaultObject( Board, ACineCameraActor::StaticClass() ) );
    TestFalse( TEXT( "A board cannot possess an animation actor: drawings belong to the shots" ), CanBoardSequenceTestPossessDefaultObject( Board, AOdysseyAnimationActor::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCanRebindPossessableAcceptsARootPossessableTest, "Odyssey.Epos.Sequence.Board.CanRebindPossessable.AcceptsARootPossessable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCanRebindPossessableAcceptsARootPossessableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();
    UMovieScene* MovieScene = Board->GetMovieScene();
    const FGuid ActorId = MovieScene->AddPossessable( TEXT( "Prop" ), AActor::StaticClass() );

    const FMovieScenePossessable* ActorPossessable = MovieScene->FindPossessable( ActorId );
    if( TestNotNull( TEXT( "The possessable added to the board exists" ), ActorPossessable ) )
    {
        TestTrue( TEXT( "A possessable without parent can be bound to another object" ), Board->CanRebindPossessable( *ActorPossessable ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCanRebindPossessableRefusesAChildPossessableTest, "Odyssey.Epos.Sequence.Board.CanRebindPossessable.RefusesAChildPossessable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCanRebindPossessableRefusesAChildPossessableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();
    UMovieScene* MovieScene = Board->GetMovieScene();
    const FGuid ActorId = MovieScene->AddPossessable( TEXT( "Prop" ), AActor::StaticClass() );
    const FGuid ComponentId = MovieScene->AddPossessable( TEXT( "Mesh" ), USceneComponent::StaticClass() );

    FMovieScenePossessable* ComponentPossessable = MovieScene->FindPossessable( ComponentId );
    if( TestNotNull( TEXT( "The possessable added to the board exists" ), ComponentPossessable ) )
    {
        ComponentPossessable->SetParent( ActorId, MovieScene );

        TestFalse( TEXT( "A possessable which has a parent, such as a component, cannot be bound to another object" ), Board->CanRebindPossessable( *ComponentPossessable ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardBindPossessableObjectReferenceResolvesToTheObjectTest, "Odyssey.Epos.Sequence.Board.BindPossessableObject.ReferenceResolvesToTheObject", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardBindPossessableObjectReferenceResolvesToTheObjectTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    const FGuid BindingId( 1, 2, 3, 4 );

    Board->BindPossessableObject( BindingId, *Actor, FTestEditorActors::GetWorld() );

    const TArray<UObject*> Objects = ResolveBoardSequenceTestBinding( Board, BindingId, FTestEditorActors::GetWorld() );
    if( TestEqual( TEXT( "The binding of an actor bound in its world resolves to 1 object" ), Objects.Num(), 1 ) )
    {
        TestTrue( TEXT( "The binding resolves to the actor bound to it" ), Objects[0] == Actor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardBindPossessableObjectNullContextAddsNoReferenceTest, "Odyssey.Epos.Sequence.Board.BindPossessableObject.NullContextAddsNoReference", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardBindPossessableObjectNullContextAddsNoReferenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    const FGuid BindingId( 1, 2, 3, 4 );

    Board->BindPossessableObject( BindingId, *Actor, nullptr );

    TestFalse( TEXT( "An object bound without context adds no reference to the board" ), Board->GetBindingReferences()->HasBinding( BindingId ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardUnbindPossessableObjectsRemovesOnlyTheBindingTest, "Odyssey.Epos.Sequence.Board.UnbindPossessableObjects.RemovesOnlyTheBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardUnbindPossessableObjectsRemovesOnlyTheBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestEditorActors Actors;
    AStaticMeshActor* UnboundActor = Actors.Spawn<AStaticMeshActor>();
    AStaticMeshActor* KeptActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The first actor of the test is spawned in the world of the editor" ), UnboundActor )
        || !TestNotNull( TEXT( "The second actor of the test is spawned in the world of the editor" ), KeptActor ) )
    {
        return false;
    }
    const FGuid UnboundId( 1, 2, 3, 4 );
    const FGuid KeptId( 5, 6, 7, 8 );
    Board->BindPossessableObject( UnboundId, *UnboundActor, FTestEditorActors::GetWorld() );
    Board->BindPossessableObject( KeptId, *KeptActor, FTestEditorActors::GetWorld() );

    Board->UnbindPossessableObjects( UnboundId );

    const FMovieSceneBindingReferences* References = Board->GetBindingReferences();
    TestFalse( TEXT( "The unbound binding has no reference left in the board" ), References->HasBinding( UnboundId ) );
    TestTrue( TEXT( "The other binding keeps its reference in the board" ), References->HasBinding( KeptId ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableNamesThePossessableAfterTheActorLabelTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.NamesThePossessableAfterTheActorLabel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableNamesThePossessableAfterTheActorLabelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    Actor->SetActorLabel( TEXT( "EposBoardTestProp" ), false );

    const FGuid ActorId = Sequence->CreatePossessable( Actor );

    const FMovieScenePossessable* ActorPossessable = Board->GetMovieScene()->FindPossessable( ActorId );
    if( TestNotNull( TEXT( "Possessing a static mesh actor of a world adds a possessable to the board" ), ActorPossessable ) )
    {
        TestEqual( TEXT( "The possessable has the label of the actor" ), ActorPossessable->GetName(), FString( TEXT( "EposBoardTestProp" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableBindsTheActorTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.BindsTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableBindsTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }

    const FGuid ActorId = Sequence->CreatePossessable( Actor );

    const TArray<UObject*> Objects = ResolveBoardSequenceTestBinding( Board, ActorId, FTestEditorActors::GetWorld() );
    if( TestEqual( TEXT( "The binding of a possessed actor resolves to 1 object in the world of the actor" ), Objects.Num(), 1 ) )
    {
        TestTrue( TEXT( "The binding of a possessed actor resolves to this actor" ), Objects[0] == Actor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableSameActorKeepsItsBindingTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.SameActorKeepsItsBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableSameActorKeepsItsBindingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    const FGuid FirstId = Sequence->CreatePossessable( Actor );

    const FGuid SecondId = Sequence->CreatePossessable( Actor );

    TestTrue( TEXT( "The first possession of the actor gives a valid binding" ), FirstId.IsValid() );
    TestTrue( TEXT( "Possessing an actor already possessed returns its existing binding" ), SecondId == FirstId );
    TestEqual( TEXT( "Possessing an actor already possessed adds no possessable to the board" ), Board->GetMovieScene()->GetPossessableCount(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableComponentIsBoundUnderItsActorTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.ComponentIsBoundUnderItsActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableComponentIsBoundUnderItsActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    USceneComponent* Component = Actor->GetRootComponent();
    if( !TestNotNull( TEXT( "The static mesh actor of the test has a root component" ), Component ) )
    {
        return false;
    }

    const FGuid ComponentId = Sequence->CreatePossessable( Component );

    UMovieScene* MovieScene = Board->GetMovieScene();
    TestTrue( TEXT( "Possessing the component of a static mesh actor gives a valid binding" ), ComponentId.IsValid() );
    if( TestEqual( TEXT( "Possessing a component adds 2 possessables to the board: its actor, then the component" ), MovieScene->GetPossessableCount(), 2 ) )
    {
        FGuid ActorId;
        for( int32 PossessableIndex = 0; PossessableIndex < 2; ++PossessableIndex )
        {
            const FGuid PossessableId = MovieScene->GetPossessable( PossessableIndex ).GetGuid();
            if( PossessableId != ComponentId )
            {
                ActorId = PossessableId;
            }
        }

        const TArray<UObject*> ActorObjects = ResolveBoardSequenceTestBinding( Board, ActorId, FTestEditorActors::GetWorld() );
        if( TestEqual( TEXT( "The possessable added with the component resolves to 1 object" ), ActorObjects.Num(), 1 ) )
        {
            TestTrue( TEXT( "The possessable added with the component is bound to the actor owning the component" ), ActorObjects[0] == Actor );
        }

        const FMovieScenePossessable* ComponentPossessable = MovieScene->FindPossessable( ComponentId );
        if( TestNotNull( TEXT( "The binding of the component is a possessable of the board" ), ComponentPossessable ) )
        {
            TestTrue( TEXT( "The possessable of the component has the possessable of its actor as parent" ), ComponentPossessable->GetParent() == ActorId );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableRefusedActorIsNotBoundTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.RefusedActorIsNotBound", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableRefusedActorIsNotBoundTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    APointLight* Light = Actors.Spawn<APointLight>();
    if( !TestNotNull( TEXT( "The light of the test is spawned in the world of the editor" ), Light ) )
    {
        return false;
    }

    const FGuid LightId = Sequence->CreatePossessable( Light );

    TestFalse( TEXT( "Possessing an actor the board cannot possess, such as a light, gives no binding" ), LightId.IsValid() );
    TestEqual( TEXT( "Possessing an actor the board cannot possess adds no possessable to the board" ), Board->GetMovieScene()->GetPossessableCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableComponentOfARefusedActorIsNotBoundTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.ComponentOfARefusedActorIsNotBound", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableComponentOfARefusedActorIsNotBoundTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    APointLight* Light = Actors.Spawn<APointLight>();
    if( !TestNotNull( TEXT( "The light of the test is spawned in the world of the editor" ), Light ) )
    {
        return false;
    }
    USceneComponent* Component = Light->GetRootComponent();
    if( !TestNotNull( TEXT( "The light of the test has a root component" ), Component ) )
    {
        return false;
    }

    const FGuid ComponentId = Sequence->CreatePossessable( Component );

    TestFalse( TEXT( "Possessing a component whose actor cannot be possessed by the board gives no binding" ), ComponentId.IsValid() );
    TestEqual( TEXT( "Possessing a component whose actor cannot be possessed adds no possessable to the board" ), Board->GetMovieScene()->GetPossessableCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableObjectOutsideAWorldIsNotBoundTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.ObjectOutsideAWorldIsNotBound", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableObjectOutsideAWorldIsNotBoundTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;

    // The default object of a class the board can possess: it is in no world
    const FGuid ActorId = Sequence->CreatePossessable( GetMutableDefault<AStaticMeshActor>() );

    TestFalse( TEXT( "Possessing an object which is in no world gives no binding" ), ActorId.IsValid() );
    TestEqual( TEXT( "Possessing an object which is in no world adds no possessable to the board" ), Board->GetMovieScene()->GetPossessableCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardCreatePossessableBoardWithoutMovieSceneBindsNothingTest, "Odyssey.Epos.Sequence.Board.CreatePossessable.BoardWithoutMovieSceneBindsNothing", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardCreatePossessableBoardWithoutMovieSceneBindsNothingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UBoardSequence* Board = CreateBoardSequenceTestBoardWithoutMovieScene();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    AddExpectedError( TEXT( "has no movie scene" ), EAutomationExpectedErrorFlags::Contains, 1 );

    const FGuid ActorId = Sequence->CreatePossessable( Actor );

    TestFalse( TEXT( "Possessing an actor in a board which has no movie scene gives no binding" ), ActorId.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardFindBindingFromObjectFindsThePossessedActorTest, "Odyssey.Epos.Sequence.Board.FindBindingFromObject.FindsThePossessedActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardFindBindingFromObjectFindsThePossessedActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSequence* Sequence = Board;
    FTestEditorActors Actors;
    AStaticMeshActor* PossessedActor = Actors.Spawn<AStaticMeshActor>();
    AStaticMeshActor* OtherActor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The first actor of the test is spawned in the world of the editor" ), PossessedActor )
        || !TestNotNull( TEXT( "The second actor of the test is spawned in the world of the editor" ), OtherActor ) )
    {
        return false;
    }
    const FGuid OtherId = Sequence->CreatePossessable( OtherActor );
    const FGuid PossessedId = Sequence->CreatePossessable( PossessedActor );

    FTestBareSequencer BareSequencer( Board );
    if( !TestTrue( TEXT( "A Sequencer opens on the board of the test" ), BareSequencer.Sequencer.IsValid() ) )
    {
        return false;
    }
    BareSequencer.Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
    BareSequencer.Sequencer->ForceEvaluate();

    const FGuid FoundId = Board->FindBindingFromObject( PossessedActor, BareSequencer.Sequencer->GetSharedPlaybackState() );

    TestTrue( TEXT( "The actor of the test is possessed by the board" ), PossessedId.IsValid() );
    TestTrue( TEXT( "The other actor of the test has its own binding" ), OtherId != PossessedId );
    TestTrue( TEXT( "The binding found from an actor, while the board plays, is the binding which possesses this actor" ), FoundId == PossessedId );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsTrackSupportedSupportsTheBoardTrackTest, "Odyssey.Epos.Sequence.Board.IsTrackSupported.SupportsTheBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsTrackSupportedSupportsTheBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board supports the track of the boards and shots it holds" ), Board->IsTrackSupportedImpl( UMovieSceneCinematicBoardTrack::StaticClass() ) == ETrackSupport::Supported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsTrackSupportedSupportsTheSingleCameraCutTrackTest, "Odyssey.Epos.Sequence.Board.IsTrackSupported.SupportsTheSingleCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsTrackSupportedSupportsTheSingleCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    // The track editors are created for the root sequence only: without this support, the shots opened inside a board would have no camera cut track
    TestTrue( TEXT( "A board supports the single camera cut track of its shots" ), Board->IsTrackSupportedImpl( UMovieSceneSingleCameraCutTrack::StaticClass() ) == ETrackSupport::Supported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsTrackSupportedSupportsTheNoteTrackTest, "Odyssey.Epos.Sequence.Board.IsTrackSupported.SupportsTheNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsTrackSupportedSupportsTheNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board supports the note track" ), Board->IsTrackSupportedImpl( UMovieSceneNoteTrack::StaticClass() ) == ETrackSupport::Supported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsTrackSupportedSupportsTheSceneTracksTest, "Odyssey.Epos.Sequence.Board.IsTrackSupported.SupportsTheSceneTracks", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsTrackSupportedSupportsTheSceneTracksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();
    UClass* MediaTrackClass = FindBoardSequenceTestClass( *this, TEXT( "/Script/MediaCompositing.MovieSceneMediaTrack" ) );
    UClass* ControlRigTrackClass = FindBoardSequenceTestClass( *this, TEXT( "/Script/ControlRig.MovieSceneControlRigParameterTrack" ) );
    UClass* TemplateSequenceTrackClass = FindBoardSequenceTestClass( *this, TEXT( "/Script/TemplateSequence.TemplateSequenceTrack" ) );
    if( !MediaTrackClass || !ControlRigTrackClass || !TemplateSequenceTrackClass )
    {
        return false;
    }

    TestTrue( TEXT( "A board supports the audio track" ), Board->IsTrackSupportedImpl( UMovieSceneAudioTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the fade track" ), Board->IsTrackSupportedImpl( UMovieSceneFadeTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the media track" ), Board->IsTrackSupportedImpl( MediaTrackClass ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the level visibility track" ), Board->IsTrackSupportedImpl( UMovieSceneLevelVisibilityTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the control rig track" ), Board->IsTrackSupportedImpl( ControlRigTrackClass ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the skeletal animation track" ), Board->IsTrackSupportedImpl( UMovieSceneSkeletalAnimationTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the template sequence track" ), Board->IsTrackSupportedImpl( TemplateSequenceTrackClass ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the spawn track" ), Board->IsTrackSupportedImpl( UMovieSceneSpawnTrack::StaticClass() ) == ETrackSupport::Supported );
    TestTrue( TEXT( "A board supports the attach track" ), Board->IsTrackSupportedImpl( UMovieScene3DAttachTrack::StaticClass() ) == ETrackSupport::Supported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsTrackSupportedRefusesTheEngineSubSequenceTracksTest, "Odyssey.Epos.Sequence.Board.IsTrackSupported.RefusesTheEngineSubSequenceTracks", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsTrackSupportedRefusesTheEngineSubSequenceTracksTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board does not support the sub sequence track of the engine, although the board track derives from it" ), Board->IsTrackSupportedImpl( UMovieSceneSubTrack::StaticClass() ) == ETrackSupport::NotSupported );
    TestTrue( TEXT( "A board does not support the cinematic shot track of the engine" ), Board->IsTrackSupportedImpl( UMovieSceneCinematicShotTrack::StaticClass() ) == ETrackSupport::NotSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsTrackSupportedRefusesTheEngineCameraCutTrackTest, "Odyssey.Epos.Sequence.Board.IsTrackSupported.RefusesTheEngineCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsTrackSupportedRefusesTheEngineCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board does not support the camera cut track of the engine" ), Board->IsTrackSupportedImpl( UMovieSceneCameraCutTrack::StaticClass() ) == ETrackSupport::NotSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsTrackSupportedRefusesAnotherTrackTest, "Odyssey.Epos.Sequence.Board.IsTrackSupported.RefusesAnotherTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsTrackSupportedRefusesAnotherTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board does not support a track which is not in its list, such as the transform track" ), Board->IsTrackSupportedImpl( UMovieScene3DTransformTrack::StaticClass() ) == ETrackSupport::NotSupported );
    TestTrue( TEXT( "A board does not support a track which is not in its list, such as the event track" ), Board->IsTrackSupportedImpl( UMovieSceneEventTrack::StaticClass() ) == ETrackSupport::NotSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsFilterSupportedSupportsTheBoardFilterTest, "Odyssey.Epos.Sequence.Board.IsFilterSupported.SupportsTheBoardFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsFilterSupportedSupportsTheBoardFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board supports the filter of the board tracks" ), Board->IsFilterSupportedImpl( FString( TEXT( "CinematicBoard" ) ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsFilterSupportedSupportsTheFiltersOfTheShotsTest, "Odyssey.Epos.Sequence.Board.IsFilterSupported.SupportsTheFiltersOfTheShots", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsFilterSupportedSupportsTheFiltersOfTheShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    // The filters are built for the root sequence only: a board must support the filters its shots need
    TestTrue( TEXT( "A board supports the camera filter of its shots" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_Camera::StaticName() ) );
    TestTrue( TEXT( "A board supports the single camera cut filter of its shots" ), Board->IsFilterSupportedImpl( FString( TEXT( "SingleCameraCut" ) ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsFilterSupportedSupportsTheCommonFiltersTest, "Odyssey.Epos.Sequence.Board.IsFilterSupported.SupportsTheCommonFilters", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsFilterSupportedSupportsTheCommonFiltersTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board supports the audio filter" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_Audio::StaticName() ) );
    TestTrue( TEXT( "A board supports the level visibility filter" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_LevelVisibility::StaticName() ) );
    TestTrue( TEXT( "A board supports the fade filter" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_Fade::StaticName() ) );
    TestTrue( TEXT( "A board supports the skeletal mesh filter" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_SkeletalMesh::StaticName() ) );
    TestTrue( TEXT( "A board supports the folder filter" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_Folder::StaticName() ) );
    TestTrue( TEXT( "A board supports the media filter" ), Board->IsFilterSupportedImpl( FString( TEXT( "Media" ) ) ) );
    TestTrue( TEXT( "A board supports the Niagara filter" ), Board->IsFilterSupportedImpl( FString( TEXT( "Niagara" ) ) ) );
    TestTrue( TEXT( "A board supports the note filter" ), Board->IsFilterSupportedImpl( FString( TEXT( "Note" ) ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsFilterSupportedRefusesAnotherFilterTest, "Odyssey.Epos.Sequence.Board.IsFilterSupported.RefusesAnotherFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsFilterSupportedRefusesAnotherFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestFalse( TEXT( "A board does not support the camera cut filter of the engine" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_CameraCut::StaticName() ) );
    TestFalse( TEXT( "A board does not support the cinematic shot filter of the engine" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_CinematicShot::StaticName() ) );
    TestFalse( TEXT( "A board does not support the sub sequence filter of the engine" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_Subsequence::StaticName() ) );
    TestFalse( TEXT( "A board does not support a filter which is not in its list, such as the light filter" ), Board->IsFilterSupportedImpl( FSequencerTrackFilter_Light::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsResizableBoardWithoutMovieSceneIsResizableTest, "Odyssey.Epos.Sequence.Board.IsResizable.BoardWithoutMovieSceneIsResizable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsResizableBoardWithoutMovieSceneIsResizableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const UBoardSequence* Board = CreateBoardSequenceTestBoardWithoutMovieScene();

    TestTrue( TEXT( "A board which has no movie scene is resizable" ), Board->IsResizable() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsResizableEmptyBoardIsResizableTest, "Odyssey.Epos.Sequence.Board.IsResizable.EmptyBoardIsResizable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsResizableEmptyBoardIsResizableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board whose tracks have no section is resizable" ), Board->IsResizable() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardIsResizableBoardWithASectionIsNotResizableTest, "Odyssey.Epos.Sequence.Board.IsResizable.BoardWithASectionIsNotResizable", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardIsResizableBoardWithASectionIsNotResizableTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* Shot = Sequences.CreateShot();
    if( !TestNotNull( TEXT( "The section of the shot is added to the board" ), FTestSequences::AddSection( Board, Shot, 0, 48 ) ) )
    {
        return false;
    }

    TestFalse( TEXT( "A board which has a section is not resizable: its sections give its duration" ), Board->IsResizable() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardResizePlaybackRangeStartsAtZeroTest, "Odyssey.Epos.Sequence.Board.Resize.PlaybackRangeStartsAtZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardResizePlaybackRangeStartsAtZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();

    Board->Resize( 48000 );

    TestTrue( TEXT( "A board resized to 48000 ticks plays the ticks [0, 48000)" ), Board->GetMovieScene()->GetPlaybackRange() == TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 48000 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardSectionAddedOrRemovedPlaybackRangeCoversTheSectionsTest, "Odyssey.Epos.Sequence.Board.SectionAddedOrRemoved.PlaybackRangeCoversTheSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardSectionAddedOrRemovedPlaybackRangeCoversTheSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* FirstShot = Sequences.CreateShot();
    UShotSequence* SecondShot = Sequences.CreateShot();
    UMovieSceneSubSection* FirstSection = FTestSequences::AddSection( Board, FirstShot, 0, 48 );
    UMovieSceneSubSection* SecondSection = FTestSequences::AddSection( Board, SecondShot, 48, 24 );
    if( !TestNotNull( TEXT( "The section of the first shot is added to the board" ), FirstSection )
        || !TestNotNull( TEXT( "The section of the second shot is added to the board" ), SecondSection ) )
    {
        return false;
    }
    // The sections now span the frames [0, 96), without telling the board
    SecondSection->SetRange( FramesToRange( 48, 96 ) );

    Board->SectionAddedOrRemoved( nullptr );

    TestTrue( TEXT( "A board told that its sections changed plays from the start of its first section to the end of its last one: 96 frames" ), Board->GetMovieScene()->GetPlaybackRange() == TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 96000 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardSectionResizedChildSequenceTakesTheSectionDurationTest, "Odyssey.Epos.Sequence.Board.SectionResized.ChildSequenceTakesTheSectionDuration", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardSectionResizedChildSequenceTakesTheSectionDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UBoardSequence* InnerBoard = Sequences.CreateBoard();
    InnerBoard->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );
    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, InnerBoard, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the inner board is added to the board" ), Section ) )
    {
        return false;
    }
    Section->SetRange( FramesToRange( 0, 72 ) );

    Board->SectionResized( Section );

    TestTrue( TEXT( "The sequence played by a section resized to 72 frames plays the ticks [0, 72000)" ), InnerBoard->GetMovieScene()->GetPlaybackRange() == TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 72000 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardSectionResizedPlaybackRangeCoversTheSectionsTest, "Odyssey.Epos.Sequence.Board.SectionResized.PlaybackRangeCoversTheSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardSectionResizedPlaybackRangeCoversTheSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const FTestArrangeSectionsSetting ArrangeSectionsSetting( EArrangeSections::OnOneRow );
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UBoardSequence* InnerBoard = Sequences.CreateBoard();
    InnerBoard->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 48 ) );
    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, InnerBoard, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the inner board is added to the board" ), Section ) )
    {
        return false;
    }
    Section->SetRange( FramesToRange( 0, 72 ) );

    Board->SectionResized( Section );

    TestTrue( TEXT( "A board whose only section is resized to 72 frames plays the ticks [0, 72000)" ), Board->GetMovieScene()->GetPlaybackRange() == TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 72000 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardPostLoadLegacyReferenceWithoutExternalPathResolvesInsideItsContextTest, "Odyssey.Epos.Sequence.Board.PostLoad.LegacyReferenceWithoutExternalPathResolvesInsideItsContext", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardPostLoadLegacyReferenceWithoutExternalPathResolvesInsideItsContextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    USceneComponent* Component = Actor->GetRootComponent();
    if( !TestNotNull( TEXT( "The static mesh actor of the test has a root component" ), Component ) )
    {
        return false;
    }
    const FGuid BindingId( 1, 2, 3, 4 );
    // A legacy reference which has only the path of the component inside its actor
    FLevelSequenceBindingReference LegacyReference;
    LegacyReference.ObjectPath = Component->GetName();
    Board->ActorsBindingIdToReferences_DEPRECATED.Add( BindingId, LegacyReference );

    Board->PostLoad();

    const TArray<UObject*> Objects = ResolveBoardSequenceTestBinding( Board, BindingId, Actor );
    if( TestEqual( TEXT( "A legacy reference which has only a path relative to its context resolves to 1 object in this context" ), Objects.Num(), 1 ) )
    {
        TestTrue( TEXT( "A legacy reference which has only a path relative to its context resolves to the object at this path inside the context" ), Objects[0] == Component );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardPostLoadLegacyReferenceWithExternalPathResolvesToTheActorTest, "Odyssey.Epos.Sequence.Board.PostLoad.LegacyReferenceWithExternalPathResolvesToTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardPostLoadLegacyReferenceWithExternalPathResolvesToTheActorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestEditorActors Actors;
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !TestNotNull( TEXT( "The actor of the test is spawned in the world of the editor" ), Actor ) )
    {
        return false;
    }
    const FGuid BindingId( 1, 2, 3, 4 );
    // A legacy reference which has the full path of the actor in its map
    FLevelSequenceBindingReference LegacyReference;
    LegacyReference.ExternalObjectPath = FSoftObjectPath( Actor );
    Board->ActorsBindingIdToReferences_DEPRECATED.Add( BindingId, LegacyReference );

    Board->PostLoad();

    const TArray<UObject*> Objects = ResolveBoardSequenceTestBinding( Board, BindingId, FTestEditorActors::GetWorld() );
    if( TestEqual( TEXT( "A legacy reference which has the path of an actor in a map resolves to 1 object in the world of the actor" ), Objects.Num(), 1 ) )
    {
        TestTrue( TEXT( "A legacy reference which has the path of an actor in a map resolves to this actor" ), Objects[0] == Actor );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceBoardPostLoadLegacyReferencesAreEmptiedTest, "Odyssey.Epos.Sequence.Board.PostLoad.LegacyReferencesAreEmptied", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposSequenceBoardPostLoadLegacyReferencesAreEmptiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FLevelSequenceBindingReference FirstLegacyReference;
    FirstLegacyReference.ObjectPath = TEXT( "StaticMeshComponent0" );
    FLevelSequenceBindingReference SecondLegacyReference;
    SecondLegacyReference.ObjectPath = TEXT( "LightComponent0" );
    Board->ActorsBindingIdToReferences_DEPRECATED.Add( FGuid( 1, 2, 3, 4 ), FirstLegacyReference );
    Board->ActorsBindingIdToReferences_DEPRECATED.Add( FGuid( 5, 6, 7, 8 ), SecondLegacyReference );

    Board->PostLoad();

    TestEqual( TEXT( "The legacy references of a board are removed once converted, so they are not converted again at the next load" ), Board->ActorsBindingIdToReferences_DEPRECATED.Num(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
