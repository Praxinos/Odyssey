// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuideDetailCustomization.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "OdysseyPainterEditorGuide.h"
#include "PropertyHandle.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "PainterEditorGuideDetails"

FOdysseyPainterEditorGuideDetailCustomization::FOdysseyPainterEditorGuideDetailCustomization(const TAttribute<int32>& InFrame)
    : mFrame(InFrame)
{
}

void FOdysseyPainterEditorGuideDetailCustomization::CustomizeDetails(IDetailLayoutBuilder& InDetailBuilder)
{
    TArray<TWeakObjectPtr<UObject>> Objects;
    InDetailBuilder.GetObjectsBeingCustomized(Objects);
    // The Guides panel edits one guide at a time.
    if (Objects.Num() != 1)
        return;

    UOdysseyPainterEditorGuide* Guide = Cast<UOdysseyPainterEditorGuide>(Objects[0].Get());
    if (!Guide)
        return;

    const UScriptStruct* StateStruct = Guide->GetStateStruct();
    if (!StateStruct)
        return;

    // The static geometry property only applies without keys: replace it with the geometry evaluated at the frame.
    // Hiding it also hides its fields, as long as it does not use ShowOnlyInnerProperties, which turns them into separate rows.
    FName CategoryName = NAME_None;
    for (TFieldIterator<FStructProperty> It(Guide->GetClass()); It; ++It)
    {
        if (It->Struct != StateStruct)
            continue;

        const TSharedRef<IPropertyHandle> StateHandle = InDetailBuilder.GetProperty(It->GetFName(), It->GetOwnerClass());
        CategoryName = StateHandle->GetDefaultCategoryName();
        InDetailBuilder.HideProperty(StateHandle);
    }

    mGuide = Guide;
    mState = MakeShared<FStructOnScope>(StateStruct);
    RefreshState();

    IDetailCategoryBuilder& Category = InDetailBuilder.EditCategory(CategoryName);
    const TArray<TSharedPtr<IPropertyHandle>> Handles = Category.AddAllExternalStructureProperties(mState.ToSharedRef());
    const FSimpleDelegate OnStateChanged = FSimpleDelegate::CreateSP(this, &FOdysseyPainterEditorGuideDetailCustomization::ApplyState);
    for (const TSharedPtr<IPropertyHandle>& Handle : Handles)
    {
        Handle->SetOnPropertyValueChanged(OnStateChanged);
        // Struct properties such as FVector2D are edited through their X and Y children.
        Handle->SetOnChildPropertyValueChanged(OnStateChanged);
    }
}

void FOdysseyPainterEditorGuideDetailCustomization::RefreshState()
{
    const UOdysseyPainterEditorGuide* Guide = mGuide.Get();
    const int32 Frame = mFrame.Get();
    if (!Guide || !mState.IsValid() || Frame == INDEX_NONE)
        return;

    Guide->CopyStateAt(Frame, *mState);
}

void FOdysseyPainterEditorGuideDetailCustomization::ApplyState()
{
    UOdysseyPainterEditorGuide* Guide = mGuide.Get();
    const int32 Frame = mFrame.Get();
    if (!Guide || !mState.IsValid() || Frame == INDEX_NONE)
        return;

    // Merges into the property editor's transaction when one is open, such as during a slider drag.
    FScopedTransaction Transaction(LOCTEXT("edit-guide-geometry-transaction", "Edit Guide Geometry"));
    Guide->Modify();
    Guide->SetStateAt(Frame, *mState);
    Guide->MarkPackageDirty();
}

#undef LOCTEXT_NAMESPACE
