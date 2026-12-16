// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Containers/StaticArray.h"
#include "OdysseyHUDElement.h"

class UTexture;

/////////////////////////////////////////////////////
// FOdysseyHUDImage
// Draws a texture stretched over a quad, such as a rotated and scaled rectangle.
class ODYSSEYHUD_API FOdysseyHUDImage : public FOdysseyHUDElement
{
public:
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams) override;

public:
    /** Sets the texture to draw. Nothing is drawn without texture. */
    void SetTexture(UTexture* iTexture);
    /** Sets the quad corners, in the element's reference: top left, top right, bottom right, bottom left of the texture. */
    void SetCorners(const TStaticArray<FVector2D, 4>& iCorners);
    void SetOpacity(float iOpacity);

protected:
    // FGCObject implementation
    virtual void AddReferencedObjects(FReferenceCollector& Collector) override;

private:
    TObjectPtr<UTexture> mTexture;
    TStaticArray<FVector2D, 4> mCorners = TStaticArray<FVector2D, 4>(InPlace, FVector2D::ZeroVector);
    float mOpacity = 1.f;
};
