// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Layout/Geometry.h"

#include "StoryboardViewport/SStoryboardViewportSettings.h"

class SBox;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SStoryboardViewportSettings.
 *
 * The function only forwards to the member of the same name: see that member for the behavior.
 */
class SStoryboardViewportSettings::FTest
{
public:
    /** Call the private static SStoryboardViewportSettings::OnCameraBoundsColorBlockMouseButtonDown (a left click opens the color picker). */
    static FReply
    OnCameraBoundsColorBlockMouseButtonDown( const FGeometry& MyGeometry, const FPointerEvent& MouseEvent, TSharedPtr<SBox> Widget )
    {
        return SStoryboardViewportSettings::OnCameraBoundsColorBlockMouseButtonDown( MyGeometry, MouseEvent, Widget );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
