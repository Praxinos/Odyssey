// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Input/OdysseyPoint.h"
#include "OdysseyPainterEditorGuidePath.h"

/**
 * Keeps one stroke exactly on a guide path: each point moves to the closest position on the path,
 * and the stroke runs along the path between consecutive points, so it follows curves however fast the user draws.
 * The path is the guide's own shape in Absolute snapping, or a shape derived from the guide in Relative snapping.
 */
class FOdysseyPainterEditorPathSnapper
{
public:
    /** Starts a stroke snapped to a copy of InPath. */
    explicit FOdysseyPainterEditorPathSnapper(const FOdysseyPainterEditorGuidePath& InPath);

    /**
     * Appends to OutPoints the snapped points leading to InPoint: one point for the stroke's first point,
     * then the points followed since the previous one. Pressure and the other attributes are interpolated along them.
     */
    void SnapTo(const FOdysseyPoint& InPoint, TArray<FOdysseyPoint>& OutPoints);

private:
    /** Path the stroke follows. */
    FOdysseyPainterEditorGuidePath mPath;
    /** Previous input point, unset before the stroke's first point. */
    TOptional<FOdysseyPoint> mPreviousPoint;
    /** Distance along the path of the previous point. */
    double mPreviousDistance = 0.0;
};
