// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "MovieSceneSequenceID.h"

#include "Export/ExportConverter.h"

class UShotSequence;
struct FMovieSceneSequenceTransform;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FExportConverter.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 * The constructor of FExportConverter already calls Convert once.
 */
class FExportConverter::FTest
{
public:
    /** Call the private FExportConverter::Convert of the given converter. */
    static void
    Convert( FExportConverter& Converter )
    {
        Converter.Convert();
    }

    /** Call the private FExportConverter::ProcessSequencerMarks of the given converter. */
    static void
    ProcessSequencerMarks( const FExportConverter& Converter, UShotSequence& ShotSequence, FMovieSceneSequenceIDRef SequenceId, const FMovieSceneSequenceTransform& RootToSequenceTransform, TArray<FExportPanel>& Panels )
    {
        Converter.ProcessSequencerMarks( ShotSequence, SequenceId, RootToSequenceTransform, Panels );
    }

    /** Call the private FExportConverter::ProcessAnimationCuts of the given converter. */
    static void
    ProcessAnimationCuts( const FExportConverter& Converter, UShotSequence& ShotSequence, FMovieSceneSequenceIDRef SequenceId, const FMovieSceneSequenceTransform& RootToSequenceTransform, TArray<FExportPanel>& Panels )
    {
        Converter.ProcessAnimationCuts( ShotSequence, SequenceId, RootToSequenceTransform, Panels );
    }

    /** Call the private FExportConverter::ProcessFirstShotFrame of the given converter. */
    static void
    ProcessFirstShotFrame( const FExportConverter& Converter, UShotSequence& ShotSequence, FMovieSceneSequenceIDRef SequenceId, const FMovieSceneSequenceTransform& RootToSequenceTransform, TArray<FExportPanel>& Panels )
    {
        Converter.ProcessFirstShotFrame( ShotSequence, SequenceId, RootToSequenceTransform, Panels );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
