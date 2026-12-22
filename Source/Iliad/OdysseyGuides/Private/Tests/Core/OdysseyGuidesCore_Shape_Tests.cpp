// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "Tests/OdysseyGuidesTestUtils.h"
#include "OdysseyPainterEditorGuidePath.h"
#include "OdysseyPainterEditorGuideSegment.h"
#include "Shapes/OdysseyPainterEditorEllipseGuide.h"
#include "Shapes/OdysseyPainterEditorGridGuide.h"
#include "Shapes/OdysseyPainterEditorLineGuide.h"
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

/** Bounds of the texture, which snapping clips the shapes to. */
const FBox2D ShapeTextureBounds(FVector2D::ZeroVector, ShapeTextureSize);

/** Bounds reaching 45 pixels beyond each texture edge, like a viewport showing the texture with a margin around it. */
const FBox2D WideBounds(FVector2D(-45.0, -45.0), FVector2D(145.0, 145.0));

/**
 * Creates an unrotated grid guide whose origin is at (30, 50) on ShapeTextureSize, with lines every 40 pixels along X
 * and every 50 pixels along Y. Its lines are at x = 30 and 70, and at y = 0, 50 and 100.
 */
UOdysseyPainterEditorGridGuide* CreateOffsetGrid()
{
    UOdysseyPainterEditorGridGuide* Grid = NewObject<UOdysseyPainterEditorGridGuide>(GetTransientPackage());
    Grid->State.Origin = FVector2D(30.0, 50.0);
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
    Grid->GetSegments(0, ShapeTextureSize, ShapeTextureBounds, Segments);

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
    Grid->GetIntersections(0, ShapeTextureSize, ShapeTextureBounds, Intersections);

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
    Perspective->State.VanishingPoint1 = FVector2D(50.0, 50.0);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, ShapeTextureBounds, Segments);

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
    Perspective->State.VanishingPoint2 = FVector2D(50.0, 50.0);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, ShapeTextureBounds, Segments);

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
    Perspective->State.VanishingPoint1 = FVector2D(-50.0, 50.0);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, ShapeTextureBounds, Segments);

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesGridWideBoundsTest, "Odyssey.Guides.Grid.LinesRunAcrossGivenBounds", TestFlags)
bool FOdysseyGuidesGridWideBoundsTest::RunTest(const FString& InParameters)
{
    const UOdysseyPainterEditorGridGuide* Grid = CreateOffsetGrid();

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Grid->GetSegments(0, ShapeTextureSize, WideBounds, Segments);

    // From -45 to 145, the lines every 40 pixels from x = 30 are at x = -10, 30, 70 and 110, and those every 50 pixels
    // from y = 50 at y = 0, 50 and 100.
    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(-10.0, -45.0), FVector2D(-10.0, 145.0) },
        { FVector2D(30.0, -45.0), FVector2D(30.0, 145.0) },
        { FVector2D(70.0, -45.0), FVector2D(70.0, 145.0) },
        { FVector2D(110.0, -45.0), FVector2D(110.0, 145.0) },
        { FVector2D(-45.0, 0.0), FVector2D(145.0, 0.0) },
        { FVector2D(-45.0, 50.0), FVector2D(145.0, 50.0) },
        { FVector2D(-45.0, 100.0), FVector2D(145.0, 100.0) }
    };
    TestSegments(*this, TEXT("Grid lines"), Segments, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPerspectiveWideRaysTest, "Odyssey.Guides.Perspective.RaysRunToGivenBounds", TestFlags)
bool FOdysseyGuidesPerspectiveWideRaysTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorPerspectiveGuide* Perspective = CreatePerspective(1, 4);
    Perspective->State.VanishingPoint1 = FVector2D(50.0, 50.0);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, WideBounds, Segments);

    // Four rays a quarter turn apart, from the center to the middle of each edge of the bounds.
    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(50.0, 50.0), FVector2D(145.0, 50.0) },
        { FVector2D(50.0, 50.0), FVector2D(50.0, 145.0) },
        { FVector2D(50.0, 50.0), FVector2D(-45.0, 50.0) },
        { FVector2D(50.0, 50.0), FVector2D(50.0, -45.0) }
    };
    TestSegments(*this, TEXT("Rays"), Segments, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPerspectiveWideParallelTest, "Odyssey.Guides.Perspective.ParallelLinesKeepTexturePlaceAcrossGivenBounds", TestFlags)
