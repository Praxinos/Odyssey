// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationPlayer.h"

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/App.h"
#include "Misc/TransactionObjectEvent.h"
#include "RenderCommandFence.h"
#include "RHITypes.h"
#include "TextureCompiler.h"
#include "UObject/DevObjectVersion.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImageTexture.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyAnimationRunTable.h"

FSimpleMulticastDelegate&
UOdysseyAnimationPlayer::OnAnimationChanged()
{
    return mOnAnimationChanged;
}

FSimpleMulticastDelegate&
UOdysseyAnimationPlayer::OnRenderTargetChanged()
{
    return mOnRenderTargetChanged;
}

FSimpleMulticastDelegate&
UOdysseyAnimationPlayer::OnCursorFrameChanged()
{
    return mOnCursorFrameChanged;
}

FSimpleMulticastDelegate&
UOdysseyAnimationPlayer::OnCurrentFrameChanged()
{
    return mOnCurrentFrameChanged;
}

FSimpleMulticastDelegate&
UOdysseyAnimationPlayer::OnDisplayedFrameChanged()
{
    return mOnDisplayedFrameChanged;
}

FSimpleMulticastDelegate&
UOdysseyAnimationPlayer::OnStatusChanged()
{
    return mOnStatusChanged;
}

namespace UE::OdysseyAnimation::Private
{
/** Returns whether an object or one of its outers still has to be loaded. */
bool IsAwaitingLoad(const TNotNull<const UObject*> Object)
{
    for (const UObject* Current = Object; Current; Current = Current->GetOuter())
    {
        if (Current->HasAnyFlags(RF_NeedLoad))
        {
            return true;
        }
    }
    return false;
}
}

UOdysseyAnimationPlayer::UOdysseyAnimationPlayer()
#if !WITH_EDITOR
    // Registering a tickable is unsafe on the loading thread, which also constructs players: StartUpdating() enables ticking.
    : FOdysseyTickClass(ETickableTickType::Never)
#endif
{
}

void
UOdysseyAnimationPlayer::StartUpdating()
{
    // Calling it again has no additional effect: Play() and GetRenderTarget() call it for players never started after construction, e.g. a subobject without saved data.
    check(IsInGameThread());
    if (IsTemplate())
    {
        return;
    }

    if (!RenderingChangedHandle.IsValid())
    {
        IOdysseyRenderingAbility::FOnChanged& RenderingChanged = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
        RenderingChangedHandle = RenderingChanged.AddUObject(this, &UOdysseyAnimationPlayer::OnRenderingChanged);
    }

#if !WITH_EDITOR
    SetTickableTickType(ETickableTickType::Conditional);
#endif
}

void
UOdysseyAnimationPlayer::StopUpdating()
{
    if (!RenderingChangedHandle.IsValid())
    {
        return;
    }

    IOdysseyRenderingAbility::FOnChanged& RenderingChanged = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
    RenderingChanged.Remove(RenderingChangedHandle);
    RenderingChangedHandle.Reset();
#if !WITH_EDITOR
    SetTickableTickType(ETickableTickType::Never);
#endif
}

FFrameTime
UOdysseyAnimationPlayer::ClampFrameToPlayRange(FFrameTime InFrame) const
{
    FFrameTime newFrame = InFrame;
    switch(PlayRange)
    {
        case EOdysseyAnimationPlayerPlayRange::AnimationBounds:
        {
            if (Animation)
                newFrame = FMath::Clamp(newFrame, FFrameTime(Animation->GetFrameRange().GetLowerBoundValue()), FFrameTime(Animation->GetFrameRange().GetUpperBoundValue(), FFrameTime::MaxSubframe));
        }
        break;

        case EOdysseyAnimationPlayerPlayRange::Custom:
        {
            newFrame = FMath::Clamp(newFrame, FFrameTime(CustomPlayRangeStartFrame), FFrameTime(CustomPlayRangeEndFrame, FFrameTime::MaxSubframe));
        }
        break;
    }

    return newFrame;
}

void
UOdysseyAnimationPlayer::Play(bool iBackward)
{
    StartUpdating();

    if (!Animation)
        return;

    if (Status == EOdysseyAnimationPlayerStatus::Playing && mIsBackward == iBackward)
        return;

    if (Status == EOdysseyAnimationPlayerStatus::Scrubbing)
        EndScrub();

    mIsBackward = iBackward;
    Status = EOdysseyAnimationPlayerStatus::Playing;

    FFrameTime newFrame = ClampFrameToPlayRange(mCursorFrame);
    SeekToFrame(mCursorFrame);
    mOnStatusChanged.Broadcast();
    BP_OnStatusChanged.Broadcast();
}

