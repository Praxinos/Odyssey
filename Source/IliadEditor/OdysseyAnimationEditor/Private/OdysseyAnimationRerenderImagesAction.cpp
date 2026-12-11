// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyAnimationRerenderImagesAction.h"

#include "ContentBrowserMenuContexts.h"
#include "ToolMenus.h"
#include "UObject/UObjectIterator.h"

#include "OdysseyAnimation.h"

#define LOCTEXT_NAMESPACE "AnimationEditor"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyAnimationRerenderImages, Log, All);

void
FOdysseyAnimationRerenderImagesAction::Start()
{
    const FSimpleMulticastDelegate::FDelegate MenuCallback = FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FOdysseyAnimationRerenderImagesAction::RegisterMenu);
    UToolMenus::RegisterStartupCallback(MenuCallback);
}

void
FOdysseyAnimationRerenderImagesAction::Stop()
{
    UToolMenus::UnRegisterStartupCallback(this);
    UToolMenus::UnregisterOwner(this);
}

void
FOdysseyAnimationRerenderImagesAction::RegisterMenu()
{
    FToolMenuOwnerScoped OwnerScoped(this);
    UToolMenus* const ToolMenus = UToolMenus::Get();
    UToolMenu* const Menu = ToolMenus->ExtendMenu("ContentBrowser.AssetContextMenu.AssetActionsSubMenu");
    FToolMenuSection& Section = Menu->FindOrAddSection("AssetActionsSection");
    const FNewToolMenuSectionDelegate AddEntry = FNewToolMenuSectionDelegate::CreateStatic(&FOdysseyAnimationRerenderImagesAction::AddMenuEntry);
    Section.AddDynamicEntry("OdysseyAnimationRerenderImages", AddEntry);
}

void
FOdysseyAnimationRerenderImagesAction::AddMenuEntry(FToolMenuSection& Section)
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
    Action.ExecuteAction = FToolMenuExecuteAction::CreateStatic(&FOdysseyAnimationRerenderImagesAction::MarkSelectedAnimations);
    Section.AddMenuEntry(
        "OdysseyAnimationRerenderImages",
        LOCTEXT("asset-action.force-baking.name", "Force Animation Baking"),
        LOCTEXT("asset-action.force-baking.tooltip", "Bakes every image of the animation again at its next save. An animation is normally baked automatically when it is saved: use this only when its baked images look wrong."),
        FSlateIcon(),
        Action);
}

void
FOdysseyAnimationRerenderImagesAction::MarkSelectedAnimations(const FToolMenuContext& Context)
{
    const UContentBrowserAssetContextMenuContext* const AssetContext = UContentBrowserAssetContextMenuContext::FindContextWithAssets(Context);
    if (!AssetContext)
    {
        return;
    }

    const TArray<UOdysseyAnimation*> Animations = AssetContext->LoadSelectedObjects<UOdysseyAnimation>();
    for (UOdysseyAnimation* const Animation : Animations)
    {
        Animation->MarkImagesToRender();
    }
}

void
FOdysseyAnimationRerenderImagesAction::MarkNamedAnimations(const TArray<FString>& ObjectPaths)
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

            Animation->MarkImagesToRender();
            NumAnimations++;
        }

        UE_LOGF(LogOdysseyAnimationRerenderImages, Display, "%d loaded animations render their images again at their next save.", NumAnimations);
        return;
    }

    for (const FString& ObjectPath : ObjectPaths)
    {
        UOdysseyAnimation* const Animation = LoadObject<UOdysseyAnimation>(nullptr, *ObjectPath);
        if (!Animation)
        {
            UE_LOGF(LogOdysseyAnimationRerenderImages, Error, "%ls is not an animation: its images are not rendered again.", *ObjectPath);
            continue;
        }

        Animation->MarkImagesToRender();
        UE_LOGF(LogOdysseyAnimationRerenderImages, Display, "%ls renders its images again at its next save.", *ObjectPath);
    }
}

#undef LOCTEXT_NAMESPACE
