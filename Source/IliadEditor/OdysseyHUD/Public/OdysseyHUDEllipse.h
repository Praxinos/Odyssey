// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "OdysseyHUDElement.h"

/////////////////////////////////////////////////////
// FOdysseyHUDEllipse
/**
 * The outline is sampled in floating point, with a segment count adapted to its on-screen size,
 * so it stays smooth at any zoom level.
 */
class ODYSSEYHUD_API FOdysseyHUDEllipse : public FOdysseyHUDElement
{
public:
    // Destructor
    virtual ~FOdysseyHUDEllipse();

    //Constructor
    /** Creates an ellipse from its center and its radius along each of its axes, in the element's reference. */
    FOdysseyHUDEllipse(const FVector2D& iCenter, const FVector2D& iRadius);

public:
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams) override;

public:
    void SetCenter(const FVector2D& iCenter);
    /** Sets the radius along each axis, in the element's reference. Nothing is drawn when both are zero or negative. */
    void SetRadius(const FVector2D& iRadius);
    /** Sets the rotation of the ellipse axes around the center, in degrees. */
    void SetRotation(float iRotationDegrees);
    /** Returns the rotation of the ellipse axes, in degrees. */
    float GetRotation() const;
    /** Sets the outline color. */
    void SetColor(const FLinearColor& iColor);
    /** Returns the outline color. */
    const FLinearColor& GetColor() const;
    /** Sets the opacity, multiplied into the color alpha, clamped to [0, 1]. */
    void SetOpacity(float iOpacity);
    /** Returns the opacity in [0, 1]. */
    float GetOpacity() const;
    /** Sets the outline thickness, clamped to zero or more. */
    void SetThickness(float iThickness);
    /** Returns the outline thickness. */
    float GetThickness() const;

    const FVector2D& GetCenter() const;
    /** Returns the radius along each axis. */
    const FVector2D& GetRadius() const;

private:
    FVector2D mCenter;
    /** Radius along the ellipse X and Y axes, in the element's reference. */
    FVector2D mRadius;
    /** Rotation of the ellipse axes, in degrees. */
    float mRotationDegrees = 0.f;
    /** Outline color. */
    FLinearColor mColor = FLinearColor::Black;
    /** Opacity in [0, 1], multiplied into the color alpha when drawing. */
    float mOpacity = 1.f;
    /** Outline thickness. */
    float mThickness = 1.f;
};
