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
class FUICommandList;
class SInlineEditableTextBlock;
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

    FGuideReorderDragDropOp(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides);

    /** Dragged guides and folders, outermost only and in display order. */
    TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>> Guides;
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
    virtual FReply OnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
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
    /** Guides of the drag operation that are still in the tree, or none when the event carries no guide drag. */
    void GetDraggedGuides(const FDragDropEvent& Event, const UOdysseyPainterEditorGuideTree& Tree, TArray<UOdysseyPainterEditorGuide*>& OutGuides) const;
    /** Whether the dragged guides can be dropped next to or onto the target, which must be neither one of them nor inside one of them. */
    static bool CanDropGuidesAt(const UOdysseyPainterEditorGuideTree& Tree, TConstArrayView<UOdysseyPainterEditorGuide*> DraggedGuides, const UOdysseyPainterEditorGuide& TargetGuide);
    /** Adds a guide or folder of GuideClass inside the selected folder, after the selected guide, or at the end of the root. */
    void AddGuide(UClass* GuideClass);
    /**
     * Inserts new guides or folders of the tree, in their order, inside the last selected folder or after the last selected
     * guide, or at the end of the root, then selects them. Callers open the transaction.
     */
    void InsertNextToSelection(UOdysseyPainterEditorGuideTree& InTree, TConstArrayView<UOdysseyPainterEditorGuide*> InGuides);
    /** Selected guides and folders in display order, without those inside a selected folder, which go with it. */
    void GetSelectedGuides(TArray<UOdysseyPainterEditorGuide*>& OutGuides) const;
    void SelectGuides(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides);
    /** In an animation, gives InGuide, and each guide in a folder, a key at the displayed frame when it has none. */
    void AddMissingKeys(UOdysseyPainterEditorGuide& InGuide) const;
    void SelectGuide(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, ESelectInfo::Type SelectInfo);
    FReply ToggleVisibility(UOdysseyPainterEditorGuide* Guide);
    FReply ToggleLock(UOdysseyPainterEditorGuide* Guide);
    /** Switches the guide to its next supported snapping mode: Off, Absolute, then Relative. */
    FReply CycleSnapping(UOdysseyPainterEditorGuide* Guide);
    /** Right-click menu of the tree, acting on the selected guide or folder. */
    TSharedPtr<SWidget> MakeGuideContextMenu();
    bool HasSelection() const;
    bool IsSingleGuideSelected() const;
    bool IsFolderSelected() const;
    bool CanPasteGuides() const;
    /** Puts the selected guide's name in edition on the next tick, once the right-click menu has closed and released the focus. */
    void RenameSelectedGuide();
    /** Adds a copy of each selected guide or folder just after it, and selects the copies. */
    void DuplicateSelectedGuides();
    void DeleteSelectedGuides();
    /** Copies the selected guides and folders to a clipboard shared by every painter editor, to paste them in another asset. */
    void CopySelectedGuides();
    /** Inserts copies of the clipboard's guides where AddGuide would add a new one. */
    void PasteGuides();
    void GroupSelectedGuides();
    void UngroupSelectedFolder();
    void ShowOnlySelectedGuides();
    void ShowAllGuides();
    /** Stops editing the guide in the viewport if a visibility change hid it. */
    void StopHiddenGuideEditing();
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
    /** The selected guide or folder when exactly one is selected, for the Details view, Rename and the viewport edit. */
    TWeakObjectPtr<UOdysseyPainterEditorGuide> mSelectedGuide;
    /** Commands of the right-click menu that have a keyboard shortcut. */
    TSharedPtr<FUICommandList> mCommandList;
    /** Name box of each row, to start a rename. Weak because the tree view owns and recycles the rows. */
    TMap<TWeakObjectPtr<UOdysseyPainterEditorGuide>, TWeakPtr<SInlineEditableTextBlock>> mNameBoxes;
    /** Guide whose name enters edition on the next tick. */
    TWeakObjectPtr<UOdysseyPainterEditorGuide> mGuidePendingRename;

    /** Copies of the last copied guides, beneath the transient package and rooted so that they outlive the editor they were copied from. */
    static inline TArray<UOdysseyPainterEditorGuide*> GuideClipboard;
};
