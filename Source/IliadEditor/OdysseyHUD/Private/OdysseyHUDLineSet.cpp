// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyHUDLineSet.h"
#include "CanvasTypes.h"

void
FOdysseyHUDLineSet::DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& iParams)
{
    // If we passed a customization in iParams, we use this one, else, we use the one that is in FOdysseyHUD
    const FOdysseyHUDElement::FHUDCustomization& customization = iParams.mCustomization ? *iParams.mCustomization : mCustomization;

    if (customization.mSegmentLength <= 0.f || customization.mGapLength < 0.f)
        return;

    FLinearColor renderColor = mColor;
    renderColor.A *= mOpacity;
    InitDrawCustomizedLine(iParams.mCanvas, customization, renderColor, mThickness);

    for (const FLine& line : mLines)
        DrawCustomizedLine(iParams, line.mStart, line.mEnd);

    if (!mMarks.IsEmpty())
    {
        // Converts the arm length from screen pixels to the element's reference.
        double armLength = MarkArmLength;
        if (GetReference() == EOdysseyHUDReference::Texture && iParams.mTextureToHUD.IsBound())
        {
            const double screenPixelsPerTexturePixel = FVector2D::Distance(iParams.mTextureToHUD.Execute(FVector2D::ZeroVector), iParams.mTextureToHUD.Execute(FVector2D(1.0, 0.0)));
            if (screenPixelsPerTexturePixel > 0.0)
                armLength /= screenPixelsPerTexturePixel;
        }

        const FVector2D armX = mMarkAxisX * armLength;
        const FVector2D armY = mMarkAxisY * armLength;
        for (const FVector2D& mark : mMarks)
        {
            DrawCustomizedLine(iParams, mark - armX, mark + armX);
            DrawCustomizedLine(iParams, mark - armY, mark + armY);
        }
    }

    FOdysseyHUDElement::DrawHUD(iParams);
}

void
FOdysseyHUDLineSet::SetLines(TArray<FLine>&& iLines)
{
    mLines = MoveTemp(iLines);
    mMarks.Reset();
}

void
FOdysseyHUDLineSet::SetMarks(TArray<FVector2D>&& iMarks, const FVector2D& iAxisX, const FVector2D& iAxisY)
{
    mMarks = MoveTemp(iMarks);
    mMarkAxisX = iAxisX;
    mMarkAxisY = iAxisY;
    mLines.Reset();
}

void
FOdysseyHUDLineSet::SetColor(const FLinearColor& iColor)
{
    mColor = iColor;
}

void
FOdysseyHUDLineSet::SetOpacity(float iOpacity)
{
    mOpacity = FMath::Clamp(iOpacity, 0.f, 1.f);
}

void
FOdysseyHUDLineSet::SetThickness(float iThickness)
{
    mThickness = FMath::Max(0.f, iThickness);
}
