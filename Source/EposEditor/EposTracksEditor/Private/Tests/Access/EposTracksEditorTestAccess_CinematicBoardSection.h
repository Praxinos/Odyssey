// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/FrameNumber.h"
#include "MovieSceneSequenceID.h"

#include "CinematicBoardTrack/CinematicBoardSection.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FCinematicBoardSection.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FCinematicBoardSection::FTest
{
public:
    /** Cached data of a board section on which its thumbnails depend (private struct FCinematicBoardSection::FCinematicSectionCacheForThumbnail): public constructor and operator!=. */
    using FCinematicSectionCacheForThumbnail = FCinematicBoardSection::FCinematicSectionCacheForThumbnail;

    /** Cached data of the view on which the drawing of a board section depends (private struct FCinematicBoardSection::FViewCachedState): public constructor and operator!=. */
    using FViewCachedState = FCinematicBoardSection::FViewCachedState;

public:
    /** Call the private FCinematicBoardSection::AddTakesMenu of the given section. */
    static void
    AddTakesMenu( FCinematicBoardSection& Section, FMenuBuilder& MenuBuilder )
    {
        Section.AddTakesMenu( MenuBuilder );
    }

    /** Call the private FCinematicBoardSection::FindCameraCutComponentRecursive of the given section. */
    static UCameraComponent*
    FindCameraCutComponentRecursive( FCinematicBoardSection& Section, FFrameNumber GlobalTime, FMovieSceneSequenceID InnerSequenceID, const FMovieSceneSequenceHierarchy& Hierarchy, IMovieScenePlayer& Player )
    {
        return Section.FindCameraCutComponentRecursive( GlobalTime, InnerSequenceID, Hierarchy, Player );
    }

    /** Return KeyThumbnailCache.GetSingleReferenceFrame() of the given section (protected member of FKeyThumbnailSection): the time, in seconds, of the frame drawn by the single thumbnail, unset when a thumbnail is drawn for each key. */
    static TOptional<double>
    GetSingleReferenceFrame( const FCinematicBoardSection& Section )
    {
        return Section.KeyThumbnailCache.GetSingleReferenceFrame();
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
