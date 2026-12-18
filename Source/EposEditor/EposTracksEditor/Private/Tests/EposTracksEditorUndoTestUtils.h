// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Editor.h"
#include "Internationalization/Text.h"

#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Return the name given to the transactions opened by the tests of the Epos tracks editor. */
inline FText
GetTestTransactionName()
{
    return FText::FromString( TEXT( "Test of the Epos tracks editor" ) );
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
 * Declare it after the fixtures owning the objects of the test (FTestSequences): it is then destroyed first,
 * and the transactions are forgotten while the objects they refer to are still alive.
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

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
