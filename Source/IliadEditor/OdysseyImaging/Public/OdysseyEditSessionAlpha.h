// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/**
 * Who keeps the alpha of the content during an edit session.
 * Transitional: RestoredFromOriginal serves the writers that do not keep a locked alpha themselves, the CPU tools and
 * FOdysseyRasterContent::Write().
 * TODO(GPU-tools): remove with the original pixels of the session once every writer keeps the alpha, as the GPU compose does.
 */
enum class EOdysseyEditSessionAlpha : uint8
{
    /** The writer of the target sets every alpha, e.g. an unlocked content, or a writer that keeps a locked alpha itself. */
    OwnedByWriter,
    /** The session keeps the alpha of the tiles at its beginning: it shows and commits the colors of its target with it. */
    RestoredFromOriginal,
};
