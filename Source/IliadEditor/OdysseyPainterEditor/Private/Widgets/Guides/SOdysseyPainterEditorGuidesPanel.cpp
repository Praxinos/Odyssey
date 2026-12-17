// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "SOdysseyPainterEditorGuidesPanel.h"

#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Input/DragAndDrop.h"
#include "IDetailsView.h"
#include "PropertyEditorModule.h"
#include "Modules/ModuleManager.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Text/SInlineEditableTextBlock.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/AppStyle.h"
#include "Widgets/Views/STreeView.h"
#include "Widgets/Views/STableRow.h"

#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorGuideDetailCustomization.h"
#include "OdysseyPainterEditorGuideFolder.h"
#include "OdysseyPainterEditorSource.h"
#include "OdysseyStyle.h"
#include "SOdysseyPainterEditorGuideTreeIcon.h"
#include "Shapes/OdysseyPainterEditorEllipseGuide.h"
#include "Shapes/OdysseyPainterEditorGridGuide.h"
#include "Shapes/OdysseyPainterEditorImageGuide.h"
#include "Shapes/OdysseyPainterEditorPerspectiveGuide.h"
#include "Shapes/OdysseyPainterEditorLineGuide.h"
#include "Tools/GuideEditTool/OdysseyPainterEditorGuideEditTool.h"

#define LOCTEXT_NAMESPACE "PainterEditorGuides"

FGuideReorderDragDropOp::FGuideReorderDragDropOp(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides)
{
    for (UOdysseyPainterEditorGuide* InGuide : InGuides)
        Guides.Add(InGuide);
}

void SOdysseyPainterEditorGuidesPanel::Construct(const FArguments& Args)
{
    mEditor = Args._Editor;
    FPropertyEditorModule& PropertyEditor = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
    FDetailsViewArgs DetailsArgs;
    DetailsArgs.bUpdatesFromSelection = false;
    DetailsArgs.bLockable = false;
    DetailsArgs.bAllowSearch = false;
    DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
    mDetailsView = PropertyEditor.CreateDetailView(DetailsArgs);
    // A locked guide shows its details read-only. It is unlocked from its row in the list.
    mDetailsView->SetIsPropertyEditingEnabledDelegate(FIsPropertyEditingEnabled::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::IsSelectedGuideEditable));
    mDetailsView->RegisterInstancedCustomPropertyLayout(UOdysseyPainterEditorGuide::StaticClass(), FOnGetDetailCustomizationInstance::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::CreateGuideDetails));

    mCommandList = MakeShared<FUICommandList>();
    mCommandList->MapAction(FGenericCommands::Get().Duplicate,
        FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::DuplicateSelectedGuides),
        FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::HasSelection));
    mCommandList->MapAction(FGenericCommands::Get().Delete,
        FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::DeleteSelectedGuides),
        FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::HasSelection));
    mCommandList->MapAction(FGenericCommands::Get().Rename,
        FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::RenameSelectedGuide),
        FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::IsSingleGuideSelected));
    mCommandList->MapAction(FGenericCommands::Get().Copy,
        FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::CopySelectedGuides),
        FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::HasSelection));
    mCommandList->MapAction(FGenericCommands::Get().Paste,
        FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::PasteGuides),
        FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::CanPasteGuides));

    SAssignNew(mTreeView, STreeView<TWeakObjectPtr<UOdysseyPainterEditorGuide>>)
        .TreeItemsSource(&mGuideItems)
        .SelectionMode(ESelectionMode::Multi)
        .OnGenerateRow(this, &SOdysseyPainterEditorGuidesPanel::MakeGuideRow)
        .OnGetChildren(this, &SOdysseyPainterEditorGuidesPanel::GetGuideChildren)
        .OnExpansionChanged(this, &SOdysseyPainterEditorGuidesPanel::SetFolderExpansion)
        .OnSelectionChanged(this, &SOdysseyPainterEditorGuidesPanel::SelectGuide)
        .OnContextMenuOpening(this, &SOdysseyPainterEditorGuidesPanel::MakeGuideContextMenu);

    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(6.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SComboButton)
                .ButtonContent()[ SNew(STextBlock).Text(LOCTEXT("add-guide", "Add Guide  +")) ]
                .MenuContent()
                [
                    MakeAddMenu()
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
            [
                SNew(SCheckBox)
                .IsEnabled_Lambda([this]() { return mEditor != nullptr; })
                .ToolTipText(LOCTEXT("guide-snapping-tooltip", "Brush and eraser strokes snap to the visible guides, each with the snapping mode set in its row"))
                .IsChecked(this, &SOdysseyPainterEditorGuidesPanel::GetGuideSnappingState)
                .OnCheckStateChanged(this, &SOdysseyPainterEditorGuidesPanel::SetGuideSnappingState)
                [
                    SNew(STextBlock).Text(LOCTEXT("guide-snapping", "Snapping"))
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right)
            [
                SNew(SButton)
                .IsEnabled_Lambda([this]()
                {
                    UOdysseyPainterEditorGuide* SelectedGuide = mSelectedGuide.Get();
                    return mEditor && SelectedGuide && !SelectedGuide->IsA<UOdysseyPainterEditorGuideFolder>() && SelectedGuide->IsVisibleRecursively() && !SelectedGuide->IsLockedRecursively();
                })
                .OnClicked(this, &SOdysseyPainterEditorGuidesPanel::ToggleViewportEditing)
                [
                    SNew(STextBlock).Text(this, &SOdysseyPainterEditorGuidesPanel::GetEditButtonText)
                ]
            ]
        ]
        + SVerticalBox::Slot().FillHeight(1.f)
        [
            SNew(SSplitter)
            .Orientation(Orient_Vertical)
            + SSplitter::Slot().Value(0.58f)
            [
                SNew(SBorder).Padding(2.f)
                [
                    mTreeView.ToSharedRef()
                ]
            ]
            + SSplitter::Slot().Value(0.42f)
            [
                SNew(SBorder).Padding(4.f)
                [
                    mDetailsView.ToSharedRef()
                ]
            ]
        ]
    ];

    if (mEditor)
        mEditor->OnSourceChanged().AddSP(this, &SOdysseyPainterEditorGuidesPanel::OnSourceChanged);

    Refresh();
}

void SOdysseyPainterEditorGuidesPanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

    // The shown geometry follows playback, scrubbing, and edits made in the viewport or the timeline.
    if (TSharedPtr<FOdysseyPainterEditorGuideDetailCustomization> GuideDetails = mGuideDetails.Pin())
        GuideDetails->RefreshState();

    if (mGuidePendingRename.IsValid())
    {
        const TWeakPtr<SInlineEditableTextBlock>* NameBoxReference = mNameBoxes.Find(mGuidePendingRename);
        const TSharedPtr<SInlineEditableTextBlock> NameBox = NameBoxReference ? NameBoxReference->Pin() : nullptr;
        if (NameBox.IsValid())
            NameBox->EnterEditingMode();
        mGuidePendingRename = nullptr;
    }
}

TSharedRef<IDetailCustomization> SOdysseyPainterEditorGuidesPanel::CreateGuideDetails()
{
    TSharedRef<FOdysseyPainterEditorGuideDetailCustomization> GuideDetails = MakeShared<FOdysseyPainterEditorGuideDetailCustomization>(TAttribute<int32>::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::GetDisplayedFrame));
    mGuideDetails = GuideDetails;
    return GuideDetails;
}

int32 SOdysseyPainterEditorGuidesPanel::GetDisplayedFrame() const
{
    return mEditor ? mEditor->GetDisplayedFrame() : INDEX_NONE;
}

bool SOdysseyPainterEditorGuidesPanel::IsSelectedGuideEditable() const
{
    const UOdysseyPainterEditorGuide* SelectedGuide = mSelectedGuide.Get();
    return SelectedGuide && !SelectedGuide->IsLockedRecursively();
}

void SOdysseyPainterEditorGuidesPanel::PostUndo(bool bSuccess)
{
    Refresh();
    if (mDetailsView.IsValid())
        mDetailsView->ForceRefresh();
}

void SOdysseyPainterEditorGuidesPanel::PostRedo(bool bSuccess)
{
    PostUndo(bSuccess);
}

void SOdysseyPainterEditorGuidesPanel::OnSourceChanged()
{
    FOdysseyPainterEditor* Editor = mEditor;
    const UOdysseyPainterEditorGuideEditTool* GuideEditTool = Editor ? Editor->GetGuideEditTool() : nullptr;
    if (GuideEditTool && Editor->GetCurrentTemporaryTool() == GuideEditTool)
        Editor->InactivateTemporaryTool();

    // Guides belong to the previous asset: drop the selection before rebuilding the list.
    mSelectedGuide = nullptr;
    if (mTreeView.IsValid())
        mTreeView->ClearSelection();
    if (mDetailsView.IsValid())
        mDetailsView->SetObject(nullptr);
    Refresh();
}

TSharedRef<SWidget> SOdysseyPainterEditorGuidesPanel::MakeAddMenu()
{
    FMenuBuilder MenuBuilder(true, nullptr);
    MenuBuilder.AddMenuEntry(LOCTEXT("add-guide-folder", "Folder"), FText(), FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.FolderClosed"), FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::AddGuide, UOdysseyPainterEditorGuideFolder::StaticClass())));
    MenuBuilder.AddMenuSeparator();
    MenuBuilder.AddMenuEntry(LOCTEXT("add-line-guide", "Line"), FText(), FSlateIcon(), FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::AddGuide, UOdysseyPainterEditorLineGuide::StaticClass())));
    MenuBuilder.AddMenuEntry(LOCTEXT("add-ellipse-guide", "Ellipse"), FText(), FSlateIcon(), FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::AddGuide, UOdysseyPainterEditorEllipseGuide::StaticClass())));
    MenuBuilder.AddMenuEntry(LOCTEXT("add-grid-guide", "Grid"), FText(), FSlateIcon(), FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::AddGuide, UOdysseyPainterEditorGridGuide::StaticClass())));
    MenuBuilder.AddMenuEntry(LOCTEXT("add-perspective-guide", "Perspective"), FText(), FSlateIcon(), FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::AddGuide, UOdysseyPainterEditorPerspectiveGuide::StaticClass())));
    MenuBuilder.AddMenuEntry(LOCTEXT("add-image-guide", "Image"), FText(), FSlateIcon(), FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::AddGuide, UOdysseyPainterEditorImageGuide::StaticClass())));
    return MenuBuilder.MakeWidget();
}

ECheckBoxState SOdysseyPainterEditorGuidesPanel::GetGuideSnappingState() const
{
    return mEditor && mEditor->IsGuideSnappingEnabled() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
}

void SOdysseyPainterEditorGuidesPanel::SetGuideSnappingState(ECheckBoxState InState)
{
    if (mEditor)
        mEditor->SetGuideSnappingEnabled(InState == ECheckBoxState::Checked);
}

void SOdysseyPainterEditorGuidesPanel::AddGuide(UClass* GuideClass)
{
    FScopedTransaction Transaction(LOCTEXT("add-guide-transaction", "Add Guide"));
    UOdysseyPainterEditorGuideTree* Tree = mEditor->FindOrCreateGuideTree();
    if (!Tree || !GuideClass || !GuideClass->IsChildOf(UOdysseyPainterEditorGuide::StaticClass()))
        return;

    // Guides at any depth are instanced beneath the tree, which finds their folder when needed.
    UOdysseyPainterEditorGuide* Guide = NewObject<UOdysseyPainterEditorGuide>(Tree, GuideClass, NAME_None, RF_Transactional);
    // Before the keys are added, so that they copy the placed geometry.
    const TSharedPtr<FOdysseyPainterEditorSource> Source = mEditor->GetSource();
    if (Source.IsValid())
        Guide->InitializeForTexture(FVector2D(Source->Width(), Source->Height()));
    AddMissingKeys(*Guide);
    InsertNextToSelection(*Tree, { Guide });
}

