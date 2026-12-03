// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "K2Node.h"
#include "Templates/SubclassOf.h"

#include "K2Node_InteractiveStoryboardOnSceneExited.generated.h"

class UInteractiveStoryboardScene;

/**
 * Blueprint node listening to the exit of a scene.
 *
 * When executed, bind to OnSceneExited of the connected scene. Then,
 * each time the scene exits, fire the exec output pin of the output
 * value it exits with. Like the asynchronous nodes, it can only be
 * placed in an event graph.
 *
 * The Scene output pin gives the scene listened to after Then, and the
 * scene which exits after an output value pin.
 *
 * The output pins are built from the OutputValues of the class of the
 * connected scene, so the scene must be typed with a scene Blueprint
 * (the base UInteractiveStoryboardScene class is not allowed).
 *
 * At compilation, the node is expanded into:
 *   Scene variable = Scene -> Add OnSceneExited -> Then
 *   Custom Event -> Scene variable = exiting scene -> Switch on Name
 *   -> output pins
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS()
class INTERACTIVESTORYBOARDBLUEPRINTNODES_API UK2Node_InteractiveStoryboardOnSceneExited
    : public UK2Node
{
    GENERATED_BODY()

public:
    UK2Node_InteractiveStoryboardOnSceneExited( const FObjectInitializer& ObjectInitializer );

public:
    /** Return the scene input pin. */
    UEdGraphPin* GetScenePin() const;

    /**
     * Return the scene output pin.
     *
     * It gives the scene listened to after the Then pin, and the scene
     * which exits after an output value pin.
     */
    UEdGraphPin* GetSceneOutputPin() const;

    /** Return the exec output pin fired once the node is bound to the scene. */
    UEdGraphPin* GetThenPin() const;

    /** Return the exec output pin of an output value, or nullptr if it does not exist. */
    UEdGraphPin* GetOutputPin( FName OutputValue ) const;

    /** Return the class of the scene the output pins are built from. */
    UClass* GetSceneClass() const;

    /**
     * Return the output values of the scene class.
     *
     * Values are unique, and None is skipped.
     */
    TArray<FName> GetSceneOutputValues() const;

    //~ Begin UEdGraphNode
    virtual void AllocateDefaultPins() override;
    virtual FText GetNodeTitle( ENodeTitleType::Type TitleType ) const override;
    virtual FText GetTooltipText() const override;
    virtual FSlateIcon GetIconAndTint( FLinearColor& OutColor ) const override;
    virtual void PinConnectionListChanged( UEdGraphPin* Pin ) override;
    virtual bool IsCompatibleWithGraph( const UEdGraph* TargetGraph ) const override;
    //~ End UEdGraphNode

    //~ Begin UK2Node
    virtual bool IsNodeSafeToIgnore() const override { return true; }
    virtual FName GetCornerIcon() const override;
    virtual FText GetToolTipHeading() const override;
    virtual void ExpandNode( FKismetCompilerContext& CompilerContext, UEdGraph* SourceGraph ) override;
    virtual bool HasExternalDependencies( TArray<UStruct*>* OptionalOutput ) const override;
    virtual void GetMenuActions( FBlueprintActionDatabaseRegistrar& ActionRegistrar ) const override;
    virtual FText GetMenuCategory() const override;
    virtual bool IsLatentForMacros() const override;
    //~ End UK2Node

private:
    /**
     * Create the pins depending on the scene class: the Scene output pin
     * and the output value pins.
     */
    void CreateSceneClassPins();

    /**
     * Rebuild the pins depending on the scene class, once it changed.
     *
     * The other pins are kept, unlike ReconstructNode(), so the Scene pin
     * being connected stays valid. The links of the rebuilt pins are moved
     * to the new pins, or kept on orphaned pins.
     */
    void RefreshSceneClassPins();

private:
    /**
     * Class of the scene the output pins are built from.
     *
     * Deduced from the pin connected to the scene input pin.
     */
    UPROPERTY()
    TSubclassOf<UInteractiveStoryboardScene> SceneClass;
};
