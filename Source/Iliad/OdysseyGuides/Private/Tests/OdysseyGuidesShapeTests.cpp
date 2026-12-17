// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "OdysseyGuidesTestUtils.h"
#include "OdysseyPainterEditorGuideSegment.h"
#include "Shapes/OdysseyPainterEditorGridGuide.h"
#include "Shapes/OdysseyPainterEditorPerspectiveGuide.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace Odyssey
{
namespace Guides
{
namespace Tests
{

namespace
{

/** Size in pixels of the texture the shapes are evaluated on. */
const FVector2D ShapeTextureSize(100.0, 100.0);

/**
 * Creates an unrotated grid guide whose origin is at (30, 50) on ShapeTextureSize, with lines every 40 pixels along X
 * and every 50 pixels along Y. Its lines are at x = 30 and 70, and at y = 0, 50 and 100.
 */
UOdysseyPainterEditorGridGuide* CreateOffsetGrid()
{
    UOdysseyPainterEditorGridGuide* Grid = NewObject<UOdysseyPainterEditorGridGuide>(GetTransientPackage());
    Grid->State.Origin = FVector2D(0.3, 0.5);
    Grid->State.Width = 40.0f;
    Grid->State.Height = 50.0f;
    Grid->State.Angle = 0.0f;
    return Grid;
}

/** Creates a perspective guide with InCount vanishing points, InRayCount rays each, and neither horizon nor parallel lines. */
UOdysseyPainterEditorPerspectiveGuide* CreatePerspective(int32 InCount, int32 InRayCount)
{
    UOdysseyPainterEditorPerspectiveGuide* Perspective = NewObject<UOdysseyPainterEditorPerspectiveGuide>(GetTransientPackage());
    Perspective->State.NumVanishingPoints = InCount;
    Perspective->NumRays = InRayCount;
    Perspective->bDisplayHorizonLine = false;
    Perspective->bDisplayParallelLines = false;
    return Perspective;
}

} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesGridLinesTest, "Odyssey.Guides.Grid.LinesAreSpacedFromOriginAcrossTexture", TestFlags)
bool FOdysseyGuidesGridLinesTest::RunTest(const FString& InParameters)
{
    const UOdysseyPainterEditorGridGuide* Grid = CreateOffsetGrid();

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Grid->GetSegments(0, ShapeTextureSize, Segments);

    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(30.0, 0.0), FVector2D(30.0, 100.0) },
        { FVector2D(70.0, 0.0), FVector2D(70.0, 100.0) },
        { FVector2D(0.0, 0.0), FVector2D(100.0, 0.0) },
        { FVector2D(0.0, 50.0), FVector2D(100.0, 50.0) },
        { FVector2D(0.0, 100.0), FVector2D(100.0, 100.0) }
    };
    TestSegments(*this, TEXT("Grid lines"), Segments, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesGridIntersectionsTest, "Odyssey.Guides.Grid.IntersectionsAreLineCrossingsOnTexture", TestFlags)
bool FOdysseyGuidesGridIntersectionsTest::RunTest(const FString& InParameters)
{
    const UOdysseyPainterEditorGridGuide* Grid = CreateOffsetGrid();

    TArray<FVector2D> Intersections;
    Grid->GetIntersections(0, ShapeTextureSize, Intersections);

    const FVector2D Expected[] = {
        FVector2D(30.0, 0.0), FVector2D(30.0, 50.0), FVector2D(30.0, 100.0),
        FVector2D(70.0, 0.0), FVector2D(70.0, 50.0), FVector2D(70.0, 100.0)
    };
    TestPositions(*this, TEXT("Grid intersections"), Intersections, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPerspectiveRaysTest, "Odyssey.Guides.Perspective.RaysLeaveVanishingPointEvenlySpaced", TestFlags)
bool FOdysseyGuidesPerspectiveRaysTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorPerspectiveGuide* Perspective = CreatePerspective(1, 4);
    Perspective->State.VanishingPoint1 = FVector2D(0.5, 0.5);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, Segments);

    // Four rays a quarter turn apart, from the center to the middle of each texture edge.
    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(50.0, 50.0), FVector2D(100.0, 50.0) },
        { FVector2D(50.0, 50.0), FVector2D(50.0, 100.0) },
        { FVector2D(50.0, 50.0), FVector2D(0.0, 50.0) },
        { FVector2D(50.0, 50.0), FVector2D(50.0, 0.0) }
    };
    TestSegments(*this, TEXT("Rays"), Segments, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPerspectiveHorizonTest, "Odyssey.Guides.Perspective.HorizonCrossesFirstTwoVanishingPoints", TestFlags)
bool FOdysseyGuidesPerspectiveHorizonTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorPerspectiveGuide* Perspective = CreatePerspective(2, 1);
    Perspective->bDisplayHorizonLine = true;
    Perspective->State.VanishingPoint1 = FVector2D(0.0, 0.0);
    Perspective->State.VanishingPoint2 = FVector2D(0.5, 0.5);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, Segments);

    // A single ray to the right from each vanishing point, then the horizon along the diagonal through both.
    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(0.0, 0.0), FVector2D(100.0, 0.0) },
        { FVector2D(50.0, 50.0), FVector2D(100.0, 50.0) },
        { FVector2D(0.0, 0.0), FVector2D(100.0, 100.0) }
    };
    TestSegments(*this, TEXT("Rays and horizon"), Segments, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPerspectiveParallelTest, "Odyssey.Guides.Perspective.ParallelLinesSplitTextureIntoRayCountBands", TestFlags)
bool FOdysseyGuidesPerspectiveParallelTest::RunTest(const FString& InParameters)
{
    // The vanishing point is outside the texture, on its left, so only its ray towards the right crosses the texture.
    UOdysseyPainterEditorPerspectiveGuide* Perspective = CreatePerspective(1, 2);
    Perspective->bDisplayParallelLines = true;
    Perspective->State.VanishingPoint1 = FVector2D(-0.5, 0.5);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, Segments);

    // The ray towards the right, then the horizontal and vertical lines splitting the texture into 2 bands: with a single
    // vanishing point, neither direction has one.
    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(0.0, 50.0), FVector2D(100.0, 50.0) },
        { FVector2D(0.0, 50.0), FVector2D(100.0, 50.0) },
        { FVector2D(50.0, 0.0), FVector2D(50.0, 100.0) }
    };
    TestSegments(*this, TEXT("Ray and parallel lines"), Segments, Expected);
    return true;
}

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
