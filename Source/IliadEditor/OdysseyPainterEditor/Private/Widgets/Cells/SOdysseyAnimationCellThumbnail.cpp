// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "SOdysseyAnimationCellThumbnail.h"

#include "Brushes/SlateImageBrush.h"
#include "Containers/Ticker.h"
#include "ObjectTools.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Widgets/Images/SImage.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCell.h"
#include "OdysseyAnimationCellThumbnailQueue.h"

namespace Odyssey::AnimationCellThumbnail
{
/** The height of a thumbnail, in pixels. */
constexpr int32 Height = 32;

/** The time the renders of all the thumbnails may take in one frame, in seconds. */
constexpr double FrameBudgetSeconds = 0.004;

/** The frames a widget may stay undrawn before its thumbnail counts as no longer shown. */
constexpr uint64 ShownFrameTolerance = 1;
}

SOdysseyAnimationCellThumbnail::~SOdysseyAnimationCellThumbnail()
{
    IOdysseyRenderingAbility::FOnChanged& OnRenderingChangedDelegate = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
    OnRenderingChangedDelegate.RemoveAll(this);
}

void
SOdysseyAnimationCellThumbnail::Construct(const FArguments& Args, TNotNull<UOdysseyAnimationCell*> ShownCell)
{
    Cell = ShownCell;
    IOdysseyRenderingAbility::FOnChanged& OnRenderingChangedDelegate = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
    OnRenderingChangedDelegate.AddSP(this, &SOdysseyAnimationCellThumbnail::OnRenderingChanged);

    // A cell out of an animation keeps a square place.
    ThumbnailSize = FIntPoint(Odyssey::AnimationCellThumbnail::Height, Odyssey::AnimationCellThumbnail::Height);
    UOdysseyAnimation* Animation = ShownCell->GetAnimation();
    if (Animation)
    {
        ThumbnailSize.X = Animation->GetWidthFromHeightKeepingRatio(Odyssey::AnimationCellThumbnail::Height);
    }

    // The brush has its size from the start, so that the first render moves no neighbour.
    UObject* const NoResource = nullptr;
    ThumbnailBrush = FSlateImageBrush(NoResource, FVector2D(ThumbnailSize));

    ChildSlot
    [
        SNew(SImage)
        .Image(&ThumbnailBrush)
        .Visibility(this, &SOdysseyAnimationCellThumbnail::GetImageVisibility)
    ];
}

void
SOdysseyAnimationCellThumbnail::Tick(const FGeometry& AllottedGeometry, const double CurrentTime, const float DeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, CurrentTime, DeltaTime);

    // Slate ticks a widget only when it draws it: a widget scrolled out of view or in a hidden tab requests nothing.
    LastDrawnFrame = GFrameCounter;
    if (bIsThumbnailOutdated && !bIsThumbnailRequested)
    {
        RequestThumbnail();
    }
}

bool
SOdysseyAnimationCellThumbnail::IsThumbnailShown() const
{
    const uint64 UndrawnFrames = GFrameCounter - LastDrawnFrame;
    return UndrawnFrames <= Odyssey::AnimationCellThumbnail::ShownFrameTolerance;
}

void
SOdysseyAnimationCellThumbnail::RenderRequestedThumbnail()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(SOdysseyAnimationCellThumbnail::RenderRequestedThumbnail);

    // The timer stays until the next draw of the widget: the queue is served after the draw of the frame, and only a draw shows the render.
    bIsThumbnailRequested = false;

    // A cell that cannot render is not requested again.
    bIsThumbnailOutdated = false;
    UOdysseyAnimationCell* ShownCell = Cell.Get();
    if (!ShownCell)
    {
        return;
    }

    if (!RenderTarget)
    {
        CreateRenderTarget();
    }

    FTextureRenderTargetResource* Resource = RenderTarget->GameThread_GetRenderTargetResource();
    ThumbnailTools::RenderThumbnail(ShownCell, ThumbnailSize.X, ThumbnailSize.Y, ThumbnailTools::EThumbnailTextureFlushMode::NeverFlush, Resource);
    Invalidate(EInvalidateWidgetReason::Paint);
}

