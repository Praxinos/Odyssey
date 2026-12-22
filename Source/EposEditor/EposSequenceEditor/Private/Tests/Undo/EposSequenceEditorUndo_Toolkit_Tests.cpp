// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the kind Undo: the helper fixing the camera of a camera cut is called by the Sequencer inside the transaction of the actors it adds,
// and only an undo shows that the camera cut is recorded by this transaction.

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersUndoNewCameraOfTheCameraCutIsUndoneTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.Undo.NewCameraOfTheCameraCutIsUndone", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersUndoNewCameraOfTheCameraCutIsUndoneTest::RunTest( const FString& Parameters )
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

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorToolkitHelpersUndoNewCameraOfTheCameraCutIsRedoneTest, "Odyssey.Epos.SequenceEditor.ToolkitHelpers.Undo.NewCameraOfTheCameraCutIsRedone", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorToolkitHelpersUndoNewCameraOfTheCameraCutIsRedoneTest::RunTest( const FString& Parameters )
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

    GEditor->UndoTransaction();

    // Without the undo, the redo would have nothing to give back
    if( CameraCut->GetCameraBindingID().GetGuid() != FirstGuid )
    {
        AddError( TEXT( "The camera cut does not show the first camera after the undo of the fix of its binding: the test cannot check the redo" ) );
        return true;
    }

    GEditor->RedoTransaction();

    TestTrue( TEXT( "The camera cut shows the second camera again once the fix of its binding is redone" ), CameraCut->GetCameraBindingID().GetGuid() == SecondGuid );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
