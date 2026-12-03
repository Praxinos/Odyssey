// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/WeakObjectPtr.h"

#include "InteractiveStoryboardSubsystem.generated.h"

class UInteractiveStoryboardScene;
class UWorld;

/**
 * Signature of the event called when a scene played by the subsystem ends.
 *
 * The scene ends either:
 * - by an exit, with one of its output values
 * - by an interruption, without output value: it is replaced by
 *   PlayScene(), its world is cleaned up (level change), or the game
 *   instance shuts down
 *
 * @param Scene                The scene which ends.
 * @param OutputValue          The output value the scene exits with, None
 *                             if it is interrupted.
 * @param bIsOutputValueValid  True if the scene exits with OutputValue,
 *                             false if it is interrupted.
 */
DECLARE_DYNAMIC_DELEGATE_ThreeParams( FInteractiveStoryboardSceneExitedEvent, UInteractiveStoryboardScene*, Scene, FName, OutputValue, bool, bIsOutputValueValid );

/**
 * Subsystem playing the scenes of an interactive storyboard.
 *
 * It displays one scene at a time, the current scene, in the viewport:
 * - PlayScene() replaces the current scene by another one
 * - ExitScene() removes the current scene and notifies its exit
 *
 * Being owned by the game instance, it is reachable from any Blueprint
 * (Level Blueprint, Game Mode, actors, scenes, ...).
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( meta = ( DisplayName = "Interactive Storyboard Subsystem" ) )
class INTERACTIVESTORYBOARD_API UInteractiveStoryboardSubsystem
    : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    //~ Begin USubsystem
    virtual void Initialize( FSubsystemCollectionBase& Collection ) override;
    virtual void Deinitialize() override;
    //~ End USubsystem

    /**
     * Play a scene, in place of the current scene.
     *
     * - Remove the current scene from the viewport
     * - Add the scene to the viewport, as the current scene
     * - Call the event of the replaced scene, as interrupted
     *
     * OnSceneExited is called once, when the scene ends:
     * - when it exits, through ExitScene() of the subsystem or of the
     *   scene: IsOutputValueValid is true
     * - when it is interrupted, by another PlayScene() (even of the same
     *   scene) or a level change: IsOutputValueValid is false and
     *   OutputValue is None
     *
     * The event of an interrupted scene is called once the new scene
     * plays: if it plays another scene, this last one wins. On a level
     * change, avoid playing a scene from the event: the scene is
     * destroyed with its world.
     */
    UFUNCTION( BlueprintCallable, Category = "Interactive Storyboard|Subsystem" )
    void PlayScene( UInteractiveStoryboardScene* Scene, FInteractiveStoryboardSceneExitedEvent OnSceneExited );

    /**
     * Exit the current scene with one of its output values.
     *
     * - Remove the current scene from the viewport
     * - Call ExitScene() of the scene, which notifies its listeners
     * - Call the OnSceneExited event given to PlayScene(), with
     *   IsOutputValueValid true
     *
     * The event can play another scene, or the same one again.
     * Nothing is done if there is no current scene, or if the value is
     * not one of its output values.
     *
     * Return true if the current scene exited.
     */
    UFUNCTION( BlueprintCallable, Category = "Interactive Storyboard|Subsystem" )
    bool ExitScene( FName OutputValue );

    /**
     * Return the scene currently played.
     *
     * Return null if no scene is played.
     */
    UFUNCTION( BlueprintPure, Category = "Interactive Storyboard|Subsystem" )
    UInteractiveStoryboardScene* GetCurrentScene() const;

private:
    /** Forward the exit of the current scene to the event given to PlayScene(). */
    UFUNCTION()
    void HandleSceneExited( UInteractiveStoryboardScene* Scene, FName OutputValue );

    /** Interrupt the current scene, when the world it belongs to is cleaned up. */
    void HandleWorldCleanup( UWorld* World, bool bSessionEnded, bool bCleanupResources );

    /**
     * Forget the current scene, then call its event as interrupted.
     *
     * The scene is not removed from the viewport.
     */
    void InterruptCurrentScene();

    /**
     * Forget the current scene and its event, without removing it from
     * the viewport.
     */
    void ReleaseCurrentScene();

private:
    /** Scene currently played, displayed in the viewport. */
    TWeakObjectPtr<UInteractiveStoryboardScene> CurrentScene;

    /** Event given to PlayScene() with the current scene. */
    FInteractiveStoryboardSceneExitedEvent CurrentSceneExitedEvent;

    /** Handle of the world cleanup delegate. */
    FDelegateHandle WorldCleanupHandle;
};
