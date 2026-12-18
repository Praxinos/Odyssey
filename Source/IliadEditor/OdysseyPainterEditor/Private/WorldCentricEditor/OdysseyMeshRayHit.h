// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

/** Where a ray hits the triangles of a mesh, and the texture coordinate at that point. */
struct FOdysseyMeshRayHit
{
    /** Hit point, in world space. */
    FVector mLocation = FVector::ZeroVector;

    /** Unit normal of the hit triangle, in world space, facing the ray origin. */
    FVector mNormal = FVector::ZeroVector;

    /** Texture coordinate at the hit point, interpolated from the hit triangle; not wrapped to [0, 1]. */
    FVector2D mUV = FVector2D::ZeroVector;
};
