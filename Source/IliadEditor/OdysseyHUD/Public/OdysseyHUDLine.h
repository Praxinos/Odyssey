// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"

#include "OdysseyHUDElement.h"

/////////////////////////////////////////////////////
// FOdysseyHUDLine
class ODYSSEYHUD_API FOdysseyHUDLine : public FOdysseyHUDElement
{
public:
    // Destructor
    virtual ~FOdysseyHUDLine();

    //Constructor
    FOdysseyHUDLine(const FVector2D& iStartPoint, const FVector2D& iEndPoint);

public:
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams) override;

public:
    void SetStartPoint(const FVector2D& iPoint);
    void SetEndPoint(const FVector2D& iPoint);
    const FVector2D& GetStartPoint() const;
    const FVector2D& GetEndPoint() const;
    /** Sets the line color. */
    void SetColor(const FLinearColor& iColor);
    /** Returns the line color. */
    const FLinearColor& GetColor() const;
    /** Sets the opacity, multiplied into the color alpha, clamped to [0, 1]. */
    void SetOpacity(float iOpacity);
    /** Returns the opacity in [0, 1]. */
    float GetOpacity() const;
    /** Sets the line thickness, clamped to zero or more. */
    void SetThickness(float iThickness);
    /** Returns the line thickness. */
    float GetThickness() const;

private:
    FVector2D mStartPoint;
    FVector2D mEndPoint;
    /** Line color. */
    FLinearColor mColor = FLinearColor::Black;
    /** Opacity in [0, 1], multiplied into the color alpha when drawing. */
    float mOpacity = 1.f;
    /** Line thickness. */
    float mThickness = 1.f;
};
