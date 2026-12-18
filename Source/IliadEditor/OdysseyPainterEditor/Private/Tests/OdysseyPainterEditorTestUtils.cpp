// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Animation/Skeleton.h"
#include "BoneWeights.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/StaticMesh.h"
#include "IMeshPaintGeometryAdapter.h"
#include "MeshDescription.h"
#include "MeshPaintAdapterFactory.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"
#include "SkinnedAssetCompiler.h"
#include "StaticMeshAttributes.h"
#include "StaticToSkeletalMeshConverter.h"
#include "UObject/Package.h"

namespace Odyssey
{
namespace PainterEditor
{
namespace Tests
{

namespace TestUtilsPrivate
{

/** Name of the single slot of the meshes made by CreateQuadsStaticMeshAdapter and CreateQuadsSkeletalMeshAdapter. */
const FName QuadsSlotName( "Quads" );

/** Transform of the test components, as CreateQuadsStaticMeshComponent describes it. */
[[nodiscard]] FTransform
CreateComponentTransform()
{
    return FTransform( FRotator( 0.0, 90.0, 0.0 ), FVector( 200.0, 30.0, -40.0 ), FVector( 2.0, 3.0, 0.5 ) );
}

/** Add the quads of the slots to a mesh description, one polygon group per slot, as FTestQuadSlot describes them. */
void
FillQuads( FMeshDescription& ioMeshDescription, FStaticMeshAttributes& ioAttributes, TConstArrayView<FTestQuadSlot> iSlots )
{
    TPolygonGroupAttributesRef<FName> slotNames = ioAttributes.GetPolygonGroupMaterialSlotNames();
    TVertexAttributesRef<FVector3f> positions = ioAttributes.GetVertexPositions();
    TVertexInstanceAttributesRef<FVector2f> uvs = ioAttributes.GetVertexInstanceUVs();
    TVertexInstanceAttributesRef<FVector3f> normals = ioAttributes.GetVertexInstanceNormals();
    TVertexInstanceAttributesRef<FVector3f> tangents = ioAttributes.GetVertexInstanceTangents();
    TVertexInstanceAttributesRef<float> binormalSigns = ioAttributes.GetVertexInstanceBinormalSigns();

    const FVector2f cornerYZs[4] = { FVector2f( -50.f, 0.f ), FVector2f( 50.f, 0.f ), FVector2f( 50.f, 100.f ), FVector2f( -50.f, 100.f ) };
    const FVector2f cornerUVs[4] = { FVector2f( 0.f, 1.f ), FVector2f( 1.f, 1.f ), FVector2f( 1.f, 0.f ), FVector2f( 0.f, 0.f ) };
    const int32 triangles[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    for( const FTestQuadSlot& slot : iSlots )
    {
        const FPolygonGroupID polygonGroupID = ioMeshDescription.CreatePolygonGroup();
        slotNames.Set( polygonGroupID, slot.mSlotName );

        for( float quadX : slot.mQuadXs )
        {
            const FVector2f quadUVOffset( -quadX / 100.f, 0.f );
            FVertexID vertexIDs[4];
            for( int32 corner = 0; corner < 4; corner++ )
            {
                vertexIDs[corner] = ioMeshDescription.CreateVertex();
                positions.Set( vertexIDs[corner], FVector3f( quadX, cornerYZs[corner].X, cornerYZs[corner].Y ) );
            }

            for( const int32 ( &triangle )[3] : triangles )
            {
                FVertexInstanceID vertexInstanceIDs[3];
                for( int32 triangleCorner = 0; triangleCorner < 3; triangleCorner++ )
                {
                    const int32 corner = triangle[triangleCorner];
                    const FVertexInstanceID vertexInstanceID = ioMeshDescription.CreateVertexInstance( vertexIDs[corner] );
                    uvs.Set( vertexInstanceID, 0, cornerUVs[corner] + quadUVOffset );
                    normals.Set( vertexInstanceID, FVector3f( 1.f, 0.f, 0.f ) );
                    tangents.Set( vertexInstanceID, FVector3f( 0.f, 1.f, 0.f ) );
                    binormalSigns.Set( vertexInstanceID, 1.f );
                    vertexInstanceIDs[triangleCorner] = vertexInstanceID;
                }
                ioMeshDescription.CreateTriangle( polygonGroupID, vertexInstanceIDs );
            }
        }
    }
}

/** Create a transient static mesh made of the quads of the slots. */
[[nodiscard]] UStaticMesh*
CreateQuadsStaticMesh( TConstArrayView<FTestQuadSlot> iSlots )
{
    FMeshDescription meshDescription;
    FStaticMeshAttributes attributes( meshDescription );
    attributes.Register();
    FillQuads( meshDescription, attributes, iSlots );

    UStaticMesh* mesh = NewObject<UStaticMesh>( GetTransientPackage(), NAME_None, RF_Transient );
    TArray<FStaticMaterial>& staticMaterials = mesh->GetStaticMaterials();
    staticMaterials.Reserve( iSlots.Num() );
    for( const FTestQuadSlot& slot : iSlots )
    {
        staticMaterials.Add( FStaticMaterial( nullptr, slot.mSlotName, slot.mSlotName ) );
    }

    UStaticMesh::FBuildMeshDescriptionsParams parameters;
    parameters.bMarkPackageDirty = false;
    parameters.bCommitMeshDescription = false;
    parameters.bFastBuild = true;
    mesh->BuildFromMeshDescriptions( { &meshDescription }, parameters );
    return mesh;
}

/** Create a transient skeletal mesh made of the quads of the slots, all bound to its single root bone. */
[[nodiscard]] USkeletalMesh*
CreateQuadsSkeletalMesh( TConstArrayView<FTestQuadSlot> iSlots )
{
    static const FName RootName( "Root" );

    USkeleton* skeleton = NewObject<USkeleton>( GetTransientPackage(), NAME_None, RF_Transient );
    {
        const FString rootExportName = RootName.ToString();
        const FMeshBoneInfo rootBoneInfo( RootName, rootExportName, INDEX_NONE );
        FReferenceSkeletonModifier modifier( skeleton );
        modifier.Add( rootBoneInfo, FTransform::Identity );
    }

    FMeshDescription meshDescription;
    FSkeletalMeshAttributes attributes( meshDescription );
    attributes.Register();
    const FBoneID rootID = attributes.CreateBone();
    FSkeletalMeshAttributes::FBoneNameAttributesRef boneNames = attributes.GetBoneNames();
    FSkeletalMeshAttributes::FBoneParentIndexAttributesRef boneParentIndices = attributes.GetBoneParentIndices();
    FSkeletalMeshAttributes::FBonePoseAttributesRef bonePoses = attributes.GetBonePoses();
    boneNames.Set( rootID, RootName );
    boneParentIndices.Set( rootID, INDEX_NONE );
    bonePoses.Set( rootID, FTransform::Identity );

    FillQuads( meshDescription, attributes, iSlots );

    const UE::AnimationCore::FBoneWeights rootBinding = UE::AnimationCore::FBoneWeights::Create( { UE::AnimationCore::FBoneWeight( 0, 1.f ) } );
    FSkinWeightsVertexAttributesRef skinWeights = attributes.GetVertexSkinWeights();
    const int32 numVertices = meshDescription.Vertices().Num();
    for( int32 vertexIndex = 0; vertexIndex < numVertices; vertexIndex++ )
    {
        skinWeights.Set( FVertexID( vertexIndex ), rootBinding );
    }

    // The parameters only hold a view on the materials
    TArray<FSkeletalMaterial> materials;
    materials.Reserve( iSlots.Num() );
    for( const FTestQuadSlot& slot : iSlots )
    {
        materials.Add( FSkeletalMaterial( nullptr, slot.mSlotName, slot.mSlotName ) );
    }
    FStaticToSkeletalMeshConverter::FInitializationParams parameters;
    parameters.Materials = materials;

    USkeletalMesh* mesh = NewObject<USkeletalMesh>( GetTransientPackage(), NAME_None, RF_Transient );
    {
        constexpr bool bCallPostEditChange = false;
        constexpr bool bReregisterComponents = false;
        FScopedSkeletalMeshPostEditChange postEditChange( mesh, bCallPostEditChange, bReregisterComponents );
        TArray<const FMeshDescription*> meshDescriptions( { &meshDescription } );
        const FReferenceSkeleton& referenceSkeleton = skeleton->GetReferenceSkeleton();
        FStaticToSkeletalMeshConverter::InitializeSkeletalMeshFromMeshDescriptions( mesh, meshDescriptions, referenceSkeleton, parameters );
    }
    mesh->SetSkeleton( skeleton );
    mesh->Build();
    FSkinnedAssetCompilingManager::Get().FinishCompilation( { mesh } );
    return mesh;
}

/** The single slot QuadsSlotName with quads at iQuadXs. */
[[nodiscard]] FTestQuadSlot
CreateQuadsSlot( TConstArrayView<float> iQuadXs )
{
    FTestQuadSlot slot;
    slot.mSlotName = QuadsSlotName;
    slot.mQuadXs = TArray<float>( iQuadXs );
    return slot;
}

} // namespace TestUtilsPrivate

UStaticMeshComponent*
CreateQuadsStaticMeshComponent( TConstArrayView<FTestQuadSlot> iSlots )
{
    UStaticMesh* mesh = TestUtilsPrivate::CreateQuadsStaticMesh( iSlots );
    const FTransform componentTransform = TestUtilsPrivate::CreateComponentTransform();

    UStaticMeshComponent* component = NewObject<UStaticMeshComponent>( GetTransientPackage(), NAME_None, RF_Transient );
    component->SetStaticMesh( mesh );
    component->SetRelativeTransform( componentTransform );
    component->UpdateComponentToWorld();
    return component;
}

USkeletalMeshComponent*
CreateQuadsSkeletalMeshComponent( TConstArrayView<FTestQuadSlot> iSlots )
{
    USkeletalMesh* mesh = TestUtilsPrivate::CreateQuadsSkeletalMesh( iSlots );
    const FTransform componentTransform = TestUtilsPrivate::CreateComponentTransform();

    USkeletalMeshComponent* component = NewObject<USkeletalMeshComponent>( GetTransientPackage(), NAME_None, RF_Transient );
    component->SetSkeletalMeshAsset( mesh );
    component->SetRelativeTransform( componentTransform );
    component->UpdateComponentToWorld();
    return component;
}

TSharedPtr<IMeshPaintGeometryAdapter>
CreateMeshPaintAdapter( TNotNull<UMeshComponent*> iComponent )
{
    return FMeshPaintAdapterFactory::CreateAdapterForMesh( iComponent, 0 );
}

TSharedPtr<IMeshPaintGeometryAdapter>
CreateQuadsStaticMeshAdapter( TConstArrayView<float> iQuadXs )
{
    const FTestQuadSlot slots[] = { TestUtilsPrivate::CreateQuadsSlot( iQuadXs ) };
    UStaticMeshComponent* component = CreateQuadsStaticMeshComponent( slots );
    return CreateMeshPaintAdapter( component );
}

TSharedPtr<IMeshPaintGeometryAdapter>
CreateQuadsSkeletalMeshAdapter( TConstArrayView<float> iQuadXs )
{
    const FTestQuadSlot slots[] = { TestUtilsPrivate::CreateQuadsSlot( iQuadXs ) };
    USkeletalMeshComponent* component = CreateQuadsSkeletalMeshComponent( slots );
    return CreateMeshPaintAdapter( component );
}

} // namespace Tests
} // namespace PainterEditor
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
