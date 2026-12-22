// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/FrameNumber.h"
#include "MovieSceneSequenceID.h"
#include "Templates/Tuple.h"

#include "Export/ImageSequence/ExportImageSequenceNamingFormatter.h"

class UEposMovieSceneSequence;
class UMovieSceneSequence;
class UShotSequence;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FExportImageSequenceNamingFormatter.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FExportImageSequenceNamingFormatter::FTest
{
public:
    /** Call the private FExportImageSequenceNamingFormatter::GetShot of the given formatter. */
    static TTuple<UShotSequence*, FMovieSceneSequenceID>
    GetShot( const FExportImageSequenceNamingFormatter& Formatter )
    {
        return Formatter.GetShot();
    }

    /** Call the private FExportImageSequenceNamingFormatter::GetSequence of the given formatter. */
    static TTuple<UMovieSceneSequence*, FMovieSceneSequenceID>
    GetSequence( const FExportImageSequenceNamingFormatter& Formatter )
    {
        return Formatter.GetSequence();
    }

    /** The private FExportImageSequenceNamingFormatter::mRootEposSequence of the given formatter. */
    static UEposMovieSceneSequence*
    GetRootEposSequence( const FExportImageSequenceNamingFormatter& Formatter )
    {
        return Formatter.mRootEposSequence;
    }

    /** The private FExportImageSequenceNamingFormatter::mRootEposSequenceId of the given formatter. */
    static FMovieSceneSequenceID
    GetRootEposSequenceId( const FExportImageSequenceNamingFormatter& Formatter )
    {
        return Formatter.mRootEposSequenceId;
    }

    /** The private FExportImageSequenceNamingFormatter::mFrameInRootEposSequence of the given formatter. */
    static FFrameNumber
    GetFrameInRootEposSequence( const FExportImageSequenceNamingFormatter& Formatter )
    {
        return Formatter.mFrameInRootEposSequence;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
