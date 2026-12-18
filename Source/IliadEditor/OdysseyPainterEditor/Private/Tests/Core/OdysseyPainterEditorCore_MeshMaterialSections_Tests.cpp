// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "IMeshPaintGeometryAdapter.h"
#include "Misc/AutomationTest.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"

#include "OdysseyMeshMaterialSections.h"
#include "OdysseyPainterEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace Odyssey
{
namespace PainterEditor
{
namespace MeshMaterialSectionsTests
{

static constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** X of the quad of the slot "Front" (see CreateFrontAndBackSlots). */
static constexpr float FrontQuadX = 0.f;

/** X of the two quads of the slot "Back" (see CreateFrontAndBackSlots). */
static constexpr float BackQuadXs[] = { -20.f, -40.f };

/** Slot 0 "Front" with one quad (2 triangles), slot 1 "Back" with two quads (4 triangles). */
[[nodiscard]] TArray<Tests::FTestQuadSlot>
CreateFrontAndBackSlots()
{
    Tests::FTestQuadSlot front;
    front.mSlotName = FName( "Front" );
    front.mQuadXs = { FrontQuadX };

    Tests::FTestQuadSlot back;
    back.mSlotName = FName( "Back" );
    back.mQuadXs = TArray<float>( BackQuadXs, UE_ARRAY_COUNT( BackQuadXs ) );

    return { front, back };
}

/**
 * Check that exactly one section uses a material slot, and that its triangles are those of the quads at iQuadXs.
 *
 * The triangles are read through the mesh paint adapter, in component space, where each quad lies at its X.
 */
void
TestSectionHasQuads( FAutomationTestBase& iTest, TConstArrayView<FOdysseyMeshMaterialSections::FSection> iSections, const IMeshPaintGeometryAdapter& iAdapter, int32 iMaterialIndex, TConstArrayView<float> iQuadXs )
{
    const FString slotText = FString::Printf( TEXT( "Material slot %d" ), iMaterialIndex );
    const TArray<FOdysseyMeshMaterialSections::FSection> slotSections = iSections.FilterByPredicate( [iMaterialIndex]( const FOdysseyMeshMaterialSections::FSection& iSection ) -> bool
                                                                                                    {
                                                                                                        return iSection.mMaterialIndex == iMaterialIndex;
                                                                                                    } );
    if( slotSections.Num() != 1 )
    {
        iTest.AddError( FString::Printf( TEXT( "%s has %d sections, 1 expected" ), *slotText, slotSections.Num() ) );
        return;
    }

    const FOdysseyMeshMaterialSections::FSection& section = slotSections[0];
    iTest.TestEqual( *FString::Printf( TEXT( "%s: two triangles per quad" ), *slotText ), section.mNumTriangles, iQuadXs.Num() * 2 );

    const TConstArrayView<FVector> vertices = iAdapter.GetMeshVertices();
    const TConstArrayView<uint32> indices = iAdapter.GetMeshIndices();
    for( int32 triangle = section.mFirstTriangle; triangle < section.mFirstTriangle + section.mNumTriangles; triangle++ )
    {
        for( int32 corner = 0; corner < 3; corner++ )
        {
            const int32 indexPosition = triangle * 3 + corner;
            if( !indices.IsValidIndex( indexPosition ) )
            {
                iTest.AddError( FString::Printf( TEXT( "%s: triangle %d is outside the index buffer" ), *slotText, triangle ) );
                return;
            }

            const double vertexX = vertices[indices[indexPosition]].X;
            const bool isQuadVertex = iQuadXs.ContainsByPredicate( [vertexX]( float iQuadX ) -> bool
                                                                   {
                                                                       return FMath::IsNearlyEqual( vertexX, static_cast<double>( iQuadX ), 1.e-3 );
                                                                   } );
            iTest.TestTrue( *FString::Printf( TEXT( "%s: triangle %d has a vertex at X = %f, on a quad of the slot" ), *slotText, triangle, vertexX ), isQuadVertex );
        }
    }
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshMaterialSectionsStaticMeshTest, "Odyssey.PainterEditor.MeshMaterialSections.StaticMeshSectionsGiveTheTrianglesOfEachSlot", TestFlags )
bool
FOdysseyMeshMaterialSectionsStaticMeshTest::RunTest( const FString& iParameters )
{
    const TArray<Tests::FTestQuadSlot> slots = CreateFrontAndBackSlots();
    UStaticMeshComponent* component = Tests::CreateQuadsStaticMeshComponent( slots );
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateMeshPaintAdapter( component );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the static mesh component" ) );
        return false;
    }

    const TArray<FOdysseyMeshMaterialSections::FSection> sections = FOdysseyMeshMaterialSections::Find( component );
    TestEqual( TEXT( "One section per slot" ), sections.Num(), 2 );
    TestSectionHasQuads( *this, sections, *adapter, 0, { FrontQuadX } );
    TestSectionHasQuads( *this, sections, *adapter, 1, BackQuadXs );
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshMaterialSectionsSkeletalMeshTest, "Odyssey.PainterEditor.MeshMaterialSections.SkeletalMeshSectionsGiveTheTrianglesOfEachSlot", TestFlags )
bool
FOdysseyMeshMaterialSectionsSkeletalMeshTest::RunTest( const FString& iParameters )
{
    const TArray<Tests::FTestQuadSlot> slots = CreateFrontAndBackSlots();
    USkeletalMeshComponent* component = Tests::CreateQuadsSkeletalMeshComponent( slots );
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateMeshPaintAdapter( component );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the skeletal mesh component" ) );
        return false;
    }

    const TArray<FOdysseyMeshMaterialSections::FSection> sections = FOdysseyMeshMaterialSections::Find( component );
    TestEqual( TEXT( "One section per slot" ), sections.Num(), 2 );
    TestSectionHasQuads( *this, sections, *adapter, 0, { FrontQuadX } );
    TestSectionHasQuads( *this, sections, *adapter, 1, BackQuadXs );
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FOdysseyMeshMaterialSectionsLODMaterialMapTest, "Odyssey.PainterEditor.MeshMaterialSections.SkeletalMeshLODMaterialMapGivesTheSlotOfEachSection", TestFlags )
bool
FOdysseyMeshMaterialSectionsLODMaterialMapTest::RunTest( const FString& iParameters )
{
    const TArray<Tests::FTestQuadSlot> slots = CreateFrontAndBackSlots();
    USkeletalMeshComponent* component = Tests::CreateQuadsSkeletalMeshComponent( slots );
    const TSharedPtr<IMeshPaintGeometryAdapter> adapter = Tests::CreateMeshPaintAdapter( component );
    if( !adapter.IsValid() )
    {
        AddError( TEXT( "The mesh paint module gives no adapter for the skeletal mesh component" ) );
        return false;
    }

    // Map each render section to the other slot, whatever the order the build gave the sections.
    // The sections' own material index is then set to 0 for both, so that only a map looked up by
    // section index, not by material index, gives each section its own slot.
    USkeletalMesh* mesh = component->GetSkeletalMeshAsset();
    FSkeletalMeshRenderData* renderData = mesh->GetResourceForRendering();
    if( !renderData || renderData->LODRenderData.IsEmpty() )
    {
        AddError( TEXT( "The test skeletal mesh has no LOD 0 render data" ) );
        return false;
    }

    FSkeletalMeshLODRenderData& lod = renderData->LODRenderData[0];
    if( lod.RenderSections.Num() != 2 )
    {
        AddError( FString::Printf( TEXT( "The test skeletal mesh has %d render sections, 2 expected" ), lod.RenderSections.Num() ) );
        return false;
    }

    FSkeletalMeshLODInfo* lodInfo = mesh->GetLODInfo( 0 );
    if( !lodInfo )
    {
        AddError( TEXT( "The test skeletal mesh has no LOD 0 info" ) );
        return false;
    }

    lodInfo->LODMaterialMap.Reset( lod.RenderSections.Num() );
    for( FSkelMeshRenderSection& renderSection : lod.RenderSections )
    {
        lodInfo->LODMaterialMap.Add( 1 - renderSection.MaterialIndex );
        renderSection.MaterialIndex = 0;
    }

    // The quads of "Front" now render with slot 1 and those of "Back" with slot 0
    const TArray<FOdysseyMeshMaterialSections::FSection> sections = FOdysseyMeshMaterialSections::Find( component );
    TestSectionHasQuads( *this, sections, *adapter, 1, { FrontQuadX } );
    TestSectionHasQuads( *this, sections, *adapter, 0, BackQuadXs );
    return true;
}

} // namespace MeshMaterialSectionsTests
} // namespace PainterEditor
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
