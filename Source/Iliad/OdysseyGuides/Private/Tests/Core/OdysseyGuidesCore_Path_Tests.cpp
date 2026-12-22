// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Tests/OdysseyGuidesTestUtils.h"
#include "OdysseyPainterEditorGuidePath.h"
#include "OdysseyPainterEditorGuideSegment.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace Odyssey
{
namespace Guides
{
namespace Tests
{

namespace
{

/** Corners of a 10 pixel square, clockwise from the origin in texture space. Closed, its distances are 0, 10, 20, 30 at the corners. */
const FVector2D SquarePoints[] = { FVector2D(0.0, 0.0), FVector2D(10.0, 0.0), FVector2D(10.0, 10.0), FVector2D(0.0, 10.0) };

/** An open path of two 10 pixel segments: right, then down. */
const FVector2D ElbowPoints[] = { FVector2D(0.0, 0.0), FVector2D(10.0, 0.0), FVector2D(10.0, 10.0) };

} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPathClosedLengthTest, "Odyssey.Guides.Path.ClosedPathLengthIncludesClosingSegment", TestFlags)
bool FOdysseyGuidesPathClosedLengthTest::RunTest(const FString& InParameters)
{
    const FOdysseyPainterEditorGuidePath Closed(SquarePoints, EOdysseyPainterEditorGuidePathClosure::Closed);
    const FOdysseyPainterEditorGuidePath Open(SquarePoints, EOdysseyPainterEditorGuidePathClosure::Open);

    TestEqual(TEXT("Closed length"), Closed.GetLength(), 40.0);
    TestEqual(TEXT("Open length"), Open.GetLength(), 30.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPathClosestDistanceTest, "Odyssey.Guides.Path.ClosestDistanceProjectsOntoNearestSegment", TestFlags)
bool FOdysseyGuidesPathClosestDistanceTest::RunTest(const FString& InParameters)
{
    const FOdysseyPainterEditorGuidePath Path(ElbowPoints, EOdysseyPainterEditorGuidePathClosure::Open);

    // (12, 5) projects onto (10, 5), halfway down the second segment, 2 pixels away.
    double SquaredDistance = 0.0;
    const double Distance = Path.FindClosestDistance(FVector2D(12.0, 5.0), SquaredDistance);
    TestEqual(TEXT("Distance along the path"), Distance, 15.0, PositionTolerance);
    TestEqual(TEXT("Squared distance to the path"), SquaredDistance, 4.0, PositionTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPathClosedWrapTest, "Odyssey.Guides.Path.ClosedPathWrapsDistances", TestFlags)
bool FOdysseyGuidesPathClosedWrapTest::RunTest(const FString& InParameters)
{
    const FOdysseyPainterEditorGuidePath Path(SquarePoints, EOdysseyPainterEditorGuidePathClosure::Closed);

    TestPosition(*this, TEXT("One turn plus half a side"), Path.GetPositionAt(45.0), FVector2D(5.0, 0.0));
    TestPosition(*this, TEXT("Half a side before the start"), Path.GetPositionAt(-5.0), FVector2D(0.0, 5.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPathOpenClampTest, "Odyssey.Guides.Path.OpenPathClampsDistancesToItsEnds", TestFlags)
bool FOdysseyGuidesPathOpenClampTest::RunTest(const FString& InParameters)
{
    const FOdysseyPainterEditorGuidePath Path(ElbowPoints, EOdysseyPainterEditorGuidePathClosure::Open);

    TestPosition(*this, TEXT("Past the end"), Path.GetPositionAt(25.0), FVector2D(10.0, 10.0));
    TestPosition(*this, TEXT("Before the start"), Path.GetPositionAt(-5.0), FVector2D(0.0, 0.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPathWalkVerticesTest, "Odyssey.Guides.Path.WalkStepsOnPassedVertices", TestFlags)
bool FOdysseyGuidesPathWalkVerticesTest::RunTest(const FString& InParameters)
{
    const FOdysseyPainterEditorGuidePath Path(ElbowPoints, EOdysseyPainterEditorGuidePathClosure::Open);

    // Walking backwards from (10, 5) to (5, 0) turns at the elbow, 5 pixels in.
    TArray<FOdysseyPainterEditorGuidePathStep> Steps;
    TestEqual(TEXT("Walked length"), Path.Walk(15.0, 5.0, Steps), 10.0, PositionTolerance);
    if (!TestEqual(TEXT("Step count"), Steps.Num(), 2))
        return false;

    TestEqual(TEXT("Elbow travelled"), Steps[0].Travelled, 5.0, PositionTolerance);
    TestPosition(*this, TEXT("Elbow position"), Steps[0].Position, FVector2D(10.0, 0.0));
    TestEqual(TEXT("End travelled"), Steps[1].Travelled, 10.0, PositionTolerance);
    TestPosition(*this, TEXT("End position"), Steps[1].Position, FVector2D(5.0, 0.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesPathWalkShorterWayTest, "Odyssey.Guides.Path.WalkTakesShorterWayRoundClosedPath", TestFlags)
bool FOdysseyGuidesPathWalkShorterWayTest::RunTest(const FString& InParameters)
{
    const FOdysseyPainterEditorGuidePath Path(SquarePoints, EOdysseyPainterEditorGuidePathClosure::Closed);

    // From (0, 5) to (5, 0): 10 pixels forward through the origin, instead of 30 backwards.
    TArray<FOdysseyPainterEditorGuidePathStep> Steps;
    TestEqual(TEXT("Walked length"), Path.Walk(35.0, 5.0, Steps), 10.0, PositionTolerance);
    if (!TestEqual(TEXT("Step count"), Steps.Num(), 2))
        return false;

    TestEqual(TEXT("Origin travelled"), Steps[0].Travelled, 5.0, PositionTolerance);
    TestPosition(*this, TEXT("Origin position"), Steps[0].Position, FVector2D(0.0, 0.0));
    TestEqual(TEXT("End travelled"), Steps[1].Travelled, 10.0, PositionTolerance);
    TestPosition(*this, TEXT("End position"), Steps[1].Position, FVector2D(5.0, 0.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesSegmentClipLineTest, "Odyssey.Guides.Segment.ClipsInfiniteLineToTextureEdges", TestFlags)
bool FOdysseyGuidesSegmentClipLineTest::RunTest(const FString& InParameters)
{
    FOdysseyPainterEditorGuideSegment Segment;
    const bool bClipped = FOdysseyPainterEditorGuideSegment::ClipToTexture(FVector2D(50.0, 50.0), FVector2D(1.0, 1.0), -UE_DOUBLE_BIG_NUMBER, FVector2D(100.0, 100.0), Segment);

    if (!TestTrue(TEXT("Clipped"), bClipped))
        return false;
    TestSegments(*this, TEXT("Diagonal"), { Segment }, { { FVector2D(0.0, 0.0), FVector2D(100.0, 100.0) } });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesSegmentClipRayTest, "Odyssey.Guides.Segment.ClipsRayFromItsStart", TestFlags)
bool FOdysseyGuidesSegmentClipRayTest::RunTest(const FString& InParameters)
{
    FOdysseyPainterEditorGuideSegment Segment;
    const bool bClipped = FOdysseyPainterEditorGuideSegment::ClipToTexture(FVector2D(50.0, 50.0), FVector2D(1.0, 1.0), 0.0, FVector2D(100.0, 100.0), Segment);

    if (!TestTrue(TEXT("Clipped"), bClipped))
        return false;
    TestPosition(*this, TEXT("Start"), Segment.Start, FVector2D(50.0, 50.0));
    TestPosition(*this, TEXT("End"), Segment.End, FVector2D(100.0, 100.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesSegmentClipRectTest, "Odyssey.Guides.Segment.ClipsLineToRectangleAwayFromOrigin", TestFlags)
bool FOdysseyGuidesSegmentClipRectTest::RunTest(const FString& InParameters)
{
    // The line y = x enters the rectangle through its bottom edge, y = -20, and leaves through its right edge, x = 30.
    FOdysseyPainterEditorGuideSegment Segment;
    const bool bClipped = FOdysseyPainterEditorGuideSegment::ClipToRect(FVector2D(0.0, 0.0), FVector2D(1.0, 1.0), -UE_DOUBLE_BIG_NUMBER, FVector2D(-50.0, -20.0), FVector2D(30.0, 100.0), Segment);

    if (!TestTrue(TEXT("Clipped"), bClipped))
        return false;
    TestSegments(*this, TEXT("Diagonal"), { Segment }, { { FVector2D(-20.0, -20.0), FVector2D(30.0, 30.0) } });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesSegmentClipMissTest, "Odyssey.Guides.Segment.RejectsLineMissingTexture", TestFlags)
bool FOdysseyGuidesSegmentClipMissTest::RunTest(const FString& InParameters)
{
    FOdysseyPainterEditorGuideSegment Segment;
    const bool bClipped = FOdysseyPainterEditorGuideSegment::ClipToTexture(FVector2D(150.0, 50.0), FVector2D(0.0, 1.0), -UE_DOUBLE_BIG_NUMBER, FVector2D(100.0, 100.0), Segment);

    TestFalse(TEXT("Clipped"), bClipped);
    return true;
}

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
