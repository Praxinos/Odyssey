// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "StoryboardViewport/SStoryboardLevelViewport.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FStoryboardLevelViewportClient.
 *
 * The function only gives the member: see FStoryboardLevelViewportClient for what reads it.
 */
class FStoryboardLevelViewportClient::FTest
{
public:
    /** The private FStoryboardLevelViewportClient::ViewportGeometry of the given client (only DrawCanvas and CalcSceneView write it). */
    static FStoryboardViewportGeometry&
    GetViewportGeometry( FStoryboardLevelViewportClient& ViewportClient )
    {
        return ViewportClient.ViewportGeometry;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
