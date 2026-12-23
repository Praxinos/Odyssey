// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the tools moving and scaling an actor in front of a camera
// (ShotSequenceTools::FitActorToCameraView and MoveAndScaleActor, without Sequencer).
//
// Unlike the Core tests of these tools, these tests undo or redo transactions:
// they are in the Undo folder, and their names hold Undo.
//
// FitActorToCameraView opens its transaction itself. MoveAndScaleActor opens none: it only saves the actor,
// the transaction is opened by its caller (the sliders of the storyboard viewport); the test opens it.

#include "CineCameraActor.h"
#include "Components/SceneComponent.h"
#include "Editor.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/ObjectMacros.h"

#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-004: the undo of the fit of an actor with a safe margin (the actor of these tests has no scaling component).
//
// Not tested either:
// - the undo of the tools of the animations of a shot (create, detach, delete, toggle visibility): they need a Sequencer whose spawn register
//   and whose answer to an undo are not verified without a window; the undo of a created animation also leaves its spawned actor to the spawn register;
// - the undo of SetCameraFocalLengthAndScaleActor: the tool opens no transaction and saves the camera component only, not the scaled actors.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * Spawn a movable actor, saved by the transactions, whose plane faces a camera looking along +X: the up vector of the actor is along +X.
 *
 * The actors of FTestEditorActors are transient and not transactional: the actor and its root component are made transactional here,
 * like the actors of a level, so that a transaction saves their location and their scale.
 *
 * @param Actors    The fixture destroying the actor at the end of the test.
 * @param Location  The location of the actor.
 * @param Scale     The scale of the actor.
 * @return          The actor, or null if it is not spawned.
 */
static AStaticMeshActor*
SpawnToolsAnimationUndoFacingActor( FTestEditorActors& Actors, const FVector& Location, const FVector& Scale )
{
    AStaticMeshActor* Actor = Actors.Spawn<AStaticMeshActor>();
    if( !Actor )
    {
        return nullptr;
    }

    Actor->SetFlags( RF_Transactional );
    Actor->GetRootComponent()->SetFlags( RF_Transactional );
    Actor->SetMobility( EComponentMobility::Movable );
    Actor->SetActorLocationAndRotation( Location, FRotator( -90., 0., 0. ) );
    Actor->SetActorScale3D( Scale );

    return Actor;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

// In the tests below, the camera is at (10, 20, 30) and looks along +X, with the test lens:
// at a distance D, its view is 2 * D wide and 2 * D / 1.5 high.
// The actor is 100 units in front of the camera, with a scale of (2, 3, 1).

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationUndoOfFitRestoresTheScaleTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Undo.UndoOfFitActorToCameraViewRestoresTheScaleOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationUndoOfFitRestoresTheScaleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationUndoFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    FTestTransactions Transactions;
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actor facing the camera is fitted" ), ShotSequenceTools::FitActorToCameraView( Actor, Camera, nullptr ) ) )
    {
        return true;
    }

    const bool bUndone = GEditor->UndoTransaction();

    TestTrue( TEXT( "The fit of the actor is undone" ), bUndone );
    TestEqual( TEXT( "The scale of the actor is the one it had before the fit once the fit is undone" ), Actor->GetRootComponent()->GetRelativeScale3D(), FVector( 2., 3., 1. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationRedoOfFitScalesTheActorAgainTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Undo.RedoOfFitActorToCameraViewScalesTheActorAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationRedoOfFitScalesTheActorAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationUndoFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    FTestTransactions Transactions;
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }
    if( !TestTrue( TEXT( "The actor facing the camera is fitted" ), ShotSequenceTools::FitActorToCameraView( Actor, Camera, nullptr ) )
        || !TestTrue( TEXT( "The fit of the actor is undone" ), GEditor->UndoTransaction() ) )
    {
        return true;
    }

    const bool bRedone = GEditor->RedoTransaction();

    // At 100 units, the view of the camera is 2 * 100 wide and 200 / 1.5 high
    TestTrue( TEXT( "The fit of the actor is redone" ), bRedone );
    TestEqual( TEXT( "The scale of the actor is the size of the view of the camera once the fit is redone" ), Actor->GetRootComponent()->GetRelativeScale3D(), FVector( 200., 133.3333, 1. ), 0.01f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationUndoOfMoveRestoresTheLocationTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Undo.UndoOfMoveAndScaleActorRestoresTheLocationOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationUndoOfMoveRestoresTheLocationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationUndoFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    FTestTransactions Transactions;
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }
    bool bMoved = false;
    {
        // The tool opens no transaction: its caller does
        const FScopedTransaction Transaction( GetTestTransactionName() );
        bMoved = ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kRelativeScale, nullptr );
    }
    if( !TestTrue( TEXT( "The actor facing the camera is moved" ), bMoved ) )
    {
        return true;
    }

    const bool bUndone = GEditor->UndoTransaction();

    // The actor is not attached: its relative location is its location in the world
    TestTrue( TEXT( "The move of the actor is undone" ), bUndone );
    TestEqual( TEXT( "The location of the actor is the one it had before the move once the move is undone" ), Actor->GetRootComponent()->GetRelativeLocation(), FVector( 110., 20., 30. ), 0.001f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsAnimationUndoOfMoveRestoresTheScaleTest, "Odyssey.Epos.TracksEditor.ToolsAnimation.Undo.UndoOfMoveAndScaleActorRestoresTheScaleOfTheActor", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsAnimationUndoOfMoveRestoresTheScaleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestEditorWorldScope WorldScope;
    FTestEditorActors Actors;
    const ACineCameraActor* Camera = SpawnTestCineCamera( Actors, FVector( 10., 20., 30. ) );
    AStaticMeshActor* Actor = SpawnToolsAnimationUndoFacingActor( Actors, FVector( 110., 20., 30. ), FVector( 2., 3., 1. ) );
    FTestTransactions Transactions;
    if( !TestNotNull( TEXT( "The test camera is spawned" ), Camera ) || !TestNotNull( TEXT( "The actor is spawned" ), Actor ) )
    {
        return true;
    }
    bool bMoved = false;
    {
        // The tool opens no transaction: its caller does
        const FScopedTransaction Transaction( GetTestTransactionName() );
        bMoved = ShotSequenceTools::MoveAndScaleActor( Actor, Camera, 250.f, EScaleActor::kRelativeScale, nullptr );
    }
    if( !TestTrue( TEXT( "The actor facing the camera is moved" ), bMoved ) )
    {
        return true;
    }

    const bool bUndone = GEditor->UndoTransaction();

    TestTrue( TEXT( "The move of the actor is undone" ), bUndone );
    TestEqual( TEXT( "The scale of the actor is the one it had before the move once the move is undone" ), Actor->GetRootComponent()->GetRelativeScale3D(), FVector( 2., 3., 1. ), 0.001f );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
