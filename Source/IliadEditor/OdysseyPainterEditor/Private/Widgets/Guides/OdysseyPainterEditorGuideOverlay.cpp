// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideOverlay.h"

#include "CanvasTypes.h"
#include "UnrealClient.h"

#include "OdysseyHUDElement.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorGuideVisualizer.h"
#include "OdysseyPainterEditorGuideTree.h"

FOdysseyPainterEditorGuideOverlay::FOdysseyPainterEditorGuideOverlay(FOdysseyPainterEditor* InEditor)
    : Editor(InEditor)
{
}

void FOdysseyPainterEditorGuideOverlay::DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& Params)
{
    EmptyElements();
    FOdysseyPainterEditor* EditorPtr = Editor;
    if (!EditorPtr || !Params.mCanvas || Params.mTextureWidth <= 0 || Params.mTextureHeight <= 0)
        return;

    UOdysseyPainterEditorGuideTree* Tree = EditorPtr->GetGuideTree();
    if (!Tree)
    {
        GuideShapes.Empty();
        return;
    }

    // Hidden guides, including those in hidden folders, are not listed: their shapes are dropped and created again when shown.
    TArray<UOdysseyPainterEditorGuide*> VisibleGuides;
    Tree->GetVisibleGuides(VisibleGuides);

    TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>> StaleGuideKeys;
    for (const TPair<TWeakObjectPtr<UOdysseyPainterEditorGuide>, TSharedPtr<FOdysseyHUDElement>>& ShapePair : GuideShapes)
    {
        UOdysseyPainterEditorGuide* Guide = ShapePair.Key.Get();
        if (!Guide || !VisibleGuides.Contains(Guide))
            StaleGuideKeys.Add(ShapePair.Key);
    }
    for (const TWeakObjectPtr<UOdysseyPainterEditorGuide>& StaleGuideKey : StaleGuideKeys)
        GuideShapes.Remove(StaleGuideKey);

    const FVector2D TextureSize(Params.mTextureWidth, Params.mTextureHeight);
    const FBox2D VisibleBounds = GetVisibleTextureBounds(Params);
    const int32 Frame = EditorPtr->GetDisplayedFrame();
    for (UOdysseyPainterEditorGuide* Guide : VisibleGuides)
    {
        const FOdysseyPainterEditorGuideVisualizer* Visualizer = FOdysseyPainterEditorGuideVisualizer::Find(Guide->GetGuideType());
        if (!Visualizer)
            continue;

        const TWeakObjectPtr<UOdysseyPainterEditorGuide> GuideReference(Guide);
        TSharedPtr<FOdysseyHUDElement>* Shape = GuideShapes.Find(GuideReference);
        if (!Shape)
            Shape = &GuideShapes.Add(GuideReference, Visualizer->CreateShape());

        Visualizer->UpdateShape(**Shape, *Guide, Frame, TextureSize, VisibleBounds);
        AddElement(*Shape);
    }
}

FBox2D FOdysseyPainterEditorGuideOverlay::GetVisibleTextureBounds(const FOdysseyHUDElement::FDrawHUDParams& Params)
{
    const FBox2D TextureBounds(FVector2D::ZeroVector, FVector2D(Params.mTextureWidth, Params.mTextureHeight));
    // While hit testing, the canvas view rect is empty: the render target gives the viewport size in both cases.
    const FRenderTarget* RenderTarget = Params.mCanvas->GetRenderTarget();
    if (!RenderTarget || !Params.mHUDToTexture.IsBound())
        return TextureBounds;

    // The viewport can be rotated relative to the texture: the bounds enclose all four mapped corners.
    const FIntPoint ViewportSize = RenderTarget->GetSizeXY();
    const FVector2D Corners[] = {
        FVector2D(0.0, 0.0),
        FVector2D(ViewportSize.X, 0.0),
        FVector2D(0.0, ViewportSize.Y),
        FVector2D(ViewportSize.X, ViewportSize.Y)
    };
    FBox2D VisibleBounds(ForceInit);
    for (const FVector2D& Corner : Corners)
        VisibleBounds += Params.mHUDToTexture.Execute(Corner);
    return VisibleBounds;
}