void
SOdysseyAnimationCellThumbnail::CancelThumbnailRequest()
{
    bIsThumbnailRequested = false;
    if (KeepSlateDrawingTimer)
    {
        UnRegisterActiveTimer(KeepSlateDrawingTimer.ToSharedRef());
        KeepSlateDrawingTimer.Reset();
    }
}

FOdysseyAnimationCellThumbnailQueue&
SOdysseyAnimationCellThumbnail::GetQueue()
{
    static FOdysseyAnimationCellThumbnailQueue Queue;
    return Queue;
}

void
SOdysseyAnimationCellThumbnail::StartServingQueue()
{
    if (bIsServingQueue)
    {
        return;
    }

    // The core ticker runs every frame, drawn or not: it also cancels the requests of the widgets Slate stopped drawing.
    bIsServingQueue = true;
    const FTickerDelegate ServeDelegate = FTickerDelegate::CreateStatic(&SOdysseyAnimationCellThumbnail::ServeQueue);
    FTSTicker& CoreTicker = FTSTicker::GetCoreTicker();
    CoreTicker.AddTicker(ServeDelegate);
}

bool
SOdysseyAnimationCellThumbnail::ServeQueue(float DeltaTime)
{
    FOdysseyAnimationCellThumbnailQueue& Queue = GetQueue();
    Queue.Serve(Odyssey::AnimationCellThumbnail::FrameBudgetSeconds);
    bIsServingQueue = !Queue.IsEmpty();
    return bIsServingQueue;
}

void
SOdysseyAnimationCellThumbnail::RequestThumbnail()
{
    bIsThumbnailRequested = true;

    // Slate sleeps when nothing asks it to draw, and a sleeping Slate would never show the render.
    if (!KeepSlateDrawingTimer)
    {
        const FWidgetActiveTimerDelegate KeepSlateDrawingDelegate = FWidgetActiveTimerDelegate::CreateSP(this, &SOdysseyAnimationCellThumbnail::KeepSlateDrawing);
        KeepSlateDrawingTimer = RegisterActiveTimer(0.0f, KeepSlateDrawingDelegate);
    }

    const TSharedRef<SOdysseyAnimationCellThumbnail> This = SharedThis(this);
    FOdysseyAnimationCellThumbnailQueue& Queue = GetQueue();
    Queue.Request(This);
    StartServingQueue();
}

void
SOdysseyAnimationCellThumbnail::CreateRenderTarget()
{
    RenderTarget = TStrongObjectPtr<UTextureRenderTarget2D>(NewObject<UTextureRenderTarget2D>());
    RenderTarget->RenderTargetFormat = RTF_RGBA8;
    RenderTarget->ClearColor = FLinearColor::Transparent;
    RenderTarget->InitAutoFormat(ThumbnailSize.X, ThumbnailSize.Y);
    RenderTarget->UpdateResourceImmediate();
    ThumbnailBrush.SetResourceObject(RenderTarget.Get());
}

EActiveTimerReturnType
SOdysseyAnimationCellThumbnail::KeepSlateDrawing(double CurrentTime, float DeltaTime)
{
    if (bIsThumbnailRequested)
    {
        return EActiveTimerReturnType::Continue;
    }

    // Slate runs the timer while it draws the widget: this draw shows the render, and the timer ends.
    KeepSlateDrawingTimer.Reset();
    return EActiveTimerReturnType::Stop;
}

void
SOdysseyAnimationCellThumbnail::OnRenderingChanged(const FOdysseyRenderingChangedEvent& Event)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(SOdysseyAnimationCellThumbnail::OnRenderingChanged);
    const UOdysseyAnimationCell* ShownCell = Cell.Get();
    if (!ShownCell)
    {
        return;
    }

    const EOdysseyRenderingChangeFlags ChangeFlags = Event.GetFlags();
    if (EnumHasAnyFlags(ChangeFlags, EOdysseyRenderingChangeFlags::Interactive))
    {
        return;
    }

    const TArray<FOdysseyRenderingCompositionEntry> Composition = ShownCell->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    if (UE::OdysseyRendering::ContainsRenderingId(Composition, Event.GetId()))
    {
        // The next draw of the widget requests the render.
        bIsThumbnailOutdated = true;
    }
}

EVisibility
SOdysseyAnimationCellThumbnail::GetImageVisibility() const
{
    if (RenderTarget)
    {
        return EVisibility::Visible;
    }

    return EVisibility::Hidden;
}