void SOdysseyPainterEditorGuidesPanel::InsertNextToSelection(UOdysseyPainterEditorGuideTree& InTree, TConstArrayView<UOdysseyPainterEditorGuide*> InGuides)
{
    TArray<UOdysseyPainterEditorGuide*> SelectedGuides;
    GetSelectedGuides(SelectedGuides);
    UOdysseyPainterEditorGuide* LastSelectedGuide = SelectedGuides.IsEmpty() ? nullptr : SelectedGuides.Last();

    UOdysseyPainterEditorGuideFolder* Parent = Cast<UOdysseyPainterEditorGuideFolder>(LastSelectedGuide);
    int32 Index = Parent ? Parent->Children.Num() : InTree.Guides.Num();
    if (LastSelectedGuide && !Parent)
    {
        Parent = InTree.FindParentFolder(LastSelectedGuide);
        Index = InTree.GetChildren(Parent).IndexOfByKey(LastSelectedGuide) + 1;
    }
    for (int32 GuideIndex = 0; GuideIndex < InGuides.Num(); ++GuideIndex)
        InTree.InsertGuide(InGuides[GuideIndex], Parent, Index + GuideIndex);
    InTree.MarkPackageDirty();
    Refresh();
    if (Parent && mTreeView.IsValid())
        mTreeView->SetItemExpansion(TWeakObjectPtr<UOdysseyPainterEditorGuide>(Parent), true);
    SelectGuides(InGuides);
}

void SOdysseyPainterEditorGuidesPanel::GetSelectedGuides(TArray<UOdysseyPainterEditorGuide*>& OutGuides) const
{
    const UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    if (!Tree || !mTreeView.IsValid())
        return;

    // The tree view's selection can still hold guides that an undo or a delete just removed: the tree leaves them out.
    TArray<UOdysseyPainterEditorGuide*> SelectedItems;
    for (const TWeakObjectPtr<UOdysseyPainterEditorGuide>& Item : mTreeView->GetSelectedItems())
    {
        if (UOdysseyPainterEditorGuide* Guide = Item.Get())
            SelectedItems.Add(Guide);
    }
    Tree->GetOutermostInOrder(SelectedItems, OutGuides);
}

void SOdysseyPainterEditorGuidesPanel::SelectGuides(TConstArrayView<UOdysseyPainterEditorGuide*> InGuides)
{
    if (!mTreeView.IsValid())
        return;

    mTreeView->ClearSelection();
    for (UOdysseyPainterEditorGuide* Guide : InGuides)
        mTreeView->SetItemSelection(TWeakObjectPtr<UOdysseyPainterEditorGuide>(Guide), true);
}

void SOdysseyPainterEditorGuidesPanel::AddMissingKeys(UOdysseyPainterEditorGuide& InGuide) const
{
    // In an animation, a guide always has at least one key, so it shows in the timeline's dope sheet.
    if (!mEditor || !mEditor->GetAnimation())
        return;

    if (UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(&InGuide))
    {
        for (UOdysseyPainterEditorGuide* Child : Folder->Children)
        {
            if (Child)
                AddMissingKeys(*Child);
        }
        return;
    }

    TArray<FOdysseyPainterEditorGuideKeyTime> KeyTimes;
    InGuide.GetKeyTimes(KeyTimes);
    if (KeyTimes.IsEmpty())
        InGuide.AddKey(FMath::Max(mEditor->GetDisplayedFrame(), 0));
}

