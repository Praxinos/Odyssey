// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "IDetailCustomization.h"
#include "Misc/Attribute.h"
#include "UObject/StructOnScope.h"

class IDetailPropertyRow;
class UOdysseyPainterEditorGuide;

/**
 * Details panel layout of a guide: shows the guide's geometry at a given frame, and writes edits back as that frame's geometry.
 * The same layout serves textures (static geometry) and animations (keyed geometry).
 */
class FOdysseyPainterEditorGuideDetailCustomization : public IDetailCustomization
{
public:
    /** InFrame gives the frame whose geometry is shown and edited. */
    explicit FOdysseyPainterEditorGuideDetailCustomization(const TAttribute<int32>& InFrame);

    //IDetailCustomization overrides
    /** For a single guide, replaces its static geometry property with the geometry at the frame; hides opacity and thickness for folders. */
    virtual void CustomizeDetails(IDetailLayoutBuilder& InDetailBuilder) override;

    /** Reloads the shown geometry from the guide, to follow frame changes and edits made elsewhere. */
    void RefreshState();

private:
    /** Writes the edited geometry to the guide at the current frame, in an undoable change. */
    void ApplyState();
    /** Shows a struct field such as an FVector2D on its header line only, since its values are already editable there. */
    static void RemoveExpansion(IDetailPropertyRow& InOutRow);

private:
    /** Frame whose geometry is shown and edited; INDEX_NONE disables both. */
    TAttribute<int32> mFrame;
    /** Guide being customized. Held weakly: the Details view may keep this layout after the guide is deleted. */
    TWeakObjectPtr<UOdysseyPainterEditorGuide> mGuide;
    /** Geometry shown in the Details panel. The guide only changes through ApplyState. */
    TSharedPtr<FStructOnScope> mState;
};
