// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideVisualizer.h"

#include "OdysseyPainterEditorEllipseGuideVisualizer.h"
#include "OdysseyPainterEditorGridGuideVisualizer.h"
#include "OdysseyPainterEditorImageGuideVisualizer.h"
#include "OdysseyPainterEditorLineGuideVisualizer.h"
#include "OdysseyPainterEditorPerspectiveGuideVisualizer.h"

const FOdysseyPainterEditorGuideVisualizer* FOdysseyPainterEditorGuideVisualizer::Find(EOdysseyPainterEditorGuideType InType)
{
    static const FOdysseyPainterEditorLineGuideVisualizer LineVisualizer;
    static const FOdysseyPainterEditorEllipseGuideVisualizer EllipseVisualizer;
    static const FOdysseyPainterEditorGridGuideVisualizer GridVisualizer;
    static const FOdysseyPainterEditorPerspectiveGuideVisualizer PerspectiveVisualizer;
    static const FOdysseyPainterEditorImageGuideVisualizer ImageVisualizer;

    switch (InType)
    {
    case EOdysseyPainterEditorGuideType::Line:
        return &LineVisualizer;
    case EOdysseyPainterEditorGuideType::Ellipse:
        return &EllipseVisualizer;
    case EOdysseyPainterEditorGuideType::Grid:
        return &GridVisualizer;
    case EOdysseyPainterEditorGuideType::Perspective:
        return &PerspectiveVisualizer;
    case EOdysseyPainterEditorGuideType::Image:
        return &ImageVisualizer;
    default:
        return nullptr;
    }
}

void FOdysseyPainterEditorGuideVisualizer::GetEditOutline(const UOdysseyPainterEditorGuide& InGuide, int32 InFrame, const FVector2D& InTextureSize, TArray<FVector2D>& OutOutline) const
{
}

void FOdysseyPainterEditorGuideVisualizer::Translate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InDelta, const FVector2D& InTextureSize) const
{
}

void FOdysseyPainterEditorGuideVisualizer::Rotate(UOdysseyPainterEditorGuide& InOutGuide, int32 InFrame, const FVector2D& InFrom, const FVector2D& InTo, const FVector2D& InTextureSize) const
{
}
