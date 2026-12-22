// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Widgets/SCompoundWidget.h"
#include "EditorUndoClient.h"
#include "Input/DragAndDrop.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Views/STableRow.h"

#include "OdysseyPainterEditorGuideTree.h"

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

    /** Holds the dragged guides weakly, in the given order. */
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
    /** Runs the shortcuts of the right-click menu (rename, duplicate, delete, copy, paste) when the tree leaves the key unused. */
    virtual FReply OnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    /** Refreshes the Details geometry to follow the displayed frame, and starts a pending rename. */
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
    /** Menu of the Add Guide button: a folder, then one entry per guide type. */
    TSharedRef<SWidget> MakeAddMenu();
    /** Whether stroke snapping to guides is enabled in the editor. */
    ECheckBoxState GetGuideSnappingState() const;
    /** Enables or disables stroke snapping to guides in the editor. */
    void SetGuideSnappingState(ECheckBoxState InState);
    /** Builds a tree row: visibility, lock and snapping buttons, the indented type icon, and the editable name. */
    TSharedRef<ITableRow> MakeGuideRow(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, const TSharedRef<STableViewBase>& OwnerTable);
    /** Non-null children of a folder; none for a guide. */
    void GetGuideChildren(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>>& OutChildren) const;
    /** Saves a folder's expansion on the folder, so that the timeline and the next session show the same tree. */
    void SetFolderExpansion(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, bool bInExpanded);
    /** Expands the tree's folders as saved on them. */
    void RestoreFolderExpansion();
    /** Accepts a guide drag above or below any valid target, and onto it only when it is a folder. */
    TOptional<EItemDropZone> CanDropGuide(const FDragDropEvent& Event, EItemDropZone Zone, TWeakObjectPtr<UOdysseyPainterEditorGuide> TargetGuide);
    /** Moves the dragged guides next to or into the target, in one transaction, then selects them. */
    FReply DropGuide(const FDragDropEvent& Event, EItemDropZone Zone, TWeakObjectPtr<UOdysseyPainterEditorGuide> TargetGuide);
    /** Starts a left-button drag of the whole selection when Guide is selected, otherwise of Guide alone. */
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
    /** Replaces the tree selection with InGuides. */
    void SelectGuides(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides);
    /** In an animation, gives InGuide, and each guide in a folder, a key at the displayed frame when it has none. */
    void AddMissingKeys(UOdysseyPainterEditorGuide& InGuide) const;
    /** Follows a selection change: the Details view and the viewport edit take the guide when exactly one is selected. */
    void SelectGuide(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, ESelectInfo::Type SelectInfo);
    /** Shows or hides the guide in a transaction, and stops the viewport edit if that hid its guide. */
    FReply ToggleVisibility(UOdysseyPainterEditorGuide* Guide);
    /** Locks or unlocks the guide in a transaction, and stops the viewport edit if that locked its guide. */
    FReply ToggleLock(UOdysseyPainterEditorGuide* Guide);
    /** Switches the guide to its next supported snapping mode: Off, Absolute, then Relative. */
    FReply CycleSnapping(UOdysseyPainterEditorGuide* Guide);
    /** Right-click menu of the tree, acting on the selected guide or folder. */
    TSharedPtr<SWidget> MakeGuideContextMenu();
    /** Whether at least one guide or folder of the tree is selected. */
    bool HasSelection() const;
    /** Whether exactly one guide or folder is selected. */
    bool IsSingleGuideSelected() const;
    /** Whether the single selected item is a folder. */
    bool IsFolderSelected() const;
    /** Whether the clipboard holds guides and an editor can receive them. */
    bool CanPasteGuides() const;
    /** Puts the selected guide's name in edition on the next tick, once the right-click menu has closed and released the focus. */
    void RenameSelectedGuide();
    /** Adds a copy of each selected guide or folder just after it, and selects the copies. */
    void DuplicateSelectedGuides();
    /** Removes the selected guides and folders, with their content, in one transaction. */
    void DeleteSelectedGuides();
    /** Copies the selected guides and folders to a clipboard shared by every painter editor, to paste them in another asset. */
    void CopySelectedGuides();
    /** Inserts copies of the clipboard's guides where AddGuide would add a new one. */
    void PasteGuides();
    /** Moves the selected guides into a new folder, in a transaction, then expands and selects it. */
    void GroupSelectedGuides();
    /** Replaces the selected folder with its content, in a transaction. */
    void UngroupSelectedFolder();
    /** Hides every guide that is not selected, in a transaction. */
    void ShowOnlySelectedGuides();
    /** Makes every guide and folder visible, in a transaction. */
    void ShowAllGuides();
    /** Stops editing the guide in the viewport if a visibility change hid it. */
    void StopHiddenGuideEditing();
    /** Starts editing the selected guide in the viewport, or stops the current viewport edit. */
    FReply ToggleViewportEditing();
    /** Display name of the guide, or empty for a null guide. */
    FText GetGuideName(UOdysseyPainterEditorGuide* Guide) const;
    /** Eye icon of the guide's own visibility, ignoring its folders. */
    const FSlateBrush* GetVisibilityBrush(UOdysseyPainterEditorGuide* Guide) const;
    /** Lock icon of the guide's own lock, ignoring its folders. */
    const FSlateBrush* GetLockBrush(UOdysseyPainterEditorGuide* Guide) const;
    /** Tooltip of the visibility button, naming the action a click performs. */
    FText GetVisibilityTooltip(UOdysseyPainterEditorGuide* Guide) const;
    /** Tooltip of the lock button, naming the action a click performs. */
    FText GetLockTooltip(UOdysseyPainterEditorGuide* Guide) const;
    /** Icon of the guide's snapping mode. */
    const FSlateBrush* GetSnappingBrush(UOdysseyPainterEditorGuide* Guide) const;
    /** Tooltip describing the guide's snapping mode and how to change it. */
    FText GetSnappingTooltip(UOdysseyPainterEditorGuide* Guide) const;
    /** Dims the guides' snapping icons while snapping is disabled in the editor. */
    FSlateColor GetSnappingColor() const;
    /** Mode following InSnapping in the cycle Off, Absolute, Relative. */
    static EOdysseyPainterEditorGuideSnapping GetNextSnapping(EOdysseyPainterEditorGuideSnapping InSnapping);
    /** Icon of the guide's type; open or closed folder icon for folders. */
    const FSlateBrush* GetTypeBrush(UOdysseyPainterEditorGuide* Guide) const;
    /** Renames the guide in a transaction, when the committed name differs. */
    void RenameGuide(const FText& NewName, ETextCommit::Type CommitType, UOdysseyPainterEditorGuide* Guide);
    /** Label of the viewport edit button, depending on whether the guide edit tool is active. */
    FText GetEditButtonText() const;

private:
    /** Painter editor whose current asset owns the guide tree. */
    FOdysseyPainterEditor* mEditor = nullptr;
    /** Root guides and folders of the tree. */
    TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>> mGuideItems;
    /** Tree of guides and folders. */
    TSharedPtr<STreeView<TWeakObjectPtr<UOdysseyPainterEditorGuide>>> mTreeView;
    /** Properties of the single selected guide, read-only when it is locked. */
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
