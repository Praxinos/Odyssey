// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyHUDElement.h"
#include "OdysseyHUDHandle.h"
#include "OdysseyHUDLineSet.h"

class UOdysseyPainterEditorGuideEditTool;

/** HUD element that draws the edit outline and the editable handles of the guide edit tool's current guide. */
class FOdysseyPainterEditorGuideEditHUD : public FOdysseyHUDElement
{
public:
    /** Maximum number of handles a guide can expose (image: four corners). */
    static constexpr int32 MaxHandles = 4;

    explicit FOdysseyPainterEditorGuideEditHUD(UOdysseyPainterEditorGuideEditTool* InTool);
    void BindToolCallbacks();

protected:
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& Params) override;

private:
    void BindHandleCallbacks(const TSharedPtr<FOdysseyHUDHandle>& Handle, int32 HandleIndex);

    TWeakObjectPtr<UOdysseyPainterEditorGuideEditTool> Tool;
    TArray<TSharedPtr<FOdysseyHUDHandle>> Handles;
    /** Outline of guides that are moved and rotated by dragging, drawn under the handles. */
    TSharedPtr<FOdysseyHUDLineSet> Outline;
};
