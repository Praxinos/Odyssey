// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "KeyParams.h"
#include "KeyframeTrackEditor.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieSceneSequenceID.h"
#include "TransformData.h"

#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of ShotSequenceTools.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class ShotSequenceTools::FTest
{
public:
    /** Scoped focus of an inner sequence (private class ShotSequenceTools::cTemporarySwitchInner): declare one in a scope, as the tools do. */
    using FTemporarySwitchInner = ShotSequenceTools::cTemporarySwitchInner;

    /** Entry of the history of the selected actors (protected struct ShotSequenceTools::FBindingAndActorClass). */
    using FBindingAndActorClass = ShotSequenceTools::FBindingAndActorClass;

public:
    //~ Begin EposSequenceTools_Board

    /** Call the private ShotSequenceTools::FindNextOrPreviousShot. */
    static UMovieSceneSubSection*
    FindNextOrPreviousShot( UMovieSceneSequence* Sequence, FFrameNumber SearchFromTime, bool bNextShot )
    {
        return ShotSequenceTools::FindNextOrPreviousShot( Sequence, SearchFromTime, bNextShot );
    }

    /** Call the private ShotSequenceTools::CloneInnerContent. */
    static void
    CloneInnerContent( ISequencer* Sequencer, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, bool bEmptyDrawings )
    {
        ShotSequenceTools::CloneInnerContent( Sequencer, Sequence, SequenceID, bEmptyDrawings );
    }

    /** Call the private ShotSequenceTools::CloneInnerAnimation. */
    static void
    CloneInnerAnimation( ISequencer* Sequencer, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, UMovieScene* MovieScene, FGuid AnimationBinding, bool bIsSpawnable, ACineCameraActor* ClonedCamera, bool bAttachAnimationToCamera )
    {
        ShotSequenceTools::CloneInnerAnimation( Sequencer, Sequence, SequenceID, MovieScene, AnimationBinding, bIsSpawnable, ClonedCamera, bAttachAnimationToCamera );
    }

    //~ End EposSequenceTools_Board

    //~ Begin EposSequenceTools

    /** Return the history of the selected actors (protected static ShotSequenceTools::mDirectBindingsSelectedHistory), to read it, or to save and restore it around a test. */
    static TArray<FBindingAndActorClass>&
    GetSelectedHistory()
    {
        return ShotSequenceTools::mDirectBindingsSelectedHistory;
    }

    /** Empty the history of the selected actors (protected static ShotSequenceTools::mDirectBindingsSelectedHistory). */
    static void
    ResetSelectedHistory()
    {
        ShotSequenceTools::mDirectBindingsSelectedHistory.Reset();
    }

    /** Call the private ShotSequenceTools::GetTransformKeys. */
    static void
    GetTransformKeys( ISequencer& Sequencer, const TOptional<FTransformData>& LastTransform, const FTransformData& CurrentTransform, EMovieSceneTransformChannel ChannelsToKey, UObject* Object, UMovieSceneSection* Section, FGeneratedTrackKeys& OutGeneratedKeys )
    {
        ShotSequenceTools::GetTransformKeys( Sequencer, LastTransform, CurrentTransform, ChannelsToKey, Object, Section, OutGeneratedKeys );
    }

    /** Call the private ShotSequenceTools::AddKeysToSection. */
    static bool
    AddKeysToSection( ISequencer& Sequencer, UMovieSceneSection* Section, FFrameNumber KeyTime, const FGeneratedTrackKeys& Keys, ESequencerKeyMode KeyMode, EKeyFrameTrackEditorSetDefault SetDefault )
    {
        return ShotSequenceTools::AddKeysToSection( Sequencer, Section, KeyTime, Keys, KeyMode, SetDefault );
    }

    //~ End EposSequenceTools

    //~ Begin EposSequenceTools_Camera

    /** Call the private ShotSequenceTools::CreateCamera. */
    static void
    CreateCamera( ISequencer& Sequencer, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, const FCameraArgs& CameraArgs, const FAnimationArgs* AnimationArgs )
    {
        ShotSequenceTools::CreateCamera( Sequencer, Sequence, SequenceID, CameraArgs, AnimationArgs );
    }

    /** Call the private ShotSequenceTools::SpawnCamera. */
    static ACineCameraActor*
    SpawnCamera( UWorld* World, const FTransform& Transform )
    {
        return ShotSequenceTools::SpawnCamera( World, Transform );
    }

    /** Call the private ShotSequenceTools::CreateCameraCut. */
    static void
    CreateCameraCut( IMovieScenePlayer& Player, UMovieSceneSequence* Sequence, FGuid CameraGuid, FFrameNumber FrameNumber )
    {
        ShotSequenceTools::CreateCameraCut( Player, Sequence, CameraGuid, FrameNumber );
    }

    /** Call the private overload of ShotSequenceTools::SnapCameraToViewport taking a player, a transform and a key interpolation. */
    static bool
    SnapCameraToViewport( IMovieScenePlayer& Player, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, FGuid CameraGuid, FFrameNumber FrameNumber, const FTransform& NewTransform, EMovieSceneKeyInterpolation Interpolation )
    {
        return ShotSequenceTools::SnapCameraToViewport( Player, Sequence, SequenceID, CameraGuid, FrameNumber, NewTransform, Interpolation );
    }

    /** Call the private overload of ShotSequenceTools::StopPilotingCamera taking the sequence and its id. */
    static void
    StopPilotingCamera( ISequencer& Sequencer, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, FFrameNumber FrameNumber, ACineCameraActor* Camera, const TOptional<FTransformData>& PreviousTransform, const FTransformData& NewTransform )
    {
        ShotSequenceTools::StopPilotingCamera( Sequencer, Sequence, SequenceID, FrameNumber, Camera, PreviousTransform, NewTransform );
    }

    //~ End EposSequenceTools_Camera

    //~ Begin EposSequenceTools_Animation

    /** Call the private ShotSequenceTools::SelectSingleAnimation. */
    static void
    SelectSingleAnimation( ISequencer& Sequencer, UMovieSceneSubSection* SubSection, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, FGuid AnimationBinding )
    {
        ShotSequenceTools::SelectSingleAnimation( Sequencer, SubSection, Sequence, SequenceID, AnimationBinding );
    }

    /** Call the private ShotSequenceTools::SelectMultiAnimation. */
    static void
    SelectMultiAnimation( ISequencer& Sequencer, UMovieSceneSubSection* SubSection, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, FGuid AnimationBinding )
    {
        ShotSequenceTools::SelectMultiAnimation( Sequencer, SubSection, Sequence, SequenceID, AnimationBinding );
    }

    /** Call the private ShotSequenceTools::SpawnAnimation. */
    static AOdysseyAnimationActor*
    SpawnAnimation( UWorld* World, ACineCameraActor* Camera, float FocusDistance, float SafeMargin, FVector2D RelativeScaling )
    {
        return ShotSequenceTools::SpawnAnimation( World, Camera, FocusDistance, SafeMargin, RelativeScaling );
    }

    /** Call the private ShotSequenceTools::SpawnAndBindAnimation. */
    static AOdysseyAnimationActor*
    SpawnAndBindAnimation( ISequencer& Sequencer, UMovieSceneSequence* Sequence, FMovieSceneSequenceIDRef SequenceID, FGuid CameraGuid, ACineCameraActor* Camera, FFrameNumber FrameNumber, const FAnimationArgs& AnimationArgs, FGuid* OutGuid )
    {
        return ShotSequenceTools::SpawnAndBindAnimation( Sequencer, Sequence, SequenceID, CameraGuid, Camera, FrameNumber, AnimationArgs, OutGuid );
    }

    //~ End EposSequenceTools_Animation
};

#endif // WITH_DEV_AUTOMATION_TESTS
