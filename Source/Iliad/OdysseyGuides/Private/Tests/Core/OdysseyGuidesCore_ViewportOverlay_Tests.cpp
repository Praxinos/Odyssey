// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Tests/OdysseyGuidesTestUtils.h"
#include "OdysseyPainterEditorViewportOverlayGeometry.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace Odyssey
{
namespace Guides
{
namespace Tests
{

namespace
{

/** Animator field labels of InTextureSize carrying InNumber, in the order the geometry appends them. */
TArray<FOdysseyPainterEditorViewportOverlayGeometry::FLabel> GetFieldLabels(const FVector2D& InTextureSize, int32 InNumber)
{
    TArray<FOdysseyPainterEditorViewportOverlayGeometry::FLabel> Labels;
    FOdysseyPainterEditorViewportOverlayGeometry::GetAnimatorFieldLabels(InTextureSize, Labels);
    return Labels.FilterByPredicate([InNumber](const FOdysseyPainterEditorViewportOverlayGeometry::FLabel& InLabel)
    {
        return InLabel.Number == InNumber;
    });
}

/** Corners of InLabels. */
TArray<FVector2D> GetCorners(TConstArrayView<FOdysseyPainterEditorViewportOverlayGeometry::FLabel> InLabels)
{
    TArray<FVector2D> Corners;
    for (const FOdysseyPainterEditorViewportOverlayGeometry::FLabel& Label : InLabels)
        Corners.Add(Label.Corner);
    return Corners;
}

} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesOverlaySafeAreaTest, "Odyssey.Guides.ViewportOverlay.SafeAreasAreCenteredAtNinetyAndEightyPercent", TestFlags)
bool FOdysseyGuidesOverlaySafeAreaTest::RunTest(const FString& InParameters)
{
    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    FOdysseyPainterEditorViewportOverlayGeometry::GetSafeAreaSegments(FVector2D(200.0, 100.0), Segments);

    // On 200 x 100, the action safe rectangle leaves 10 x 5 pixels on each side, the title safe one 20 x 10.
    const FOdysseyPainterEditorGuideSegment Expected[] = {
        { FVector2D(10.0, 5.0), FVector2D(190.0, 5.0) },
        { FVector2D(190.0, 5.0), FVector2D(190.0, 95.0) },
        { FVector2D(190.0, 95.0), FVector2D(10.0, 95.0) },
        { FVector2D(10.0, 95.0), FVector2D(10.0, 5.0) },
        { FVector2D(20.0, 10.0), FVector2D(180.0, 10.0) },
        { FVector2D(180.0, 10.0), FVector2D(180.0, 90.0) },
        { FVector2D(180.0, 90.0), FVector2D(20.0, 90.0) },
        { FVector2D(20.0, 90.0), FVector2D(20.0, 10.0) }
    };
    TestSegments(*this, TEXT("Safe areas"), Segments, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesOverlayFieldChartTest, "Odyssey.Guides.ViewportOverlay.FieldChartCrossHasAlternatingTicks", TestFlags)
bool FOdysseyGuidesOverlayFieldChartTest::RunTest(const FString& InParameters)
{
    // On 96 x 48, ticks are 2 pixels apart from the center (48, 24): 24 on each side along the horizontal line, 12 on each
    // side along the vertical one. A step other than 1 catches ticks that stop scaling with the texture.
    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    FOdysseyPainterEditorViewportOverlayGeometry::GetFieldChartSegments(FVector2D(96.0, 48.0), Segments);

    // Odd ticks reach 0.25 pixel on each side of their line, even ones 0.5.
    TArray<FOdysseyPainterEditorGuideSegment> Expected = {
        { FVector2D(0.0, 24.0), FVector2D(96.0, 24.0) },
        { FVector2D(48.0, 0.0), FVector2D(48.0, 48.0) },
    };
    for (int32 Tick = 1; Tick <= 24; ++Tick)
    {
        const double HalfLength = Tick % 2 == 0 ? 0.5 : 0.25;
        const double Offset = 2.0 * Tick;
        Expected.Add({ FVector2D(48.0 - Offset, 24.0 - HalfLength), FVector2D(48.0 - Offset, 24.0 + HalfLength) });
        Expected.Add({ FVector2D(48.0 + Offset, 24.0 - HalfLength), FVector2D(48.0 + Offset, 24.0 + HalfLength) });
        if (Tick <= 12)
        {
            Expected.Add({ FVector2D(48.0 - HalfLength, 24.0 - Offset), FVector2D(48.0 + HalfLength, 24.0 - Offset) });
            Expected.Add({ FVector2D(48.0 - HalfLength, 24.0 + Offset), FVector2D(48.0 + HalfLength, 24.0 + Offset) });
        }
    }
    TestSegments(*this, TEXT("Field chart"), Segments, Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesOverlayAnimatorGridTest, "Odyssey.Guides.ViewportOverlay.AnimatorFieldSplitsEachQuarterIntoTwelveCellsPerSide", TestFlags)
bool FOdysseyGuidesOverlayAnimatorGridTest::RunTest(const FString& InParameters)
{
    // On 240 x 132, each quarter spans 12 cells of 10 x 5.5 pixels: 25 vertical and 25 horizontal lines, edges included,
    // plus the center circle. A grid of square cells would put the line below the center at 76 instead of 71.5.
    TArray<FOdysseyPainterEditorGuideSegment> Segments;
    FOdysseyPainterEditorViewportOverlayGeometry::GetAnimatorFieldSegments(FVector2D(240.0, 132.0), Segments);

    const int32 GridLineCount = 25 + 25;
    TestEqual(TEXT("Segment count"), Segments.Num(), GridLineCount + FOdysseyPainterEditorViewportOverlayGeometry::CenterCircleSegmentCount);
    TArray<FOdysseyPainterEditorGuideSegment> Expected;
    for (int32 Line = 0; Line <= 24; ++Line)
    {
        Expected.Add({ FVector2D(10.0 * Line, 0.0), FVector2D(10.0 * Line, 132.0) });
        Expected.Add({ FVector2D(0.0, 5.5 * Line), FVector2D(240.0, 5.5 * Line) });
    }
    // The circle segments follow the grid lines.
    TestSegments(*this, TEXT("Grid lines"), TConstArrayView<FOdysseyPainterEditorGuideSegment>(Segments).Left(GridLineCount), Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesOverlayAnimatorLabelsTest, "Odyssey.Guides.ViewportOverlay.AnimatorFieldNumbersLieOnFieldCorners", TestFlags)
bool FOdysseyGuidesOverlayAnimatorLabelsTest::RunTest(const FString& InParameters)
{
    TArray<FOdysseyPainterEditorViewportOverlayGeometry::FLabel> Labels;
    FOdysseyPainterEditorViewportOverlayGeometry::GetAnimatorFieldLabels(FVector2D(240.0, 132.0), Labels);

    // Twelve fields with four corners each; field 6 spans half the texture, so its corners are halfway to the texture's.
    TestEqual(TEXT("Label count"), Labels.Num(), 48);
    const FVector2D Expected[] = { FVector2D(60.0, 33.0), FVector2D(180.0, 33.0), FVector2D(180.0, 99.0), FVector2D(60.0, 99.0) };
    TestPositions(*this, TEXT("Field 6 corners"), GetCorners(GetFieldLabels(FVector2D(240.0, 132.0), 6)), Expected);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyGuidesOverlayAnimatorLabelsInwardTest, "Odyssey.Guides.ViewportOverlay.AnimatorFieldNumbersFaceTheCenter", TestFlags)
bool FOdysseyGuidesOverlayAnimatorLabelsInwardTest::RunTest(const FString& InParameters)
{
    // Each number goes into the grid cell between its corner and the center (120, 66): a flipped sign puts it in the next
    // field. Each corner is checked against its own direction, since the four directions together are the same set either way.
    const TPair<FVector2D, FVector2D> Expected[] = {
        { FVector2D(60.0, 33.0), FVector2D(1.0, 1.0) },
        { FVector2D(180.0, 33.0), FVector2D(-1.0, 1.0) },
        { FVector2D(180.0, 99.0), FVector2D(-1.0, -1.0) },
        { FVector2D(60.0, 99.0), FVector2D(1.0, -1.0) },
    };
    const TArray<FOdysseyPainterEditorViewportOverlayGeometry::FLabel> Labels = GetFieldLabels(FVector2D(240.0, 132.0), 6);
    for (const TPair<FVector2D, FVector2D>& Pair : Expected)
    {
        const FOdysseyPainterEditorViewportOverlayGeometry::FLabel* Label = Labels.FindByPredicate([&Pair](const FOdysseyPainterEditorViewportOverlayGeometry::FLabel& InLabel)
        {
            return InLabel.Corner.Equals(Pair.Key, PositionTolerance);
        });
        if (!TestNotNull(*FString::Printf(TEXT("Label at %s"), *Pair.Key.ToString()), Label))
            continue;
        TestPosition(*this, *FString::Printf(TEXT("Inward direction at %s"), *Pair.Key.ToString()), Label->Inward, Pair.Value);
    }
    return true;
}

} // namespace Tests
} // namespace Guides
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
