// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraphUtilities.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Factory of the widgets of the Name pins edited with a list of values.
 *
 * A Name input pin gets a list, in place of its free text, when its
 * node implements IInteractiveStoryboardPinValueOptions and gives
 * values for the pin: the Input Value pin of the Play Board node, with
 * the input values of its board.
 */
class FInteractiveStoryboardPinFactory
    : public FGraphPanelPinFactory
{
public:
    //~ Begin FGraphPanelPinFactory
    virtual TSharedPtr<SGraphPin> CreatePin( UEdGraphPin* Pin ) const override;
    //~ End FGraphPanelPinFactory
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
