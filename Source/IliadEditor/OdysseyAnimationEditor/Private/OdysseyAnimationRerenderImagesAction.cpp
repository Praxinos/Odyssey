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
    UClass* const AnimationClass = UOdysseyAnimation::StaticClass();
    UToolMenu* const Menu = UE::ContentBrowser::ExtendToolMenu_AssetContextMenu(AnimationClass);
    FToolMenuSection& Section = Menu->FindOrAddSection("GetAssetActions");
    const FNewToolMenuSectionDelegate AddEntry = FNewToolMenuSectionDelegate::CreateStatic(&FOdysseyAnimationRerenderImagesAction::AddMenuEntry);
    Section.AddDynamicEntry("OdysseyAnimationRerenderImages", AddEntry);
}

void
FOdysseyAnimationRerenderImagesAction::AddMenuEntry(FToolMenuSection& Section)
{
    FToolUIAction Action;
    Action.ExecuteAction = FToolMenuExecuteAction::CreateStatic(&FOdysseyAnimationRerenderImagesAction::MarkSelectedAnimations);
    Section.AddMenuEntry(
        "OdysseyAnimationRerenderImages",
        LOCTEXT("asset-action.rerender-images.name", "Re-render Images"),
        LOCTEXT("asset-action.rerender-images.tooltip", "Makes the next save render every image of the animation again. Use it after editing a palette or a brush texture while the animation was not loaded."),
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
