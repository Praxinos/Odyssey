// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "IMeshPaintGeometryAdapter.h"
#include "Misc/AutomationTest.h"

#include "OdysseyMeshRayUVQuery.h"
#include "OdysseyPainterEditorTestUtils.h"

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
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateQuadsSkeletalMeshAdapter( quadXs );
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
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateQuadsStaticMeshAdapter( quadXs );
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
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateQuadsSkeletalMeshAdapter( quadXs );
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
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateQuadsSkeletalMeshAdapter( quadXs );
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
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateQuadsSkeletalMeshAdapter( quadXs );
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
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateQuadsSkeletalMeshAdapter( quadXs );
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
