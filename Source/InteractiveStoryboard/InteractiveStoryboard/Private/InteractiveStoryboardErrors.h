// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Report an error of an interactive storyboard to the user.
 *
 * The error is an invalid call or value, or a broken board, found while
 * playing: it is visible beyond the Output Log.
 * - Always log it, in LogInteractiveStoryboard
 * - In the editor, while a Blueprint runs: raise it as a Blueprint
 *   runtime error of the calling node, in the PIE Message Log, with a
 *   link to the node (and a break if Break on Exceptions is set)
 * - Else in the editor: add it to the PIE Message Log, with links to
 *   Objects
 *
 * In a packaged game, only the log remains.
 *
 * @param Message  The error, in English, as logged.
 * @param Objects  The objects of the error (board, scene class, ...),
 *                 linked in the PIE Message Log. Null objects are skipped.
 */
void ReportError( const FString& Message, TArrayView<const UObject* const> Objects = {} );

} // namespace InteractiveStoryboard
} // namespace Odyssey
