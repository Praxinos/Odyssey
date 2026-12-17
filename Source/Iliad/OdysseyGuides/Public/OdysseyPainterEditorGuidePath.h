// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** Whether a guide path joins its last point back to its first. */
enum class EOdysseyPainterEditorGuidePathClosure : uint8
{
    /** The path ends at its last point. */
    Open,
    /** The path joins its last point back to its first. */
    Closed
};

/** A point reached while walking along a guide path. */
struct FOdysseyPainterEditorGuidePathStep
{
    /** Length walked from the start of the walk, from 0 to the walk's total length. */
    double Travelled = 0.0;
    /** Position in texture pixels. */
    FVector2D Position = FVector2D::ZeroVector;
};

/**
 * A polyline in texture pixels that strokes can follow, located by distance along it.
 * On a closed path, distances wrap around the path's length.
 */
class ODYSSEYGUIDES_API FOdysseyPainterEditorGuidePath
{
public:
    /** InPoints needs at least one point; a closed path joins its last point back to its first. */
    FOdysseyPainterEditorGuidePath(TConstArrayView<FVector2D> InPoints, EOdysseyPainterEditorGuidePathClosure InClosure);

    /** Total length in pixels, including the closing segment of a closed path. */
    double GetLength() const;

    /** Returns the distance along the path of its point closest to InPosition, and the squared distance to that point. */
    double FindClosestDistance(const FVector2D& InPosition, double& OutSquaredDistance) const;

    /** Returns the position at InDistance along the path: clamped to the ends on an open path, wrapped on a closed one. */
    FVector2D GetPositionAt(double InDistance) const;

    /** Returns the unit direction of the path at InDistance, or zero where the path has no length. */
    FVector2D GetDirectionAt(double InDistance) const;

    /**
     * Walks from InFromDistance to InToDistance, and appends every vertex passed then the end position to OutSteps.
     * On a closed path, the walk takes the shorter way round. Returns the length walked.
     */
    double Walk(double InFromDistance, double InToDistance, TArray<FOdysseyPainterEditorGuidePathStep>& OutSteps) const;

private:
    /** Returns InDistance clamped to [0, length] on an open path, wrapped into [0, length) on a closed one. */
    double WrapDistance(double InDistance) const;
    /** Returns the segment holding InWrappedDistance, a distance already wrapped or clamped to the path. */
    int32 FindSegmentIndex(double InWrappedDistance) const;

private:
    /** Path vertices; a closed path repeats its first point at the end, so segment i always joins points i and i + 1. */
    TArray<FVector2D> mPoints;
    /** Distance along the path of each vertex, from 0 to the path's length. */
    TArray<double> mDistances;
    /** Whether the path joins its last point back to its first. */
    EOdysseyPainterEditorGuidePathClosure mClosure;
};