TSharedRef<ITableRow> SOdysseyPainterEditorGuidesPanel::MakeGuideRow(TWeakObjectPtr<UOdysseyPainterEditorGuide> GuideReference, const TSharedRef<STableViewBase>& OwnerTable)
{
    UOdysseyPainterEditorGuide* Guide = GuideReference.Get();
    if (!Guide)
    {
        // Refresh() skips null guides, so this is not expected; show an empty row rather than crashing the editor.
        return SNew(STableRow<TWeakObjectPtr<UOdysseyPainterEditorGuide>>, OwnerTable);
    }

    const bool bIsFolder = Guide->IsA<UOdysseyPainterEditorGuideFolder>();
    TSharedRef<STableRow<TWeakObjectPtr<UOdysseyPainterEditorGuide>>> Row = SNew(STableRow<TWeakObjectPtr<UOdysseyPainterEditorGuide>>, OwnerTable)
        .OnCanAcceptDrop(this, &SOdysseyPainterEditorGuidesPanel::CanDropGuide)
        .OnAcceptDrop(this, &SOdysseyPainterEditorGuidesPanel::DropGuide)
        .OnDragDetected(this, &SOdysseyPainterEditorGuidesPanel::BeginGuideDrag, GuideReference);
    // The row's own expander would indent the whole row, buttons included. As in the layer stack, the buttons stay in
    // one column and only the type icon and the name are indented, by the tree icon placed before the name.
    Row->SetExpanderArrowVisibility(EVisibility::Collapsed);

    TSharedPtr<SInlineEditableTextBlock> NameBox;
    Row->SetContent(
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().Padding(2.f)
        [
            SNew(SButton)
            .ButtonStyle(&FOdysseyStyle::GetWidgetStyle<FButtonStyle>("SimpleButton.NoPadding"))
            .ToolTipText(this, &SOdysseyPainterEditorGuidesPanel::GetVisibilityTooltip, Guide)
            .OnClicked(this, &SOdysseyPainterEditorGuidesPanel::ToggleVisibility, Guide)
            [
                SNew(SImage)
                .Image(this, &SOdysseyPainterEditorGuidesPanel::GetVisibilityBrush, Guide)
                .ColorAndOpacity(FSlateColor::UseForeground())
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(2.f)
        [
            SNew(SButton)
            .ButtonStyle(&FOdysseyStyle::GetWidgetStyle<FButtonStyle>("SimpleButton.NoPadding"))
            .ToolTipText(this, &SOdysseyPainterEditorGuidesPanel::GetLockTooltip, Guide)
            .OnClicked(this, &SOdysseyPainterEditorGuidesPanel::ToggleLock, Guide)
            [
                SNew(SImage)
                .Image(this, &SOdysseyPainterEditorGuidesPanel::GetLockBrush, Guide)
                .ColorAndOpacity(FSlateColor::UseForeground())
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(2.f)
        [
            SNew(SButton)
            .ButtonStyle(&FOdysseyStyle::GetWidgetStyle<FButtonStyle>("SimpleButton.NoPadding"))
            .ToolTipText(this, &SOdysseyPainterEditorGuidesPanel::GetSnappingTooltip, Guide)
            // Guides that only support Off, such as images, have nothing to cycle through. Folders have no snapping at all.
            .IsEnabled(Guide->SupportsSnapping(EOdysseyPainterEditorGuideSnapping::Absolute))
            .Visibility(bIsFolder ? EVisibility::Hidden : EVisibility::Visible)
            .OnClicked(this, &SOdysseyPainterEditorGuidesPanel::CycleSnapping, Guide)
            [
                SNew(SImage)
                .Image(this, &SOdysseyPainterEditorGuidesPanel::GetSnappingBrush, Guide)
                .ColorAndOpacity(this, &SOdysseyPainterEditorGuidesPanel::GetSnappingColor)
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(FMargin(4.f, 0.f))
        [
            SNew(SOdysseyPainterEditorGuideTreeIcon, Row)
            .Image(this, &SOdysseyPainterEditorGuidesPanel::GetTypeBrush, Guide)
        ]
        + SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f).VAlign(VAlign_Center)
        [
            // As in the layer stack, a click on the name of the only selected guide starts editing it, so the first
            // click selects the guide and a later one renames it.
            SAssignNew(NameBox, SInlineEditableTextBlock)
            .Text(this, &SOdysseyPainterEditorGuidesPanel::GetGuideName, Guide)
            .OnTextCommitted(this, &SOdysseyPainterEditorGuidesPanel::RenameGuide, Guide)
            .IsSelected(Row, &STableRow<TWeakObjectPtr<UOdysseyPainterEditorGuide>>::IsSelectedExclusively)
        ]);
    mNameBoxes.Add(GuideReference, NameBox);
    return Row;
}

void SOdysseyPainterEditorGuidesPanel::GetGuideChildren(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>>& OutChildren) const
{
    const UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(Guide.Get());
    if (!Folder)
        return;

    for (UOdysseyPainterEditorGuide* Child : Folder->Children)
    {
        if (Child)
            OutChildren.Add(Child);
    }
}

void SOdysseyPainterEditorGuidesPanel::SetFolderExpansion(TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide, bool bInExpanded)
{
    // A view state, like a scroll position: not undoable and not enough to dirty the asset.
    if (UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(Guide.Get()))
        Folder->bExpanded = bInExpanded;
}

void SOdysseyPainterEditorGuidesPanel::RestoreFolderExpansion()
{
    const UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    if (!Tree || !mTreeView.IsValid())
        return;

    Tree->VisitGuides([this](UOdysseyPainterEditorGuide& InGuide, int32)
    {
        if (const UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(&InGuide))
            mTreeView->SetItemExpansion(TWeakObjectPtr<UOdysseyPainterEditorGuide>(&InGuide), Folder->bExpanded);
        return EOdysseyPainterEditorGuideVisit::Continue;
    });
}

TOptional<EItemDropZone> SOdysseyPainterEditorGuidesPanel::CanDropGuide(const FDragDropEvent& Event, EItemDropZone Zone, TWeakObjectPtr<UOdysseyPainterEditorGuide> TargetGuideReference)
{
    const UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    const UOdysseyPainterEditorGuide* TargetGuide = TargetGuideReference.Get();
    if (!Tree || !TargetGuide)
        return TOptional<EItemDropZone>();

    TArray<UOdysseyPainterEditorGuide*> DraggedGuides;
    GetDraggedGuides(Event, *Tree, DraggedGuides);
    if (!CanDropGuidesAt(*Tree, DraggedGuides, *TargetGuide))
        return TOptional<EItemDropZone>();
    // Only folders accept guides onto them.
    if (Zone == EItemDropZone::OntoItem && !TargetGuide->IsA<UOdysseyPainterEditorGuideFolder>())
        return TOptional<EItemDropZone>();
    return Zone;
}

FReply SOdysseyPainterEditorGuidesPanel::DropGuide(const FDragDropEvent& Event, EItemDropZone Zone, TWeakObjectPtr<UOdysseyPainterEditorGuide> TargetGuideReference)
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor->GetGuideTree();
    UOdysseyPainterEditorGuide* TargetGuide = TargetGuideReference.Get();
    if (!Tree || !TargetGuide || !Tree->Contains(TargetGuide))
        return FReply::Unhandled();

    TArray<UOdysseyPainterEditorGuide*> DraggedGuides;
    GetDraggedGuides(Event, *Tree, DraggedGuides);
    if (!CanDropGuidesAt(*Tree, DraggedGuides, *TargetGuide))
        return FReply::Unhandled();

    FScopedTransaction Transaction(DraggedGuides.Num() > 1 ? LOCTEXT("move-guides-transaction", "Move Guides") : LOCTEXT("move-guide-transaction", "Move Guide"));
    // Removing first means the target's index below already accounts for the dragged guides leaving the same folder.
    // The target stays in the tree, since it is neither dragged nor inside a dragged folder.
    for (UOdysseyPainterEditorGuide* DraggedGuide : DraggedGuides)
        Tree->RemoveGuide(DraggedGuide);

    UOdysseyPainterEditorGuideFolder* TargetFolder = Cast<UOdysseyPainterEditorGuideFolder>(TargetGuide);
    const bool bDropOntoFolder = Zone == EItemDropZone::OntoItem && TargetFolder;
    UOdysseyPainterEditorGuideFolder* Parent = bDropOntoFolder ? TargetFolder : Tree->FindParentFolder(TargetGuide);
    int32 Index = bDropOntoFolder ? TargetFolder->Children.Num() : Tree->GetChildren(Parent).IndexOfByKey(TargetGuide);
    if (Zone == EItemDropZone::BelowItem)
        ++Index;
    for (int32 i = 0; i < DraggedGuides.Num(); ++i)
        Tree->InsertGuide(DraggedGuides[i], Parent, Index + i);
    Tree->MarkPackageDirty();
    Refresh();
    if (bDropOntoFolder && mTreeView.IsValid())
        mTreeView->SetItemExpansion(TargetGuideReference, true);
    SelectGuides(DraggedGuides);
    return FReply::Handled();
}

FReply SOdysseyPainterEditorGuidesPanel::BeginGuideDrag(const FGeometry&, const FPointerEvent& Event, TWeakObjectPtr<UOdysseyPainterEditorGuide> Guide)
{
    if (!Event.IsMouseButtonDown(EKeys::LeftMouseButton) || !Guide.IsValid())
        return FReply::Unhandled();

    // Dragging a selected row moves the whole selection, as in the layer stack. Dragging another row moves only that row.
    TArray<UOdysseyPainterEditorGuide*> DraggedGuides;
    if (mTreeView.IsValid() && mTreeView->IsItemSelected(Guide))
        GetSelectedGuides(DraggedGuides);
    if (DraggedGuides.IsEmpty())
        DraggedGuides.Add(Guide.Get());

    TSharedRef<FGuideReorderDragDropOp> Operation = MakeShared<FGuideReorderDragDropOp>(DraggedGuides);
    Operation->Construct();
    return FReply::Handled().BeginDragDrop(Operation);
}

void SOdysseyPainterEditorGuidesPanel::GetDraggedGuides(const FDragDropEvent& Event, const UOdysseyPainterEditorGuideTree& Tree, TArray<UOdysseyPainterEditorGuide*>& OutGuides) const
{
    const TSharedPtr<FGuideReorderDragDropOp> Operation = Event.GetOperationAs<FGuideReorderDragDropOp>();
    if (!Operation.IsValid())
        return;
    for (const TWeakObjectPtr<UOdysseyPainterEditorGuide>& GuideReference : Operation->Guides)
    {
        UOdysseyPainterEditorGuide* Guide = GuideReference.Get();
        if (Guide && Tree.Contains(Guide))
            OutGuides.Add(Guide);
    }
}

bool SOdysseyPainterEditorGuidesPanel::CanDropGuidesAt(const UOdysseyPainterEditorGuideTree& Tree, TConstArrayView<UOdysseyPainterEditorGuide*> DraggedGuides, const UOdysseyPainterEditorGuide& TargetGuide)
{
    if (DraggedGuides.IsEmpty())
        return false;
    for (const UOdysseyPainterEditorGuide* DraggedGuide : DraggedGuides)
    {
        // A folder cannot go inside itself, at any depth.
        if (DraggedGuide == &TargetGuide || Tree.IsInside(&TargetGuide, DraggedGuide))
            return false;
    }
    return true;
}

void SOdysseyPainterEditorGuidesPanel::SelectGuide(TWeakObjectPtr<UOdysseyPainterEditorGuide>, ESelectInfo::Type)
{
    // The Details view and the viewport edit show one guide: they follow the selection only while it holds a single one.
    const TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>> SelectedItems = mTreeView.IsValid() ? mTreeView->GetSelectedItems() : TArray<TWeakObjectPtr<UOdysseyPainterEditorGuide>>();
    UOdysseyPainterEditorGuide* SelectedGuide = SelectedItems.Num() == 1 ? SelectedItems[0].Get() : nullptr;
    mSelectedGuide = SelectedGuide;
    if (mDetailsView.IsValid())
        mDetailsView->SetObject(SelectedGuide);
    FOdysseyPainterEditor* Editor = mEditor;
    UOdysseyPainterEditorGuideEditTool* GuideEditTool = Editor ? Editor->GetGuideEditTool() : nullptr;
    if (GuideEditTool && Editor->GetCurrentTemporaryTool() == GuideEditTool)
    {
        GuideEditTool->SetGuide(SelectedGuide);
        // The viewport edit stops when the newly selected guide is locked or hidden, or when several are selected.
        if (!GuideEditTool->IsActivable())
            Editor->InactivateTemporaryTool();
    }
}

FReply SOdysseyPainterEditorGuidesPanel::ToggleVisibility(UOdysseyPainterEditorGuide* Guide)
{
    FScopedTransaction Transaction(LOCTEXT("toggle-guide-visibility-transaction", "Toggle Guide Visibility"));
    Guide->Modify();
    Guide->bVisible = !Guide->bVisible;
    Guide->MarkPackageDirty();
    Refresh();
    // Hiding a folder also hides the guide being edited when it is inside.
    StopHiddenGuideEditing();
    return FReply::Handled();
}

FReply SOdysseyPainterEditorGuidesPanel::ToggleLock(UOdysseyPainterEditorGuide* Guide)
{
    FOdysseyPainterEditor* Editor = mEditor;
    FScopedTransaction Transaction(LOCTEXT("toggle-guide-lock-transaction", "Toggle Guide Lock"));
    Guide->Modify();
    Guide->bLocked = !Guide->bLocked;
    Guide->MarkPackageDirty();
    Refresh();
    // Locking a folder also locks the guide being edited when it is inside.
    const UOdysseyPainterEditorGuideEditTool* GuideEditTool = Editor ? Editor->GetGuideEditTool() : nullptr;
    if (GuideEditTool && Editor->GetCurrentTemporaryTool() == GuideEditTool && !GuideEditTool->IsActivable())
        Editor->InactivateTemporaryTool();
    return FReply::Handled();
}

FReply SOdysseyPainterEditorGuidesPanel::CycleSnapping(UOdysseyPainterEditorGuide* Guide)
{
    // Off is supported by every guide, so the loop ends.
    EOdysseyPainterEditorGuideSnapping Snapping = GetNextSnapping(Guide->Snapping);
    while (!Guide->SupportsSnapping(Snapping))
        Snapping = GetNextSnapping(Snapping);

    FScopedTransaction Transaction(LOCTEXT("change-guide-snapping-transaction", "Change Guide Snapping"));
    Guide->Modify();
    Guide->Snapping = Snapping;
    Guide->MarkPackageDirty();
    return FReply::Handled();
}

EOdysseyPainterEditorGuideSnapping SOdysseyPainterEditorGuidesPanel::GetNextSnapping(EOdysseyPainterEditorGuideSnapping InSnapping)
{
    switch (InSnapping)
    {
        case EOdysseyPainterEditorGuideSnapping::Off:
            return EOdysseyPainterEditorGuideSnapping::Absolute;
        case EOdysseyPainterEditorGuideSnapping::Absolute:
            return EOdysseyPainterEditorGuideSnapping::Relative;
        case EOdysseyPainterEditorGuideSnapping::Relative:
            return EOdysseyPainterEditorGuideSnapping::Off;
    }
    return EOdysseyPainterEditorGuideSnapping::Off;
}

TSharedPtr<SWidget> SOdysseyPainterEditorGuidesPanel::MakeGuideContextMenu()
{
    // A right click on a row selects it first. Entries that need a selection are disabled without one.
    FMenuBuilder MenuBuilder(true, mCommandList);
    MenuBuilder.AddMenuEntry(FGenericCommands::Get().Rename);
    MenuBuilder.AddMenuEntry(FGenericCommands::Get().Duplicate);
    MenuBuilder.AddMenuEntry(FGenericCommands::Get().Delete);
    MenuBuilder.AddSeparator();
    MenuBuilder.AddMenuEntry(FGenericCommands::Get().Copy);
    MenuBuilder.AddMenuEntry(FGenericCommands::Get().Paste);
    MenuBuilder.AddSeparator();
    MenuBuilder.AddMenuEntry(
        LOCTEXT("group-guide", "Group into Folder"),
        LOCTEXT("group-guide-tooltip", "Puts the selected guides in a new folder"),
        FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.FolderClosed"),
        FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::GroupSelectedGuides), FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::HasSelection)));
    MenuBuilder.AddMenuEntry(
        LOCTEXT("ungroup-guide-folder", "Ungroup Folder"),
        LOCTEXT("ungroup-guide-folder-tooltip", "Replaces the folder with its content"),
        FSlateIcon(),
        FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::UngroupSelectedFolder), FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::IsFolderSelected)));
    MenuBuilder.AddSeparator();
    MenuBuilder.AddMenuEntry(
        LOCTEXT("show-only-guide", "Show Only Selected"),
        LOCTEXT("show-only-guide-tooltip", "Hides every guide that is not selected"),
        FSlateIcon(),
        FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::ShowOnlySelectedGuides), FCanExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::HasSelection)));
    MenuBuilder.AddMenuEntry(
        LOCTEXT("show-all-guides", "Show All"),
        LOCTEXT("show-all-guides-tooltip", "Shows every guide and folder"),
        FSlateIcon(),
        FUIAction(FExecuteAction::CreateSP(this, &SOdysseyPainterEditorGuidesPanel::ShowAllGuides)));
    return MenuBuilder.MakeWidget();
}

