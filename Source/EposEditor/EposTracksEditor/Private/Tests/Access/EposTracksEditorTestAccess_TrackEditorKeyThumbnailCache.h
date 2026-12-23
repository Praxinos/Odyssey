// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Math/Range.h"

#include "KeyThumbnail/TrackEditorKeyThumbnail.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FTrackEditorKeyThumbnailCache.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FTrackEditorKeyThumbnailCache::FTest
{
public:
    /** Data of one thumbnail to generate or to remove (protected struct FTrackEditorKeyThumbnailCache::FThumbnailData). */
    using FThumbnailData = FTrackEditorKeyThumbnailCache::FThumbnailData;

public:
    /** Call the protected FTrackEditorKeyThumbnailCache::GenerateData of the given cache. */
    static TArray<FThumbnailData>
    GenerateData( FTrackEditorKeyThumbnailCache& Cache, const TRange<double>& Boundary )
    {
        return Cache.GenerateData( Boundary );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
