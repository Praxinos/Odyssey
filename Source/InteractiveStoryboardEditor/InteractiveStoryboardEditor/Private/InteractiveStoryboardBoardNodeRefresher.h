// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"

class UInteractiveStoryboardBoard;
class UObject;
struct FPropertyChangedEvent;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Refresh the Play Board nodes in memory when their board changes.
 *
 * A Blueprint in memory is not compiled again when a board it plays
 * changes: its Play Board nodes would keep the pins of the previous
 * output values, and run their previous code. So, when the input or
 * output values of a board are edited, or after an undo or a redo of
 * the board, each Play Board node with this board chosen on its Board
 * pin is refreshed:
 * - if its output value pins changed: the node is reconstructed (a pin
 *   still linked whose output value disappeared is kept as an orphaned
 *   pin), and its Blueprint is marked as modified, so it is compiled
 *   again before the next play, where the orphaned pin is an error
 * - otherwise: its graph is refreshed, for the list of its Input Value
 *   pin, and its Blueprint is marked as modified if the value of the
 *   Input Value pin is not an input value of the board anymore (an
 *   error at the next compilation)
 *
 * The nodes of the Blueprints loaded but not opened are refreshed too.
 * A Blueprint which is not loaded is compiled when it is loaded, which
 * reconstructs its nodes.
 */
class FInteractiveStoryboardBoardNodeRefresher
{
public:
    ~FInteractiveStoryboardBoardNodeRefresher();

public:
    /** Refresh the Play Board nodes in memory with a board chosen on their Board pin. */
    static void RefreshNodes( const UInteractiveStoryboardBoard& Board );

public:
    /** Listen to the changes of the boards. */
    void Register();

    /** Stop listening to the changes of the boards. */
    void Unregister();

private:
    /** Refresh the nodes of a board whose input or output values may have changed. */
    void OnObjectPropertyChanged( UObject* Object, FPropertyChangedEvent& PropertyChangedEvent );

private:
    /** Handle of the registration to the changes of the objects. */
    FDelegateHandle ObjectPropertyChangedHandle;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