void
UOdysseyAnimationPlayer::Pause()
{
    if (Status == EOdysseyAnimationPlayerStatus::Paused)
        return;

    if (Status == EOdysseyAnimationPlayerStatus::Scrubbing)
        EndScrub();

    Status = EOdysseyAnimationPlayerStatus::Paused;
    mOnStatusChanged.Broadcast();
    BP_OnStatusChanged.Broadcast();
}

void
UOdysseyAnimationPlayer::Stop()
{
    if (Status == EOdysseyAnimationPlayerStatus::Stopped)
        return;

    if (Status == EOdysseyAnimationPlayerStatus::Scrubbing)
    {
        EndScrub();
        return;
    }

    Status = EOdysseyAnimationPlayerStatus::Stopped;

    switch( StopBehaviour )
    {
        case EOdysseyAnimationPlayerStopBehaviour::SeekToStart:
        {
            FFrameTime newFrame = ClampFrameToPlayRange(0);
            SeekToFrame(newFrame);
        }
        break;

        case EOdysseyAnimationPlayerStopBehaviour::SeekToDisplayedFrame:
        {
            mCurrentFrame = mDisplayedFrame;
            mOnCurrentFrameChanged.Broadcast();
            BP_OnFrameChanged.Broadcast();
        }
        break;

        case EOdysseyAnimationPlayerStopBehaviour::SeekToCurrentFrame:
        {
            SeekToFrame(mCurrentFrame);
        }
        break;
    }

    mOnStatusChanged.Broadcast();
    BP_OnStatusChanged.Broadcast();
}

void
UOdysseyAnimationPlayer::SeekToFrame(FFrameTime iFrame)
{
    bool cursorFrameChanged = false;
    bool displayedFrameChanged = false;
    bool currentFrameChanged = false;

    if (mCursorFrame != iFrame)
    {
        mCursorFrame = iFrame;
        cursorFrameChanged = true;
    }

#if WITH_EDITOR
    FFrameTime displayedFrame = mCursorFrame;
    if (!mIgnorePrePostBehaviour)
        displayedFrame = ApplyPrePostBehaviour(mCursorFrame);
#else
    FFrameTime displayedFrame = ApplyPrePostBehaviour(mCursorFrame);
#endif

    if (mDisplayedFrame != displayedFrame)
    {
        mDisplayedFrame = displayedFrame;
        displayedFrameChanged = true;
        UpdateTexture();
    }

    if (Status == EOdysseyAnimationPlayerStatus::Stopped && mCurrentFrame != displayedFrame)
    {
        mCurrentFrame = displayedFrame;
        currentFrameChanged = true;
    }

    if (cursorFrameChanged)
        mOnCursorFrameChanged.Broadcast();

    if (displayedFrameChanged)
        mOnDisplayedFrameChanged.Broadcast();

    if (currentFrameChanged)
        mOnCurrentFrameChanged.Broadcast();

    BP_OnFrameChanged.Broadcast();
}

void
UOdysseyAnimationPlayer::InitializeRenderTarget()
{
    if (!RenderTarget || RenderTarget->GetOuter() != this)
    {
        RenderTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Public);
        mOnRenderTargetChanged.Broadcast();
    }

    RenderTarget->LODGroup = LODGroup;
    RenderTarget->RenderTargetFormat = RTF_RGBA16f;
    RenderTarget->bAutoGenerateMips = true;

    if (Animation)
    {
        RenderTarget->ResizeTarget(Animation->GetWidth(), Animation->GetHeight());
        mInvalidTileMap = FOdysseyInvalidTileMap(64, Animation->GetWidth(), Animation->GetHeight());
    }
    else
    {
        RenderTarget->ResizeTarget(1, 1);
        mInvalidTileMap = FOdysseyInvalidTileMap(64, 1, 1);
    }

    mImageRenderingComposition.Empty();
    bShowsCookedImage = false;

    if (!RenderTarget->GetResource())
    {
        RenderTarget->UpdateResource();
    }

    //Force update on GPU and Generate Mips
    RenderTarget->UpdateResourceImmediate(false);
}

UTextureRenderTarget2D*
UOdysseyAnimationPlayer::GetRenderTarget()
{
    if (!RenderTarget)
    {
        // The render target is updated on rendering changes.
        StartUpdating();
        InitializeRenderTarget();
        UpdateTexture();
    }

    return RenderTarget;
}

FFrameTime
UOdysseyAnimationPlayer::GetCursorFrame() const
{
    return mCursorFrame;
}

FFrameTime
UOdysseyAnimationPlayer::GetCurrentFrame() const
{
    return mCurrentFrame;
}

FFrameTime
UOdysseyAnimationPlayer::GetDisplayedFrame() const
{
    return mDisplayedFrame;
}

