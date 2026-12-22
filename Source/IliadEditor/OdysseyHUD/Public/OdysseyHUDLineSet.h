// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyHUDElement.h"

/////////////////////////////////////////////////////
// FOdysseyHUDLineSet
/** Draws a set of lines, or a cross at each of a set of marks. Crosses keep the same size on screen at any zoom level. */
class ODYSSEYHUD_API FOdysseyHUDLineSet : public FOdysseyHUDElement
{
public:
    /** A line to draw, in the element's reference. */
    struct FLine
    {
        /** Start point of the line. */
        FVector2D mStart;
        /** End point of the line. */
        FVector2D mEnd;
    };

public:
    /** Draws the lines, then the marks, with the line customization of iParams or of the element. */
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams) override;

public:
    /** Draws iLines, and no marks. */
    void SetLines(TArray<FLine>&& iLines);
    /** Draws a cross at each of iMarks, with arms along iAxisX and iAxisY, and no lines. */
    void SetMarks(TArray<FVector2D>&& iMarks, const FVector2D& iAxisX, const FVector2D& iAxisY);
    /** Sets the color of lines and marks. */
    void SetColor(const FLinearColor& iColor);
    /** Sets the opacity, multiplied into the color alpha, clamped to [0, 1]. */
    void SetOpacity(float iOpacity);
    /** Sets the thickness of lines and marks, clamped to zero or more. */
    void SetThickness(float iThickness);

private:
    /** Length in screen pixels of each arm of a mark's cross. */
    static constexpr double MarkArmLength = 5.0;

    /** Lines to draw. Empty while marks are set. */
    TArray<FLine> mLines;
    /** Positions of the mark crosses, in the element's reference. Empty while lines are set. */
    TArray<FVector2D> mMarks;
    /** Direction of the first arm of each mark cross. */
    FVector2D mMarkAxisX = FVector2D(1.0, 0.0);
    /** Direction of the second arm of each mark cross. */
    FVector2D mMarkAxisY = FVector2D(0.0, 1.0);
    /** Color of lines and marks. */
    FLinearColor mColor = FLinearColor::Black;
    /** Opacity in [0, 1], multiplied into the color alpha when drawing. */
    float mOpacity = 1.f;
    /** Thickness of lines and marks. */
    float mThickness = 1.f;
};