bool SOdysseyPainterEditorGuidesPanel::HasSelection() const
{
    TArray<UOdysseyPainterEditorGuide*> SelectedGuides;
    GetSelectedGuides(SelectedGuides);
    return !SelectedGuides.IsEmpty();
}

bool SOdysseyPainterEditorGuidesPanel::IsSingleGuideSelected() const
{
    return mSelectedGuide.IsValid();
}

bool SOdysseyPainterEditorGuidesPanel::IsFolderSelected() const
{
    const UOdysseyPainterEditorGuide* SelectedGuide = mSelectedGuide.Get();
    return SelectedGuide && SelectedGuide->IsA<UOdysseyPainterEditorGuideFolder>();
}

bool SOdysseyPainterEditorGuidesPanel::CanPasteGuides() const
{
    // Pasting into an asset that cannot hold guides does nothing.
    return !GuideClipboard.IsEmpty() && mEditor;
}

void SOdysseyPainterEditorGuidesPanel::RenameSelectedGuide()
{
    mGuidePendingRename = mSelectedGuide;
}

void SOdysseyPainterEditorGuidesPanel::CopySelectedGuides()
{
    TArray<UOdysseyPainterEditorGuide*> SelectedGuides;
    GetSelectedGuides(SelectedGuides);
    if (SelectedGuides.IsEmpty())
        return;

    for (UOdysseyPainterEditorGuide* Copy : GuideClipboard)
        Copy->RemoveFromRoot();
    GuideClipboard.Reset();
    // The copies are transient: they are never saved, and Paste copies them again into the target tree.
    for (const UOdysseyPainterEditorGuide* Guide : SelectedGuides)
    {
        UOdysseyPainterEditorGuide* Copy = UOdysseyPainterEditorGuideTree::CopyGuide(*Guide, GetTransientPackage());
        Copy->AddToRoot();
        GuideClipboard.Add(Copy);
    }
}

