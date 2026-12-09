// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraphPin.h"

class FBlueprintActionDatabaseRegistrar;
class FKismetCompilerContext;
class UBlueprint;
class UEdGraph;
class UEdGraphNode;
class UFunction;
class UK2Node;
class UK2Node_AssignmentStatement;
class UK2Node_CustomEvent;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Shared code of the Blueprint nodes with an exec output pin per output
 * value of a scene (On Scene Exited, Play Scene).
 *
 * These nodes have:
 * - a Scene input pin, whose class gives the output values
 * - a Scene output pin, typed with the scene class
 * - an exec output pin per output value of the scene class
 */
namespace SceneNodeUtils
{

//--- Pins

/** Return the name of the scene input pin. */
FName GetScenePinName();

/** Return the name of the scene output pin. */
FName GetSceneOutputPinName();

/** Return the name of the exec output pin of an output value. */
FName GetOutputPinName( FName OutputValue );

/**
 * Return the scene class given by a pin type.
 *
 * A self pin gives the class of the blueprint holding the node, and a
 * blueprint class is resolved to its generated class (never its
 * skeleton class).
 * Return nullptr if the type is not a scene.
 */
UClass* GetSceneClassFromPinType( const FEdGraphPinType& PinType, const UEdGraphNode& Node );

/**
 * Check if a scene class can be used to build the output pins.
 *
 * Return false for nullptr and for the base scene class.
 */
bool IsSceneClassValid( const UClass* SceneClass );

/**
 * Return the output values of a scene class.
 *
 * Values are unique, and None is skipped.
 */
TArray<FName> GetSceneOutputValues( const UClass* SceneClass );

/**
 * Create the Scene input pin of a node.
 *
 * It is typed with the base scene class, so a scene of any class can be
 * connected.
 */
void CreateScenePin( UEdGraphNode& Node, const FText& Tooltip );

/**
 * Create the Scene output pin of a node.
 *
 * It is typed with the scene class, or with the base scene class if the
 * scene class is not valid.
 */
void CreateSceneOutputPin( UEdGraphNode& Node, UClass* SceneClass, const FText& Tooltip );

/**
 * Create an exec output pin per output value of a scene class.
 *
 * TooltipFormat receives the output value as {0}.
 */
void CreateOutputValuePins( UEdGraphNode& Node, UClass* SceneClass, const FText& TooltipFormat );

/**
 * Remove from a node the pins depending on its scene class, without
 * destroying them.
 *
 * These pins are:
 * - the output pins, except Then
 * - the orphaned pins
 *
 * The input pins and Then are kept, so their links and the pin being
 * connected stay valid (a drag and drop onto the Scene pin still uses
 * it after the connection).
 * Return the removed pins, to give to UK2Node::RewireOldPinsToNewPins()
 * once the new pins are created.
 */
TArray<UEdGraphPin*> RemoveSceneClassPins( UEdGraphNode& Node );

/** Refresh the graph of a node and mark its blueprint as modified, once its pins changed. */
void NotifySceneClassPinsChanged( UK2Node& Node );

//--- Node behavior

/** Check if a graph is an event graph, the only graph where the nodes can be placed. */
bool IsEventGraph( const UEdGraph* Graph );

/**
 * Add the scene class to the external dependencies of a node.
 *
 * So the node is reconstructed when the scene blueprint is compiled.
 * Return true if the scene class is an external dependency.
 */
bool AddSceneClassDependency( UClass* SceneClass, const UBlueprint* NodeBlueprint, TArray<UStruct*>* OptionalOutput );

/** Register the menu action spawning a node class. */
void RegisterMenuAction( const UEdGraphNode& Node, FBlueprintActionDatabaseRegistrar& ActionRegistrar );

/** Return the menu category of the nodes. */
FText GetMenuCategory();

/**
 * Return the tooltip heading of the nodes, like the latent function
 * calls (Delay).
 *
 * "Latent" is put first, before the heading of UK2Node (a breakpoint
 * state for instance).
 */
FText GetLatentToolTipHeading( const FText& SuperHeading );

//--- Expansion

/**
 * Check the Scene input pin before the expansion.
 *
 * The pin must be connected to a scene of SceneClass, which must be
 * valid.
 * Return false, after logging an error, if the node cannot be expanded.
 */
bool CheckScenePin( FKismetCompilerContext& CompilerContext, const UK2Node& Node, UClass* SceneClass );

/**
 * Spawn an assignment node, with its variable pin connected.
 *
 * The caller connects its exec pin and its value pin.
 */
UK2Node_AssignmentStatement* SpawnAssignment( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UEdGraphPin& VariablePin, bool& bIsErrorFree );

/**
 * Spawn the event receiving the exits of a scene or of a board, bound
 * to a delegate pin.
 *
 * The event gets the parameters of Signature. DelegateInputPin receives
 * the delegate of the event. The event is named from EventNamePrefix
 * and the node.
 *
 * Return the event node.
 */
UK2Node_CustomEvent* SpawnExitEvent( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UFunction* Signature, UEdGraphPin& DelegateInputPin, const TCHAR* EventNamePrefix, bool& bIsErrorFree );

/**
 * Assign the Scene parameter of the exit event, cast to the scene class,
 * to a variable, when the event is fired.
 *
 * Return the exec pin fired after the assignment, or nullptr on error.
 */
UEdGraphPin* AssignEventScene( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UK2Node_CustomEvent& EventNode, UEdGraphPin& VariablePin, UClass* SceneClass, bool& bIsErrorFree );

/**
 * Switch on the OutputValue parameter of the exit event.
 *
 * Each case is linked to the exec output pin of its output value on the
 * node. The switch is executed from ExecSourcePin.
 */
void ExpandSwitchOnOutputValue( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UEdGraphPin& ExecSourcePin, UK2Node_CustomEvent& EventNode, UClass* SceneClass, bool& bIsErrorFree );

} // namespace SceneNodeUtils
} // namespace InteractiveStoryboard
} // namespace Odyssey
