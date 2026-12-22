// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Templates/SharedPointer.h"

#include "OdysseyEditorTab.h"

class FOdysseyPainterEditor;

/** Painter editor tab hosting the guides panel. */
class ODYSSEYPAINTEREDITOR_API FOdysseyPainterEditorGuidesTab : public FOdysseyEditorTab
{
public:
    /** iEditor is passed to the guides panel. */
    FOdysseyPainterEditorGuidesTab(FOdysseyPainterEditor* iEditor);
    /** Identifier of the tab in the editor layout. */
    static const FName& StaticId();

protected:
    /** Returns StaticId(). */
    virtual const FName& GetId() const override;
    /** Creates the guides panel for the editor. */
    virtual TSharedPtr<SWidget> CreateWidget() override;

private:
    /** Painter editor given to the guides panel. */
    FOdysseyPainterEditor* mEditor;
};
