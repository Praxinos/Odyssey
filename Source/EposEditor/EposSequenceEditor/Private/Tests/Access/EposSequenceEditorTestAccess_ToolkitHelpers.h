// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"
#include "Tracks/MovieSceneMaterialTrack.h"

#include "ToolkitHelpers.h"

class AActor;
class ISequencer;
class UActorComponent;
class UClass;
class UMovieSceneTrack;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of ToolkitHelpers.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class ToolkitHelpers::FTest
{
public:
    /** Call the private static ToolkitHelpers::CreateTrack. */
    static UMovieSceneTrack*
    CreateTrack( ISequencer* Sequencer, AActor* Actor, const FGuid& Binding, UClass* TrackClass, FComponentMaterialInfo MaterialTrackInfo = FComponentMaterialInfo() )
    {
        return ToolkitHelpers::CreateTrack( Sequencer, Actor, Binding, TrackClass, MaterialTrackInfo );
    }

    /** Call the private static ToolkitHelpers::CreateComponentTrack. */
    static FGuid
    CreateComponentTrack( ISequencer* Sequencer, AActor* Actor, UActorComponent* Component )
    {
        return ToolkitHelpers::CreateComponentTrack( Sequencer, Actor, Component );
    }

    /** Call the private static ToolkitHelpers::CreatePropertyTrack. */
    static void
    CreatePropertyTrack( ISequencer* Sequencer, AActor* Actor, const FGuid& Binding, UClass* TrackClass, const FString& ComponentPath, const FString& PropertyPath )
    {
        ToolkitHelpers::CreatePropertyTrack( Sequencer, Actor, Binding, TrackClass, ComponentPath, PropertyPath );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
