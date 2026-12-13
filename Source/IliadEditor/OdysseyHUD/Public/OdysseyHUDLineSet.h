// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyHUDElement.h"

/////////////////////////////////////////////////////
// FOdysseyHUDLineSet
// Draws a set of lines, or a cross at each of a set of marks. Crosses keep the same size on screen at any zoom level.
class ODYSSEYHUD_API FOdysseyHUDLineSet : public FOdysseyHUDElement
{
public:
    /** A line to draw, in the element's reference. */
    struct FLine
    {
        FVector2D mStart;
        FVector2D mEnd;
    };

public:
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams) override;

public:
    /** Draws iLines, and no marks. */
    void SetLines(TArray<FLine>&& iLines);
    /** Draws a cross at each of iMarks, with arms along iAxisX and iAxisY, and no lines. */
    void SetMarks(TArray<FVector2D>&& iMarks, const FVector2D& iAxisX, const FVector2D& iAxisY);
    void SetColor(const FLinearColor& iColor);
    void SetOpacity(float iOpacity);
    void SetThickness(float iThickness);

private:
    /** Length in screen pixels of each arm of a mark's cross. */
    static constexpr double MarkArmLength = 5.0;

    TArray<FLine> mLines;
    TArray<FVector2D> mMarks;
    FVector2D mMarkAxisX = FVector2D(1.0, 0.0);
    FVector2D mMarkAxisY = FVector2D(0.0, 1.0);
    FLinearColor mColor = FLinearColor::Black;
    float mOpacity = 1.f;
    float mThickness = 1.f;
};
