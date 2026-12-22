// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Input/OdysseyPoint.h"
#include "OdysseyPainterEditorGuidePath.h"
#include "OdysseyPainterEditorPathSnapper.h"

class FOdysseyPainterEditor;
class UOdysseyPainterEditorGuide;

/**
 * Applies the editor's guide snapping to a drawing tool's strokes, one stroke at a time.
 * A stroke starting within the snapping distance of a guide in Absolute snapping follows the closest one at once.
 * Otherwise, once the stroke leaves the dead zone around its first point, it follows the Relative snapping path
 * closest to its direction; the points received meanwhile are held back, then snapped.
 * The stroke keeps its path until it ends. Distances come from the editor settings in screen pixels.
 */
class FOdysseyPainterEditorStrokeSnapping
{
public:
    /** Starts a stroke with the editor's visible snapping guides at the displayed frame, if snapping is enabled. Drops any stroke in progress. */
    void Begin(const FOdysseyPainterEditor& InEditor);
    /** Appends to OutPoints the points of InPoints that are no longer held back: snapped once a path is followed, unchanged without one. */
    void Apply(TConstArrayView<FOdysseyPoint> InPoints, TArray<FOdysseyPoint>& OutPoints);
    /** Appends the points still held back, unchanged: the stroke ended before leaving the dead zone. */
    void Flush(TArray<FOdysseyPoint>& OutPoints);
    /** Ends the stroke. Points are left unchanged until the next Begin. */
    void End();

private:
    /** Stage of a stroke regarding the path it follows. */
    enum class EStrokeState : uint8
    {
        /** Points pass unchanged. */
        Free,
        /** Points are held back until the path to follow is chosen. */
        Choosing,
        /** Points are snapped to the chosen path. */
        Following
    };

    /** Chooses the path to follow from the held points once they allow it, or frees the stroke if none fits. */
    void ChoosePath();
    /** Returns the closest Absolute snapping path within the snapping distance of InStart, or null. */
    const FOdysseyPainterEditorGuidePath* FindAbsolutePath(const FVector2D& InStart) const;
    /** Returns the Relative snapping path through InStart whose direction is closest to InDirection, if any. */
    TOptional<FOdysseyPainterEditorGuidePath> FindRelativePath(const FVector2D& InStart, const FVector2D& InDirection) const;
    /** Makes the stroke follow InPath from now on. */
    void Follow(const FOdysseyPainterEditorGuidePath& InPath);
    /** Appends InPoint to OutPoints, snapped while a path is followed. */
    void AddPoint(const FOdysseyPoint& InPoint, TArray<FOdysseyPoint>& OutPoints);
    /** Appends the held points to OutPoints through AddPoint, then clears them. */
    void ReleaseHeldPoints(TArray<FOdysseyPoint>& OutPoints);
    /** Screen pixels per texture pixel in the editor's viewport, or zero without a viewport. */
    static double GetViewportZoom(const FOdysseyPainterEditor& InEditor);

private:
    /** Stage of the stroke in progress, Free outside a stroke. */
    EStrokeState mState = EStrokeState::Free;
    /** Frame whose guide shapes the stroke snaps to, INDEX_NONE when no snapping stroke is in progress. */
    int32 mFrame = INDEX_NONE;
    /** Size of the edited texture when the stroke began, in pixels. */
    FVector2D mTextureSize = FVector2D::ZeroVector;
    /** Snapping distance and dead zone in texture pixels, converted from screen pixels with the zoom when the stroke begins. */
    double mSnappingDistance = 0.0;
    /** Distance the stroke must travel from its first point before a Relative snapping path is chosen, in texture pixels. */
    double mDeadZone = 0.0;
    /** Paths of the visible guides in Absolute snapping. */
    TArray<FOdysseyPainterEditorGuidePath> mAbsolutePaths;
    /** Visible guides in Relative snapping: their paths depend on the stroke's first point. Guides are not deleted during a stroke. */
    TArray<const UOdysseyPainterEditorGuide*> mRelativeGuides;
    /** Points received while choosing the path. */
    TArray<FOdysseyPoint> mHeldPoints;
    /** Snapper of the followed path, set while Following. */
    TOptional<FOdysseyPainterEditorPathSnapper> mSnapper;
};
