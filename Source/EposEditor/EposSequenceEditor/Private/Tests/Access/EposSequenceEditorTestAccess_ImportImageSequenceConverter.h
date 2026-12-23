// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "Import/ImportImageSequenceConverter.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FImportImageSequenceConverter.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 * The constructor of FImportImageSequenceConverter already converts the structure it is given.
 */
class FImportImageSequenceConverter::FTest
{
public:
    /** Call the private FImportImageSequenceConverter::GetDuration( const FImportImageSequenceBoard& ) of the given converter. */
    static int32
    GetBoardDuration( const FImportImageSequenceConverter& Converter, const FImportImageSequenceBoard& Board )
    {
        return Converter.GetDuration( Board );
    }

    /** Call the private FImportImageSequenceConverter::GetDuration( const FImportImageSequenceShot& ) of the given converter. */
    static int32
    GetShotDuration( const FImportImageSequenceConverter& Converter, const FImportImageSequenceShot& Shot )
    {
        return Converter.GetDuration( Shot );
    }

    /** Call the private FImportImageSequenceConverter::ConvertFromDisplayRateToTickResolution of the given converter. */
    static int32
    ConvertFromDisplayRateToTickResolution( const FImportImageSequenceConverter& Converter, int32 Duration )
    {
        return Converter.ConvertFromDisplayRateToTickResolution( Duration );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
