// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorViewportOverlayGeometry.h"

void FOdysseyPainterEditorViewportOverlayGeometry::GetFieldChartSegments(const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments)
{
    const FVector2D Center = InTextureSize * 0.5;
    OutSegments.Add({ FVector2D(0.0, Center.Y), FVector2D(InTextureSize.X, Center.Y) });
    OutSegments.Add({ FVector2D(Center.X, 0.0), FVector2D(Center.X, InTextureSize.Y) });

    const double Step = InTextureSize.GetMin() / FieldChartTickCount;
    if (Step <= 0.0)
        return;

    // Ticks start one step from the center on each side, long on even steps and short on odd ones.
    const int32 TickCountX = FMath::FloorToInt32(Center.X / Step);
    const int32 TickCountY = FMath::FloorToInt32(Center.Y / Step);
    for (int32 TickIndex = 1; TickIndex <= FMath::Max(TickCountX, TickCountY); ++TickIndex)
    {
        const double HalfLength = Step * (TickIndex % 2 == 0 ? 0.25 : 0.125);
        const double Offset = Step * TickIndex;
        for (const double Side : { -1.0, 1.0 })
        {
            if (TickIndex <= TickCountX)
            {
                const double X = Center.X + Side * Offset;
                OutSegments.Add({ FVector2D(X, Center.Y - HalfLength), FVector2D(X, Center.Y + HalfLength) });
            }
            if (TickIndex <= TickCountY)
            {
                const double Y = Center.Y + Side * Offset;
                OutSegments.Add({ FVector2D(Center.X - HalfLength, Y), FVector2D(Center.X + HalfLength, Y) });
            }
        }
    }
}

void FOdysseyPainterEditorViewportOverlayGeometry::GetSafeAreaSegments(const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments)
{
    AddCenteredRectangle(InTextureSize, ActionSafeScale, OutSegments);
    AddCenteredRectangle(InTextureSize, TitleSafeScale, OutSegments);
}

void FOdysseyPainterEditorViewportOverlayGeometry::GetAnimatorFieldSegments(const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments)
{
    const FVector2D Center = InTextureSize * 0.5;
    const FVector2D Cell = Center / AnimatorFieldCount;

    // Lines run every cell from the center, so the center lines and the texture edges are among them.
    const int32 LineCount = AnimatorFieldCount;
    for (int32 LineIndex = -LineCount; LineIndex <= LineCount; ++LineIndex)
    {
        const double X = Center.X + Cell.X * LineIndex;
        OutSegments.Add({ FVector2D(X, 0.0), FVector2D(X, InTextureSize.Y) });
    }
    for (int32 LineIndex = -LineCount; LineIndex <= LineCount; ++LineIndex)
    {
        const double Y = Center.Y + Cell.Y * LineIndex;
        OutSegments.Add({ FVector2D(0.0, Y), FVector2D(InTextureSize.X, Y) });
    }

    const double Radius = Cell.GetMin() * 0.5;
    for (int32 SegmentIndex = 0; SegmentIndex < CenterCircleSegmentCount; ++SegmentIndex)
    {
        const double StartAngle = UE_DOUBLE_TWO_PI * SegmentIndex / CenterCircleSegmentCount;
        const double EndAngle = UE_DOUBLE_TWO_PI * (SegmentIndex + 1) / CenterCircleSegmentCount;
        OutSegments.Add({ Center + FVector2D(FMath::Cos(StartAngle), FMath::Sin(StartAngle)) * Radius, Center + FVector2D(FMath::Cos(EndAngle), FMath::Sin(EndAngle)) * Radius });
    }
}

void FOdysseyPainterEditorViewportOverlayGeometry::GetAnimatorFieldLabels(const FVector2D& InTextureSize, TArray<FLabel>& OutLabels)
{
    // Field N spans N twelfths of the texture: its corners lie N twelfths of the way from the center to the texture corners.
    const FVector2D HalfSize = InTextureSize * 0.5;
    OutLabels.Reserve(OutLabels.Num() + AnimatorFieldCount * 4);
    for (int32 Field = 1; Field <= AnimatorFieldCount; ++Field)
    {
        const FVector2D CornerOffset = HalfSize * (static_cast<double>(Field) / AnimatorFieldCount);
        for (const FVector2D& Direction : { FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0) })
            OutLabels.Add({ HalfSize + CornerOffset * Direction, -Direction, Field });
    }
}

void FOdysseyPainterEditorViewportOverlayGeometry::AddCenteredRectangle(const FVector2D& InTextureSize, double InScale, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments)
{
    const FVector2D Margin = InTextureSize * ((1.0 - InScale) * 0.5);
    const FVector2D Min = Margin;
    const FVector2D Max = InTextureSize - Margin;
    OutSegments.Add({ Min, FVector2D(Max.X, Min.Y) });
    OutSegments.Add({ FVector2D(Max.X, Min.Y), Max });
    OutSegments.Add({ Max, FVector2D(Min.X, Max.Y) });
    OutSegments.Add({ FVector2D(Min.X, Max.Y), Min });
}
