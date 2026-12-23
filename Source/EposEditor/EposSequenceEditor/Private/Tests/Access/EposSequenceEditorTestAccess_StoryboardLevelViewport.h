// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Layout/Geometry.h"
#include "Layout/Visibility.h"
#include "Misc/Optional.h"
#include "Types/SlateStructs.h"
#include "UObject/WeakObjectPtr.h"
#include "Widgets/SWidget.h"

#include "StoryboardViewport/SStoryboardLevelViewport.h"

class AActor;
class ACineCameraActor;
class ISequencer;
class UStoryNote;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SStoryboardLevelViewport.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class SStoryboardLevelViewport::FTest
{
public:
    /** Call the private SStoryboardLevelViewport::Setup of the given viewport. */
    static void
    Setup( SStoryboardLevelViewport& Viewport )
    {
        Viewport.Setup();
    }

    /** Call the private SStoryboardLevelViewport::CleanUp of the given viewport. */
    static void
    CleanUp( SStoryboardLevelViewport& Viewport )
    {
        Viewport.CleanUp();
    }

    /** Call the private SStoryboardLevelViewport::OnSequencerChanged of the given viewport. */
    static void
    OnSequencerChanged( SStoryboardLevelViewport& Viewport )
    {
        Viewport.OnSequencerChanged();
    }

    /** Call the private SStoryboardLevelViewport::GetSequencer of the given viewport. */
    static ISequencer*
    GetSequencer( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetSequencer();
    }

    /** Call the private SStoryboardLevelViewport::CacheDesiredViewportSize of the given viewport. */
    static void
    CacheDesiredViewportSize( SStoryboardLevelViewport& Viewport, const FGeometry& AllottedGeometry )
    {
        Viewport.CacheDesiredViewportSize( AllottedGeometry );
    }

    /** Call the private SStoryboardLevelViewport::GetDesiredViewportWidth of the given viewport. */
    static FOptionalSize
    GetDesiredViewportWidth( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetDesiredViewportWidth();
    }

    /** Call the private SStoryboardLevelViewport::GetDesiredViewportHeight of the given viewport. */
    static FOptionalSize
    GetDesiredViewportHeight( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetDesiredViewportHeight();
    }

    /** Call the private SStoryboardLevelViewport::GetVisibleWidgetIndex of the given viewport. */
    static int32
    GetVisibleWidgetIndex( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetVisibleWidgetIndex();
    }

    /** Call the private SStoryboardLevelViewport::GetControlsVisibility of the given viewport. */
    static EVisibility
    GetControlsVisibility( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetControlsVisibility();
    }

    /** Call the private SStoryboardLevelViewport::GetMinTime of the given viewport. */
    static TOptional<double>
    GetMinTime( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetMinTime();
    }

    /** Call the private SStoryboardLevelViewport::GetMaxTime of the given viewport. */
    static TOptional<double>
    GetMaxTime( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetMaxTime();
    }

    /** Call the private SStoryboardLevelViewport::SetTime of the given viewport. */
    static void
    SetTime( SStoryboardLevelViewport& Viewport, double Value )
    {
        Viewport.SetTime( Value );
    }

    /** Call the private SStoryboardLevelViewport::GetTime of the given viewport. */
    static double
    GetTime( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.GetTime();
    }

    /** Call the private SStoryboardLevelViewport::NoteSettingsGetMenuContent of the given viewport. */
    static TSharedRef<SWidget>
    NoteSettingsGetMenuContent( SStoryboardLevelViewport& Viewport )
    {
        return Viewport.NoteSettingsGetMenuContent();
    }

    /** The private SStoryboardLevelViewport::UIData of the given viewport (filled once per Tick). */
    static const FUIData&
    GetUIData( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.UIData;
    }

    /** The private SStoryboardLevelViewport::mActorToMove of the given viewport. */
    static const TWeakObjectPtr<AActor>&
    GetActorToMove( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.mActorToMove;
    }

    /** The private SStoryboardLevelViewport::mCameraToFocalLength of the given viewport. */
    static const TWeakObjectPtr<ACineCameraActor>&
    GetCameraToFocalLength( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.mCameraToFocalLength;
    }

    /** The private SStoryboardLevelViewport::mNotes of the given viewport. */
    static const TArray<TWeakObjectPtr<UStoryNote>>&
    GetNotes( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.mNotes;
    }

    /** The private SStoryboardLevelViewport::mIsRotating of the given viewport. */
    static bool
    IsRotating( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.mIsRotating;
    }

    /** The private SStoryboardLevelViewport::mIsPaning of the given viewport. */
    static bool
    IsPaning( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.mIsPaning;
    }

    /** The private SStoryboardLevelViewport::mIsZooming of the given viewport. */
    static bool
    IsZooming( const SStoryboardLevelViewport& Viewport )
    {
        return Viewport.mIsZooming;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