bool FOdysseyGuidesPerspectiveWideParallelTest::RunTest(const FString& InParameters)
{
    // The vanishing point at x = -50 lies outside the bounds too: its ray towards the right enters them at x = -45.
    UOdysseyPainterEditorPerspectiveGuide* Perspective = CreatePerspective(1, 2);
    Perspective->bDisplayParallelLines = true;
    Perspective->State.VanishingPoint1 = FVector2D(-50.0, 50.0);

    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    Perspective->GetSegments(0, ShapeTextureSize, WideBounds, Segments);

    // The parallel lines still split the texture into 2 bands, at its middle, but run across the whole bounds.
    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(-45.0, 50.0), FVector2D(145.0, 50.0) },
        { FVector2D(-45.0, 50.0), FVector2D(145.0, 50.0) },
        { FVector2D(50.0, -45.0), FVector2D(50.0, 145.0) }
    };
    TestSegments(*this, TEXT("Ray and parallel lines"), Segments, Expected);
    return true;
}

namespace
{

/** Creates a line guide through (30, 20) and (50, 40) on ShapeTextureSize: the line y = x - 10, which crosses the texture from (10, 0) to (100, 90). */
UOdysseyPainterEditorLineGuide* CreateDiagonalLine(EOdysseyPainterEditorLineGuideDisplayMode InDisplayMode)
{
    UOdysseyPainterEditorLineGuide* Line = NewObject<UOdysseyPainterEditorLineGuide>(GetTransientPackage());
    Line->State.Start = FVector2D(30.0, 20.0);
    Line->State.End = FVector2D(50.0, 40.0);
    Line->DisplayMode = InDisplayMode;
    return Line;
}

/** Returns the ends of an open path as a segment. */
FOdysseyPainterEditorGuideSegment GetPathEnds(const FOdysseyPainterEditorGuidePath& InPath)
{
    return { InPath.GetPositionAt(0.0), InPath.GetPositionAt(InPath.GetLength()) };
}

} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesLineSegmentPathTest, "Odyssey.Guides.Line.SegmentPathStopsAtGuidePoints", TestFlags)
bool FOdysseyGuidesLineSegmentPathTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorLineGuide* Line = CreateDiagonalLine(EOdysseyPainterEditorLineGuideDisplayMode::Segment);

    TArray<FOdysseyPainterEditorGuidePath> Paths;
    Line->GetPaths(0, ShapeTextureSize, Paths);

    if (!TestEqual(TEXT("Path count"), Paths.Num(), 1))
        return false;
    TestSegments(*this, TEXT("Path ends"), { GetPathEnds(Paths[0]) }, { { FVector2D(30.0, 20.0), FVector2D(50.0, 40.0) } });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesLineInfinitePathTest, "Odyssey.Guides.Line.InfiniteLinePathCrossesTexture", TestFlags)
bool FOdysseyGuidesLineInfinitePathTest::RunTest(const FString& InParameters)
{
    UOdysseyPainterEditorLineGuide* Line = CreateDiagonalLine(EOdysseyPainterEditorLineGuideDisplayMode::InfiniteLine);

    TArray<FOdysseyPainterEditorGuidePath> Paths;
    Line->GetPaths(0, ShapeTextureSize, Paths);

    if (!TestEqual(TEXT("Path count"), Paths.Num(), 1))
        return false;
    TestSegments(*this, TEXT("Path ends"), { GetPathEnds(Paths[0]) }, { { FVector2D(10.0, 0.0), FVector2D(100.0, 90.0) } });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesLineMoveCenterTest, "Odyssey.Guides.Line.MovingCenterMovesBothPointsAlike", TestFlags)
