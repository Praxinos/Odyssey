// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuideVisualizer.h"

/** Shows a perspective guide as HUD rays and lines, with one handle per vanishing point used, in order. */
class FOdysseyPainterEditorPerspectiveGuideVisualizer : public FOdysseyPainterEditorGuideVisualizer
{
public:
    virtual TSharedRef<FOdysseyHUDElement> CreateShape() const override;
    virtual void UpdateShape(FOdysseyHUDElement& InOutShape, const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InVisibleBounds) const override;
    virtual void GetHandlePositions(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutPositions) const override;
    /** Moves the vanishing point without clamping it to the texture, as vanishing points often lie outside the frame. */
    virtual void SetHandlePosition(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, int32 InHandleIndex, const FVector2D& InPosition, const FVector2D& InTextureSize) const override;
};
