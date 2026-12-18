// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyMeshRayUVQuery.h"

#include "IMeshPaintGeometryAdapter.h"
#include "Math/Ray.h"

namespace Odyssey::PainterEditor::MeshRayUVQueryPrivate
{

/**
 * Convert a component-space triangle hit to a world-space hit with its texture coordinate.
 *
 * @param iTriangleIndex     Index of the hit triangle in the adapter's index buffer, counted in triangles.
 * @param iBarycentrics      Barycentric weights of the triangle's three vertices at the hit point.
 * @param iComponentHitPoint Hit point, in component space.
 * @param iWorldRayOrigin    Ray origin, in world space; the normal is turned to face it.
 */
[[nodiscard]] FOdysseyMeshRayHit
CreateMeshRayHit(const IMeshPaintGeometryAdapter& iAdapter, int32 iTriangleIndex, FVector iBarycentrics, FVector iComponentHitPoint, FVector iWorldRayOrigin, int32 iUVChannel)
{
    const TConstArrayView<FVector> vertices = iAdapter.GetMeshVertices();
    const TConstArrayView<uint32> indices = iAdapter.GetMeshIndices();
    const int32 firstIndex = iTriangleIndex * 3;
    const FMatrix componentToWorld = iAdapter.GetComponentToWorldMatrix();

    FOdysseyMeshRayHit hit;
    FVector worldVertices[3];
    for (int32 corner = 0; corner < 3; corner++)
    {
        const int32 vertexIndex = static_cast<int32>(indices[firstIndex + corner]);
        worldVertices[corner] = componentToWorld.TransformPosition(vertices[vertexIndex]);

        FVector2D cornerUV;
        iAdapter.GetTextureCoordinate(vertexIndex, iUVChannel, cornerUV);
        hit.mUV += cornerUV * iBarycentrics[corner];
    }

    hit.mLocation = componentToWorld.TransformPosition(iComponentHitPoint);

    // The normal is computed from the world-space vertices, so a non-uniform scale of the component does not skew it
    const FVector triangleCross = FVector::CrossProduct(worldVertices[1] - worldVertices[0], worldVertices[2] - worldVertices[0]);
    hit.mNormal = triangleCross.GetSafeNormal();
    if (FVector::DotProduct(hit.mNormal, hit.mLocation - iWorldRayOrigin) > 0.0)
    {
        hit.mNormal = -hit.mNormal;
    }

    return hit;
}

} // namespace Odyssey::PainterEditor::MeshRayUVQueryPrivate

//---

FOdysseyMeshRayUVQuery::FOdysseyMeshRayUVQuery(TSharedRef<const IMeshPaintGeometryAdapter> iAdapter)
    : mAdapter(iAdapter)
    , mTriangles(&iAdapter->GetMeshVertices(), &iAdapter->GetMeshIndices())
{
    RebuildTreeIfMeshChanged();
}

TOptional<FOdysseyMeshRayHit>
FOdysseyMeshRayUVQuery::Trace(FVector iWorldRayOrigin, FVector iWorldRayDirection, int32 iUVChannel)
{
    using namespace Odyssey::PainterEditor::MeshRayUVQueryPrivate;

    // Rebuild the tree first when the mesh changed since it was built
    RebuildTreeIfMeshChanged();
    if (mTreeIndexCount < 3)
    {
        return TOptional<FOdysseyMeshRayHit>(); // No triangle: the tree is not built
    }

    const FMatrix componentToWorld = mAdapter->GetComponentToWorldMatrix();
    const FVector componentRayOrigin = componentToWorld.InverseTransformPosition(iWorldRayOrigin);
    const FVector componentRayDirection = componentToWorld.InverseTransformVector(iWorldRayDirection);
    const FRay3d componentRay(componentRayOrigin, componentRayDirection);

    double rayParameter = 0.0;
    int triangleIndex = INDEX_NONE;
    FVector3d barycentrics;
    if (!mTree.FindNearestHitTriangle(componentRay, rayParameter, triangleIndex, barycentrics))
    {
        return TOptional<FOdysseyMeshRayHit>();
    }

    const FVector componentHitPoint = componentRay.PointAt(rayParameter);
    return CreateMeshRayHit(*mAdapter, triangleIndex, barycentrics, componentHitPoint, iWorldRayOrigin, iUVChannel);
}

void
FOdysseyMeshRayUVQuery::RebuildTreeIfMeshChanged()
{
    const int32 vertexCount = mAdapter->GetMeshVertices().Num();
    const int32 indexCount = mAdapter->GetMeshIndices().Num();
    if (vertexCount == mTreeVertexCount && indexCount == mTreeIndexCount)
    {
        return;
    }

    mTreeVertexCount = vertexCount;
    mTreeIndexCount = indexCount;
    if (indexCount < 3)
    {
        return;
    }

    mTree.SetMesh(&mTriangles);
}
