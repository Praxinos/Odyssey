// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

// Wrappers called by the automation tests of the OTHER modules, which cannot include the headers of Private/Tests/Access.
// Each one forwards to the access of the tests of this module, and is defined at the bottom of the .cpp owning the wrapped code.

/**
 * A copy of the history of the selected actors of ShotSequenceTools (protected static ShotSequenceTools::mDirectBindingsSelectedHistory).
 *
 * Its content is only known by this module: the type of its entries is protected.
 */
struct FShotSequenceToolsSelectedHistoryCopy;

/** Return a copy of the history of the selected actors (ShotSequenceTools::FTest::GetSelectedHistory()), to give back to RestoreShotSequenceToolsSelectedHistory(). */
EPOSTRACKSEDITOR_API TSharedRef<const FShotSequenceToolsSelectedHistoryCopy> CopyShotSequenceToolsSelectedHistory();

/** Empty the history of the selected actors (ShotSequenceTools::FTest::ResetSelectedHistory()). */
EPOSTRACKSEDITOR_API void ResetShotSequenceToolsSelectedHistory();

/** Give to the history of the selected actors the content of a copy (ShotSequenceTools::FTest::GetSelectedHistory()). */
EPOSTRACKSEDITOR_API void RestoreShotSequenceToolsSelectedHistory( const TSharedRef<const FShotSequenceToolsSelectedHistoryCopy>& HistoryCopy );

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
