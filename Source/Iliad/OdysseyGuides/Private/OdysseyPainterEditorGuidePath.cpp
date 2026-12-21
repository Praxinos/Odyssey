// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuidePath.h"

#include "Algo/BinarySearch.h"

FOdysseyPainterEditorGuidePath::FOdysseyPainterEditorGuidePath(TConstArrayView<FVector2D> InPoints, EOdysseyPainterEditorGuidePathClosure InClosure)
    : mPoints(InPoints)
    , mClosure(InClosure)
{
    check(!mPoints.IsEmpty());
    // Copy the first point before adding it: Add may reallocate the array the reference points into.
    if (mClosure == EOdysseyPainterEditorGuidePathClosure::Closed)
    {
        const FVector2D FirstPoint = mPoints[0];
        mPoints.Add(FirstPoint);
    }

    mDistances.Reserve(mPoints.Num());
    mDistances.Add(0.0);
    for (int32 Index = 1; Index < mPoints.Num(); ++Index)
        mDistances.Add(mDistances.Last() + FVector2D::Distance(mPoints[Index - 1], mPoints[Index]));
}

double FOdysseyPainterEditorGuidePath::GetLength() const
{
    return mDistances.Last();
}

double FOdysseyPainterEditorGuidePath::FindClosestDistance(const FVector2D& InPosition, double& OutSquaredDistance) const
{
    double ClosestDistance = 0.0;
    OutSquaredDistance = FVector2D::DistSquared(InPosition, mPoints[0]);
    for (int32 Index = 0; Index + 1 < mPoints.Num(); ++Index)
    {
        const FVector2D SegmentStart = mPoints[Index];
        const FVector2D Segment = mPoints[Index + 1] - SegmentStart;
        const double SegmentSquaredLength = Segment.SizeSquared();
        double Alpha = 0.0;
        if (SegmentSquaredLength > UE_SMALL_NUMBER)
            Alpha = FMath::Clamp(FVector2D::DotProduct(InPosition - SegmentStart, Segment) / SegmentSquaredLength, 0.0, 1.0);

        const double SquaredDistance = FVector2D::DistSquared(InPosition, SegmentStart + Segment * Alpha);
        if (SquaredDistance < OutSquaredDistance)
        {
            OutSquaredDistance = SquaredDistance;
            ClosestDistance = FMath::Lerp(mDistances[Index], mDistances[Index + 1], Alpha);
        }
    }
    return ClosestDistance;
}

FVector2D FOdysseyPainterEditorGuidePath::GetPositionAt(double InDistance) const
{
    if (mPoints.Num() == 1)
        return mPoints[0];

    const double Distance = WrapDistance(InDistance);
    const int32 SegmentIndex = FindSegmentIndex(Distance);
    const double SegmentLength = mDistances[SegmentIndex + 1] - mDistances[SegmentIndex];
    double Alpha = 0.0;
    if (SegmentLength > UE_SMALL_NUMBER)
        Alpha = (Distance - mDistances[SegmentIndex]) / SegmentLength;
    return FMath::Lerp(mPoints[SegmentIndex], mPoints[SegmentIndex + 1], Alpha);
}

FVector2D FOdysseyPainterEditorGuidePath::GetDirectionAt(double InDistance) const
{
    if (mPoints.Num() == 1)
        return FVector2D::ZeroVector;

    const int32 SegmentIndex = FindSegmentIndex(WrapDistance(InDistance));
    return (mPoints[SegmentIndex + 1] - mPoints[SegmentIndex]).GetSafeNormal();
}

double FOdysseyPainterEditorGuidePath::Walk(double InFromDistance, double InToDistance, TArray<FOdysseyPainterEditorGuidePathStep>& OutSteps) const
{
    const double Length = GetLength();
    const double From = WrapDistance(InFromDistance);
    const double To = WrapDistance(InToDistance);
    double Delta = To - From;
    if (mClosure == EOdysseyPainterEditorGuidePathClosure::Closed)
    {
        // Take the shorter way round.
        if (Delta > Length * 0.5)
            Delta -= Length;
        else if (Delta < -Length * 0.5)
            Delta += Length;
    }
    const double Total = FMath::Abs(Delta);

    // The last vertex of a closed path repeats the first one: a walk that wraps skips it.
    const int32 LastIndex = mPoints.Num() - 1;
    if (Delta > 0.0)
    {
        int32 Index = Algo::UpperBound(mDistances, From);
        double Offset = 0.0;
        while (true)
        {
            if (Index > LastIndex)
            {
                if (mClosure == EOdysseyPainterEditorGuidePathClosure::Open)
                    break;
                Index = 1;
                Offset += Length;
            }

            const double Travelled = mDistances[Index] + Offset - From;
            if (Travelled >= Total)
                break;
            OutSteps.Add({ Travelled, mPoints[Index] });
            ++Index;
        }
    }
    else if (Delta < 0.0)
    {
        int32 Index = Algo::LowerBound(mDistances, From) - 1;
        double Offset = 0.0;
        while (true)
        {
            if (Index < 0)
            {
                if (mClosure == EOdysseyPainterEditorGuidePathClosure::Open)
                    break;
                Index = LastIndex - 1;
                Offset -= Length;
            }

            const double Travelled = From - (mDistances[Index] + Offset);
            if (Travelled >= Total)
                break;
            OutSteps.Add({ Travelled, mPoints[Index] });
            --Index;
        }
    }

    OutSteps.Add({ Total, GetPositionAt(To) });
    return Total;
}

double FOdysseyPainterEditorGuidePath::WrapDistance(double InDistance) const
{
    const double Length = GetLength();
    if (mClosure == EOdysseyPainterEditorGuidePathClosure::Open || Length <= UE_SMALL_NUMBER)
        return FMath::Clamp(InDistance, 0.0, Length);

    const double Wrapped = FMath::Fmod(InDistance, Length);
    return Wrapped < 0.0 ? Wrapped + Length : Wrapped;
}

int32 FOdysseyPainterEditorGuidePath::FindSegmentIndex(double InWrappedDistance) const
{
    // Segment whose start is the last vertex at or before the distance.
    return FMath::Clamp(Algo::UpperBound(mDistances, InWrappedDistance) - 1, 0, mPoints.Num() - 2);
}
