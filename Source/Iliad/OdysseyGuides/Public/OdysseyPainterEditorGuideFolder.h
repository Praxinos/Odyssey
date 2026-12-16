// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorGuideFolder.generated.h"

/**
 * Groups guides and other folders in the Guides panel. It has no shape, keys or snapping of its own.
 * Hiding or locking a folder hides or locks everything it contains.
 */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGUIDES_API UOdysseyPainterEditorGuideFolder : public UOdysseyPainterEditorGuide
{
    GENERATED_BODY()

public:
    /** Creates a folder with its default name and snapping off. */
    UOdysseyPainterEditorGuideFolder();
    /** Returns the folder guide type. */
    virtual EOdysseyPainterEditorGuideType GetGuideType() const override;
    /** Only Off: a folder has no shape for strokes to follow. */
    virtual bool SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const override;

    /** Guides and folders inside this folder, in display order. Each one is instanced beneath the tree, like the root guides. */
    UPROPERTY(Instanced)
    TArray<TObjectPtr<UOdysseyPainterEditorGuide>> Children;

    /** Whether the Guides panel and the timeline show the children. Toggled from the Guides panel only. */
    UPROPERTY()
    bool bExpanded = true;
};
