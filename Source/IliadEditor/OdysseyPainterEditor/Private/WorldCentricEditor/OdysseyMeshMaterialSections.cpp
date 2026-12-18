// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyMeshMaterialSections.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/StaticMesh.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"

namespace Odyssey::PainterEditor::MeshMaterialSectionsPrivate
{

/** Sections of the LOD 0 render data of a static mesh component. */
TArray<FOdysseyMeshMaterialSections::FSection>
FindStaticMeshSections(TNotNull<const UStaticMeshComponent*> iComponent)
{
    TArray<FOdysseyMeshMaterialSections::FSection> sections;
    const UStaticMesh* mesh = iComponent->GetStaticMesh();
    if (!mesh)
    {
        return sections;
    }

    const FStaticMeshRenderData* renderData = mesh->GetRenderData();
    if (!renderData || renderData->LODResources.IsEmpty())
    {
        return sections;
    }

    const FStaticMeshLODResources& lod = renderData->LODResources[0];
    sections.Reserve(lod.Sections.Num());
    for (const FStaticMeshSection& meshSection : lod.Sections)
    {
        if (meshSection.NumTriangles == 0)
        {
            continue;
        }

        FOdysseyMeshMaterialSections::FSection section;
        section.mFirstTriangle = static_cast<int32>(meshSection.FirstIndex / 3);
        section.mNumTriangles = static_cast<int32>(meshSection.NumTriangles);
        section.mMaterialIndex = meshSection.MaterialIndex;
        sections.Add(section);
    }

    return sections;
}

/** Sections of the LOD 0 render data of a skeletal mesh component, with the material slots remapped by the LOD info. */
TArray<FOdysseyMeshMaterialSections::FSection>
FindSkeletalMeshSections(TNotNull<const USkeletalMeshComponent*> iComponent)
{
    TArray<FOdysseyMeshMaterialSections::FSection> sections;
    const USkeletalMesh* mesh = iComponent->GetSkeletalMeshAsset();
    if (!mesh)
    {
        return sections;
    }

    const FSkeletalMeshRenderData* renderData = mesh->GetResourceForRendering();
    if (!renderData || renderData->LODRenderData.IsEmpty())
    {
        return sections;
    }

    const FSkeletalMeshLODRenderData& lod = renderData->LODRenderData[0];
    const FSkeletalMeshLODInfo* lodInfo = mesh->GetLODInfo(0);
    sections.Reserve(lod.RenderSections.Num());
    for (int32 sectionIndex = 0; sectionIndex < lod.RenderSections.Num(); sectionIndex++)
    {
        const FSkelMeshRenderSection& renderSection = lod.RenderSections[sectionIndex];
        if (!renderSection.IsValid())
        {
            continue; // Disabled or empty: not rendered
        }

        FOdysseyMeshMaterialSections::FSection section;
        section.mFirstTriangle = static_cast<int32>(renderSection.BaseIndex / 3);
        section.mNumTriangles = static_cast<int32>(renderSection.NumTriangles);
        section.mMaterialIndex = renderSection.MaterialIndex;

        // The component renders a section with the material its LOD info maps it to, as USkinnedMeshComponent does
        if (lodInfo && lodInfo->LODMaterialMap.IsValidIndex(sectionIndex) && lodInfo->LODMaterialMap[sectionIndex] != INDEX_NONE)
        {
            section.mMaterialIndex = lodInfo->LODMaterialMap[sectionIndex];
        }

        sections.Add(section);
    }

    return sections;
}

} // namespace Odyssey::PainterEditor::MeshMaterialSectionsPrivate

//---

TArray<FOdysseyMeshMaterialSections::FSection>
FOdysseyMeshMaterialSections::Find(TNotNull<const UMeshComponent*> iComponent)
{
    using namespace Odyssey::PainterEditor::MeshMaterialSectionsPrivate;

    if (const UStaticMeshComponent* staticMeshComponent = Cast<UStaticMeshComponent>(iComponent))
    {
        return FindStaticMeshSections(staticMeshComponent);
    }

    if (const USkeletalMeshComponent* skeletalMeshComponent = Cast<USkeletalMeshComponent>(iComponent))
    {
        return FindSkeletalMeshSections(skeletalMeshComponent);
    }

    return TArray<FSection>();
}
