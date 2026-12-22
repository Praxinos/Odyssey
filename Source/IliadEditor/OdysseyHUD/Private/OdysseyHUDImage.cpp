// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyHUDImage.h"

#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Texture.h"
#include "TextureResource.h"

void
FOdysseyHUDImage::DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams)
{
    FOdysseyHUDElement::DrawHUD(iParams);

    const FTexture* resource = mTexture ? mTexture->GetResource() : nullptr;
    if (!resource || mOpacity <= 0.f)
        return;

    TStaticArray<FVector2D, 4> corners = mCorners;
    if (GetReference() == EOdysseyHUDReference::Texture)
    {
        for (FVector2D& corner : corners)
            corner = iParams.mTextureToHUD.Execute(corner);
    }

    // Two triangles cover the quad, so any rotation or scale maps the texture exactly.
    const FLinearColor color(1.f, 1.f, 1.f, mOpacity);
    FCanvasTriangleItem firstTriangle(corners[0], corners[1], corners[2], FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), resource);
    firstTriangle.BlendMode = SE_BLEND_Translucent;
    firstTriangle.SetColor(color);
    iParams.mCanvas->DrawItem(firstTriangle);

    FCanvasTriangleItem secondTriangle(corners[0], corners[2], corners[3], FVector2D(0.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0), resource);
    secondTriangle.BlendMode = SE_BLEND_Translucent;
    secondTriangle.SetColor(color);
    iParams.mCanvas->DrawItem(secondTriangle);
}

void
FOdysseyHUDImage::SetTexture(UTexture* iTexture)
{
    mTexture = iTexture;
}

void
FOdysseyHUDImage::SetCorners(const TStaticArray<FVector2D, 4>& iCorners)
{
    mCorners = iCorners;
}

void
FOdysseyHUDImage::SetOpacity(float iOpacity)
{
    mOpacity = FMath::Clamp(iOpacity, 0.f, 1.f);
}

void
FOdysseyHUDImage::AddReferencedObjects(FReferenceCollector& Collector)
{
    FOdysseyHUDElement::AddReferencedObjects(Collector);
    Collector.AddReferencedObject(mTexture);
}
