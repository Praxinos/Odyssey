// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

struct FToolMenuContext;
struct FToolMenuSection;

/** Lets the user mark the images of animations dirty: every image is rendered again at the next save. */
class FOdysseyAnimationMarkImagesDirtyAction
{
public:
    /** Adds the action to the Asset Actions sub-menu of the animation assets, once the menus exist. */
    void Start();

    /** Removes the action from the sub-menu. */
    void Stop();

private:
    /** Extends the Asset Actions sub-menu of the content browser with the entry of the action. */
    void RegisterMenu();

    /** Adds the entry of the action to a section of the sub-menu when every selected asset is an animation. */
    static void AddMenuEntry(FToolMenuSection& Section);

    /** Asks the animations selected in the content browser to render their images again, loading them. */
    static void MarkSelectedAnimations(const FToolMenuContext& Context);

    /**
     * Asks animations to render their images again.
     *
     * @param ObjectPaths The object paths of the animations, loaded when they are not; empty for every loaded animation
     */
    static void MarkNamedAnimations(const TArray<FString>& ObjectPaths);

    /** The console command of the action. */
    FAutoConsoleCommand Command = FAutoConsoleCommand(
        TEXT("Odyssey.Animation.MarkImagesDirty"),
        TEXT("Marks the images of animations dirty: their next save renders every image again. Arguments: the object paths of the animations; none for every loaded animation."),
        FConsoleCommandWithArgsDelegate::CreateStatic(&FOdysseyAnimationMarkImagesDirtyAction::MarkNamedAnimations));
};
