// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyHUDLine.h"

#include "Shapes/OdysseyPainterEditorLineGuide.h"

/**
 * HUD line of a line guide: either the segment between the guide points, or the line through them,
 * cut at the edges of the visible viewport area.
 */
class FOdysseyPainterEditorLineGuideShape : public FOdysseyHUDLine
{
public:
    /** Creates a shape with both guide points at the origin. */
    FOdysseyPainterEditorLineGuideShape();

    /** Sets the guide points, in texture pixels. */
    void SetGuidePoints(const FVector2D& InStart, const FVector2D& InEnd);
    /** Sets whether the segment or the whole line through the guide points is drawn. */
    void SetDisplayMode(EOdysseyPainterEditorLineGuideDisplayMode InDisplayMode);
    /** Draws the segment, or the part of the line that crosses the viewport. */
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& InParams) override;

private:
    /** Fills the bounds of the viewport area, in texture pixels. Returns false if the HUD cannot map the viewport to the texture. */
    static bool GetVisibleTextureBounds(const FOdysseyHUDElement::FDrawHUDParams& InParams, FVector2D& OutMin, FVector2D& OutMax);

    /** First guide point, in texture pixels. */
    FVector2D GuideStart = FVector2D::ZeroVector;
    /** Second guide point, in texture pixels. */
    FVector2D GuideEnd = FVector2D::ZeroVector;
    /** Whether the segment or the whole line through the guide points is drawn. */
    EOdysseyPainterEditorLineGuideDisplayMode DisplayMode = EOdysseyPainterEditorLineGuideDisplayMode::Segment;
};
