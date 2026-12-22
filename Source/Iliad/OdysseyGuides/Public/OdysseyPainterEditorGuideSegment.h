// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

/** A straight piece of a guide drawn in the viewport, in texture pixels. */
struct ODYSSEYGUIDES_API FOdysseyPainterEditorGuideSegment
{
    /**
     * Clips the line InPoint + InDirection * T, for T >= InMinT, to the texture rectangle.
     * Pass a very negative InMinT for an infinite line, 0 for a ray from InPoint.
     * Returns false if no part of it lies on the texture.
     */
    static bool ClipToTexture(const FVector2D& InPoint, const FVector2D& InDirection, double InMinT, const FVector2D& InTextureSize, FOdysseyPainterEditorGuideSegment& OutSegment);

    /**
     * Clips the line InPoint + InDirection * T, for T >= InMinT, to the rectangle from InRectMin to InRectMax.
     * Returns false if no part of it lies in the rectangle.
     */
    static bool ClipToRect(const FVector2D& InPoint, const FVector2D& InDirection, double InMinT, const FVector2D& InRectMin, const FVector2D& InRectMax, FOdysseyPainterEditorGuideSegment& OutSegment);

    /** Start point in texture pixels. */
    FVector2D Start;
    /** End point in texture pixels. */
    FVector2D End;
};
