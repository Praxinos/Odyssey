// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideSegment.h"

bool FOdysseyPainterEditorGuideSegment::ClipToTexture(const FVector2D& InPoint, const FVector2D& InDirection, double InMinT, const FVector2D& InTextureSize, FOdysseyPainterEditorGuideSegment& OutSegment)
{
    return ClipToRect(InPoint, InDirection, InMinT, FVector2D::ZeroVector, InTextureSize, OutSegment);
}

bool FOdysseyPainterEditorGuideSegment::ClipToRect(const FVector2D& InPoint, const FVector2D& InDirection, double InMinT, const FVector2D& InRectMin, const FVector2D& InRectMax, FOdysseyPainterEditorGuideSegment& OutSegment)
{
    // Clips the parameter range against each pair of rectangle edges in turn.
    double MinT = InMinT;
    double MaxT = UE_DOUBLE_BIG_NUMBER;
    for (int32 Axis = 0; Axis < 2; ++Axis)
    {
        const double Point = InPoint[Axis];
        const double Direction = InDirection[Axis];
        if (FMath::IsNearlyZero(Direction))
        {
            if (Point < InRectMin[Axis] || Point > InRectMax[Axis])
                return false;
            continue;
        }

        const double T0 = (InRectMin[Axis] - Point) / Direction;
        const double T1 = (InRectMax[Axis] - Point) / Direction;
        MinT = FMath::Max(MinT, FMath::Min(T0, T1));
        MaxT = FMath::Min(MaxT, FMath::Max(T0, T1));
    }

    if (MaxT <= MinT)
        return false;

    OutSegment.Start = InPoint + InDirection * MinT;
    OutSegment.End = InPoint + InDirection * MaxT;
    return true;
}
