// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Widgets/SOdysseyPaletteTreeView.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Editor.h"
#include "Framework/Commands/GenericCommands.h"
#include "ISinglePropertyView.h"
#include "Misc/ITransaction.h"
#include "ScopedTransaction.h"
#include "ToolMenuContext.h"
#include "ToolMenus.h"
#include "UObject/OdysseyObjectEditorUtils.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/SavePackage.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyCommandList.h"
#include "OdysseyLayer.h"
#include "OdysseyPalette.h"
#include "OdysseyPaletteEntryColor.h"
#include "OdysseyPaletteEntryFolder.h"
#include "OdysseyPaletteUndoRemovePaletteEntry.h"
#include "OdysseyStyle.h"
#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorObject.h"
#include "SOdysseyPaletteEntryRow.h"
#include "SOdysseyPaletteFolderRow.h"
#include "SOdysseyPaletteColorRow.h"
#include "OdysseyAnimationEditorData.h"


#define LOCTEXT_NAMESPACE "Palette"

static FName contextMenuName = "OdysseyPaletteContextMenu";

SLATE_IMPLEMENT_WIDGET(SOdysseyPaletteTreeView)
void
SOdysseyPaletteTreeView::PrivateRegisterAttributes(FSlateAttributeInitializer& AttributeInitializer)
{
    SLATE_ADD_MEMBER_ATTRIBUTE_DEFINITION(AttributeInitializer, mPaletteAttribute, EInvalidateWidgetReason::None)
    .OnValueChanged(FSlateAttributeDescriptor::FAttributeValueChangedDelegate::CreateLambda(
        [](SWidget& Widget)
        {
            static_cast<SOdysseyPaletteTreeView&>(Widget).OnPaletteChanged();
        }
    ));

    SLATE_ADD_MEMBER_ATTRIBUTE_DEFINITION(AttributeInitializer, mCurrentColorEntryAttribute, EInvalidateWidgetReason::None)
    .OnValueChanged(FSlateAttributeDescriptor::FAttributeValueChangedDelegate::CreateLambda(
        [](SWidget& Widget)
        {
            static_cast<SOdysseyPaletteTreeView&>(Widget).OnCurrentColorEntryChanged();
        }
    ));
}

SOdysseyPaletteTreeView::~SOdysseyPaletteTreeView()
{
    UOdysseyPalette::OnHierarchyChanged().RemoveAll(this);
}

SOdysseyPaletteTreeView::SOdysseyPaletteTreeView()
    : mPaletteAttribute(*this, nullptr)
    , mPalette(nullptr)
    , mCurrentColorEntryAttribute(*this, nullptr)
    , mCurrentColorEntry(nullptr)
    , mSelectedEntry(nullptr)
    , mCommandList(MakeShared<FOdysseyCommandList>())
{
    MapActionsToCommandList();
    UOdysseyPalette::OnHierarchyChanged().AddRaw(this, &SOdysseyPaletteTreeView::OnPaletteHierarchyChanged);
}

