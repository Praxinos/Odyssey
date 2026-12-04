// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

#include "InteractiveStoryboardPanel.h"

#include "InteractiveStoryboardScenePanel.generated.h"

class APlayerController;
class UInteractiveStoryboardScene;

/**
 * A panel playing a scene.
 *
 * The panel has a single implicit input value, Enter, and the output
 * values of its scene.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( meta = ( DisplayName = "Scene" ) )
class INTERACTIVESTORYBOARD_API UInteractiveStoryboardScenePanel
    : public UInteractiveStoryboardPanel
{
    GENERATED_BODY()

public:
    UInteractiveStoryboardScenePanel( const FObjectInitializer& ObjectInitializer );

public:
    /** Return the implicit input value of the scene panels. */
    static FName GetEnterValue();

public:
    /** Return the class of the scene played by the panel. */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Board|Advanced" )
    TSubclassOf<UInteractiveStoryboardScene> GetSceneClass() const;

    /** Set the class of the scene played by the panel. */
    void SetSceneClass( TSubclassOf<UInteractiveStoryboardScene> InSceneClass );

    /**
     * Create the scene of the panel, like Create Widget does.
     *
     * The scene is owned by OwningPlayer if set, else by the world of
     * WorldContextObject.
     * Return null if the panel has no scene class.
     */
    UFUNCTION( BlueprintCallable, Category = "Interactive Storyboard|Board|Advanced", meta = ( WorldContext = "WorldContextObject" ) )
    UInteractiveStoryboardScene* CreateScene( UObject* WorldContextObject, APlayerController* OwningPlayer ) const;

    //~ Begin UInteractiveStoryboardPanel
    virtual UObject* GetContent() const override;
    virtual TArray<FName> GetInputValues() const override;
    virtual TArray<FName> GetOutputValues() const override;
    //~ End UInteractiveStoryboardPanel

private:
    /** Class of the scene played by the panel (a scene Widget Blueprint). */
    UPROPERTY( EditAnywhere, Category = "Interactive Storyboard|Panel", meta = ( AllowPrivateAccess = "true" ) )
    TSubclassOf<UInteractiveStoryboardScene> SceneClass;
};
