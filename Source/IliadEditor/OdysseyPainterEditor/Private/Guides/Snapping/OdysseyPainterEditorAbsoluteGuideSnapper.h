// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuideSnapper.h"
#include "OdysseyPainterEditorGuidePath.h"

/**
 * Keeps a stroke exactly on one guide path: each point moves to the closest position on the path,
 * and the stroke runs along the path between consecutive points, so it follows curves however fast the user draws.
 * Works for any guide type, since it only needs the guide's paths.
 */
class FOdysseyPainterEditorAbsoluteGuideSnapper : public FOdysseyPainterEditorGuideSnapper
{
public:
    explicit FOdysseyPainterEditorAbsoluteGuideSnapper(const FOdysseyPainterEditorGuidePath& InPath);

    //FOdysseyPainterEditorGuideSnapper overrides
    virtual void SnapTo(const FOdysseyPoint& InPoint, TArray<FOdysseyPoint>& OutPoints) override;

private:
    FOdysseyPainterEditorGuidePath mPath;
    /** Previous input point, unset before the stroke's first point. */
    TOptional<FOdysseyPoint> mPreviousPoint;
    /** Distance along the path of the previous point. */
    double mPreviousDistance = 0.0;
};
