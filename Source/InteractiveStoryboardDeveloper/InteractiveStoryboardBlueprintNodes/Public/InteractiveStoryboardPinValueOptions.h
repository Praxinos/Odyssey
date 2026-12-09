// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"

#include "InteractiveStoryboardPinValueOptions.generated.h"

class UEdGraphPin;

/**
 * Reflection class of IInteractiveStoryboardPinValueOptions.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UINTERFACE( MinimalAPI, meta = ( CannotImplementInterfaceInBlueprint ) )
class UInteractiveStoryboardPinValueOptions
    : public UInterface
{
    GENERATED_BODY()
};

/**
 * Interface of the Blueprint nodes giving the values a Name pin can
 * take.
 *
 * The Name input pins of a node implementing it are edited with a list
 * of these values, in place of a free text (see
 * FInteractiveStoryboardPinFactory in the editor module).
 */
class INTERACTIVESTORYBOARDBLUEPRINTNODES_API IInteractiveStoryboardPinValueOptions
{
    GENERATED_BODY()

public:
    /**
     * Give the values a Name pin of the node can take.
     *
     * @param Pin         The pin of the node.
     * @param OutOptions  The values of the pin, in the order to display.
     *
     * @return True if the pin is edited with the list of OutOptions,
     *         false if it stays a free text.
     */
    virtual bool GetPinValueOptions( const UEdGraphPin& Pin, TArray<FName>& OutOptions ) const = 0;
};
