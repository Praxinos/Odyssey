// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorAbsoluteGuideSnapper.h"

FOdysseyPainterEditorAbsoluteGuideSnapper::FOdysseyPainterEditorAbsoluteGuideSnapper(const FOdysseyPainterEditorGuidePath& InPath)
    : mPath(InPath)
{
}

void FOdysseyPainterEditorAbsoluteGuideSnapper::SnapTo(const FOdysseyPoint& InPoint, TArray<FOdysseyPoint>& OutPoints)
{
    double SquaredDistance = 0.0;
    const double Distance = mPath.FindClosestDistance(FVector2D(InPoint), SquaredDistance);

    if (!mPreviousPoint.IsSet())
    {
        const FVector2D Position = mPath.GetPositionAt(Distance);
        FOdysseyPoint SnappedPoint = InPoint;
        SnappedPoint.x = Position.X;
        SnappedPoint.y = Position.Y;
        OutPoints.Add(SnappedPoint);
    }
    else
    {
        TArray<FOdysseyPainterEditorGuidePathStep> Steps;
        const double Total = mPath.Walk(mPreviousDistance, Distance, Steps);
        for (const FOdysseyPainterEditorGuidePathStep& Step : Steps)
        {
            // Spread the move from the previous point to this one, such as a pressure change, along the walk.
            double Alpha = 1.0;
            if (Total > UE_SMALL_NUMBER)
                Alpha = Step.Travelled / Total;

            FOdysseyPoint SnappedPoint = FOdysseyPoint::Lerp(mPreviousPoint.GetValue(), InPoint, static_cast<float>(Alpha));
            SnappedPoint.x = Step.Position.X;
            SnappedPoint.y = Step.Position.Y;
            OutPoints.Add(SnappedPoint);
        }
    }

    mPreviousPoint = InPoint;
    mPreviousDistance = Distance;
}
