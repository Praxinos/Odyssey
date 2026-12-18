// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "MeshAdapter.h"
#include "Spatial/MeshAABBTree3.h"

#include "OdysseyMeshRayHit.h"

class IMeshPaintGeometryAdapter;

/**
 * Finds where a world-space ray hits the triangles of a mesh paint geometry adapter, and the texture coordinate there.
 *
 * Gives the same result for static and skeletal meshes, whatever the component's collision and physics settings.
 * Construction is costly: keep one instance per adapter.
 */
class FOdysseyMeshRayUVQuery : FNoncopyable
{
public:
    /** Prepare ray queries against the triangles of iAdapter. */
    explicit FOdysseyMeshRayUVQuery(TSharedRef<const IMeshPaintGeometryAdapter> iAdapter);

public:
    /**
     * Trace a ray against the adapter's triangles, front and back faces.
     *
     * Reflects mesh changes that alter the adapter's vertex or index count, e.g. a reimport.
     *
     * @param iWorldRayOrigin    Origin of the ray, in world space.
     * @param iWorldRayDirection Direction of the ray, in world space; it does not need to be normalized.
     * @param iUVChannel         Texture coordinate channel to interpolate at the hit point.
     * @return The closest hit in front of the origin, or an unset value when the ray misses the mesh.
     */
    TOptional<FOdysseyMeshRayHit> Trace(FVector iWorldRayOrigin, FVector iWorldRayDirection, int32 iUVChannel);

private:
    /** Build the tree again when the adapter's vertex or index count differs from the one it was built from. */
    void RebuildTreeIfMeshChanged();

private:
    /** Read-only view of the adapter's vertices and indices, as the tree reads triangles. */
    using FTriangles = UE::Geometry::TIndexMeshArrayAdapter<uint32, double, FVector>;

    /** The mesh the rays are traced against, with the vertices it paints (for a skeletal mesh, the reference pose). */
    TSharedRef<const IMeshPaintGeometryAdapter> mAdapter;

    /** The adapter's triangles, which the tree points to. */
    FTriangles mTriangles;

    /** Bounding volume tree of mTriangles, in component space. */
    UE::Geometry::TMeshAABBTree3<FTriangles> mTree;

    /** Vertex count of the adapter when the tree was last built or skipped; INDEX_NONE before the first build. */
    int32 mTreeVertexCount = INDEX_NONE;

    /** Index count of the adapter when the tree was last built or skipped; below 3, the tree is not built. */
    int32 mTreeIndexCount = INDEX_NONE;
};
