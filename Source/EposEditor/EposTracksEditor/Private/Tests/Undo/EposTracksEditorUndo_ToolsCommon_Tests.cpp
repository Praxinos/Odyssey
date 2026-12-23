// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the tools of Private/Tools/EposSequenceTools.cpp: the renaming of a binding.
//
// Unlike the Core tests of these tools, these tests undo or redo the transaction a tool opens:
// they are in the Undo folder, and their names hold Undo.
//
// The tool opens its transaction itself (ShotSequenceTools::RenameBinding): no test opens one.

#include "Misc/AutomationTest.h"

#include "Containers/UnrealString.h"
#include "Editor.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieScenePossessable.h"

#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested:
// - the undo of the label given to the actor bound to a renamed binding, and the undo of ShotSequenceTools::FitActorToCameraView:
//   what the undo of the editor gives back to a transient actor of the world of the editor, and to its root component, is not verified without running;
// - the answer of an opened Sequencer to an undo: the Sequencer of each test is closed before the undo, which then only shows what the tool saved in its transaction.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A root shot holding one binding named "OldName", renamed "NewName" by the tool in a Sequencer closed afterwards.
 *
 * The binding is added outside any transaction: the only transaction of the editor is the one of the tool.
 */
struct FTestToolsCommonUndoRenamedBinding
{
    FTestToolsCommonUndoRenamedBinding()
        : Shot( Sequences.CreateShot() )
    {
        Shot->Resize( FramesToTicks( 48 ) );
        Binding = Shot->GetMovieScene()->AddPossessable( TEXT( "OldName" ), AActor::StaticClass() );

        FTestSpawningSequencer TestSequencer( Shot );
        ShotSequenceTools::RenameBinding( TestSequencer.Sequencer.Get(), Binding, TEXT( "NewName" ) );
    }

    FTestToolsCommonUndoRenamedBinding( const FTestToolsCommonUndoRenamedBinding& ) = delete;
    FTestToolsCommonUndoRenamedBinding& operator=( const FTestToolsCommonUndoRenamedBinding& ) = delete;

    /** Return the name of the binding, or an empty string if the shot has not the binding anymore. */
    FString GetBindingName() const
    {
        const FMovieScenePossessable* Possessable = Shot->GetMovieScene()->FindPossessable( Binding );

        return Possessable ? Possessable->GetName() : FString();
    }

    /** Owns the shot. */
    FTestSequences Sequences;

    /** The root shot. */
    UShotSequence* Shot = nullptr;

    /** Forgets the transactions of the editor at the start and at the end of the test. */
    FTestTransactions Transactions;

    /** Keeps the world of the editor as it is before the test. */
    FTestEditorWorldScope WorldScope;

    /** The binding of the shot. */
    FGuid Binding;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonUndoOfRenameBindingGivesTheNameBackTest, "Odyssey.Epos.TracksEditor.ToolsCommon.Undo.UndoOfRenameBindingGivesItsNameBackToTheBinding", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonUndoOfRenameBindingGivesTheNameBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonUndoRenamedBinding Fixture;

    TestTrue( TEXT( "The renaming of the binding is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The binding renamed from \"OldName\" to \"NewName\" is named \"OldName\" again once the renaming is undone" ), Fixture.GetBindingName(), FString( TEXT( "OldName" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCommonRedoOfRenameBindingGivesTheNewNameAgainTest, "Odyssey.Epos.TracksEditor.ToolsCommon.Undo.RedoOfRenameBindingGivesTheNewNameToTheBindingAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCommonRedoOfRenameBindingGivesTheNewNameAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestToolsCommonUndoRenamedBinding Fixture;
    if( !TestTrue( TEXT( "The renaming of the binding is undone" ), GEditor->UndoTransaction() ) )
    {
        return false;
    }

    TestTrue( TEXT( "The renaming of the binding is redone" ), GEditor->RedoTransaction() );

    TestEqual( TEXT( "The binding renamed from \"OldName\" to \"NewName\" is named \"NewName\" again once the undone renaming is redone" ), Fixture.GetBindingName(), FString( TEXT( "NewName" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
