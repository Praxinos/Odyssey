// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Input/Events.h"
#include "Layout/Geometry.h"
#include "SequencerKeyCollection.h"
#include "Templates/UniquePtr.h"

#include "StoryboardViewport/SStoryboardTransportRange.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SStoryboardTransportRange.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class SStoryboardTransportRange::FTest
{
public:
    /** Call the private SStoryboardTransportRange::SetTime of the given widget. */
    static void
    SetTime( SStoryboardTransportRange& TransportRange, const FGeometry& MyGeometry, const FPointerEvent& MouseEvent )
    {
        TransportRange.SetTime( MyGeometry, MouseEvent );
    }

    /** The private SStoryboardTransportRange::ActiveKeyCollection of the given widget (keys the time snaps to). */
    static TUniquePtr<FSequencerKeyCollection>&
    GetActiveKeyCollection( SStoryboardTransportRange& TransportRange )
    {
        return TransportRange.ActiveKeyCollection;
    }

    /** The private SStoryboardTransportRange::bDraggingTime of the given widget. */
    static bool
    IsDraggingTime( const SStoryboardTransportRange& TransportRange )
    {
        return TransportRange.bDraggingTime;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
