// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "KeyThumbnail/KeyThumbnailSection.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FKeyThumbnailSection.
 */
class FKeyThumbnailSection::FTest
{
public:
    /** Return the cache of the key thumbnails of the given section (protected member FKeyThumbnailSection::KeyThumbnailCache). */
    static FTrackEditorKeyThumbnailCache&
    GetKeyThumbnailCache( FKeyThumbnailSection& Section )
    {
        return Section.KeyThumbnailCache;
    }

    /** Return KeyThumbnailCache.GetSingleReferenceFrame() of the given section: the time, in seconds, of the frame drawn by the single thumbnail, unset when a thumbnail is drawn for each key. */
    static TOptional<double>
    GetSingleReferenceFrame( const FKeyThumbnailSection& Section )
    {
        return Section.KeyThumbnailCache.GetSingleReferenceFrame();
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
