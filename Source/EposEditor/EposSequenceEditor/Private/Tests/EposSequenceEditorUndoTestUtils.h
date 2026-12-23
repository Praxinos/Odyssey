// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Editor.h"
#include "Internationalization/Text.h"

#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Return the name given to the transactions opened by the tests of the Epos sequence editor. */
inline FText
GetTestTransactionName()
{
    return FText::FromString( TEXT( "Test of the Epos sequence editor" ) );
}

/** Forget every transaction of the editor, so that none refers to the objects of a test. */
inline void
ResetTestTransactions()
{
    if( GEditor )
    {
        GEditor->ResetTransaction( GetTestTransactionName() );
    }
}

/**
 * Forgets the transactions of the editor at the start and at the end of a test of the kind Undo.
 *
 * How to use it: declare it after the fixtures owning the objects of the test (FTestSequences): it is then destroyed first,
 * and the transactions are forgotten while the objects they refer to are still alive. Then:
 *
 *   ... call the code under test, which opens its own transaction ...
 *   GEditor->UndoTransaction();   ... check the state before ...
 *   GEditor->RedoTransaction();   ... check the state after ...
 *
 * A fixture which builds its content with the tools opens transactions while it is built: call ResetTestTransactions() once the content is built,
 * just before the action under test, so that the test undoes only its own action.
 *
 * Limits: the whole undo history of the editor is lost, as with any test of the kind Undo.
 */
struct FTestTransactions
{
    FTestTransactions()
    {
        ResetTestTransactions();
    }

    ~FTestTransactions()
    {
        ResetTestTransactions();
    }

    FTestTransactions( const FTestTransactions& ) = delete;
    FTestTransactions& operator=( const FTestTransactions& ) = delete;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
