// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/WeakObjectPtr.h"

#include "InteractiveStoryboardSubsystem.h"

#include "InteractiveStoryboardSubsystemTestListener.generated.h"

class UInteractiveStoryboardScene;

/**
 * Listener of the Interactive Storyboard subsystem tests.
 *
 * It records the exits notified by the subsystem (the event given to
 * PlayScene()) and by the scenes (OnSceneExited), with the state of the
 * subsystem at notification time.
 *
 * @note Only used by the automation tests. UHT does not support reflected
 *       types inside a WITH_DEV_AUTOMATION_TESTS block, so it is always
 *       compiled.
 */
UCLASS( Transient )
class UInteractiveStoryboardSubsystemTestListener
    : public UObject
{
    GENERATED_BODY()

public:
    /** An exit notification, with the state at notification time. */
    struct FExit
    {
        /** The scene which exits. */
        TWeakObjectPtr<UInteractiveStoryboardScene> Scene;

        /** The output value the scene exits with. */
        FName OutputValue;

        /** Whether the scene exits with OutputValue, false if it is interrupted. */
        bool bIsOutputValueValid = false;

        /** Whether the scene was in the viewport. */
        bool bWasInViewport = false;

        /** The current scene of the subsystem. */
        TWeakObjectPtr<UInteractiveStoryboardScene> CurrentScene;
    };

public:
    /** Return an event calling HandleSubsystemExit(), to give to PlayScene(). */
    FInteractiveStoryboardSceneExitedEvent MakeSubsystemEvent();

    /** Record an end notified by the subsystem, and play the scene again after an exit if asked. */
    UFUNCTION()
    void HandleSubsystemExit( UInteractiveStoryboardScene* Scene, FName OutputValue, bool bIsOutputValueValid );

    /** Record an exit notified by OnSceneExited of a scene. */
    UFUNCTION()
    void HandleSceneExit( UInteractiveStoryboardScene* Scene, FName OutputValue );

private:
    /** Return an exit notification, with the current state. */
    FExit MakeExit( UInteractiveStoryboardScene* Scene, FName OutputValue, bool bIsOutputValueValid ) const;

public:
    /** Subsystem playing the scenes. */
    UPROPERTY()
    TObjectPtr<UInteractiveStoryboardSubsystem> Subsystem;

    /** Whether HandleSubsystemExit() plays the exiting scene again, after an exit (not an interruption). */
    bool bPlayAgainOnExit = false;

    /** Exits notified by the subsystem. */
    TArray<FExit> SubsystemExits;

    /** Exits notified by the scenes. */
    TArray<FExit> SceneExits;
};