EOdysseyAnimationPlayerStatus
UOdysseyAnimationPlayer::GetStatus() const
{
    return Status;
}

FFrameTime
UOdysseyAnimationPlayer::ApplyPrePostBehaviour(FFrameTime iFrame) const
{
    if (!Animation)
        return iFrame;

    FInt32Range frameRange = Animation->GetFrameRange();
    FFrameTime leftBound = FFrameTime(frameRange.GetLowerBoundValue());
    FFrameTime rightBound = FFrameTime(frameRange.GetUpperBoundValue()) + FFrameTime(1);

    if(iFrame < leftBound)
    {
        return ApplyPreBehaviour(iFrame);
    }
    else if (iFrame >= rightBound)
    {
        return ApplyPostBehaviour(iFrame);
    }

    return iFrame;
}

void
UOdysseyAnimationPlayer::SetPreBehaviour(EOdysseyAnimationPlayerPostBehaviour iValue)
{
    PreBehaviour = iValue;
}

void
UOdysseyAnimationPlayer::SetPostBehaviour(EOdysseyAnimationPlayerPostBehaviour iValue)
{
    PostBehaviour = iValue;
}

FFrameTime
UOdysseyAnimationPlayer::ApplyPreBehaviour(FFrameTime iFrame) const
{
    if (!Animation)
        return iFrame;

    switch(PreBehaviour)
    {
        case EOdysseyAnimationPlayerPostBehaviour::Hold:
        {
            return FFrameTime(Animation->GetFrameRange().GetLowerBoundValue());
        }

        case EOdysseyAnimationPlayerPostBehaviour::Loop:
        {
            FFrameTime duration(Animation->GetFrameCount());
            if ( duration <= 0 )
                return iFrame;

            FInt32Range frameRange = Animation->GetFrameRange();
            FFrameTime leftBound = FFrameTime(frameRange.GetLowerBoundValue());
            FFrameTime rightBound = FFrameTime(frameRange.GetUpperBoundValue());

            return rightBound - ((leftBound - iFrame) % duration);
        }
    }
    return iFrame;
}

FFrameTime
UOdysseyAnimationPlayer::ApplyPostBehaviour(FFrameTime iFrame) const
{
    if ( !Animation )
        return iFrame;

    switch(PostBehaviour)
    {
        case EOdysseyAnimationPlayerPostBehaviour::Hold:
        {
            return FFrameTime(Animation->GetFrameRange().GetUpperBoundValue());
        }

        case EOdysseyAnimationPlayerPostBehaviour::Loop:
        {
            FFrameTime duration(Animation->GetFrameCount());
            if ( duration <= 0 )
                return iFrame;

            FFrameTime leftBound = FFrameTime(Animation->GetFrameRange().GetLowerBoundValue());

            return (iFrame - leftBound) % duration + leftBound;
        }
    }

    return iFrame;
}

bool
UOdysseyAnimationPlayer::IsBackward() const
{
    return mIsBackward;
}

void
UOdysseyAnimationPlayer::SetAnimation(UOdysseyAnimation* iAnimation)
{
    if (iAnimation == Animation)
        return;

    Animation = iAnimation;
    AnimationChanged();
}

UOdysseyAnimation*
UOdysseyAnimationPlayer::GetAnimation() const
{
    return Animation;
}

void
UOdysseyAnimationPlayer::Tick(float iDeltaTime)
{
    if (GetFlags() & RF_ClassDefaultObject)
        return;

    if (!Animation)
        return;

    if (Status == EOdysseyAnimationPlayerStatus::Playing)
    {
        FFrameTime leftBound = FFrameTime(Animation->GetFrameRange().GetLowerBoundValue());
        FFrameTime rightBound = FFrameTime(Animation->GetFrameRange().GetUpperBoundValue());
        if(PlayRange == EOdysseyAnimationPlayerPlayRange::Custom)
        {
            leftBound = CustomPlayRangeStartFrame;
            rightBound = CustomPlayRangeEndFrame;
        }

        FFrameTime duration = rightBound - leftBound + FFrameTime(1);

        bool bStop = false;
        FFrameTime newFrame = mDisplayedFrame;
        if ( mIsBackward )
        {
            newFrame -= FFrameTime::FromDecimal(iDeltaTime * PlayRate * Animation->GetFramesPerSecond());

            if (newFrame < leftBound)
            {
                if ( IsLoopingInPlayRange )
                {
                    while ( newFrame < leftBound )
                    {
                        newFrame += duration;
                    }
                }
                else if (PlayRange != EOdysseyAnimationPlayerPlayRange::Infinite)
                {
                    newFrame = leftBound;
                    bStop = true;
                }
            }
        }
        else
        {
            newFrame += FFrameTime::FromDecimal(iDeltaTime * PlayRate * Animation->GetFramesPerSecond());

            if (newFrame >= rightBound + FFrameTime(1))
            {
                if ( IsLoopingInPlayRange )
                {
                    while ( newFrame >= rightBound + FFrameTime(1) )
                    {
                        newFrame -= duration;
                    }
                }
                else if (PlayRange != EOdysseyAnimationPlayerPlayRange::Infinite)
                {
                    newFrame = rightBound;
                    bStop = true;
                }
            }
        }


        if (bStop)
        {
            Stop();
        }
        else
        {
            SeekToFrame(newFrame);
        }
    }

    //If the frame has changed, render the whole frame
    UpdateTexture();
}

