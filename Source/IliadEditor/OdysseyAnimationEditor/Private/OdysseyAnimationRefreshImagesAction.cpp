// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationRefreshImagesAction.h"

#include "ContentBrowserMenuContexts.h"
#include "ToolMenus.h"
#include "UObject/UObjectIterator.h"

#include "OdysseyAnimation.h"

#define LOCTEXT_NAMESPACE "AnimationEditor"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyAnimationRefreshImages, Log, All);

void
FOdysseyAnimationRefreshImagesAction::Start()
{
    const FSimpleMulticastDelegate::FDelegate MenuCallback = FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FOdysseyAnimationRefreshImagesAction::RegisterMenu);
    UToolMenus::RegisterStartupCallback(MenuCallback);
}

void
FOdysseyAnimationRefreshImagesAction::Stop()
{
    UToolMenus::UnRegisterStartupCallback(this);
    UToolMenus::UnregisterOwner(this);
}

void
FOdysseyAnimationRefreshImagesAction::RegisterMenu()
{
    FToolMenuOwnerScoped OwnerScoped(this);
    UToolMenus* const ToolMenus = UToolMenus::Get();
    UToolMenu* const Menu = ToolMenus->ExtendMenu("ContentBrowser.AssetContextMenu.AssetActionsSubMenu");
    FToolMenuSection& Section = Menu->FindOrAddSection("AssetActionsSection");
    const FNewToolMenuSectionDelegate AddEntry = FNewToolMenuSectionDelegate::CreateStatic(&FOdysseyAnimationRefreshImagesAction::AddMenuEntry);
    Section.AddDynamicEntry("OdysseyAnimationRefreshImages", AddEntry);
}

void
FOdysseyAnimationRefreshImagesAction::AddMenuEntry(FToolMenuSection& Section)
{
    // The sub-menu is shared by every asset class: the entry shows only when the whole selection is animations.
    const UContentBrowserAssetContextMenuContext* const AssetContext = Section.FindContext<UContentBrowserAssetContextMenuContext>();
    if (!AssetContext)
    {
        return;
    }

    const UClass* const CommonClass = AssetContext->CommonClass;
    if (!CommonClass)
    {
        return;
    }

    const UClass* const AnimationClass = UOdysseyAnimation::StaticClass();
    if (!CommonClass->IsChildOf(AnimationClass))
    {
        return;
    }

    FToolUIAction Action;
    Action.ExecuteAction = FToolMenuExecuteAction::CreateStatic(&FOdysseyAnimationRefreshImagesAction::MarkSelectedAnimations);
    Section.AddMenuEntry(
        "OdysseyAnimationRefreshImages",
        LOCTEXT("asset-action.refresh-images.name", "Refresh Animation Images"),
        LOCTEXT("asset-action.refresh-images.tooltip", "Renders every image of the animation again at its next save. The images of an animation are normally rendered automatically when it is saved: use this only when its saved images look wrong."),
        FSlateIcon(),
        Action);
}

void
FOdysseyAnimationRefreshImagesAction::MarkSelectedAnimations(const FToolMenuContext& Context)
{
    const UContentBrowserAssetContextMenuContext* const AssetContext = UContentBrowserAssetContextMenuContext::FindContextWithAssets(Context);
    if (!AssetContext)
    {
        return;
    }

    const TArray<UOdysseyAnimation*> Animations = AssetContext->LoadSelectedObjects<UOdysseyAnimation>();
    for (UOdysseyAnimation* const Animation : Animations)
    {
        Animation->MarkImagesDirty();
    }
}

void
FOdysseyAnimationRefreshImagesAction::MarkNamedAnimations(const TArray<FString>& ObjectPaths)
{
    if (ObjectPaths.IsEmpty())
    {
        int32 NumAnimations = 0;
        for (UOdysseyAnimation* const Animation : TObjectRange<UOdysseyAnimation>())
        {
            if (Animation->IsTemplate())
            {
                continue;
            }

            Animation->MarkImagesDirty();
            NumAnimations++;
        }

        UE_LOGF(LogOdysseyAnimationRefreshImages, Display, "%d loaded animations render their images again at their next save.", NumAnimations);
        return;
    }

    for (const FString& ObjectPath : ObjectPaths)
    {
        UOdysseyAnimation* const Animation = LoadObject<UOdysseyAnimation>(nullptr, *ObjectPath);
        if (!Animation)
        {
            UE_LOGF(LogOdysseyAnimationRefreshImages, Error, "%ls is not an animation: its images are not rendered again.", *ObjectPath);
            continue;
        }

        Animation->MarkImagesDirty();
        UE_LOGF(LogOdysseyAnimationRefreshImages, Display, "%ls renders its images again at its next save.", *ObjectPath);
    }
}

#undef LOCTEXT_NAMESPACE
