// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Input/OdysseyPoint.h"
#include "OdysseyPainterEditorGuidePath.h"
#include "OdysseyPainterEditorGuideSnapping.h"

class FOdysseyPainterEditor;
class FOdysseyPainterEditorGuideSnapper;

/**
 * Applies the editor's guide snapping to a drawing tool's strokes, one stroke at a time.
 * Each stroke snaps to the visible guide closest to its first point, and stays on it until the stroke ends.
 */
class FOdysseyPainterEditorStrokeSnapping
{
public:
    FOdysseyPainterEditorStrokeSnapping();
    ~FOdysseyPainterEditorStrokeSnapping();

    /** Starts a stroke with the editor's snapping mode and its visible guides at the displayed frame. Drops any stroke in progress. */
    void Begin(const FOdysseyPainterEditor& InEditor);
    /** Appends InPoints to OutPoints: snapped while a snapped stroke is in progress, unchanged otherwise. */
    void Apply(TConstArrayView<FOdysseyPoint> InPoints, TArray<FOdysseyPoint>& OutPoints);
    /** Ends the stroke. Points are left unchanged until the next Begin. */
    void End();

private:
    /** Creates the snapper of the stroke starting at InFirstPoint, which follows the guide path closest to it. */
    TUniquePtr<FOdysseyPainterEditorGuideSnapper> CreateSnapper(const FOdysseyPoint& InFirstPoint) const;

private:
    EOdysseyPainterEditorGuideSnapping mMode = EOdysseyPainterEditorGuideSnapping::Off;
    /** Paths of the visible guides, taken when the stroke begins. */
    TArray<FOdysseyPainterEditorGuidePath> mPaths;
    /** Snapper of the stroke in progress, created at its first point. */
    TUniquePtr<FOdysseyPainterEditorGuideSnapper> mSnapper;
};
