// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"

#include "InteractiveStoryboardEditorTestViewportClient.generated.h"

class SWidget;

/**
 * Game viewport client of the Interactive Storyboard tests.
 *
 * It has no window and no overlay: it only records the widgets added
 * to the viewport, so the tests can count them.
 *
 * @note Only used by the automation tests. UHT does not support reflected
 *       types inside a WITH_DEV_AUTOMATION_TESTS block, so it is always
 *       compiled.
 */
UCLASS( Transient )
class UInteractiveStoryboardTestViewportClient
    : public UGameViewportClient
{
    GENERATED_BODY()

public:
    /** Return the number of widgets added to the viewport. */
    int32 GetViewportWidgetCount() const { return ViewportWidgets.Num(); }

    //~ Begin UGameViewportClient
    virtual void AddViewportWidgetContent( TSharedRef<SWidget> ViewportContent, const int32 ZOrder = 0 ) override { ViewportWidgets.AddUnique( ViewportContent ); }
    virtual void RemoveViewportWidgetContent( TSharedRef<SWidget> ViewportContent ) override { ViewportWidgets.Remove( ViewportContent ); }
    //~ End UGameViewportClient

private:
    /** Widgets added to the viewport. */
    TArray<TSharedRef<SWidget>> ViewportWidgets;
};