void
UOdysseyAnimationPlayer::UpdateTexture()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimationPlayer::UpdateTexture);

    if (!Animation || !RenderTarget)
        return;

    if( !RenderTarget->GameThread_GetRenderTargetResource() )
        return;

    if (IsRenderSuspended())
    {
        // The record of the image shown is kept: the first update that is not suspended renders the frame.
        return;
    }

    FFrameTime frame = mDisplayedFrame;
    EOdysseyRenderingType renderType = mRenderType.Get();
    const EOdysseyRenderingFlags CurrentRenderFlags = RenderFlags.Get();
    const TArray<FOdysseyRenderingCompositionEntry> renderingComposition = Animation->GetRenderingComposition(renderType, frame.GetFrame().Value);
    TArray<FGuid> imageRenderingComposition = UE::OdysseyRendering::GetRenderingIds(renderingComposition);
    // e.g. the editor display options are shown when stopped, not while playing.
    if ( imageRenderingComposition != mImageRenderingComposition || renderType != RenderedType || CurrentRenderFlags != RenderedFlags )
    {
        FOdysseyRenderContext RenderContext = RenderPreview ? RenderPreview->GetContext() : FOdysseyRenderContext();
        RenderContext.Type = renderType;
        RenderContext.Flags = CurrentRenderFlags;
        RenderContext.FindOrAddExtension<FOdysseyAnimationRenderContext>().Frame = frame.GetFrame();
        if (!AcquireCookedImage(RenderContext))
        {
            // The composition is not recorded: the next tick finds the frame still to render.
            return;
        }

        mImageRenderingComposition = imageRenderingComposition;
        RenderedType = renderType;
        RenderedFlags = CurrentRenderFlags;

        RenderTarget->WaitForPendingInitOrStreaming();
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimationPlayer::RenderFrame);
            Animation->Render_GameThread(RenderTarget, RenderContext);
        }
        {
            TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimationPlayer::UpdateTargetMips);
            RenderTarget->UpdateResourceImmediate(false);
        }

        mInvalidTileMap.Clear();
        return;
    }

    if (!mInvalidTileMap.InvalidTiles().IsEmpty())
    {
        FOdysseyRenderContext RenderContext = RenderPreview ? RenderPreview->GetContext() : FOdysseyRenderContext();
        RenderContext.Type = renderType;
        RenderContext.Flags = CurrentRenderFlags;
        RenderContext.FindOrAddExtension<FOdysseyAnimationRenderContext>().Frame = frame.GetFrame();
        if (!AcquireCookedImage(RenderContext))
        {
            // The tiles stay invalid: the next tick renders them.
            return;
        }

        RenderTarget->WaitForPendingInitOrStreaming();

        TArray<FIntRect> invalidTiles = mInvalidTileMap.InvalidRects();
        for (const FIntRect& rect : invalidTiles)
        {
            Animation->Render_GameThread(RenderTarget, RenderContext, rect);
        }
        RenderTarget->UpdateResourceImmediate(false); //Update MipMaps

        mInvalidTileMap.Clear();
    }
}

