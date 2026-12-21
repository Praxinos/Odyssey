// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/FrameNumber.h"

#include "SingleCameraCutTrack/SingleCameraCutSection.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FSingleCameraCutSection.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FSingleCameraCutSection::FTest
{
public:
    /** Call the private FSingleCameraCutSection::GetCameraForFrame of the given section. */
    static AActor*
    GetCameraForFrame( const FSingleCameraCutSection& Section, FFrameNumber Time )
    {
        return Section.GetCameraForFrame( Time );
    }

    /** Call the private FSingleCameraCutSection::HandleSelectCameraMenuEntryExecute of the given section. */
    static void
    HandleSelectCameraMenuEntryExecute( FSingleCameraCutSection& Section, AActor* Camera )
    {
        Section.HandleSelectCameraMenuEntryExecute( Camera );
    }

    /** Call the private FSingleCameraCutSection::CanSelectCameraActor of the given section. */
    static bool
    CanSelectCameraActor( const FSingleCameraCutSection& Section, AActor* Camera )
    {
        return Section.CanSelectCameraActor( Camera );
    }

    /** Call the private FSingleCameraCutSection::HandleSetCameraMenuEntryExecute of the given section. */
    static void
    HandleSetCameraMenuEntryExecute( FSingleCameraCutSection& Section, AActor* Camera )
    {
        Section.HandleSetCameraMenuEntryExecute( Camera );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
