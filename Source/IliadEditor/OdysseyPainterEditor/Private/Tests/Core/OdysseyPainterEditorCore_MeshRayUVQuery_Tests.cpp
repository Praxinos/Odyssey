// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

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
#include "Misc/AutomationTest.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"
#include "SkinnedAssetCompiler.h"
#include "StaticMeshAttributes.h"
#include "StaticToSkeletalMeshConverter.h"
#include "UObject/Package.h"

#include "OdysseyMeshRayUVQuery.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace Odyssey
{
namespace PainterEditor
{
namespace MeshRayUVQueryTests
{

static constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Tolerance on the positions and normals, which the meshes store in single precision; TestEqual takes it as a float for vectors. */
static constexpr float VectorTolerance = 1.e-3f;

/** Tolerance on the texture coordinates, which the meshes store in single precision. */
static constexpr double UVTolerance = 1.e-3;

/** Name of the only material slot of the test meshes. */
static const FName SlotName( "Quads" );

/**
 * Add quads facing +X to a mesh description, in the polygon group of the slot SlotName.
 *
 * Each quad spans Y in [-50, 50] and Z in [0, 100] at one X, with the texture coordinates
 * U = (Y + 50) / 100 - X / 100 and V = 1 - Z / 100 on channel 0: quads at different X have different U.
 */
void
FillQuads( FMeshDescription& ioMeshDescription, FStaticMeshAttributes& ioAttributes, TConstArrayView<float> iQuadXs )
{
    TPolygonGroupAttributesRef<FName> slotNames = ioAttributes.GetPolygonGroupMaterialSlotNames();
    TVertexAttributesRef<FVector3f> positions = ioAttributes.GetVertexPositions();
    TVertexInstanceAttributesRef<FVector2f> uvs = ioAttributes.GetVertexInstanceUVs();
    TVertexInstanceAttributesRef<FVector3f> normals = ioAttributes.GetVertexInstanceNormals();
    TVertexInstanceAttributesRef<FVector3f> tangents = ioAttributes.GetVertexInstanceTangents();
    TVertexInstanceAttributesRef<float> binormalSigns = ioAttributes.GetVertexInstanceBinormalSigns();

    const FPolygonGroupID polygonGroupID = ioMeshDescription.CreatePolygonGroup();
    slotNames.Set( polygonGroupID, SlotName );

    const FVector2f cornerYZs[4] = { FVector2f( -50.f, 0.f ), FVector2f( 50.f, 0.f ), FVector2f( 50.f, 100.f ), FVector2f( -50.f, 100.f ) };
    const FVector2f cornerUVs[4] = { FVector2f( 0.f, 1.f ), FVector2f( 1.f, 1.f ), FVector2f( 1.f, 0.f ), FVector2f( 0.f, 0.f ) };
    const int32 triangles[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    for( float quadX : iQuadXs )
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

/** Create a transient static mesh made of the quads of FillQuads. */
[[nodiscard]] UStaticMesh*
CreateQuadsStaticMesh( TConstArrayView<float> iQuadXs )
{
    FMeshDescription meshDescription;
    FStaticMeshAttributes attributes( meshDescription );
    attributes.Register();
    FillQuads( meshDescription, attributes, iQuadXs );

    UStaticMesh* mesh = NewObject<UStaticMesh>( GetTransientPackage(), NAME_None, RF_Transient );
    mesh->GetStaticMaterials().Add( FStaticMaterial( nullptr, SlotName, SlotName ) );

    UStaticMesh::FBuildMeshDescriptionsParams parameters;
    parameters.bMarkPackageDirty = false;
    parameters.bCommitMeshDescription = false;
    parameters.bFastBuild = true;
    mesh->BuildFromMeshDescriptions( { &meshDescription }, parameters );
    return mesh;
}

/** Create a transient skeletal mesh made of the quads of FillQuads, all bound to its single root bone. */
[[nodiscard]] USkeletalMesh*
CreateQuadsSkeletalMesh( TConstArrayView<float> iQuadXs )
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

    FillQuads( meshDescription, attributes, iQuadXs );

    const UE::AnimationCore::FBoneWeights rootBinding = UE::AnimationCore::FBoneWeights::Create( { UE::AnimationCore::FBoneWeight( 0, 1.f ) } );
    FSkinWeightsVertexAttributesRef skinWeights = attributes.GetVertexSkinWeights();
    const int32 numVertices = meshDescription.Vertices().Num();
    for( int32 vertexIndex = 0; vertexIndex < numVertices; vertexIndex++ )
    {
        skinWeights.Set( FVertexID( vertexIndex ), rootBinding );
    }

    // The parameters only hold a view on the materials
    const TArray<FSkeletalMaterial> materials( { FSkeletalMaterial( nullptr, SlotName, SlotName ) } );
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

/**
 * Transform of the test components: translation (200, 30, -40), yaw 90 degrees, scale (2, 3, 0.5).
 *
 * It maps the quad point (0, 10, 30) to (170, 30, -25) and the quad normal +X to +Y.
 */
[[nodiscard]] FTransform
CreateComponentTransform()
{
    return FTransform( FRotator( 0.0, 90.0, 0.0 ), FVector( 200.0, 30.0, -40.0 ), FVector( 2.0, 3.0, 0.5 ) );
}

/** Create a transient static mesh component of the quads of FillQuads, placed by CreateComponentTransform. */
[[nodiscard]] UStaticMeshComponent*
CreateQuadsStaticMeshComponent( TConstArrayView<float> iQuadXs )
{
    UStaticMesh* mesh = CreateQuadsStaticMesh( iQuadXs );
    const FTransform componentTransform = CreateComponentTransform();

    UStaticMeshComponent* component = NewObject<UStaticMeshComponent>( GetTransientPackage(), NAME_None, RF_Transient );
    component->SetStaticMesh( mesh );
    component->SetRelativeTransform( componentTransform );
    component->UpdateComponentToWorld();
    return component;
}

/** Create a transient skeletal mesh component of the quads of FillQuads, placed by CreateComponentTransform. */
[[nodiscard]] USkeletalMeshComponent*
CreateQuadsSkeletalMeshComponent( TConstArrayView<float> iQuadXs )
{
    USkeletalMesh* mesh = CreateQuadsSkeletalMesh( iQuadXs );
    const FTransform componentTransform = CreateComponentTransform();

    USkeletalMeshComponent* component = NewObject<USkeletalMeshComponent>( GetTransientPackage(), NAME_None, RF_Transient );
    component->SetSkeletalMeshAsset( mesh );
    component->SetRelativeTransform( componentTransform );
    component->UpdateComponentToWorld();
    return component;
}

/**
 * Create the mesh paint adapter of a transient skeletal mesh component of the quads of FillQuads,
 * placed by CreateComponentTransform; an invalid pointer when the mesh paint module gives none.
 */
[[nodiscard]] TSharedPtr<IMeshPaintGeometryAdapter>
CreateQuadsSkeletalMeshAdapter( TConstArrayView<float> iQuadXs )
{
    USkeletalMeshComponent* component = CreateQuadsSkeletalMeshComponent( iQuadXs );
    return FMeshPaintAdapterFactory::CreateAdapterForMesh( component, 0 );
}

/**
 * Create the mesh paint adapter of a transient static mesh component of the quads of FillQuads,
 * placed by CreateComponentTransform; an invalid pointer when the mesh paint module gives none.
 */
[[nodiscard]] TSharedPtr<IMeshPaintGeometryAdapter>
CreateQuadsStaticMeshAdapter( TConstArrayView<float> iQuadXs )
{
    UStaticMeshComponent* component = CreateQuadsStaticMeshComponent( iQuadXs );
    return FMeshPaintAdapterFactory::CreateAdapterForMesh( component, 0 );
}

/** The ray from (170, 500, -25) toward -Y, which hits the quad at X = 0 at its point (0, 10, 30). */
static const FVector RayOrigin( 170.0, 500.0, -25.0 );
static const FVector RayDirection( 0.0, -1.0, 0.0 );

/** Check that a hit is the point (0, 10, 30) of the quad at X = 0, seen from the +Y side. */
void
TestHitIsQuadPoint( FAutomationTestBase& iTest, const TOptional<FOdysseyMeshRayHit>& iHit )
{
    if( !iHit.IsSet() )
    {
        iTest.AddError( TEXT( "The ray toward the quad gives no hit" ) );
        return;
    }

    iTest.TestEqual( TEXT( "Hit location" ), iHit->mLocation, FVector( 170.0, 30.0, -25.0 ), VectorTolerance );
    iTest.TestEqual( TEXT( "Hit normal, facing the ray origin" ), iHit->mNormal, FVector( 0.0, 1.0, 0.0 ), VectorTolerance );
    iTest.TestEqual( TEXT( "Hit U = (10 + 50) / 100" ), iHit->mUV.X, 0.6, UVTolerance );
    iTest.TestEqual( TEXT( "Hit V = 1 - 30 / 100" ), iHit->mUV.Y, 0.7, UVTolerance );
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshRayUVQuerySkeletalMeshHitTest, "Odyssey.PainterEditor.MeshRayUVQuery.SkeletalMeshHitGivesTheUVOfTheHitPoint", TestFlags )
bool
FOdysseyMeshRayUVQuerySkeletalMeshHitTest::RunTest( const FString& iParameters )
{
    const float quadXs[] = { 0.f };
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = CreateQuadsSkeletalMeshAdapter( quadXs );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the skeletal mesh component" ) );
        return false;
    }

    FOdysseyMeshRayUVQuery query( adapter.ToSharedRef() );

    const TOptional<FOdysseyMeshRayHit> hit = query.Trace( RayOrigin, RayDirection, 0 );
    TestHitIsQuadPoint( *this, hit );
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshRayUVQueryStaticMeshHitTest, "Odyssey.PainterEditor.MeshRayUVQuery.StaticMeshHitGivesTheUVOfTheHitPoint", TestFlags )
bool
FOdysseyMeshRayUVQueryStaticMeshHitTest::RunTest( const FString& iParameters )
{
    const float quadXs[] = { 0.f };
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = CreateQuadsStaticMeshAdapter( quadXs );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the static mesh component" ) );
        return false;
    }

    FOdysseyMeshRayUVQuery query( adapter.ToSharedRef() );

    const TOptional<FOdysseyMeshRayHit> hit = query.Trace( RayOrigin, RayDirection, 0 );
    TestHitIsQuadPoint( *this, hit );
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshRayUVQueryClosestHitTest, "Odyssey.PainterEditor.MeshRayUVQuery.HitIsTheTriangleClosestToTheRayOrigin", TestFlags )
bool
FOdysseyMeshRayUVQueryClosestHitTest::RunTest( const FString& iParameters )
{
    // The quad at X = -20 is at world Y = -10 with U shifted by 0.2, the quad at X = 0 at world Y = 30.
    // Whatever the triangle order, keeping the first or the last hit triangle instead of the closest
    // one fails one of the two rays, and so does a hit whose UV comes from the farther quad.
    const float quadXs[] = { -20.f, 0.f };
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = CreateQuadsSkeletalMeshAdapter( quadXs );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the skeletal mesh component" ) );
        return false;
    }

    FOdysseyMeshRayUVQuery query( adapter.ToSharedRef() );

    const TOptional<FOdysseyMeshRayHit> hit = query.Trace( RayOrigin, RayDirection, 0 );
    TestHitIsQuadPoint( *this, hit );

    const FVector rayFromMinusYOrigin( 170.0, -500.0, -25.0 );
    const TOptional<FOdysseyMeshRayHit> hitFromMinusY = query.Trace( rayFromMinusYOrigin, -RayDirection, 0 );
    if( !hitFromMinusY.IsSet() )
    {
        AddError( TEXT( "The ray from the -Y side gives no hit" ) );
        return false;
    }

    TestEqual( TEXT( "Hit location from the -Y side, on the quad at X = -20" ), hitFromMinusY->mLocation, FVector( 170.0, -10.0, -25.0 ), VectorTolerance );
    TestEqual( TEXT( "Hit U from the -Y side = (10 + 50) / 100 + 20 / 100" ), hitFromMinusY->mUV.X, 0.8, UVTolerance );
    TestEqual( TEXT( "Hit V from the -Y side = 1 - 30 / 100" ), hitFromMinusY->mUV.Y, 0.7, UVTolerance );
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshRayUVQueryBackFaceHitTest, "Odyssey.PainterEditor.MeshRayUVQuery.BackFaceHitGivesTheNormalFacingTheRayOrigin", TestFlags )
bool
FOdysseyMeshRayUVQueryBackFaceHitTest::RunTest( const FString& iParameters )
{
    const float quadXs[] = { 0.f };
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = CreateQuadsSkeletalMeshAdapter( quadXs );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the skeletal mesh component" ) );
        return false;
    }

    FOdysseyMeshRayUVQuery query( adapter.ToSharedRef() );

    // The quad faces +Y in world: this ray from the -Y side hits its back face
    const FVector rayFromMinusYOrigin( 170.0, -500.0, -25.0 );
    const TOptional<FOdysseyMeshRayHit> hit = query.Trace( rayFromMinusYOrigin, -RayDirection, 0 );
    if( !hit.IsSet() )
    {
        AddError( TEXT( "The ray toward the back face gives no hit" ) );
        return false;
    }

    TestEqual( TEXT( "Hit location" ), hit->mLocation, FVector( 170.0, 30.0, -25.0 ), VectorTolerance );
    TestEqual( TEXT( "Hit normal, facing the ray origin" ), hit->mNormal, FVector( 0.0, -1.0, 0.0 ), VectorTolerance );
    TestEqual( TEXT( "Hit U = (10 + 50) / 100" ), hit->mUV.X, 0.6, UVTolerance );
    TestEqual( TEXT( "Hit V = 1 - 30 / 100" ), hit->mUV.Y, 0.7, UVTolerance );
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshRayUVQueryRayBesideTest, "Odyssey.PainterEditor.MeshRayUVQuery.RayPassingBesideTheMeshGivesNoHit", TestFlags )
bool
FOdysseyMeshRayUVQueryRayBesideTest::RunTest( const FString& iParameters )
{
    const float quadXs[] = { 0.f };
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = CreateQuadsSkeletalMeshAdapter( quadXs );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the skeletal mesh component" ) );
        return false;
    }

    FOdysseyMeshRayUVQuery query( adapter.ToSharedRef() );

    // The quad spans world Z in [-40, 10]
    const FVector rayAboveOrigin( 170.0, 500.0, 500.0 );
    const TOptional<FOdysseyMeshRayHit> hit = query.Trace( rayAboveOrigin, RayDirection, 0 );
    TestFalse( TEXT( "The ray above the quad gives a hit" ), hit.IsSet() );
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshRayUVQueryMeshBehindTest, "Odyssey.PainterEditor.MeshRayUVQuery.MeshBehindTheRayOriginGivesNoHit", TestFlags )
bool
FOdysseyMeshRayUVQueryMeshBehindTest::RunTest( const FString& iParameters )
{
    const float quadXs[] = { 0.f };
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = CreateQuadsSkeletalMeshAdapter( quadXs );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the skeletal mesh component" ) );
        return false;
    }

    FOdysseyMeshRayUVQuery query( adapter.ToSharedRef() );

    const TOptional<FOdysseyMeshRayHit> hit = query.Trace( RayOrigin, -RayDirection, 0 );
    TestFalse( TEXT( "The ray pointing away from the quad gives a hit" ), hit.IsSet() );
    return true;
}

} // namespace MeshRayUVQueryTests
} // namespace PainterEditor
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
