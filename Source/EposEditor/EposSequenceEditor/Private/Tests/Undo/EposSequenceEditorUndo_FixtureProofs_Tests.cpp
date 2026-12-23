// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Proofs of the shared fixtures. Remove once the category files cover them.
//
// Test of the kind Undo: it proves the fixture of the transactions (Tests/EposSequenceEditorUndoTestUtils.h)
// and the helpers of the cameras (Tests/EposSequenceEditorTestUtils.h) on one real behavior of the module.

#include "CineCameraActor.h"
#include "Editor.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieSceneObjectBindingID.h"
#include "ScopedTransaction.h"

#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tests/EposSequenceEditorUndoTestUtils.h"
#include "ToolkitHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorFixtureProofsUndoFixCameraBindingOnCameraCutIsUndoneTest, "Odyssey.Epos.SequenceEditor.FixtureProofs.Undo.FixCameraBindingOnCameraCutIsUndone", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorFixtureProofsUndoFixCameraBindingOnCameraCutIsUndoneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    FTestEditorActors Actors;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 48 );
    ACineCameraActor* FirstCamera = SpawnTestCineCamera( Actors );
    ACineCameraActor* SecondCamera = SpawnTestCineCamera( Actors );
    if( !FirstCamera || !SecondCamera )
    {
        AddError( TEXT( "The two cameras of the test are not spawned: the test cannot run" ) );
        return true;
    }

    const FGuid FirstGuid = PossessTestActor( *Shot, *FirstCamera );
    const FGuid SecondGuid = PossessTestActor( *Shot, *SecondCamera );
    const UMovieSceneSingleCameraCutSection* CameraCut = AddTestSingleCameraCut( *Shot, FirstGuid );
    if( !CameraCut )
    {
        AddError( TEXT( "The camera cut of the test shot is not created: the test cannot run" ) );
        return true;
    }

    FTestSpawningSequencer TestSequencer( Shot );
    FTestTransactions Transactions;

    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        ToolkitHelpers::FixCameraBindingOnCameraCut( TestSequencer.Sequencer.Get(), SecondCamera, SecondGuid );
    }

    // Without the change, the undo would have nothing to give back
    if( CameraCut->GetCameraBindingID().GetGuid() != SecondGuid )
    {
        AddError( TEXT( "The camera cut does not show the second camera after the fix of its binding: the test cannot check the undo" ) );
        return true;
    }

    GEditor->UndoTransaction();

    TestTrue( TEXT( "The camera cut shows the first camera again once the fix of its binding is undone" ), CameraCut->GetCameraBindingID().GetGuid() == FirstGuid );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
