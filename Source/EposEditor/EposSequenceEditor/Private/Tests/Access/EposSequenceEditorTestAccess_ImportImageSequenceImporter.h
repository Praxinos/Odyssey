// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "Import/ImportImageSequenceImporter.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FImportImageSequenceImporter.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 * The constructor of FImportImageSequenceImporter already calls Build once.
 */
class FImportImageSequenceImporter::FTest
{
public:
    /** Call the private FImportImageSequenceImporter::Build of the given importer. */
    static void
    Build( FImportImageSequenceImporter& Importer, const FPatternKeywordLists& PatternKeywordLists, FString& OutErrorMessage )
    {
        Importer.Build( PatternKeywordLists, OutErrorMessage );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
