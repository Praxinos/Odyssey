// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Channels/MovieSceneChannelHandle.h"

#include "CinematicBoardTrack/MetaChannelProxy.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FMetaChannel.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FMetaChannel::FTest
{
public:
    /** Call the protected FMetaChannel::FindFirstChannelEditorInterface of the given meta channel. */
    static ISequencerChannelInterface*
    FindFirstChannelEditorInterface( const FMetaChannel& MetaChannel )
    {
        return MetaChannel.FindFirstChannelEditorInterface();
    }

    /** Call the protected FMetaChannel::FindChannelEditorInterface of the given meta channel. */
    static ISequencerChannelInterface*
    FindChannelEditorInterface( const FMetaChannel& MetaChannel, FMovieSceneChannelHandle ChannelHandle )
    {
        return MetaChannel.FindChannelEditorInterface( ChannelHandle );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
