// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

// Unreal Headers
#include "CoreMinimal.h"
#include "IDetailsView.h"
// Ariane Headers
#include "ArianeLayer.h"
#include "ArianeLayerVector.h"

class FArianeEditor;
struct FArianePainting3DComponentInvalidationFlags;
class UArianeEditorTool;

/**
 * Implements the Scene Tree View Widget
 */
class ARIANEEDITOR_API SArianeEditorLayerStackPanel
    : public SCompoundWidget
    , public FGCObject
{
public:
    SLATE_BEGIN_ARGS(SArianeEditorLayerStackPanel)
        {}
        //SLATE_ARGUMENT(UArianeEditorTool*, CurrentTool)
    SLATE_END_ARGS()

public:
    // Construction / Destruction
    ~SArianeEditorLayerStackPanel();
    SArianeEditorLayerStackPanel();

    void Construct(const FArguments& InArgs, FArianeEditor* InEditor);

public:
    // Implements FGCObject::AddReferencedObjects
    virtual void AddReferencedObjects( FReferenceCollector& Collector );
    // Implements FGCObject::GetReferencerName
    FString GetReferencerName() const;

protected:
    FReply NewLayer();
    FReply NewFolderLayer();
    void OnPrePainting3DComponentUpdate( bool bInteractive, const FArianePainting3DComponentInvalidationFlags& InvalidationFlags );
    void OnPostPainting3DComponentUpdate( bool bInteractive );
    void OnPostLayerSelectionChanged();
    void OnPre3DPaintingComponentSelectionChanged();
    void OnPost3DPaintingComponentSelectionChanged();
    UArianeLayer* GetEditedLayer();

protected:
    FArianeEditor* Editor;
    TSharedPtr<IDetailsView> LayerDetailsView;
    // Set by the Pre update, the details view is refreshed by the Post update
    bool bDoUpdate;
};