bool FOdysseyGuidesLineMoveCenterTest::RunTest(const FString& InParameters)
{
    // The middle starts at (40, 30): moving it to (120, 50) offsets both points by (80, 20), taking them past the
    // right edge of the texture, which does not stop them.
    UOdysseyPainterEditorLineGuide* Line = CreateDiagonalLine(EOdysseyPainterEditorLineGuideDisplayMode::Segment);
    Line->MoveCenterTo(0, FVector2D(120.0, 50.0));

    TestPosition(*this, TEXT("Start"), Line->State.Start, FVector2D(110.0, 40.0));
    TestPosition(*this, TEXT("End"), Line->State.End, FVector2D(130.0, 60.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesEllipseInitializeTest, "Odyssey.Guides.Ellipse.InitializedCircleFitsSmallerTextureSide", TestFlags)
bool FOdysseyGuidesEllipseInitializeTest::RunTest(const FString& InParameters)
{
    // On a 200 x 100 texture, the circle is centered at (100, 50) with a radius of a quarter of the height, 25 pixels
    // along both axes: radii scaled by each texture dimension would give an ellipse of 50 x 25.
    UOdysseyPainterEditorEllipseGuide* Ellipse = NewObject<UOdysseyPainterEditorEllipseGuide>(GetTransientPackage());
    Ellipse->InitializeForTexture(FVector2D(200.0, 100.0));

    TestPosition(*this, TEXT("Center"), Ellipse->State.Center, FVector2D(100.0, 50.0));
    TestPosition(*this, TEXT("Radius"), Ellipse->State.Radius, FVector2D(25.0, 25.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesEllipseBoxTest, "Odyssey.Guides.Ellipse.BoxEnclosesRotatedRadii", TestFlags)
bool FOdysseyGuidesEllipseBoxTest::RunTest(const FString& InParameters)
{
    // Turned a quarter, the 20 pixel X radius runs vertically and the 10 pixel Y radius horizontally around (50, 50).
    UOdysseyPainterEditorEllipseGuide* Ellipse = NewObject<UOdysseyPainterEditorEllipseGuide>(GetTransientPackage());
    Ellipse->State.Center = FVector2D(50.0, 50.0);
    Ellipse->State.Radius = FVector2D(20.0, 10.0);
    Ellipse->State.Angle = 90.0f;

    const TStaticArray<FVector2D, 4> Corners = Ellipse->GetBoxCorners(0);
    const FVector2D Expected[] = { FVector2D(40.0, 30.0), FVector2D(60.0, 30.0), FVector2D(60.0, 70.0), FVector2D(40.0, 70.0) };
    TestPositions(*this, TEXT("Box corners"), TConstArrayView<FVector2D>(Corners.GetData(), Corners.Num()), Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTurnQuarterTest, "Odyssey.Guides.Turn.FollowsDirectionAroundCenter", TestFlags)
bool FOdysseyGuidesTurnQuarterTest::RunTest(const FString& InParameters)
{
    // With Y pointing down, going from the right of the center to below it is a quarter turn of +90 degrees.
    const float Turn = UOdysseyPainterEditorGuide::ComputeTurnDegrees(FVector2D(10.0, 10.0), FVector2D(20.0, 10.0), FVector2D(10.0, 30.0));

    TestEqual(TEXT("Turn"), Turn, 90.0f, 1e-4f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTurnShortestTest, "Odyssey.Guides.Turn.TakesShorterWayAcrossHalfTurn", TestFlags)
bool FOdysseyGuidesTurnShortestTest::RunTest(const FString& InParameters)
{
    // From 170 to -170 degrees, the direction angles differ by -340 degrees: the shorter way is +20.
    const FVector2D From(FMath::Cos(FMath::DegreesToRadians(170.0)), FMath::Sin(FMath::DegreesToRadians(170.0)));
    const FVector2D To(FMath::Cos(FMath::DegreesToRadians(-170.0)), FMath::Sin(FMath::DegreesToRadians(-170.0)));
    const float Turn = UOdysseyPainterEditorGuide::ComputeTurnDegrees(FVector2D::ZeroVector, From, To);

    TestEqual(TEXT("Turn"), Turn, 20.0f, 1e-3f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesTurnCenterTest, "Odyssey.Guides.Turn.IsZeroFromCenter", TestFlags)
bool FOdysseyGuidesTurnCenterTest::RunTest(const FString& InParameters)
{
    // A point on the center has no direction, so a drag starting there must not turn the guide.
    const float Turn = UOdysseyPainterEditorGuide::ComputeTurnDegrees(FVector2D(10.0, 10.0), FVector2D(10.0, 10.0), FVector2D(10.0, 30.0));

    TestEqual(TEXT("Turn"), Turn, 0.0f);
    return true;
}

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
