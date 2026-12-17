// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Templates/SharedPointer.h"

#include "OdysseyHUDElement.h"

class FOdysseyPainterEditor;
class UOdysseyPainterEditorGuide;

/** Draws all visible guides for the editor's current asset. */
class FOdysseyPainterEditorGuideOverlay : public FOdysseyHUDElement
{
public:
    /** InEditor gives the guide tree and the displayed frame. */
    FOdysseyPainterEditorGuideOverlay(FOdysseyPainterEditor* InEditor);

protected:
    /** Updates a shape per visible guide at the displayed frame, creating missing ones and dropping those of hidden or removed guides. */
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& Params) override;

private:
    /** Painter editor whose current asset's guides are drawn. */
    FOdysseyPainterEditor* Editor;
    /** HUD shape of each guide, created by the guide type's visualizer. */
    TMap<TWeakObjectPtr<UOdysseyPainterEditorGuide>, TSharedPtr<FOdysseyHUDElement>> GuideShapes;
};
