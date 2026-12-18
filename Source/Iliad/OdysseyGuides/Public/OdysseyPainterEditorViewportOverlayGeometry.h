// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#include "OdysseyPainterEditorGuideSegment.h"

/**
 * Lines and labels of the viewport overlays drawn over the texture, in texture pixels: a field chart, safe areas and
 * a 12-field animator grid. Unlike guides, overlays are not edited and strokes do not snap to them.
 */
struct ODYSSEYGUIDES_API FOdysseyPainterEditorViewportOverlayGeometry
{
    /** A number written on an overlay. */
    struct FLabel
    {
        /** Field corner the text sits next to, a grid crossing, in texture pixels. */
        FVector2D Corner;
        /** Diagonal pointing from Corner into the grid cell holding the text, toward the texture center: each axis is -1 or 1. */
        FVector2D Inward;
        /** Number written. */
        int32 Number = 0;
    };

    /**
     * Appends a horizontal and a vertical line crossing at the texture center, both graduated every FieldChartTickCount-th
     * of the smaller texture side, with ticks alternately long and short.
     */
    static void GetFieldChartSegments(const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments);
    /** Appends the action safe and title safe rectangles, centered on the texture and scaled by ActionSafeScale and TitleSafeScale. */
    static void GetSafeAreaSegments(const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments);
    /**
     * Appends the grid of the 12-field chart: from the center, each quarter of the texture is split into AnimatorFieldCount
     * cells across and as many down, so cells share the texture's aspect ratio. Also appends a circle around the center,
     * half the smaller cell side in radius.
     */
    static void GetAnimatorFieldSegments(const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments);
    /**
     * Appends the field numbers of the 12-field chart, from 1 to 12, at the four corners of each field, on the texture
     * diagonals. Field N spans N twelfths of the texture, so its corners are grid crossings.
     */
    static void GetAnimatorFieldLabels(const FVector2D& InTextureSize, TArray<FLabel>& OutLabels);

    /** Number of field chart graduations along the smaller texture side. */
    static constexpr int32 FieldChartTickCount = 24;
    /** Size of the action safe rectangle relative to the texture. */
    static constexpr double ActionSafeScale = 0.9;
    /** Size of the title safe rectangle relative to the texture. */
    static constexpr double TitleSafeScale = 0.8;
    /** Number of fields across the texture width in the animator field chart. */
    static constexpr int32 AnimatorFieldCount = 12;
    /** Number of straight segments drawing the animator field's center circle. */
    static constexpr int32 CenterCircleSegmentCount = 32;

private:
    /** Appends the four sides of the rectangle centered on the texture and scaled by InScale. */
    static void AddCenteredRectangle(const FVector2D& InTextureSize, double InScale, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments);
};
