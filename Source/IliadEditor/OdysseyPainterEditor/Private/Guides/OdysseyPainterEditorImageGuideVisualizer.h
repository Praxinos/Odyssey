// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuideVisualizer.h"

/**
 * Shows an image guide as a textured quad. While edited, a rectangle outlines it: dragging inside moves it,
 * dragging outside rotates it, and its four corner handles scale it around its center.
 */
class FOdysseyPainterEditorImageGuideVisualizer : public FOdysseyPainterEditorGuideVisualizer
{
public:
    virtual TSharedRef<FOdysseyHUDElement> CreateShape() const override;
    virtual void UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const override;
    virtual void GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const override;
    /** Whatever the corner, scales the image uniformly around its center so that the corner lies under InPosition. */
    virtual void SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const override;
    virtual void GetEditOutline(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutOutline) const override;
    /** Moves the image center without clamping it to the texture, so that the image can lie partly outside. */
    virtual void Translate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InDelta, const FVector2D& InTextureSize) const override;
    /** Adds the shortest turn from InFrom to InTo to the angle, kept continuous rather than wrapped so that keys interpolate the way the user turned. */
    virtual void Rotate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InFrom, const FVector2D& InTo, const FVector2D& InTextureSize) const override;
    /** False: Opacity only fades the image, and nothing draws a stroke of Thickness. */
    virtual bool UsesStrokeStyle() const override { return false; }
};