//CONSTRUCTION/DESTRUCTION-----------------------------------------------
void SOdysseyPaletteTreeView::Construct(const FArguments& InArgs)
{
    mIsReadOnly = InArgs._IsReadOnly;
    mPaletteAttribute.Assign(*this, InArgs._Palette);
    mPalette = mPaletteAttribute.Get();
    mCurrentColorEntryAttribute.Assign(*this, InArgs._CurrentColorEntry);
    mCurrentColorEntry = mCurrentColorEntryAttribute.Get();
    mSet = InArgs._Set;
    mSelectedEntry = mCurrentColorEntry;
    mOnCurrentColorEntryChanged = InArgs._OnCurrentColorEntryChanged;

    mItemsSource = MakeShared<UE::Slate::Containers::TObservableArray<UOdysseyPaletteEntry*>>();
    RefreshItemsSource();

    TSharedRef<SHeaderRow> headerRow = SNew(SHeaderRow)
        + SHeaderRow::Column("Header")
        .DefaultLabel(FText())
        .VAlignCell(VAlign_Top)
        .FillWidth(0.5f)

        + SHeaderRow::Column("Color")
        .DefaultLabel(FText())
        .VAlignCell(VAlign_Top)
        .FillWidth(0.5f);

    STreeView<UOdysseyPaletteEntry*>::Construct(
        STreeView<UOdysseyPaletteEntry*>::FArguments()
        .TreeItemsSource(mItemsSource)
        .SelectionMode( ESelectionMode::Multi )
        .OnGenerateRow( this, &SOdysseyPaletteTreeView::OnGenerateRow )
        .OnGetChildren( this, &SOdysseyPaletteTreeView::OnGetChildren )
        .OnSelectionChanged(this, &SOdysseyPaletteTreeView::OnSelectionChanged)
        .OnItemScrolledIntoView(this, &SOdysseyPaletteTreeView::OnItemScrolledIntoView)
        .OnContextMenuOpening( this, &SOdysseyPaletteTreeView::OnContextMenuOpening )
        .HeaderRow(headerRow)
    );

    if (mCurrentColorEntry)
        SetItemSelection(mCurrentColorEntry, true);

    //Menus
    CreateContextMenu();
}

//--------------------------------------------------------------------------------------
//-------------------------------------------------------------------- SWidget overrides

