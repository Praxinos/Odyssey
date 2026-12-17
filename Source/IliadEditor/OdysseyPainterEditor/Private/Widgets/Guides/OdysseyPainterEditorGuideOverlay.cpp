// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideOverlay.h"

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

        Visualizer->UpdateShape(**Shape, *Guide, Frame, TextureSize);
        AddElement(*Shape);
    }
}
