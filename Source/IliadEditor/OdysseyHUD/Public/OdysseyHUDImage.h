// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Containers/StaticArray.h"
#include "OdysseyHUDElement.h"

class UTexture;

/////////////////////////////////////////////////////
// FOdysseyHUDImage
/** Draws a texture stretched over a quad, such as a rotated and scaled rectangle. */
class ODYSSEYHUD_API FOdysseyHUDImage : public FOdysseyHUDElement
{
public:
    /** Draws the texture over the quad as two triangles. Draws nothing without texture or at zero opacity. */
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams) override;

public:
    /** Sets the texture to draw. Nothing is drawn without texture. */
    void SetTexture(UTexture* iTexture);
    /** Sets the quad corners, in the element's reference: top left, top right, bottom right, bottom left of the texture. */
    void SetCorners(const TStaticArray<FVector2D, 4>& iCorners);
    /** Sets the opacity of the image, clamped to [0, 1]. */
    void SetOpacity(float iOpacity);

protected:
    // FGCObject implementation
    /** Keeps the drawn texture referenced. */
    virtual void AddReferencedObjects(FReferenceCollector& Collector) override;

private:
    /** Texture drawn over the quad. */
    TObjectPtr<UTexture> mTexture;
    /** Quad corners in the element's reference, in the order given to SetCorners. */
    TStaticArray<FVector2D, 4> mCorners = TStaticArray<FVector2D, 4>(InPlace, FVector2D::ZeroVector);
    /** Opacity of the image in [0, 1]. */
    float mOpacity = 1.f;
};
