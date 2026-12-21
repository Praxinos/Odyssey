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
    /** Creates the outline and the MaxHandles handles as children of this element. */
    explicit FOdysseyPainterEditorGuideEditHUD(UOdysseyPainterEditorGuideEditTool* InTool);
    /** Forwards each handle's drags to the tool. Call it once the HUD is owned by a shared pointer, since the callbacks hold weak pointers to it. */
    void BindToolCallbacks();

protected:
    /** Places the outline and the used handles on the guide at the displayed frame, in the guide's color. Hides the unused handles, and makes the handles non-interactable while the guide is locked. */
    virtual void DrawHUD(const FOdysseyHUDElement::FDrawHUDParams& Params) override;

private:
    /** Forwards the drag begin, move and end of Handle to the tool's handle drag, as handle HandleIndex. */
    void BindHandleCallbacks(const TSharedPtr<FOdysseyHUDHandle>& Handle, int32 HandleIndex);

public:
    /** Maximum number of handles a guide can expose (image: four corners). */
    static constexpr int32 MaxHandles = 4;

private:
    /** Tool that owns this HUD element, and whose guide is drawn. */
    TWeakObjectPtr<UOdysseyPainterEditorGuideEditTool> Tool;
    /** MaxHandles handles, of which the current guide uses the first ones. */
    TArray<TSharedPtr<FOdysseyHUDHandle>> Handles;
    /** Outline of guides that are moved and rotated by dragging, drawn under the handles. */
    TSharedPtr<FOdysseyHUDLineSet> Outline;
};