bool
UOdysseyAnimationPlayer::AcquireCookedImage(FOdysseyRenderContext& InOutRenderContext)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimationPlayer::AcquireCookedImage);

    FOdysseyAnimationRenderContext& AnimationContext = InOutRenderContext.FindOrAddExtension<FOdysseyAnimationRenderContext>();
    const FFrameNumber FrameNumber = AnimationContext.Frame.Get(FFrameNumber(0));
    const int32 Frame = FrameNumber.Value;
    const FOdysseyAnimationCookedImages& CookedImages = Animation->GetCookedImages();
    const int32 NumCookedImages = CookedImages.Num();
    if (NumCookedImages == 0)
    {
        // The animation renders its editable content.
        return true;
    }

    FOdysseyAnimationImageStream& Stream = FindOrCreateImageStream();
    // A negative rate plays the other way.
    const bool bHasNegativeRate = PlayRate < 0.f;
    EOdysseyAnimationReadDirection Direction = EOdysseyAnimationReadDirection::Forward;
    if (mIsBackward != bHasNegativeRate)
    {
        Direction = EOdysseyAnimationReadDirection::Backward;
    }
    const FInt32Range ReadRange = GetReadRange();
    const int32 Capacity = Stream.GetCapacity();
    const FOdysseyAnimationRunTable& RunTable = Animation->GetRunTable();
    const TArray<int32> UpcomingImages = RunTable.FindUpcomingImages(Frame, Direction, ReadRange, Capacity);
    Stream.Request(UpcomingImages);

    const int32 ImageIndex = Animation->GetFrameIndexAtFrame(Frame);
    if (ImageIndex < 0 || ImageIndex >= NumCookedImages)
    {
        // The frame is rendered empty: the target has no image left for a late one to keep.
        bShowsCookedImage = false;
        return true;
    }

    // An offline render shows each frame with its own image, and a target that shows no image has none to keep.
    EOdysseyAnimationLateImageBehaviour Behaviour = LateImageBehaviour;
    const bool bIsOfflineRender = IsOfflineRender();
    if (bIsOfflineRender || !bShowsCookedImage)
    {
        Behaviour = EOdysseyAnimationLateImageBehaviour::Wait;
    }

    const TSharedPtr<const FOdysseyAnimationImageTexture> CookedImage = Stream.Acquire(ImageIndex, Behaviour);
    if (!CookedImage.IsValid())
    {
        return false;
    }

    AnimationContext.CookedImage = CookedImage;
    bShowsCookedImage = true;
    return true;
}

FOdysseyAnimationImageStream&
UOdysseyAnimationPlayer::FindOrCreateImageStream()
{
    // Compared at each call: the animation also changes through an undo or the details panel.
    const UOdysseyAnimation* const StreamAnimation = ImageStreamAnimation.Get();
    if (!ImageStream.IsValid() || StreamAnimation != Animation)
    {
        ImageStream.Reset();
        const FOdysseyAnimationCookedImages& CookedImages = Animation->GetCookedImages();
        ImageStream = MakeUnique<FOdysseyAnimationImageStream>(CookedImages);
        ImageStreamAnimation = Animation;
        bShowsCookedImage = false;
    }
    return *ImageStream;
}

FInt32Range
UOdysseyAnimationPlayer::GetReadRange() const
{
    const FInt32Range FrameRange = Animation->GetFrameRange();
    if (PlayRange != EOdysseyAnimationPlayerPlayRange::Custom)
    {
        return FrameRange;
    }

    // Past the frames of the animation, the pre and post behaviours pick the frame shown among all of them.
    const FInt32Range CustomRange = FInt32Range::Inclusive(CustomPlayRangeStartFrame.Value, CustomPlayRangeEndFrame.Value);
    const bool bIsInverted = CustomPlayRangeStartFrame > CustomPlayRangeEndFrame;
    if (bIsInverted || !FrameRange.Contains(CustomRange))
    {
        return FrameRange;
    }
    return CustomRange;
}

void
UOdysseyAnimationPlayer::SetRenderPreview(TSharedPtr<FOdysseyRenderPreview> Preview)
{
    if (RenderPreview == Preview)
    {
        return;
    }
    if (RenderPreview)
    {
        RenderPreview->OnInvalidated().Remove(RenderPreviewInvalidatedHandle);
    }
    RenderPreview = MoveTemp(Preview);
    if (RenderPreview)
    {
        RenderPreviewInvalidatedHandle = RenderPreview->OnInvalidated().AddUObject(this, &UOdysseyAnimationPlayer::OnRenderPreviewInvalidated);
    }
    OnRenderPreviewInvalidated({});
}

void
UOdysseyAnimationPlayer::OnRenderPreviewInvalidated(const TArray<FIntRect>& Rects)
{
    if (!Animation)
        return;

    if (Rects.IsEmpty())
    {
        mInvalidTileMap.Invalidate(FIntRect(0, 0, Animation->GetWidth(), Animation->GetHeight()));
    }
    else
    {
        mInvalidTileMap.Invalidate(Rects);
    }
}

void
UOdysseyAnimationPlayer::OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(UOdysseyAnimationPlayer::OnRenderingChanged);
    if ( !Animation )
        return;

    if (iEvent.GetType() == EOdysseyRenderingChangeType::Pixels)
    {
        if (mImageRenderingComposition.Contains(iEvent.GetId()))
        {
            mInvalidTileMap.Invalidate(iEvent.GetRects());
        }
        return;
    }

    if (iEvent.GetType() == EOdysseyRenderingChangeType::Composition)
    {
        if ( !mImageRenderingComposition.Contains(iEvent.GetId()) )
            return;

        FFrameTime frame = mDisplayedFrame;
        const TArray<FOdysseyRenderingCompositionEntry> renderingComposition = Animation->GetRenderingComposition(mRenderType.Get(), frame.GetFrame().Value);
        TArray<FGuid> imageRenderingComposition = UE::OdysseyRendering::GetRenderingIds(renderingComposition);
        if ( imageRenderingComposition == mImageRenderingComposition )
            return;

        mInvalidTileMap.Invalidate(FIntRect(0, 0, Animation->GetWidth(), Animation->GetHeight()));
    }
}

