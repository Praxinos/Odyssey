// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "OdysseyPainterEditorGuide.h"

class FOdysseyHUDElement;

/**
 * Shows and edits one guide type in the painter editor viewport: its HUD shape and its handles.
 * Positions given to and returned by a visualizer are in texture pixels.
 */
class FOdysseyPainterEditorGuideVisualizer
{
public:
    /** Virtual so that visualizers are deleted through the base class. */
    virtual ~FOdysseyPainterEditorGuideVisualizer() = default;

    /** Returns the visualizer for the given guide type, or nullptr if the type has none. */
    static const FOdysseyPainterEditorGuideVisualizer* Find(EOdysseyPainterEditorGuideType InType);

    /** Creates the HUD element that draws a guide of this type. */
    virtual TSharedRef<FOdysseyHUDElement> CreateShape() const = 0;

    /**
     * Updates a shape created by CreateShape so it matches the guide at InFrame.
     * InVisibleBounds encloses the viewport area, in texture pixels: infinite lines are cut at its edges.
     */
    virtual void UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const = 0;

    /** Fills the positions of the guide's handles at InFrame, in handle index order. */
    virtual void GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const = 0;

    /**
     * Moves the handle at InHandleIndex to InPosition and updates the guide at InFrame accordingly.
     * If the guide has keys, this edits the key at InFrame, created if missing.
     */
    virtual void SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const = 0;

    /**
     * Fills the closed outline drawn around the guide while it is edited.
     * With an outline, dragging inside it moves the guide and dragging outside rotates it.
     * The base fills nothing: the guide is edited through its handles only.
     */
    virtual void GetEditOutline(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutOutline) const;

    /** Moves the guide at InFrame by InDelta. Only called for guides with an edit outline; the base does nothing. */
    virtual void Translate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InDelta, const FVector2D& InTextureSize) const;

    /** Rotates the guide at InFrame around its center by the angle from InFrom to InTo. Only called for guides with an edit outline; the base does nothing. */
    virtual void Rotate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InFrom, const FVector2D& InTo, const FVector2D& InTextureSize) const;

    /**
     * Whether the guide's Opacity and Thickness style its strokes, and so its edit handles and outline too.
     * The base returns true; a guide that uses them for something else draws its edit HUD opaque, one pixel thick.
     */
    virtual bool UsesStrokeStyle() const { return true; }
};
