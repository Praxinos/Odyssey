// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** How drawing strokes follow the visual guides. */
enum class EOdysseyPainterEditorGuideSnapping : uint8
{
    /** Strokes are drawn freely. */
    Off,
    /** Strokes follow the exact shape of the guide closest to where they start. */
    Absolute
};
