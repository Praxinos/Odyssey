// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Input/OdysseyPoint.h"

/**
 * Constrains the points of one stroke to a guide. A snapper serves a single stroke, and keeps
 * what the stroke's earlier points decided, such as the guide followed or the direction taken.
 * Absolute snapping follows the guide's own shape; relative snapping, per guide type, follows a
 * shape derived from the guide, such as a parallel to a line guide.
 */
class FOdysseyPainterEditorGuideSnapper
{
public:
    virtual ~FOdysseyPainterEditorGuideSnapper() = default;

    /**
     * Appends to OutPoints the constrained points leading to InPoint: one point for the stroke's first point,
     * then the points followed since the previous one. Pressure and the other attributes are interpolated along them.
     */
    virtual void SnapTo(const FOdysseyPoint& InPoint, TArray<FOdysseyPoint>& OutPoints) = 0;
};
