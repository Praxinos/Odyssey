// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** Qualifies a change of what a rendering ability renders, for IOdysseyRenderingAbility::RenderingChanged(). */
enum class EOdysseyRenderingChangeFlags : uint8
{
    /** A finished change of what every render shows. */
    None = 0,

    /** The change is in progress, e.g. a value being dragged. */
    Interactive = 1 << 0,

    /**
     * A change of display state, e.g. a display option or an out of pegs transform: the image of a plain
     * EOdysseyRenderingType::Render render is unchanged, so the ability keeps its revision.
     */
    EditorOnly = 1 << 1,
};
ENUM_CLASS_FLAGS(EOdysseyRenderingChangeFlags);

namespace UE::OdysseyRendering
{
/** Returns the flags of a change that is in progress or finished, for callers holding that as a boolean. */
[[nodiscard]] constexpr EOdysseyRenderingChangeFlags MakeInteractiveChangeFlags(bool bIsInteractive)
{
    return bIsInteractive ? EOdysseyRenderingChangeFlags::Interactive : EOdysseyRenderingChangeFlags::None;
}
}
