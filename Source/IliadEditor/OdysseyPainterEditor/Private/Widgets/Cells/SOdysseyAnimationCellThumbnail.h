// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/NotNull.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"

#include "OdysseyAnimationCellThumbnailRequester.h"
#include "OdysseyRenderingAbility.h"

class FActiveTimerHandle;
class FOdysseyAnimationCellThumbnailQueue;
class UOdysseyAnimationCell;

/**
 * The thumbnail of an animation cell, 32 pixels high, as wide as the ratio of the animation gives.
 *
 * The thumbnail costs nothing until the widget is drawn: it then renders within a few frames, and renders again after
 * its cell changes. The widget keeps its size and shows nothing until its first render.
 */
class SOdysseyAnimationCellThumbnail
    : public SCompoundWidget
    , public IOdysseyAnimationCellThumbnailRequester
{
public:
    SLATE_BEGIN_ARGS(SOdysseyAnimationCellThumbnail)
        {}
    SLATE_END_ARGS()

public:
    virtual ~SOdysseyAnimationCellThumbnail() override;

    /** Builds the widget for a cell. */
    void Construct(const FArguments& Args, TNotNull<UOdysseyAnimationCell*> ShownCell);

public:
    //~ Begin SWidget interface
    virtual void Tick(const FGeometry& AllottedGeometry, const double CurrentTime, const float DeltaTime) override;
    //~ End SWidget interface

    //~ Begin IOdysseyAnimationCellThumbnailRequester interface
    virtual bool IsThumbnailShown() const override;
    virtual void RenderRequestedThumbnail() override;
    virtual void CancelThumbnailRequest() override;
    //~ End IOdysseyAnimationCellThumbnailRequester interface

private:
    /** Returns the queue shared by all the thumbnails. */
    static FOdysseyAnimationCellThumbnailQueue& GetQueue();

    /** Serves the shared queue every frame from now until it is empty. */
    static void StartServingQueue();

    /** Serves the shared queue for one frame. Returns whether it must be served again. */
    static bool ServeQueue(float DeltaTime);

private:
    /** Asks the shared queue for a render and keeps Slate drawing until the render is shown. */
    void RequestThumbnail();

    /** Creates the render target and shows it. */
    void CreateRenderTarget();

    /** Keeps Slate drawing while the request waits, and for the draw that shows the render. */
    EActiveTimerReturnType KeepSlateDrawing(double CurrentTime, float DeltaTime);

    /** Marks the thumbnail as outdated when the change touches the cell. */
    void OnRenderingChanged(const FOdysseyRenderingChangedEvent& Event);

    /** Returns Hidden while the render target is null, Visible after. */
    EVisibility GetImageVisibility() const;

private:
    /** Whether the shared queue is served every frame. */
    static inline bool bIsServingQueue = false;

    /** The cell the thumbnail renders. Weak: the widget does not keep the cell alive. */
    TWeakObjectPtr<UOdysseyAnimationCell> Cell;

    /** The rendered thumbnail. Null until the first render. */
    TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget;

    /** The brush showing the render target. */
    FSlateBrush ThumbnailBrush;

    /** The size of the thumbnail, in pixels. */
    FIntPoint ThumbnailSize = FIntPoint::ZeroValue;

    /** The timer that keeps Slate drawing from a request to the draw that shows its render. Null when no timer runs. */
    TSharedPtr<FActiveTimerHandle> KeepSlateDrawingTimer;

    /** The value of GFrameCounter at the last Tick, which IsThumbnailShown() compares with the current frame. */
    uint64 LastDrawnFrame = 0;

    /** Whether the render target does not show the current content of the cell. */
    bool bIsThumbnailOutdated = true;

    /** Whether a request waits in the shared queue. */
    bool bIsThumbnailRequested = false;
};
