// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Test of the kind Undo of the last third of UEposSequenceEditorBlueprintLibrary (from RestorePreAnimatedState() to GetCurrentSequencer()):
// the lock of the Epos sequences opens no transaction itself, it only records the sequences in the transaction of its caller.

#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "MovieScene.h"
#include "ScopedTransaction.h"

#include "Board/BoardSequence.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tests/EposSequenceEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time.

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorEposLibraryCUndoLockOfTheEposSequenceIsUndoneTest, "Odyssey.Epos.SequenceEditor.EposLibrary.SetLockEposSequence.Undo.LockIsUndone", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorEposLibraryCUndoLockOfTheEposSequenceIsUndoneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestBoardHierarchy Hierarchy( 2 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 2 boards is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    FTestTransactions Transactions;

    {
        const FScopedTransaction Transaction( GetTestTransactionName() );
        UEposSequenceEditorBlueprintLibrary::SetLockEposSequence( true );
    }

    // Without the lock, the undo would have nothing to give back
    if( !Hierarchy.GetRootBoard()->GetMovieScene()->IsReadOnly() || !Hierarchy.LeafShot->GetMovieScene()->IsReadOnly() )
    {
        AddError( TEXT( "The root board or the shot played under it is not read-only once the root board is locked: the test cannot check the undo" ) );
        return true;
    }

    GEditor->UndoTransaction();

    TestFalse( TEXT( "The focused root board is not read-only anymore once its lock is undone" ), Hierarchy.GetRootBoard()->GetMovieScene()->IsReadOnly() );
    TestFalse( TEXT( "The shot played by the board the root board plays is not read-only anymore once the lock of the root board is undone" ), Hierarchy.LeafShot->GetMovieScene()->IsReadOnly() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