void
UOdysseyAnimationPlayer::AnimationChanged()
{
    // The stream reads the images of the previous animation.
    ImageStream.Reset();

    if (RenderTarget)
    {
        //Reinitialize the RenderTArget if it already exists
        //so it can match the animation size/format
        InitializeRenderTarget();
    }

    FFrameTime newFrame = ClampFrameToPlayRange(0);
    SeekToFrame(newFrame);
    UpdateTexture();
    mOnAnimationChanged.Broadcast();
}

void
UOdysseyAnimationPlayer::LODGroupChanged()
{
    if (RenderTarget)
    {
        RenderTarget->LODGroup = LODGroup;
        RenderTarget->UpdateResource();
        RenderTarget->UpdateResourceImmediate(false);
    }

    mInvalidTileMap.Clear();
    mImageRenderingComposition.Empty();
    bShowsCookedImage = false;
    UpdateTexture();
}

void
UOdysseyAnimationPlayer::BeginScrub()
{
    if ( Status == EOdysseyAnimationPlayerStatus::Scrubbing )
        return;

    if ( Status == EOdysseyAnimationPlayerStatus::Playing || Status == EOdysseyAnimationPlayerStatus::Paused )
        Stop();

    Status = EOdysseyAnimationPlayerStatus::Scrubbing;
    mOnStatusChanged.Broadcast();
    BP_OnStatusChanged.Broadcast();
}

void
UOdysseyAnimationPlayer::EndScrub()
{
    if ( Status != EOdysseyAnimationPlayerStatus::Scrubbing )
        return;

    Status = EOdysseyAnimationPlayerStatus::Stopped;
    SeekToFrame(mCursorFrame);
    mOnStatusChanged.Broadcast();
    BP_OnStatusChanged.Broadcast();
}

void
UOdysseyAnimationPlayer::SetIsLoopingInPlayRange(bool IsLooping)
{
    IsLoopingInPlayRange = IsLooping;
}

bool
UOdysseyAnimationPlayer::GetIsLoopingInPlayRange() const
{
    return IsLoopingInPlayRange;
}

void
UOdysseyAnimationPlayer::SetPlayRange(EOdysseyAnimationPlayerPlayRange InPlayRange)
{
    PlayRange = InPlayRange;
}

EOdysseyAnimationPlayerPlayRange
UOdysseyAnimationPlayer::GetPlayRange() const
{
    return PlayRange;
}

void
UOdysseyAnimationPlayer::SetViewerState(const TNotNull<const UObject*> Viewer, const EOdysseyAnimationViewerState State)
{
    check(IsInGameThread());

    const bool bWasSuspended = IsRenderSuspended();
    Viewers.SetState(Viewer, State);
    const bool bIsSuspended = IsRenderSuspended();
    if (bWasSuspended && !bIsSuspended)
    {
        UpdateTexture();
    }
}

void
UOdysseyAnimationPlayer::RemoveViewer(const TNotNull<const UObject*> Viewer)
{
    check(IsInGameThread());

    // No image is rendered here: a viewer often leaves because it is destroyed, with its player.
    Viewers.Remove(Viewer);
}

bool
UOdysseyAnimationPlayer::IsOfflineRender()
{
    const bool bUsesFixedTimeStep = FApp::UseFixedTimeStep();
    const bool bIsBenchmarking = FApp::IsBenchmarking();
    return bUsesFixedTimeStep || bIsBenchmarking;
}

bool
UOdysseyAnimationPlayer::IsRenderSuspended() const
{
    // A render target that shows no image is rendered once: a viewer coming back on screen never shows it empty.
    if (mImageRenderingComposition.IsEmpty())
    {
        return false;
    }

    if (IsOfflineRender())
    {
        return false;
    }
    return Viewers.AreAllOffScreen();
}

void
UOdysseyAnimationPlayer::SetLateImageBehaviour(const EOdysseyAnimationLateImageBehaviour InLateImageBehaviour)
{
    LateImageBehaviour = InLateImageBehaviour;
}

EOdysseyAnimationLateImageBehaviour
UOdysseyAnimationPlayer::GetLateImageBehaviour() const
{
    return LateImageBehaviour;
}

void
UOdysseyAnimationPlayer::SetCustomPlayRange(FFrameNumber StartFrame, FFrameNumber EndFrame)
{
    CustomPlayRangeStartFrame = StartFrame;
    CustomPlayRangeEndFrame = EndFrame;
}

