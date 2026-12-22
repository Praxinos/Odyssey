// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "Import/ImportImageSequenceSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of UImportImageSequenceUISettings.
 *
 * The function only gives the member: nothing is saved to the configuration files.
 */
class UImportImageSequenceUISettings::FTest
{
public:
    /** The private UImportImageSequenceUISettings::mThumbnailScaleMultiplier of the given settings. */
    static float&
    GetThumbnailScaleMultiplierMember( UImportImageSequenceUISettings& Settings )
    {
        return Settings.mThumbnailScaleMultiplier;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
