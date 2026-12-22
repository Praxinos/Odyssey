// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Templates/SharedPointer.h"

#include "OdysseyHUDElement.h"

class FOdysseyHUDLineSet;

/**
 * Draws the viewport overlay chosen in the painter editor settings over the texture, one pixel thick whatever the zoom,
 * with the overlay color and opacity of the settings.
 */
class FOdysseyPainterEditorViewportOverlay : public FOdysseyHUDElement
{
public:
    /** Creates the overlay with its line set as only child. */
    FOdysseyPainterEditorViewportOverlay();

protected:
    /** Updates the lines from the settings and draws the field numbers of the animator field. */
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& Params) override;

private:
    /** Draws the animator field numbers, in the overlay color, in the corner of the grid cell each one belongs to. */
    static void DrawAnimatorFieldLabels(const FOdysseyHUDElement::FDrawHUDParams& Params, const FVector2D& TextureSize, const FLinearColor& Color);

    /** Size of the animator field numbers, in points. */
    static constexpr int32 LabelFontSize = 9;

    /** Gap between an animator field number and the grid lines of its corner, in screen pixels. */
    static constexpr double LabelMargin = 2.0;

    /** Lines of the current overlay, empty when the overlay is off. */
    TSharedRef<FOdysseyHUDLineSet> Lines;
};