void
UOdysseyAnimationPlayer::GetCustomPlayRange(FFrameNumber& StartFrame, FFrameNumber& EndFrame)
{
    StartFrame = CustomPlayRangeStartFrame;
    EndFrame = CustomPlayRangeEndFrame;
}

void
UOdysseyAnimationPlayer::SetRewindOnStop(bool Rewind)
{
    StopBehaviour = Rewind ? EOdysseyAnimationPlayerStopBehaviour::SeekToCurrentFrame : EOdysseyAnimationPlayerStopBehaviour::SeekToDisplayedFrame;
}

bool
UOdysseyAnimationPlayer::GetRewindOnStop() const
{
    return StopBehaviour == EOdysseyAnimationPlayerStopBehaviour::SeekToCurrentFrame;
}

void
UOdysseyAnimationPlayer::SetStopBehaviour(EOdysseyAnimationPlayerStopBehaviour Value)
{
    StopBehaviour = Value;
}

EOdysseyAnimationPlayerStopBehaviour
UOdysseyAnimationPlayer::GetStopBehaviour() const
{
    return StopBehaviour;
}

void
UOdysseyAnimationPlayer::SetLODGroup(enum TextureGroup iTextureGroup)
{
    LODGroup = iTextureGroup;
    LODGroupChanged();
}

enum TextureGroup
UOdysseyAnimationPlayer::GetLODGroup() const
{
    return LODGroup;
}

#if WITH_EDITOR

void
UOdysseyAnimationPlayer::SetRenderType(TAttribute<EOdysseyRenderingType> iRenderType)
{
    mRenderType = iRenderType;
}

EOdysseyRenderingType
UOdysseyAnimationPlayer::GetRenderType() const
{
    return mRenderType.Get();
}

void
UOdysseyAnimationPlayer::SetRenderFlags(TAttribute<EOdysseyRenderingFlags> InRenderFlags)
{
    RenderFlags = MoveTemp(InRenderFlags);
}

EOdysseyRenderingFlags
UOdysseyAnimationPlayer::GetRenderFlags() const
{
    return RenderFlags.Get();
}

void
UOdysseyAnimationPlayer::SetIgnorePrePostBehaviour(bool iValue)
{
    mIgnorePrePostBehaviour = iValue;
}

bool
UOdysseyAnimationPlayer::GetIgnorePrePostBehaviour() const
{
    return mIgnorePrePostBehaviour;
}

void
UOdysseyAnimationPlayer::PropertyChanged(const FName& iPropertyName)
{
    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationPlayer, Animation) )
        AnimationChanged();
    if ( iPropertyName == GET_MEMBER_NAME_CHECKED(UOdysseyAnimationPlayer, LODGroup) )
        LODGroupChanged();
}

void
UOdysseyAnimationPlayer::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent)
{
    if (GetFlags() & RF_ClassDefaultObject)
    {
        Super::PostEditChangeProperty(PropertyChangedEvent);
        return;
    }

    bool isInteractive = PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive;
    if (!isInteractive)
    {
        PropertyChanged(PropertyChangedEvent.GetMemberPropertyName());
    }

    Super::PostEditChangeProperty(PropertyChangedEvent);
}

void
UOdysseyAnimationPlayer::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
    if (GetFlags() & RF_ClassDefaultObject)
    {
        Super::PostEditChangeChainProperty(PropertyChangedEvent);
        return;
    }

    //PostEditChangeChainProperty is called on the Archetype Component Object before PostEditChangeProperty
    //This fixes incoherences like  UOdysseyAnimationComponent::Animation != UOdysseyAnimationPlayer::Animation
    bool isInteractive = PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive;
    if (!isInteractive)
    {
        PropertyChanged(PropertyChangedEvent.GetPropertyName());
    }

    Super::PostEditChangeChainProperty(PropertyChangedEvent);
}

void
UOdysseyAnimationPlayer::PostTransacted(const FTransactionObjectEvent& iTransactionEvent)
{
    Super::PostTransacted(iTransactionEvent);

    if ( iTransactionEvent.GetEventType() != ETransactionObjectEventType::UndoRedo )
        return;

    const TArray<FName>& changedPropertyNames = iTransactionEvent.GetChangedProperties();
    if (changedPropertyNames.Contains(GET_MEMBER_NAME_CHECKED(UOdysseyAnimationPlayer, Animation)))
    {
        if (!IsValid(Animation))
            Animation = nullptr; //ensure Animation is nullptr here to avoid relying on an invalid animation and crash
    }

    if (changedPropertyNames.Contains(GET_MEMBER_NAME_CHECKED(UOdysseyAnimationPlayer, RenderTarget)))
    {
        if (!IsValid(RenderTarget))
            RenderTarget = nullptr; //ensure RenderTarget is nullptr here to avoid relying on an invalid RenderTarget and crash
    }

    for ( const FName& propertyName : changedPropertyNames )
    {
        PropertyChanged(propertyName);
    }
}
#endif