void SOdysseyPainterEditorGuidesPanel::PasteGuides()
{
    if (GuideClipboard.IsEmpty() || !mEditor)
        return;

    FScopedTransaction Transaction(LOCTEXT("paste-guide-transaction", "Paste Guides"));
    UOdysseyPainterEditorGuideTree* Tree = mEditor->FindOrCreateGuideTree();
    if (!Tree)
        return;

    TArray<UOdysseyPainterEditorGuide*> Guides;
    for (const UOdysseyPainterEditorGuide* Copy : GuideClipboard)
    {
        UOdysseyPainterEditorGuide* Guide = UOdysseyPainterEditorGuideTree::CopyGuide(*Copy, Tree);
        AddMissingKeys(*Guide);
        Guides.Add(Guide);
    }
    InsertNextToSelection(*Tree, Guides);
}

void SOdysseyPainterEditorGuidesPanel::GroupSelectedGuides()
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    TArray<UOdysseyPainterEditorGuide*> SelectedGuides;
    GetSelectedGuides(SelectedGuides);
    if (!Tree || SelectedGuides.IsEmpty())
        return;

    FScopedTransaction Transaction(LOCTEXT("group-guide-transaction", "Group Guides"));
    UOdysseyPainterEditorGuideFolder* Folder = Tree->GroupGuides(SelectedGuides);
    if (!Folder)
        return;

    Tree->MarkPackageDirty();
    Refresh();
    if (mTreeView.IsValid())
        mTreeView->SetItemExpansion(TWeakObjectPtr<UOdysseyPainterEditorGuide>(Folder), true);
    SelectGuides({ Folder });
}