int32
SOdysseyPaletteTreeView::OnPaint( const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 EntryId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled ) const
{
    int32 entryId = STreeView<UOdysseyPaletteEntry*>::OnPaint( Args, AllottedGeometry, MyCullingRect, OutDrawElements, EntryId, InWidgetStyle, bParentEnabled );

    if (mIsReadOnly)
        return entryId;

    if (mDisplayDropZone)
    {
        if ( GetRootItems().Num() == 0 )
            return entryId;

        TSharedPtr<SMultiColumnTableRow<UOdysseyPaletteEntry*>> rowWidget = StaticCastSharedPtr<SMultiColumnTableRow<UOdysseyPaletteEntry*>>(WidgetFromItem(GetRootItems().Last()));
        if (!rowWidget)
            return entryId;

        const FTableRowStyle& style = FOdysseyStyle::GetWidgetStyle<FTableRowStyle>("OdysseyLayerStack.AlternatedRows");
        const FSlateBrush* DropIndicatorBrush = &style.DropIndicator_Above;

        FGeometry geometry = rowWidget->GetPaintSpaceGeometry();
        const FVector2D& widgetSize = geometry.GetLocalSize();
        FVector2D translate(0.f, widgetSize.Y);
        FVector2D parentAbsolutePosition(geometry.AbsolutePosition.X, geometry.AbsolutePosition.Y);
        geometry = FGeometry(translate, parentAbsolutePosition, widgetSize, 1.0f);

        if (Private_GetOrientation() == Orient_Vertical)
        {
            FSlateDrawElement::MakeBox
            (
                OutDrawElements,
                entryId++,
                geometry.ToPaintGeometry(),
                DropIndicatorBrush,
                ESlateDrawEffect::None,
                DropIndicatorBrush->GetTint(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
            );
        }
        else
        {
            // Reuse the drop indicator asset for horizontal, by rotating the drawn box 90 degrees.
            const FVector2D LocalSize(geometry.GetLocalSize());
            const FVector2D Pivot(LocalSize * 0.5f);
            const FVector2D RotatedLocalSize(LocalSize.Y, LocalSize.X);
            FSlateLayoutTransform RotatedTransform(Pivot - RotatedLocalSize * 0.5f);    // Make the box centered to the alloted geometry, so that it can be rotated around the center.

            FSlateDrawElement::MakeRotatedBox(
                OutDrawElements,
                entryId++,
                geometry.ToPaintGeometry(RotatedLocalSize, RotatedTransform),
                DropIndicatorBrush,
                ESlateDrawEffect::None,
                -HALF_PI,    // 90 deg CCW
                RotatedLocalSize * 0.5f,    // Relative center to the flipped
                FSlateDrawElement::RelativeToElement,
                DropIndicatorBrush->GetTint(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint()
            );
        }
    }

    return entryId;
}

FReply
SOdysseyPaletteTreeView::OnKeyDown( const FGeometry& iGeometry, const FKeyEvent& iKeyEvent )
{
    if (!mIsReadOnly)
    {
        if (mCommandList->ProcessCommandBindings(iKeyEvent))
            return FReply::Handled();

        //If Odyssey encountered a shortcut that could not be executed
        //then don't let Unreal have a chance to execute a shorcut of its own.
        if (mCommandList->HasActionForKeyEvent(iKeyEvent))
        {
            return FReply::Handled();
        }
    }

    return STreeView<UOdysseyPaletteEntry*>::OnKeyDown(iGeometry, iKeyEvent);
}

FReply
SOdysseyPaletteTreeView::OnDragOver(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
    if (mIsReadOnly)
        return FReply::Unhandled();

    if ( !mPalette )
        return FReply::Unhandled();

    TSharedPtr<FOdysseyPaletteDragDropOperation> operation = DragDropEvent.GetOperationAs<FOdysseyPaletteDragDropOperation>();
    if (!operation)
        return FReply::Unhandled();

    UOdysseyPalette* operationPalette = operation->GetPalette();
    if ( !operationPalette)
        return FReply::Unhandled();

    if (GetRootItems().Num() == 0)
        return FReply::Unhandled();

    TSharedPtr<SMultiColumnTableRow<UOdysseyPaletteEntry*>> rowWidget = StaticCastSharedPtr<SMultiColumnTableRow<UOdysseyPaletteEntry*>>(WidgetFromItem(GetRootItems().Last()));
    if (!rowWidget)
        return FReply::Unhandled();

    FGeometry geometry = rowWidget->GetTickSpaceGeometry();
    const FVector2D localPointerPos = geometry.AbsoluteToLocal(DragDropEvent.GetScreenSpacePosition());
    const FVector2D& widgetSize = geometry.GetLocalSize();

    //Don't display the dropzone if we don't drag under the last line
    if (localPointerPos.Y <= widgetSize.Y)
    {
        mDisplayDropZone = false;
        return FReply::Unhandled();
    }

    mDisplayDropZone = true;

    return FReply::Handled();
}

void
SOdysseyPaletteTreeView::OnDragLeave(const FDragDropEvent& DragDropEvent)
{
    if (mIsReadOnly)
        return;

    mDisplayDropZone = false;
}

FReply
SOdysseyPaletteTreeView::OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
    if (mIsReadOnly)
        return FReply::Unhandled();

    mDisplayDropZone = false;

    if ( !mPalette )
        return FReply::Unhandled();

    TSharedPtr<FOdysseyPaletteDragDropOperation> operation = DragDropEvent.GetOperationAs<FOdysseyPaletteDragDropOperation>();
    if (!operation)
        return FReply::Unhandled();

    UOdysseyPalette* operationPalette = operation->GetPalette();
    if ( !operationPalette)
        return FReply::Unhandled();

    TSharedPtr<SMultiColumnTableRow<UOdysseyPaletteEntry*>> rowWidget = StaticCastSharedPtr<SMultiColumnTableRow<UOdysseyPaletteEntry*>>(WidgetFromItem(GetRootItems().Last()));
    if (!rowWidget)
        return FReply::Unhandled();

    FGeometry geometry = rowWidget->GetTickSpaceGeometry();
    const FVector2D localPointerPos = geometry.AbsoluteToLocal(DragDropEvent.GetScreenSpacePosition());
    const FVector2D& widgetSize = geometry.GetLocalSize();

    //Don't drop if we don't drag under the last line
    if (localPointerPos.Y <= widgetSize.Y)
        return FReply::Unhandled();

    FText copyEntriesTransactionName = LOCTEXT("tree-view.drag-drop.transaction.copy-entries", "Copy Entries");
    FText moveEntriesTransactionName = LOCTEXT("tree-view.drag-drop.transaction.move-entries", "Move Entries");
    TArray<UOdysseyPaletteEntry*> entries = operation->GetPaletteEntries();
    if ( operationPalette == mPalette ) //dropped from same Palette, do a move of topmost dropped entries
    {
        FScopedTransaction ScopedTransaction(moveEntriesTransactionName);

        mPalette->MoveEntries(entries, nullptr, mPalette->GetRootEntries().Num());
    }
    else
    {
        FScopedTransaction ScopedTransaction(copyEntriesTransactionName);

        mPalette->CopyEntries(entries, nullptr, mPalette->GetRootEntries().Num());
    }
    return FReply::Handled();
}

void
SOdysseyPaletteTreeView::ResetDropZone()
{
    if (mIsReadOnly)
        return;

    mDisplayDropZone = false;
}

//PRIVATE API-----------------------------------------------------------

void
SOdysseyPaletteTreeView::OnGetChildren(UOdysseyPaletteEntry* iEntry, TArray<UOdysseyPaletteEntry*>& oChildren) const
{
    if (!mPalette)
        return;

    TArray<UOdysseyPaletteEntry*> children = iEntry->GetChildren();
    TArray<UOdysseyPaletteEntry*> colorAndFolderEntries;
    for ( UOdysseyPaletteEntry* entry : children )
    {
        if (!entry || (!entry->IsA<UOdysseyPaletteEntryColor>() && !entry->IsA<UOdysseyPaletteEntryFolder>()))
            continue;

        colorAndFolderEntries.Add(entry);
    }

    oChildren = colorAndFolderEntries;
}

void
SOdysseyPaletteTreeView::OnPaletteHierarchyChanged(UOdysseyPalette* iPalette)
{
    if (iPalette != mPalette)
        return;

    RefreshItemsSource();
}

// ContextMenu

TSharedPtr<SWidget>
SOdysseyPaletteTreeView::OnContextMenuOpening()
{
    if (mIsReadOnly)
        return nullptr;

    //Create a new command, so that we can add context menu specific entries
    TSharedRef<FUICommandList> commandList = MakeShared<FUICommandList>();
    commandList->Append(mCommandList);

    //Allows us to extend the menu context by inserting entries everywhere we want
    //Overriding CreateContextMenu does not allow that
    TArray<TSharedPtr<FExtender>> extenders = ExtendContextMenu();
    TSharedPtr<FExtender> extender = FExtender::Combine(extenders);

    //Build menu
    FToolMenuContext menuContext(commandList, extender);
    return UToolMenus::Get()->GenerateWidget(contextMenuName, menuContext);
}

void SOdysseyPaletteTreeView::CreateContextMenu()
{
    if (mIsReadOnly)
        return;

    UToolMenus* ToolMenus = UToolMenus::Get();
    if (!ensure(ToolMenus))
        return;

    if (ToolMenus->IsMenuRegistered(contextMenuName))
        return;

    UToolMenu* Menu = ToolMenus->RegisterMenu(contextMenuName);

    FToolMenuSection& selectionSection = Menu->AddSection("Selection", LOCTEXT("entries-tree-view.context-menu.selection-section", "Selection"));
    {
        selectionSection.AddMenuEntry(FGenericCommands::Get().SelectAll);
    }

    FToolMenuSection& commonSection = Menu->AddSection("Common", LOCTEXT("entries-tree-view.context-menu.common-section", "Common"));
    {
        commonSection.AddMenuEntry(FGenericCommands::Get().Delete);
        commonSection.AddMenuEntry(FGenericCommands::Get().Duplicate);
        commonSection.AddMenuEntry(FGenericCommands::Get().Rename);
    }
}

TArray<TSharedPtr<FExtender>>
SOdysseyPaletteTreeView::ExtendContextMenu()
{
    return TArray< TSharedPtr<FExtender> >();
}

void
SOdysseyPaletteTreeView::MapActionsToCommandList()
{
    if (mIsReadOnly)
        return;

    mCommandList->MapAction(
        FGenericCommands::Get().SelectAll,
        FExecuteAction::CreateRaw(this, &SOdysseyPaletteTreeView::SelectAllEntries)
    );

    mCommandList->MapAction(
        FGenericCommands::Get().Delete,
        FExecuteAction::CreateRaw(this, &SOdysseyPaletteTreeView::DeleteSelectedEntries),
        FCanExecuteAction::CreateRaw(this, &SOdysseyPaletteTreeView::CanDeleteSelectedEntries)
    );

    mCommandList->MapAction(
        FGenericCommands::Get().Duplicate,
        FExecuteAction::CreateRaw(this, &SOdysseyPaletteTreeView::DuplicateSelectedEntries)
    );

    mCommandList->MapAction(
        FGenericCommands::Get().Rename,
        FExecuteAction::CreateRaw(this, &SOdysseyPaletteTreeView::RenameCurrentEntry)
    );
}

// Commands

void
SOdysseyPaletteTreeView::SelectAllEntries()
{
    if (mIsReadOnly)
        return;

    if ( !mPalette )
        return;

    //ItemsSource is the ListView::ItemsSource, which contains all displayed items, even deep children
    //It is NOT the same as TreeItemsSource or mRootEntries which only contain root elements
    SetItemSelection( SListView<UOdysseyPaletteEntry*>::GetItems(), true);
}

void
SOdysseyPaletteTreeView::DeleteSelectedEntries()
{
    if (mIsReadOnly)
        return;

    if ( !mPalette )
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(LOCTEXT("tree-view.transaction.remove-selected-entries", "Remove Entries"));
#endif

    TArray<UOdysseyPaletteEntry*> parents;
    TArray<UOdysseyPaletteEntry*> entriesToRemove = GetSelectedItems();
    for (UOdysseyPaletteEntry* entry : entriesToRemove)
    {
        parents.AddUnique(entry->Parent);
    }

    //Call propertyPreChange in a stable state of the palette
    for (UOdysseyPaletteEntry* entry : entriesToRemove)
        FOdysseyObjectEditorUtils::PreChangePropertyValue(entry, "Parent");

    for (UOdysseyPaletteEntry* parent : parents)
        FOdysseyObjectEditorUtils::PreChangePropertyValue(parent, "Children");

    TArray<FOdysseyVectorCell*> cells = GetVectorCellsUsedByEntries(entriesToRemove);

    mPalette->RemoveEntries(entriesToRemove);

    for (FOdysseyVectorCell* cell : cells)
    {
        cell->GetLayer()->RequestRedraw(cell, 0);
    }

    if (GUndo)
    {
        FOdysseyPaletteUndoRemovePaletteEntry* undo = new FOdysseyPaletteUndoRemovePaletteEntry(cells);

        GUndo->StoreUndo(GEditor, TUniquePtr<FChange>(undo));
    }

    //Call propertyPostChange in a stable state of the palette
    for (UOdysseyPaletteEntry* entry : entriesToRemove)
        FOdysseyObjectEditorUtils::PostChangePropertyValue(entry, "Parent", EPropertyChangeType::ValueSet);

    for (UOdysseyPaletteEntry* parent : parents)
        FOdysseyObjectEditorUtils::PostChangePropertyValue(parent, "Children", EPropertyChangeType::ArrayRemove);
}

bool
SOdysseyPaletteTreeView::CanDeleteSelectedEntries()
{
    if (mIsReadOnly)
        return false;

    if ( !mPalette )
        return false;

    TArray<UOdysseyPaletteEntry*> selectedEntries = GetSelectedItems();
    if (selectedEntries.Num() <= 0)
        return false;

    //If one of the root layers is not selected, we can delete selected entries
    const TArray<UOdysseyPaletteEntry*>& rootEntries = mPalette->GetRootEntries();
    for (UOdysseyPaletteEntry* rootEntry : rootEntries)
    {
        if (!selectedEntries.Contains(rootEntry))
            return true;
    }

    return false;
}

void
SOdysseyPaletteTreeView::DuplicateSelectedEntries()
{
    if (mIsReadOnly)
        return;

    if ( !mPalette )
        return;

    TArray<UOdysseyPaletteEntry*> selectedEntries = GetSelectedItems();
    if (selectedEntries.Num() <= 0)
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(LOCTEXT("tree-view.transaction.duplicate-selected-entries", "Duplicate Entries"));
#endif

    TArray<UOdysseyPaletteEntry*> duplicatedEntries = mPalette->DuplicateEntries(selectedEntries);
    SetItemSelection(duplicatedEntries, true);
}

void
SOdysseyPaletteTreeView::RenameCurrentEntry()
{
    if (mIsReadOnly)
        return;

    if ( !mPalette )
        return;

    if (!mSelectedEntry)
        return;

    mIsRenamePending = true; //has to come before ScrollItemIntoView() in case the item is already into view, which will trigger OnItemScrolledIntoView() immediately
    RequestScrollIntoView(mSelectedEntry);
}

TArray<FOdysseyVectorCell*>
SOdysseyPaletteTreeView::GetVectorCellsUsedByEntries(const TArray<UOdysseyPaletteEntry*> &iEntriesToRemove)
{
    if( iEntriesToRemove.Num() <= 0 )
        return TArray<FOdysseyVectorCell*>();

    UOdysseyPalette* palette = iEntriesToRemove[0]->GetPalette(); //All entries in parameter have the same palette
    TArray<FOdysseyVectorBucket*> buckets;

    FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
    IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

    FAssetData AssetData = AssetRegistry.GetAssetByObjectPath(FSoftObjectPath(mPalette->GetPathName()));
    FName AssetPath;

    TArray<FName> outDependencies;

    if (AssetData.IsValid())
    {
        AssetPath = AssetData.PackageName;
    }

    AssetRegistry.GetReferencers(AssetPath, outDependencies);

    for( int i = 0; i < outDependencies.Num(); i++ )
    {
        UOdysseyAnimation* animation = LoadObject<UOdysseyAnimation>(nullptr, *outDependencies[i].ToString());
        UTexture2D* texture = LoadObject<UTexture2D>(nullptr, *outDependencies[i].ToString());

        UOdysseyAnimationLayerStack* layerStack = OdysseyAnimationEditor::GetLayerStack(animation);
        if( layerStack )
        {
            for( UOdysseyLayer* layer : layerStack->GetLayers() )
            {
                UOdysseyAnimationLayerImageVector* imageVectorLayer = Cast< UOdysseyAnimationLayerImageVector >(layer);
                if( imageVectorLayer )
                {
                    for (UOdysseyPaletteEntry* entry : iEntriesToRemove)
                    {
                        FOdysseyVectorObject::GetBucketsFromPaletteEntryRecursively(imageVectorLayer->GetVectorLayer().Get(), entry, buckets);
                    }
                }
            }
        }

        if (texture)
        {
            UOdysseyTextureLayerStackUserData* textureUserData = Cast<UOdysseyTextureLayerStackUserData>(texture->GetAssetUserDataOfClass(UOdysseyTextureLayerStackUserData::StaticClass()));
            if( textureUserData )
            {
                for (UOdysseyLayer* layer : textureUserData->GetLayerStack()->GetLayers())
                {
                    UOdysseyTextureLayerImageVector* imageVectorLayer = Cast< UOdysseyTextureLayerImageVector >(layer);
                    if (imageVectorLayer)
                    {
                        for (UOdysseyPaletteEntry* entry : iEntriesToRemove)
                        {
                            FOdysseyVectorObject::GetBucketsFromPaletteEntryRecursively(imageVectorLayer->GetVectorLayer().Get(), entry, buckets);
                        }
                    }
                }
            }
        }
    }

    TArray<FOdysseyVectorCell*> cells;
    for (FOdysseyVectorBucket* bucket : buckets)
    {
        FOdysseyVectorCell* cell = bucket->GetOwner()->GetCell();
        if( cells.Find(cell) == INDEX_NONE )
        {
            cells.Add(cell);
        }
    }

    return cells;
}

void
SOdysseyPaletteTreeView::OnItemScrolledIntoView(UOdysseyPaletteEntry* iEntry, const TSharedPtr<ITableRow>& iRow)
{
    if (mIsReadOnly)
        return;

    if ( !mPalette )
        return;

    if (!iEntry || !iRow)
        return;

    if (mIsRenamePending && iEntry == mSelectedEntry)
    {
        TSharedPtr<SOdysseyPaletteEntryRow> entryRow = StaticCastSharedPtr<SOdysseyPaletteEntryRow>(iRow);
        entryRow->Rename();
        mIsRenamePending = false;
    }
}

TSharedPtr<FOdysseyPaletteDragDropOperation>
SOdysseyPaletteTreeView::CreateDragDropOperation() const
{
    if (mIsReadOnly)
        return nullptr;

    if ( !mPalette )
        return nullptr;

    TSharedRef<FOdysseyPaletteDragDropOperation> operation =  MakeShared<FOdysseyPaletteDragDropOperation>(mPalette, GetSelectedItems());
    operation->Construct();
    return operation;
}



TSharedRef<ITableRow>
SOdysseyPaletteTreeView::OnGenerateRow(UOdysseyPaletteEntry* iEntry, const TSharedRef<STableViewBase>& iOwnerTable)
{
    if (iEntry->IsA<UOdysseyPaletteEntryFolder>())
        return SNew(SOdysseyPaletteFolderRow, SharedThis(this), Cast<UOdysseyPaletteEntryFolder>(iEntry))
            .IsReadOnly(mIsReadOnly);

    if (iEntry->IsA<UOdysseyPaletteEntryColor>())
        return SNew(SOdysseyPaletteColorRow, SharedThis(this), Cast<UOdysseyPaletteEntryColor>(iEntry))
            .Set(mSet)
            .IsReadOnly(mIsReadOnly);

    return SNew(STableRow<UOdysseyPaletteEntry*>, iOwnerTable);
}

void
SOdysseyPaletteTreeView::OnSelectionChanged(UOdysseyPaletteEntry* iEntry, ESelectInfo::Type iSelectInfo)
{
    if (!mPalette)
        return;

    mSelectedEntry = iEntry;

    if (!iEntry || !iEntry->IsA<UOdysseyPaletteEntryColor>())
    {
        mOnCurrentColorEntryChanged.ExecuteIfBound(nullptr);
        return;
    }

    mOnCurrentColorEntryChanged.ExecuteIfBound(Cast<UOdysseyPaletteEntryColor>(iEntry));
}

void
SOdysseyPaletteTreeView::OnPaletteChanged()
{
    mPalette = mPaletteAttribute.Get();
    RefreshItemsSource();
}

void
SOdysseyPaletteTreeView::OnCurrentColorEntryChanged()
{
    bool canClearSelection = mCurrentColorEntry == mSelectedEntry;
    mCurrentColorEntry = mCurrentColorEntryAttribute.Get();

    if (!mCurrentColorEntry)
    {
        if (canClearSelection)
            ClearSelection();
        return;
    }

    if (!IsItemSelected(mCurrentColorEntry) && canClearSelection)
        ClearSelection();

    SetItemSelection(mCurrentColorEntry, true);
}

void
SOdysseyPaletteTreeView::RefreshItemsSource()
{
    mItemsSource->Reset();

    if (!mPalette)
        return;

    TArray<UOdysseyPaletteEntry*> colorAndFolderEntries;
    for ( UOdysseyPaletteEntry* entry : mPalette->GetRootEntries() )
    {
        if (!entry || (!entry->IsA<UOdysseyPaletteEntryColor>() && !entry->IsA<UOdysseyPaletteEntryFolder>()))
            continue;

        colorAndFolderEntries.Add(entry);
    }

    mItemsSource->Append(colorAndFolderEntries);
}

UOdysseyPalette*
SOdysseyPaletteTreeView::GetPalette() const
{
    return mPalette;
}

UOdysseyPaletteEntryColor*
SOdysseyPaletteTreeView::GetCurrentColorEntry() const
{
    return mCurrentColorEntry;
}

#undef LOCTEXT_NAMESPACE
