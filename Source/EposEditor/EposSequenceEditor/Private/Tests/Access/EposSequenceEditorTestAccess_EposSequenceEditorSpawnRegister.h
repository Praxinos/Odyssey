// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Containers/Map.h"
#include "Containers/Set.h"
#include "Delegates/IDelegateInstance.h"

#include "Misc/EposSequenceEditorSpawnRegister.h"

class ACineCameraActor;
class FLevelEditorViewportClient;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FEposSequenceEditorSpawnRegister.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FEposSequenceEditorSpawnRegister::FTest
{
public:
    /** Call the private FEposSequenceEditorSpawnRegister::BindToLevelViewportClients of the given register. */
    static void
    BindToLevelViewportClients( FEposSequenceEditorSpawnRegister& SpawnRegister )
    {
        SpawnRegister.BindToLevelViewportClients();
    }

    /** Call the private FEposSequenceEditorSpawnRegister::HandleLevelViewportClientListChanged of the given register. */
    static void
    HandleLevelViewportClientListChanged( FEposSequenceEditorSpawnRegister& SpawnRegister )
    {
        SpawnRegister.HandleLevelViewportClientListChanged();
    }

    /** Call the private FEposSequenceEditorSpawnRegister::HandleLockChanged of the given register. */
    static void
    HandleLockChanged( FEposSequenceEditorSpawnRegister& SpawnRegister, FLevelEditorViewportClient* ViewportClient )
    {
        SpawnRegister.HandleLockChanged( ViewportClient );
    }

    /** Call the private FEposSequenceEditorSpawnRegister::PilotCamera of the given register. */
    static void
    PilotCamera( FEposSequenceEditorSpawnRegister& SpawnRegister, FLevelEditorViewportClient& ViewportClient, ACineCameraActor& Camera )
    {
        SpawnRegister.PilotCamera( ViewportClient, Camera );
    }

    /** The private FEposSequenceEditorSpawnRegister::LockChangedHandles of the given register. */
    static const TMap<FLevelEditorViewportClient*, FDelegateHandle>&
    GetLockChangedHandles( const FEposSequenceEditorSpawnRegister& SpawnRegister )
    {
        return SpawnRegister.LockChangedHandles;
    }

    /** The private FEposSequenceEditorSpawnRegister::ViewportsPilotingSpawnedCameras of the given register. */
    static const TSet<FLevelEditorViewportClient*>&
    GetViewportsPilotingSpawnedCameras( const FEposSequenceEditorSpawnRegister& SpawnRegister )
    {
        return SpawnRegister.ViewportsPilotingSpawnedCameras;
    }

    /** The private FEposSequenceEditorSpawnRegister::IgnoreLockChangedDelegate of the given register. */
    static bool
    GetIgnoreLockChangedDelegate( const FEposSequenceEditorSpawnRegister& SpawnRegister )
    {
        return SpawnRegister.IgnoreLockChangedDelegate;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