void SOdysseyPainterEditorGuidesPanel::UngroupSelectedFolder()
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    UOdysseyPainterEditorGuideFolder* Folder = Cast<UOdysseyPainterEditorGuideFolder>(mSelectedGuide.Get());
    if (!Tree || !Folder)
        return;

    FScopedTransaction Transaction(LOCTEXT("ungroup-guide-folder-transaction", "Ungroup Folder"));
    if (!Tree->UngroupFolder(Folder))
        return;

    // The folder may have been hiding or locking its content: ungrouped guides follow their own state again.
    Tree->MarkPackageDirty();
    Refresh();
}

void SOdysseyPainterEditorGuidesPanel::ShowOnlySelectedGuides()
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    TArray<UOdysseyPainterEditorGuide*> SelectedGuides;
    GetSelectedGuides(SelectedGuides);
    if (!Tree || SelectedGuides.IsEmpty())
        return;

    FScopedTransaction Transaction(LOCTEXT("show-only-guide-transaction", "Show Only Selected Guides"));
    Tree->ShowOnly(SelectedGuides);
    Tree->MarkPackageDirty();
    Refresh();
    StopHiddenGuideEditing();
}

void SOdysseyPainterEditorGuidesPanel::ShowAllGuides()
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    if (!Tree)
        return;

    FScopedTransaction Transaction(LOCTEXT("show-all-guides-transaction", "Show All Guides"));
    Tree->ShowAll();
    Tree->MarkPackageDirty();
    Refresh();
}

void SOdysseyPainterEditorGuidesPanel::StopHiddenGuideEditing()
{
    FOdysseyPainterEditor* Editor = mEditor;
    const UOdysseyPainterEditorGuideEditTool* GuideEditTool = Editor ? Editor->GetGuideEditTool() : nullptr;
    if (GuideEditTool && Editor->GetCurrentTemporaryTool() == GuideEditTool && !GuideEditTool->IsActivable())
        Editor->InactivateTemporaryTool();
}

void SOdysseyPainterEditorGuidesPanel::DuplicateSelectedGuides()
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    TArray<UOdysseyPainterEditorGuide*> SelectedGuides;
    GetSelectedGuides(SelectedGuides);
    if (!Tree || SelectedGuides.IsEmpty())
        return;

    FScopedTransaction Transaction(LOCTEXT("duplicate-guide-transaction", "Duplicate Guides"));
    TArray<UOdysseyPainterEditorGuide*> Copies;
    for (UOdysseyPainterEditorGuide* Guide : SelectedGuides)
    {
        if (UOdysseyPainterEditorGuide* Copy = Tree->DuplicateGuide(Guide))
            Copies.Add(Copy);
    }

    Tree->MarkPackageDirty();
    Refresh();
    SelectGuides(Copies);
}

void SOdysseyPainterEditorGuidesPanel::DeleteSelectedGuides()
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor ? mEditor->GetGuideTree() : nullptr;
    TArray<UOdysseyPainterEditorGuide*> SelectedGuides;
    GetSelectedGuides(SelectedGuides);
    if (!Tree || SelectedGuides.IsEmpty())
        return;

    FScopedTransaction Transaction(LOCTEXT("delete-guides-transaction", "Delete Guides"));
    for (UOdysseyPainterEditorGuide* Guide : SelectedGuides)
        Tree->RemoveGuide(Guide);
    Tree->MarkPackageDirty();
    mTreeView->ClearSelection();
    // Refresh() stops the viewport edit when its guide was among the deleted ones.
    Refresh();
}

FReply SOdysseyPainterEditorGuidesPanel::OnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    // Reached when the tree has the focus and does not use the key; a name being edited keeps its own Delete key.
    if (mCommandList.IsValid() && mCommandList->ProcessCommandBindings(InKeyEvent))
        return FReply::Handled();
    return SCompoundWidget::OnKeyDown(InGeometry, InKeyEvent);
}

FReply SOdysseyPainterEditorGuidesPanel::ToggleViewportEditing()
{
    FOdysseyPainterEditor* Editor = mEditor;
    UOdysseyPainterEditorGuide* SelectedGuide = mSelectedGuide.Get();
    if (!Editor || !SelectedGuide)
        return FReply::Unhandled();
    UOdysseyPainterEditorGuideEditTool* Tool = Editor->GetGuideEditTool();
    if (!Tool)
        return FReply::Unhandled();
    if (Editor->GetCurrentTemporaryTool() == Tool)
    {
        Editor->InactivateTemporaryTool();
    }
    else
    {
        Tool->SetGuide(SelectedGuide);
        Editor->ActivateTemporaryTool(Tool);
    }
    return FReply::Handled();
}

FText SOdysseyPainterEditorGuidesPanel::GetGuideName(UOdysseyPainterEditorGuide* Guide) const
{
    return Guide ? Guide->Name : FText::GetEmpty();
}

const FSlateBrush* SOdysseyPainterEditorGuidesPanel::GetVisibilityBrush(UOdysseyPainterEditorGuide* Guide) const
{
    return FOdysseyStyle::GetBrush(Guide && Guide->bVisible ? "OdysseyLayerStack.Visible16" : "OdysseyLayerStack.NotVisible16");
}

const FSlateBrush* SOdysseyPainterEditorGuidesPanel::GetLockBrush(UOdysseyPainterEditorGuide* Guide) const
{
    return FOdysseyStyle::GetBrush(Guide && Guide->bLocked ? "OdysseyLayerStack.Locked16" : "OdysseyLayerStack.Unlocked16");
}

FText SOdysseyPainterEditorGuidesPanel::GetVisibilityTooltip(UOdysseyPainterEditorGuide* Guide) const
{
    return Guide && Guide->bVisible ? LOCTEXT("hide-guide-tooltip", "Hide guide") : LOCTEXT("show-guide-tooltip", "Show guide");
}

