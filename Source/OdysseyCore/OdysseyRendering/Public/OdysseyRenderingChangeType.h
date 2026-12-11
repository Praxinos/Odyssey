// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** What a change of a rendering ability is about, for IOdysseyRenderingAbility::RenderingChanged() and its listeners. */
enum class EOdysseyRenderingChangeType : uint8
{
    /** What the ability itself draws changed: the ability takes a new revision, unless the change is editor-only. */
    Pixels,

    /**
     * The nodes the ability is rendered from changed, e.g. the cell a layer shows on a frame or the children of a
     * layer: the nodes each frame lists tell the change, so the ability keeps its revision.
     */
    Composition,
};
