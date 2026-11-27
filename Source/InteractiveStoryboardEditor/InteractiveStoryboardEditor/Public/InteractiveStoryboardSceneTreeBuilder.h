// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

class UWidgetBlueprint;

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Build the default hierarchy of a scene in a Widget Blueprint.
 *
 * The hierarchy bound by UInteractiveStoryboardScene is:
 *
 *   SceneBorder (Border, black, padding 0, content fill)
 *   - SceneScaleBox (Scale Box, fill)
 *     - SceneOverlay (Overlay, centered)
 *       - BackgroundImage (Image, padding 0, fill)
 *       - SceneCanvas (Canvas Panel, padding 0, fill)
 *
 * Nothing is done when the blueprint already has a hierarchy, or when
 * it inherits its widget tree from a parent Widget Blueprint.
 * An empty root panel (the default root of new Widget Blueprints)
 * is replaced.
 *
 * @param Blueprint  The blueprint to fill.
 * @return true if the hierarchy was built.
 */
INTERACTIVESTORYBOARDEDITOR_API bool BuildDefaultSceneWidgetTree( UWidgetBlueprint& Blueprint );

} // namespace InteractiveStoryboard
} // namespace Odyssey
