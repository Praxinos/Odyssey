// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "K2Node.h"
#include "Templates/SubclassOf.h"

#include "K2Node_InteractiveStoryboardPlayScene.generated.h"

class UInteractiveStoryboardScene;

/**
 * Blueprint node playing a scene with the Interactive Storyboard subsystem.
 *
 * When executed, play the connected scene with the connected subsystem,
 * in place of its current scene (see
 * UInteractiveStoryboardSubsystem::PlayScene()), and fire Then. When the
 * scene ends, fire:
 * - the exec output pin of the output value it exits with
 * - Interrupted, if it is replaced by another scene or a level change
 *
 * The Scene output pin gives the scene played after Then, and the scene
 * which ends after an output value pin or Interrupted.
 *
 * The output pins are built from the OutputValues of the class of the
 * connected scene, so the scene must be typed with a scene Blueprint
 * (the base UInteractiveStoryboardScene class is not allowed). Like the
 * asynchronous nodes, it can only be placed in an event graph.
 *
 * At compilation, the node is expanded into:
 *   Scene variable = Scene -> Played = Scene
 *   -> Subsystem.PlayScene( Played, exit event )
 *   -> Scene variable = Played -> Then
 *   Custom Event -> Scene variable = ending scene
 *   -> Branch on IsOutputValueValid -> Switch on Name -> output pins
 *                                   -> Interrupted
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS()
class INTERACTIVESTORYBOARDBLUEPRINTNODES_API UK2Node_InteractiveStoryboardPlayScene
    : public UK2Node
{
    GENERATED_BODY()

public:
    UK2Node_InteractiveStoryboardPlayScene( const FObjectInitializer& ObjectInitializer );

public:
    /** Return the subsystem input pin. */
    UEdGraphPin* GetSubsystemPin() const;

    /** Return the scene input pin. */
    UEdGraphPin* GetScenePin() const;

    /**
     * Return the scene output pin.
     *
     * It gives the scene played after the Then pin, and the scene which
     * ends after an output value pin or the Interrupted pin.
     */
    UEdGraphPin* GetSceneOutputPin() const;

    /** Return the exec output pin fired once the scene is played. */
    UEdGraphPin* GetThenPin() const;

    /** Return the exec output pin of an output value, or nullptr if it does not exist. */
    UEdGraphPin* GetOutputPin( FName OutputValue ) const;

    /** Return the exec output pin fired when the scene is interrupted. */
    UEdGraphPin* GetInterruptedPin() const;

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
     * and the output value pins, then
     * Interrupted.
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
