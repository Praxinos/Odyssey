// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Math/Color.h"

#include "StoryboardViewport/FilmOverlays.h"

struct FSlateBrush;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of SFilmOverlayOptions.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class SFilmOverlayOptions::FTest
{
public:
    /** Call the private SFilmOverlayOptions::GetCurrentThumbnail of the given widget. */
    static const FSlateBrush*
    GetCurrentThumbnail( const SFilmOverlayOptions& Options )
    {
        return Options.GetCurrentThumbnail();
    }

    /** Call the private SFilmOverlayOptions::GetPrimaryFilmOverlay of the given widget. */
    static IFilmOverlay*
    GetPrimaryFilmOverlay( const SFilmOverlayOptions& Options )
    {
        return Options.GetPrimaryFilmOverlay();
    }

    /** Call the private SFilmOverlayOptions::GetActiveFilmOverlays of the given widget. */
    static TArray<IFilmOverlay*>
    GetActiveFilmOverlays( const SFilmOverlayOptions& Options )
    {
        return Options.GetActiveFilmOverlays();
    }

    /** Call the private SFilmOverlayOptions::SetPrimaryFilmOverlay of the given widget. */
    static FReply
    SetPrimaryFilmOverlay( SFilmOverlayOptions& Options, FName Name )
    {
        return Options.SetPrimaryFilmOverlay( Name );
    }

    /** Call the private SFilmOverlayOptions::GetPrimaryColorTint of the given widget. */
    static FLinearColor
    GetPrimaryColorTint( const SFilmOverlayOptions& Options )
    {
        return Options.GetPrimaryColorTint();
    }

    /** Call the private SFilmOverlayOptions::SetPrimaryColorTint of the given widget. */
    static void
    SetPrimaryColorTint( SFilmOverlayOptions& Options, const FLinearColor& Tint )
    {
        Options.SetPrimaryColorTint( Tint );
    }

    /** Call the private SFilmOverlayOptions::ToggleFilmOverlay of the given widget. */
    static FReply
    ToggleFilmOverlay( SFilmOverlayOptions& Options, FName Name )
    {
        return Options.ToggleFilmOverlay( Name );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
