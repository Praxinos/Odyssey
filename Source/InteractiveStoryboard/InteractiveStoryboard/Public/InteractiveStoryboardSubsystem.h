// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/WeakObjectPtr.h"

#include "InteractiveStoryboardSubsystem.generated.h"

class UInteractiveStoryboardBoard;
class UInteractiveStoryboardBoardPanel;
class UInteractiveStoryboardScene;
class UInteractiveStoryboardScenePanel;
class UWorld;
struct FInteractiveStoryboardStep;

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
 * Signature of the event called when a board played by the subsystem ends.
 *
 * The board ends either:
 * - by an exit, with one of its output values
 * - without output value: it is interrupted (see
 *   FInteractiveStoryboardSceneExitedEvent), or it stops on a link
 *   leading nowhere
 *
 * @param Board                The board which ends.
 * @param OutputValue          The output value the board exits with, None
 *                             if it ends without output value.
 * @param bIsOutputValueValid  True if the board exits with OutputValue,
 *                             false if it ends without output value.
 */
DECLARE_DYNAMIC_DELEGATE_ThreeParams( FInteractiveStoryboardBoardExitedEvent, UInteractiveStoryboardBoard*, Board, FName, OutputValue, bool, bIsOutputValueValid );

/**
 * A board being played by the subsystem, in the stack of the boards.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this struct stays in the global namespace.
 */
USTRUCT()
struct FInteractiveStoryboardBoardFrame
{
    GENERATED_BODY()

public:
    /** The board being played. */
    UPROPERTY()
    TObjectPtr<UInteractiveStoryboardBoard> Board;

    /**
     * The board panel playing the board, in the board of the previous
     * frame.
     *
     * Null for the board given to PlayBoard().
     */
    UPROPERTY()
    TObjectPtr<UInteractiveStoryboardBoardPanel> Panel;
};

/**
 * Subsystem playing the scenes of an interactive storyboard.
 *
 * It displays one scene at a time, the current scene, in the viewport:
 * - PlayScene() replaces the current scene by another one
 * - ExitScene() removes the current scene and notifies its exit
 * - PlayBoard() plays the scenes of a board one after the other,
 *   following its links
 * - ExitBoard() ends the current board and notifies its exit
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
    /**
     * Report an output value of a board which the Play Board node does
     * not know.
     *
     * Called by the Play Board node, when the board it played exits
     * with an output value the node has no pin for: the board changed
     * since the Blueprint of the node was compiled. The node then fires
     * Interrupted.
     */
    UFUNCTION( BlueprintCallable, Category = "Interactive Storyboard|Subsystem", meta = ( BlueprintInternalUseOnly = "true" ) )
    static void ReportUnknownBoardOutputValue( const UInteractiveStoryboardBoard* Board, FName OutputValue );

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
     * Play a board from one of its input values, in place of the
     * current scene or board.
     *
     * Follow the links of the board from InputValue:
     * - a scene panel creates its scene and plays it, like PlayScene();
     *   when the scene exits, the board goes on from its output value
     * - a board panel plays its board, from the same input value; when
     *   this board exits, the board goes on from its output value
     * - an output value of the board ends it
     *
     * Each scene is created again for each panel played, owned by the
     * game instance.
     *
     * OnBoardExited is called once, when the board ends:
     * - when it exits with one of its output values:
     *   IsOutputValueValid is true
     * - when it is interrupted, like a scene (another PlayScene() or
     *   PlayBoard(), a level change): IsOutputValueValid is false and
     *   OutputValue is None
     * - when it stops on a link leading nowhere, a panel without
     *   content, or a loop of links playing no scene: IsOutputValueValid
     *   is false and OutputValue is None
     *
     * The event of an interrupted board is called once the new board
     * plays.
     */
    UFUNCTION( BlueprintCallable, Category = "Interactive Storyboard|Subsystem" )
    void PlayBoard( UInteractiveStoryboardBoard* Board, FName InputValue, FInteractiveStoryboardBoardExitedEvent OnBoardExited );

    /**
     * Exit the current board with one of its output values.
     *
     * The current board is the board given to PlayBoard(), whatever
     * board panel plays the current scene.
     * - Forget the board
     * - Remove its current scene from the viewport, as interrupted:
     *   OnSceneExited of the scene is not broadcast
     * - Call the OnBoardExited event given to PlayBoard(), with
     *   IsOutputValueValid true
     *
     * The event can play another board, or the same one again.
     * Nothing is done if no board is played, or if the value is not one
     * of its output values.
     *
     * Return true if the current board exited.
     */
    UFUNCTION( BlueprintCallable, Category = "Interactive Storyboard|Subsystem" )
    bool ExitBoard( FName OutputValue );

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

    /** Go on with the current board, once its scene ends. */
    UFUNCTION()
    void HandleBoardSceneExited( UInteractiveStoryboardScene* Scene, FName OutputValue, bool bIsOutputValueValid );

    /**
     * Follow the links of the current board from a step, until a scene
     * plays or the board ends.
     */
    void AdvanceBoard( FInteractiveStoryboardStep Step );

    /** Forget the current board, then call its event. */
    void EndBoard( FName OutputValue, bool bIsOutputValueValid );

    /**
     * Forget the current board and its event, without touching its
     * scene.
     */
    void ReleaseBoard();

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

    /**
     * Stack of the boards being played, from the board given to
     * PlayBoard() to the board of the current scene panel.
     *
     * Empty if no board is played.
     */
    UPROPERTY()
    TArray<FInteractiveStoryboardBoardFrame> BoardFrames;

    /** Scene panel of the current board whose scene is played. */
    UPROPERTY()
    TObjectPtr<UInteractiveStoryboardScenePanel> BoardScenePanel;

    /** Scene played by the current board. */
    TWeakObjectPtr<UInteractiveStoryboardScene> BoardScene;

    /** Event given to PlayBoard() with the current board. */
    FInteractiveStoryboardBoardExitedEvent CurrentBoardExitedEvent;

    /** Handle of the world cleanup delegate. */
    FDelegateHandle WorldCleanupHandle;
};
