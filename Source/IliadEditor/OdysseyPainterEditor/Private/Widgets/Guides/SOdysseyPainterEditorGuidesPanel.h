// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Widgets/SCompoundWidget.h"
#include "EditorUndoClient.h"
#include "Input/DragAndDrop.h"
#include "OdysseyPainterEditorGuideTree.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Views/STableRow.h"

class FOdysseyPainterEditor;
class FOdysseyPainterEditorGuideDetailCustomization;
class IDetailCustomization;
class IDetailsView;
class UOdysseyPainterEditorGuideFolder;
template<typename ItemType> class STreeView;

/** Drag operation used to reorder guides in the panel and to move them in and out of folders. */
class FGuideReorderDragDropOp : public FDragDropOperation
{
public:
    DRAG_DROP_OPERATOR_TYPE(FGuideReorderDragDropOp, FDragDropOperation)
    using FDragDropOperation::Construct;

    FGuideReorderDragDropOp(TWeakObjectPtr<UOdysseyPainterEditorGuide> InGuide);

    TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide;
};

/** Slate panel for creating, ordering into folders, selecting, and editing an asset's visual guides. */
class SOdysseyPainterEditorGuidesPanel : public SCompoundWidget, public FSelfRegisteringEditorUndoClient
{
public:
    SLATE_BEGIN_ARGS(SOdysseyPainterEditorGuidesPanel) {}
        /** Painter editor whose current asset owns the guide tree. */
        SLATE_ARGUMENT(FOdysseyPainterEditor*, Editor)
    SLATE_END_ARGS()

    /** Builds the guide tree, Add Guide menu, viewport-edit button, and property details. */
    void Construct(const FArguments& Args);
    /** Reloads the tree from the current asset's guide tree. */
    void Refresh();

    //SWidget overrides
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

    //FEditorUndoClient overrides
    virtual void PostUndo(bool bSuccess) override;
    virtual void PostRedo(bool bSuccess) override;

private:
    /** Called when the editor switches to another texture or animation. */
    void OnSourceChanged();
    /** Creates the Details layout of the selected guide, which edits its geometry at the displayed frame. */
    TSharedRef<IDetailCustomization> CreateGuideDetails();
    /** Frame shown in the viewport, or INDEX_NONE without an editor. */
    int32 GetDisplayedFrame() const;
    /** Whether the Details view can edit the selected guide: false without a selection or when the guide is locked. */
    bool IsSelectedGuideEditable() const;
    TSharedRef<SWidget> MakeAddMenu();
    ECheckBoxState GetGuideSnappingState() const;
    void SetGuideSnappingState(ECheckBoxState InState);
    TSharedRef<ITableRow> MakeGuideRow(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, const TSharedRef<STableViewBase>& OwnerTable);
    void GetGuideChildren(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>>& OutChildren) const;
    /** Saves a folder's expansion on the folder, so that the timeline and the next session show the same tree. */
    void SetFolderExpansion(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, bool bInExpanded);
    /** Expands the tree's folders as saved on them. */
    void RestoreFolderExpansion();
    TOptional<EItemDropZone> CanDropGuide(const FDragDropEvent& Event, EItemDropZone Zone, TWeakObjectPtr<UOdysseyPainterEditorGuide> TargetGuide);
    FReply DropGuide(const FDragDropEvent& Event, EItemDropZone Zone, TWeakObjectPtr<UOdysseyPainterEditorGuide> TargetGuide);
    FReply BeginGuideDrag(const FGeometry& Geometry, const FPointerEvent& Event, TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide);
    /** Adds a guide or folder of GuideClass inside the selected folder, after the selected guide, or at the end of the root. */
    void AddGuide(UClass* GuideClass);
    void SelectGuide(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, ESelectInfo::Type SelectInfo);
    FReply ToggleVisibility(UOdysseyPainterEditorGuide* Guide);
    FReply ToggleLock(UOdysseyPainterEditorGuide* Guide);
    /** Switches the guide to its next supported snapping mode: Off, Absolute, then Relative. */
    FReply CycleSnapping(UOdysseyPainterEditorGuide* Guide);
    FReply DeleteGuide(UOdysseyPainterEditorGuide* Guide);
    FReply ToggleViewportEditing();
    FText GetGuideName(UOdysseyPainterEditorGuide* Guide) const;
    const FSlateBrush* GetVisibilityBrush(UOdysseyPainterEditorGuide* Guide) const;
    const FSlateBrush* GetLockBrush(UOdysseyPainterEditorGuide* Guide) const;
    FText GetVisibilityTooltip(UOdysseyPainterEditorGuide* Guide) const;
    FText GetLockTooltip(UOdysseyPainterEditorGuide* Guide) const;
    const FSlateBrush* GetSnappingBrush(UOdysseyPainterEditorGuide* Guide) const;
    FText GetSnappingTooltip(UOdysseyPainterEditorGuide* Guide) const;
    /** Dims the guides' snapping icons while snapping is disabled in the editor. */
    FSlateColor GetSnappingColor() const;
    /** Mode following InSnapping in the cycle Off, Absolute, Relative. */
    static EOdysseyPainterEditorGuideSnapping GetNextSnapping(EOdysseyPainterEditorGuideSnapping InSnapping);
    const FSlateBrush* GetTypeBrush(UOdysseyPainterEditorGuide* Guide) const;
    void RenameGuide(const FText& NewName, ETextCommit::Type CommitType, UOdysseyPainterEditorGuide* Guide);
    FText GetEditButtonText() const;

private:
    FOdysseyPainterEditor* mEditor = nullptr;
    /** Root guides and folders of the tree. */
    TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>> mGuideItems;
    TSharedPtr<STreeView<TWeakObjectPtr<UOdysseyPainterEditorGuide>>> mTreeView;
    TSharedPtr<IDetailsView> mDetailsView;
    /** Current Details layout. Owned by the Details view, which recreates it on every refresh. */
    TWeakPtr<FOdysseyPainterEditorGuideDetailCustomization> mGuideDetails;
    TWeakObjectPtr<UOdysseyPainterEditorGuide> mSelectedGuide;
};