FText SOdysseyPainterEditorGuidesPanel::GetLockTooltip(UOdysseyPainterEditorGuide* Guide) const
{
    return Guide && Guide->bLocked ? LOCTEXT("unlock-guide-tooltip", "Unlock guide") : LOCTEXT("lock-guide-tooltip", "Lock guide");
}

const FSlateBrush* SOdysseyPainterEditorGuidesPanel::GetSnappingBrush(UOdysseyPainterEditorGuide* Guide) const
{
    if (!Guide)
        return FOdysseyStyle::GetNoBrush();

    switch (Guide->Snapping)
    {
        case EOdysseyPainterEditorGuideSnapping::Off:
            return FOdysseyStyle::GetBrush("PainterEditor.Guides.SnappingOff16");
        case EOdysseyPainterEditorGuideSnapping::Absolute:
            return FOdysseyStyle::GetBrush("PainterEditor.Guides.SnappingAbsolute16");
        case EOdysseyPainterEditorGuideSnapping::Relative:
            return FOdysseyStyle::GetBrush("PainterEditor.Guides.SnappingRelative16");
    }
    return FOdysseyStyle::GetNoBrush();
}

FText SOdysseyPainterEditorGuidesPanel::GetSnappingTooltip(UOdysseyPainterEditorGuide* Guide) const
{
    if (!Guide)
        return FText::GetEmpty();

    switch (Guide->Snapping)
    {
        case EOdysseyPainterEditorGuideSnapping::Off:
            return LOCTEXT("guide-snapping-off-tooltip", "Snapping off: strokes ignore this guide.\nClick to change the snapping mode.");
        case EOdysseyPainterEditorGuideSnapping::Absolute:
            return LOCTEXT("guide-snapping-absolute-tooltip", "Absolute snapping: strokes follow the exact shape of this guide.\nClick to change the snapping mode.");
        case EOdysseyPainterEditorGuideSnapping::Relative:
            return LOCTEXT("guide-snapping-relative-tooltip", "Relative snapping: strokes follow a shape derived from this guide, such as a parallel line.\nClick to change the snapping mode.");
    }
    return FText::GetEmpty();
}

FSlateColor SOdysseyPainterEditorGuidesPanel::GetSnappingColor() const
{
    if (mEditor && mEditor->IsGuideSnappingEnabled())
        return FSlateColor::UseForeground();
    return FSlateColor::UseSubduedForeground();
}

const FSlateBrush* SOdysseyPainterEditorGuidesPanel::GetTypeBrush(UOdysseyPainterEditorGuide* Guide) const
{
    if (!Guide)
        return FOdysseyStyle::GetNoBrush();

    switch (Guide->GetGuideType())
    {
    case EOdysseyPainterEditorGuideType::Line:
        return FOdysseyStyle::GetBrush("Shapes.Line");
    case EOdysseyPainterEditorGuideType::Ellipse:
        return FOdysseyStyle::GetBrush("Shapes.Ellipse_Filled");
    case EOdysseyPainterEditorGuideType::Grid:
        return FOdysseyStyle::GetBrush("PainterEditor.Guides.Grid16");
    case EOdysseyPainterEditorGuideType::Perspective:
        return FOdysseyStyle::GetBrush("PainterEditor.Guides.Perspective16");
    case EOdysseyPainterEditorGuideType::Image:
        return FOdysseyStyle::GetBrush("PainterEditor.Guides.Image16");
    case EOdysseyPainterEditorGuideType::Folder:
        return FAppStyle::GetBrush(CastChecked<UOdysseyPainterEditorGuideFolder>(Guide)->bExpanded ? "Icons.FolderOpen" : "Icons.FolderClosed");
    default:
        return FOdysseyStyle::GetNoBrush();
    }
}

void SOdysseyPainterEditorGuidesPanel::RenameGuide(const FText& NewName, ETextCommit::Type, UOdysseyPainterEditorGuide* Guide)
{
    if (Guide && Guide->Name.ToString() != NewName.ToString())
    {
        FScopedTransaction Transaction(LOCTEXT("rename-guide-transaction", "Rename Guide"));
        Guide->Modify();
        Guide->Name = NewName;
        Guide->MarkPackageDirty();
        if (mTreeView.IsValid()) mTreeView->RequestListRefresh();
    }
}

FText SOdysseyPainterEditorGuidesPanel::GetEditButtonText() const
{
    FOdysseyPainterEditor* Editor = mEditor;
    return Editor && Editor->GetCurrentTemporaryTool() == Editor->GetGuideEditTool()
        ? LOCTEXT("stop-editing-in-viewport", "Stop editing")
        : LOCTEXT("edit-in-viewport", "Edit in viewport");
}

void SOdysseyPainterEditorGuidesPanel::Refresh()
{
    UOdysseyPainterEditorGuideTree* Tree = mEditor->GetGuideTree();
    mGuideItems.Reset();
    if (Tree)
    {
        for (UOdysseyPainterEditorGuide* Guide : Tree->Guides)
        {
            if (Guide)
            {
                mGuideItems.Add(Guide);
            }
        }
    }

    // The edited guide may have been removed by a delete, an undo/redo or a source change.
    FOdysseyPainterEditor* Editor = mEditor;
    UOdysseyPainterEditorGuideEditTool* GuideEditTool = Editor ? Editor->GetGuideEditTool() : nullptr;
    if (GuideEditTool && Editor->GetCurrentTemporaryTool() == GuideEditTool && (!Tree || !Tree->Contains(GuideEditTool->GetGuide())))
        Editor->InactivateTemporaryTool();

    // So may the selected guides. Deselecting them updates the Details view through SelectGuide.
    if (mTreeView.IsValid())
    {
        for (const TWeakObjectPtr<UOdysseyPainterEditorGuide>& Item : mTreeView->GetSelectedItems())
        {
            if (!Tree || !Tree->Contains(Item.Get()))
                mTreeView->SetItemSelection(Item, false);
        }
    }

    RestoreFolderExpansion();
    if (mTreeView.IsValid())
        mTreeView->RequestTreeRefresh();
}

#undef LOCTEXT_NAMESPACE
