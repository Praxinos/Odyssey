// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

class IMeshPaintGeometryAdapter;
class UMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

namespace Odyssey
{
namespace PainterEditor
{
namespace Tests
{

/**
 * Quads of one material slot of a test mesh.
 *
 * Each quad faces +X, spans Y in [-50, 50] and Z in [0, 100] at one X, and has the texture coordinates
 * U = (Y + 50) / 100 - X / 100 and V = 1 - Z / 100 on channel 0: quads at different X have different U.
 */
struct FTestQuadSlot
{
    /** Name of the material slot, in the mesh's material list in the order of the slots. */
    FName mSlotName;

    /** X of each quad of the slot. */
    TArray<float> mQuadXs;
};

/**
 * Create a transient static mesh component made of quads, one material slot per FTestQuadSlot.
 *
 * The component is placed with the translation (200, 30, -40), the yaw 90 degrees and the scale (2, 3, 0.5):
 * it maps the quad point (0, 10, 30) to (170, 30, -25) and the quad normal +X to +Y.
 */
[[nodiscard]] UStaticMeshComponent* CreateQuadsStaticMeshComponent( TConstArrayView<FTestQuadSlot> iSlots );

/**
 * Create a transient skeletal mesh component made of quads, one material slot per FTestQuadSlot, placed as
 * CreateQuadsStaticMeshComponent places its component.
 *
 * All the vertices are bound to the single root bone of the mesh.
 */
[[nodiscard]] USkeletalMeshComponent* CreateQuadsSkeletalMeshComponent( TConstArrayView<FTestQuadSlot> iSlots );

/** Create the mesh paint adapter of a component; an invalid pointer when the mesh paint module gives none. */
[[nodiscard]] TSharedPtr<IMeshPaintGeometryAdapter> CreateMeshPaintAdapter( TNotNull<UMeshComponent*> iComponent );

/** Create the mesh paint adapter of a static mesh component of quads at iQuadXs, all in the slot "Quads". */
[[nodiscard]] TSharedPtr<IMeshPaintGeometryAdapter> CreateQuadsStaticMeshAdapter( TConstArrayView<float> iQuadXs );

/** Create the mesh paint adapter of a skeletal mesh component of quads at iQuadXs, all in the slot "Quads". */
[[nodiscard]] TSharedPtr<IMeshPaintGeometryAdapter> CreateQuadsSkeletalMeshAdapter( TConstArrayView<float> iQuadXs );

} // namespace Tests
} // namespace PainterEditor
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
