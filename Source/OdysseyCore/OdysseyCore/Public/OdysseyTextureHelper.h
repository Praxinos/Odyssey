// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR
#include "Misc/NotNull.h"

class UTexture2D;

namespace Odyssey::TextureHelper
{
/**
 * Releases a legacy texture whose pixels another object now holds: it is garbage at once, outside its package, and
 * costs no memory until the garbage collector destroys it. Call it once its pixels are copied: its source is freed.
 *
 * @param Texture The legacy texture, loaded or not yet post-loaded
 */
ODYSSEYCORE_API void ReleaseLegacyTexture(TNotNull<UTexture2D*> Texture);
}
#endif