void
UOdysseyAnimationPlayer::PostInitProperties()
{
    Super::PostInitProperties();

    if (GetFlags() & RF_ClassDefaultObject)
        return;

    if (GetFlags() & RF_ArchetypeObject)
    {
        RenderTarget = nullptr;
        return;
    }

    // A player still awaiting load is started by PostLoad() instead.
    if (IsInGameThread() && !UE::OdysseyAnimation::Private::IsAwaitingLoad(this))
    {
        StartUpdating();
    }
}

void
UOdysseyAnimationPlayer::PostReinitProperties()
{
    Super::PostReinitProperties();

    if (GetFlags() & RF_ClassDefaultObject)
        return;

    if (GetFlags() & RF_ArchetypeObject)
    {
        RenderTarget = nullptr;
        return;
    }
}

void
UOdysseyAnimationPlayer::PostLoad()
{
    Super::PostLoad();

    if (GetFlags() & RF_ClassDefaultObject)
        return;

    if (GetFlags() & RF_ArchetypeObject)
    {
        RenderTarget = nullptr;
        return;
    }

    StartUpdating();

    //DO NOT CALL UpdateTexture() HERE
    //Because RenderTarget::PostLoad() has not been called yet
    //RenderTarget::PostLoad() calls UpdateResource(), which totally erases the RenderTarget
    //Causing a Black RenderTarget
}

void
UOdysseyAnimationPlayer::PostDuplicate(EDuplicateMode::Type iDuplicateMode)
{
    Super::PostDuplicate(iDuplicateMode);

    if (GetFlags() & RF_ClassDefaultObject)
        return;

    if (GetFlags() & RF_ArchetypeObject)
    {
        RenderTarget = nullptr;
        return;
    }

    /* InitializeRenderTarget();
    RenderTarget->UpdateResource();
    RenderTarget->UpdateResourceImmediate( false );
    UpdateTexture(); */
}

void
UOdysseyAnimationPlayer::BeginDestroy()
{
    StopUpdating();
    // Here, on the game thread, where its reads are stopped; not in the destructor.
    ImageStream.Reset();
    Super::BeginDestroy();
}

#if WITH_EDITOR
void
UOdysseyAnimationPlayer::PostEditImport()
{
    Super::PostEditImport();

    if (GetFlags() & RF_ClassDefaultObject)
        return;

    if (GetFlags() & RF_ArchetypeObject)
    {
        RenderTarget = nullptr;
        return;
    }
}
#endif
struct FOdysseyAnimationPlayerObjectVersion
{
    enum Type
    {
        // Added the Play Range system
        AddPlayRange,

        // Added Stop Behaviour
        AddStopBehaviour,

        // -----<new versions can be added above this line>-------------------------------------------------
        VersionPlusOne,
        LatestVersion = VersionPlusOne - 1
    };

    // The GUID for this custom version number
    const static FGuid GUID;

private:
    FOdysseyAnimationPlayerObjectVersion() {}
};

const FGuid FOdysseyAnimationPlayerObjectVersion::GUID(0x19967258, 0x708644FE, 0x92B03E58, 0x23F1B6BC);
FDevVersionRegistration GRegisterOdysseyAnimationPlayerObjectVersion(FOdysseyAnimationPlayerObjectVersion::GUID, FOdysseyAnimationPlayerObjectVersion::LatestVersion, TEXT("OdysseyAnimationPlayer"));

void
UOdysseyAnimationPlayer::Serialize(FArchive& Ar)
{
    Super::Serialize(Ar);

    Ar.UsingCustomVersion(FOdysseyAnimationPlayerObjectVersion::GUID);
    if( Ar.IsLoading() && Ar.CustomVer(FOdysseyAnimationPlayerObjectVersion::GUID) < FOdysseyAnimationPlayerObjectVersion::AddPlayRange )
    {
        PlayRange = EOdysseyAnimationPlayerPlayRange::Infinite;
    }

    if( Ar.IsLoading() && Ar.CustomVer(FOdysseyAnimationPlayerObjectVersion::GUID) < FOdysseyAnimationPlayerObjectVersion::AddStopBehaviour )
    {
        StopBehaviour = bRewindOnStop_DEPRECATED ? EOdysseyAnimationPlayerStopBehaviour::SeekToCurrentFrame : EOdysseyAnimationPlayerStopBehaviour::SeekToDisplayedFrame;
    }


}
