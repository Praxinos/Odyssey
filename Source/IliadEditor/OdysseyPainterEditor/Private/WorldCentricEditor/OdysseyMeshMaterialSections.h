// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

class UMeshComponent;

/**
 * Lists the material sections of the LOD 0 a mesh component renders: which triangles of its index buffer use which material slot.
 *
 * The triangles are counted in the index buffer the mesh paint geometry adapters read, so a section's triangles can be
 * read through the component's adapter.
 */
class FOdysseyMeshMaterialSections
{
public:
    /** A run of consecutive triangles that use the same material slot of the component. */
    struct FSection
    {
        /** First triangle of the section in the LOD 0 index buffer, counted in triangles. */
        int32 mFirstTriangle = 0;

        /** Length of the run starting at mFirstTriangle, counted in triangles. */
        int32 mNumTriangles = 0;

        /** Material slot of the component the section renders with, as UMeshComponent::GetMaterial takes it. */
        int32 mMaterialIndex = INDEX_NONE;
    };

public:
    /**
     * Find the rendered sections of the LOD 0 of a static or skeletal mesh component.
     *
     * @return The sections with at least one triangle, disabled skeletal sections left out; empty for another kind of
     *         component or one without a mesh.
     */
    static TArray<FSection> Find(TNotNull<const UMeshComponent*> iComponent);
};
