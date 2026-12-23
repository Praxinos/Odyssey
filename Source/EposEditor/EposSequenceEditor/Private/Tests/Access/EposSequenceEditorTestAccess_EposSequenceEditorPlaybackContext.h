// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakInterfacePtr.h"
#include "UObject/WeakObjectPtr.h"

#include "Misc/EposSequenceEditorPlaybackContext.h"

class IMovieScenePlaybackClient;
class UEposMovieSceneSequence;
class UWorld;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FEposSequenceEditorPlaybackContext.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FEposSequenceEditorPlaybackContext::FTest
{
public:
    /** Call the private static FEposSequenceEditorPlaybackContext::ComputePlaybackContextAndClient. */
    static FEposSequenceEditorPlaybackContext::FContextAndClient
    ComputePlaybackContextAndClient( const UEposMovieSceneSequence* EposSequence )
    {
        return FEposSequenceEditorPlaybackContext::ComputePlaybackContextAndClient( EposSequence );
    }

    /** Call the private FEposSequenceEditorPlaybackContext::UpdateCachedContextAndClient of the given context. */
    static void
    UpdateCachedContextAndClient( const FEposSequenceEditorPlaybackContext& PlaybackContext )
    {
        PlaybackContext.UpdateCachedContextAndClient();
    }

    /** Call the private FEposSequenceEditorPlaybackContext::OnPieEvent of the given context. */
    static void
    OnPieEvent( FEposSequenceEditorPlaybackContext& PlaybackContext, bool bIsSimulating )
    {
        PlaybackContext.OnPieEvent( bIsSimulating );
    }

    /** Call the private FEposSequenceEditorPlaybackContext::OnMapChange of the given context. */
    static void
    OnMapChange( FEposSequenceEditorPlaybackContext& PlaybackContext, uint32 MapChangeFlags )
    {
        PlaybackContext.OnMapChange( MapChangeFlags );
    }

    /** Call the private FEposSequenceEditorPlaybackContext::OnWorldListChanged of the given context. */
    static void
    OnWorldListChanged( FEposSequenceEditorPlaybackContext& PlaybackContext, UWorld* World )
    {
        PlaybackContext.OnWorldListChanged( World );
    }

    /** The private FEposSequenceEditorPlaybackContext::WeakCurrentContext of the given context (cached world). */
    static TWeakObjectPtr<UWorld>&
    GetWeakCurrentContext( const FEposSequenceEditorPlaybackContext& PlaybackContext )
    {
        return PlaybackContext.WeakCurrentContext;
    }

    /** The private FEposSequenceEditorPlaybackContext::WeakCurrentClient of the given context (cached playback client). */
    static TWeakInterfacePtr<IMovieScenePlaybackClient>&
    GetWeakCurrentClient( const FEposSequenceEditorPlaybackContext& PlaybackContext )
    {
        return PlaybackContext.WeakCurrentClient;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
