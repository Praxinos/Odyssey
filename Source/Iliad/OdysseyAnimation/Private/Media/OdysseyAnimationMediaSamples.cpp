// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "Media/OdysseyAnimationMediaSamples.h"

#include "Engine/TextureRenderTarget2D.h"
#include "UObject/StrongObjectPtr.h"

#include "Media/OdysseyAnimationMediaPlayer.h"
#include "Media/OdysseyAnimationMediaTextureSample.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImageTexture.h"
#include "OdysseyAnimationReadDirection.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyAnimationRunTable.h"

FOdysseyAnimationMediaSamples::FOdysseyAnimationMediaSamples()
    : mAnimation(nullptr)
    , mCurrentFrameIndex(INDEX_NONE)
    , mImageRenderingComposition()
    , mRenderTarget()
{
}

void
FOdysseyAnimationMediaSamples::Init(TSharedPtr<FOdysseyAnimationMediaPlayer> iPlayer, TSharedPtr<FOdysseyAnimationMediaControls> iControls)
{
    mPlayer = iPlayer;
    mControls = iControls;
}

void
FOdysseyAnimationMediaSamples::OnOpen(UOdysseyAnimation* iAnimation)
{
    mAnimation = iAnimation;
    IOdysseyRenderingAbility::OnRenderingChangedDelegate().AddRaw(this, &FOdysseyAnimationMediaSamples::OnRenderingChanged);
    //IOdysseyAnimationImageRenderingAbility::OnCompositionChanged().AddRaw(this, &FOdysseyAnimationMediaSamples::OnRenderingCompositionChanged);
    mRenderTarget = TStrongObjectPtr<UTextureRenderTarget2D>(NewObject<UTextureRenderTarget2D>());
    mRenderTarget->InitAutoFormat(mAnimation->GetWidth(), mAnimation->GetHeight());
    mRenderTarget->UpdateResourceImmediate();

    mSample = MakeShared<FOdysseyAnimationMediaTextureSample>(mAnimation->GetWidth(), mAnimation->GetHeight(), mRenderTarget.Get());
    mImageRenderingComposition.Empty();

    mInvalidTileMap = FOdysseyInvalidTileMap(64, mAnimation->GetWidth(), mAnimation->GetHeight());

    const FOdysseyAnimationCookedImages& CookedImages = mAnimation->GetCookedImages();
    ImageStream = MakeUnique<FOdysseyAnimationImageStream>(CookedImages);
}

uint64
FOdysseyAnimationMediaSamples::GetRenderType() const
{
    return mRenderType;
}

void
FOdysseyAnimationMediaSamples::SetRenderType(uint64 iRenderType)
{
    if (!mAnimation)
        return;

    mRenderType = iRenderType;

    const TArray<FOdysseyRenderingCompositionEntry> renderingComposition = mAnimation->GetRenderingComposition(mRenderType, mCurrentFrameIndex);
    TArray<FGuid> imageRenderingComposition = UE::OdysseyRendering::GetRenderingIds(renderingComposition);
    if ( imageRenderingComposition == mImageRenderingComposition )
        return;

    mInvalidTileMap.Invalidate();
    mImageRenderingComposition = imageRenderingComposition;
}

void
FOdysseyAnimationMediaSamples::OnClose()
{
    SetRenderType(EOdysseyRenderingType::Render);
    Render();
    IOdysseyRenderingAbility::OnRenderingChangedDelegate().RemoveAll(this);

    mInvalidTileMap.Clear();

    // Here, on the game thread, where its reads are stopped; not in the destructor.
    ImageStream.Reset();
    mAnimation = nullptr;
    mSample = nullptr;
    mRenderTarget = nullptr;

    mImageRenderingComposition.Empty();
}

void
FOdysseyAnimationMediaSamples::FlushSamples()
{
    //ES:we should remove all the samples from the sample queue here
    //But we don't have a sample queue, so we do nothing

    TSharedPtr<FOdysseyAnimationMediaControls> controls = mControls.Pin();
    if (!controls || !controls->IsValid() || controls->GetState() == EMediaState::Closed )
        return;

    controls->SetSequenceIndex(0);
}

int
FOdysseyAnimationMediaSamples::GetFrameIndexAtTime(FTimespan iTime) const
{
    //Add 1 tick to be sure to retrieve the right frame in case the frame starts between iTime and iTime + 1 tick
    FTimespan time = iTime + FTimespan(1);
    return int(time.GetTotalSeconds() * mAnimation->GetFramesPerSecond());
}

FTimespan
FOdysseyAnimationMediaSamples::FindMaxOverlapingFrame(FTimespan iStartTime, FTimespan iEndTime, int* oIndex)
{
    if (!mAnimation)
        return FTimespan();

    int startFrameIndex = GetFrameIndexAtTime(iStartTime);
    int endFrameIndex = GetFrameIndexAtTime(iEndTime);
    FTimespan bestOverlap(-1);
    int bestFrameIndex = INDEX_NONE;
    for (int frameIndex = startFrameIndex; frameIndex <= endFrameIndex; frameIndex++)
    {
        //Compute Overlap for frameIndex
        TRange<FTimespan> range = mAnimation->GetFrameTimeRange(frameIndex);
        FTimespan frameStartTime = range.GetLowerBoundValue();
        FTimespan frameEndTime = range.GetUpperBoundValue();
        FTimespan overlap = FMath::Min(frameEndTime, iEndTime) - FMath::Max(frameStartTime, iStartTime);

        if(overlap > bestOverlap)
        {
            bestOverlap = overlap;
            bestFrameIndex = frameIndex;
        }
    }

    *oIndex = bestFrameIndex;
    return bestOverlap;
}

bool
FOdysseyAnimationMediaSamples::SanitizeTimeRange(TRange<FMediaTimeStamp>* oTimeRange, bool bReverse)
{
    if (!mAnimation)
        return false;

    TRange<FMediaTimeStamp>& timeRange = *oTimeRange;
    TSharedPtr<FOdysseyAnimationMediaControls> controls = mControls.Pin();
    if (!controls || !controls->IsValid() || controls->GetState() == EMediaState::Closed )
        return false;

    //Even if the media player does some kind of looping, we need to ensure the timerange bounds are looping correctly and are valid
    bool isLowerOutOfBound = timeRange.HasLowerBound() && timeRange.GetLowerBoundValue().Time < 0.0f;
    if (isLowerOutOfBound && controls->IsLooping())
    {
        FMediaTimeStamp timestamp = timeRange.GetLowerBoundValue();
        timestamp.Time += controls->GetDuration();
        timestamp.SetSequenceIndex( timestamp.GetSequenceIndex( ) - 1 );
        timeRange.SetLowerBoundValue(timestamp);
        isLowerOutOfBound = false;
    }

    bool isUpperOutOfBound = timeRange.HasUpperBound() && timeRange.GetUpperBoundValue().Time >= controls->GetDuration();
    if (isUpperOutOfBound && controls->IsLooping())
    {
        FMediaTimeStamp timestamp = timeRange.GetUpperBoundValue();
        timestamp.Time -= controls->GetDuration();
        timestamp.SetSequenceIndex( timestamp.GetSequenceIndex() + 1 );
        timeRange.SetUpperBoundValue(timestamp);
        isUpperOutOfBound = false;
    }

    //Clamp timerange just for security

    FMediaTimeStamp lowerBoundTimestamp = timeRange.GetLowerBoundValue();
    FMediaTimeStamp upperBoundTimestamp = timeRange.GetUpperBoundValue();
    lowerBoundTimestamp.Time = FMath::Max(FTimespan(0), lowerBoundTimestamp.Time);
    upperBoundTimestamp.Time = FMath::Min(controls->GetDuration(), upperBoundTimestamp.Time);
    timeRange.SetLowerBoundValue(lowerBoundTimestamp);
    timeRange.SetUpperBoundValue(upperBoundTimestamp);

    //End is different if we are playing forward or backward
    bool isAtEnd = controls->GetRate() >= 0 ? isUpperOutOfBound : isLowerOutOfBound;

    return isAtEnd;
}

IMediaSamples::EFetchBestSampleResult
FOdysseyAnimationMediaSamples::FetchBestVideoSampleForTimeRange(const TRange<FMediaTimeStamp>& iTimeRange, TSharedPtr<IMediaTextureSample, ESPMode::ThreadSafe>& OutSample, bool bReverse, bool bConsistentResult)
{
    if (!mAnimation)
        return EFetchBestSampleResult::NoSample;

    //    iTimeRange is always goes forward, never backward
    //  which means LowerBoundValue is always <= UpperBoundValue

    TSharedPtr<FOdysseyAnimationMediaPlayer> player = mPlayer.Pin();
    if ( !player )
        return EFetchBestSampleResult::NoSample;

    TSharedPtr<FOdysseyAnimationMediaControls> controls = mControls.Pin();
    if (!controls || !controls->IsValid() || controls->GetState() == EMediaState::Closed )
        return EFetchBestSampleResult::NoSample;

    if ( controls->GetState() == EMediaState::Stopped )
        return EFetchBestSampleResult::NoSample;

    //Sanitize the timeRange, to ensure looping and clamp it to animation duration
    //also detects if we reached the end of the animation
    TRange<FMediaTimeStamp> timeRange = controls->GetState() == EMediaState::Paused ? TRange<FMediaTimeStamp>(iTimeRange.GetLowerBoundValue(), iTimeRange.GetLowerBoundValue()) : iTimeRange;
    bool isAtEnd = SanitizeTimeRange(&timeRange, bReverse);

    //Once time range is sanitized
    //Find which frame overlaps the timerange the most
    FTimespan startTime = timeRange.GetLowerBoundValue().Time;
    FTimespan endTime = timeRange.GetUpperBoundValue().Time;
    int startFrameIndex = FMath::Clamp(GetFrameIndexAtTime(startTime), 0, controls->GetFrameCount());
    int endFrameIndex = FMath::Clamp(GetFrameIndexAtTime(endTime), 0, controls->GetFrameCount());
    int64 startSequenceIndex = timeRange.GetLowerBoundValue().GetSequenceIndex();
    int64 endSequenceIndex = timeRange.GetUpperBoundValue().GetSequenceIndex();
    int64 startLoopIndex = timeRange.GetLowerBoundValue().GetLoopIndex();
    int64 endLoopIndex = timeRange.GetUpperBoundValue().GetLoopIndex();

    //Check if range is valid
    if ( startLoopIndex > endLoopIndex )
        return EFetchBestSampleResult::NoSample;

    if (startLoopIndex == endLoopIndex && startTime > endTime)
        return EFetchBestSampleResult::NoSample;

    //range is valid
    //check overlap of each frame with the time range

    int64 resultingLoopIndex = 0;
    int64 resultingSequenceIndex = startSequenceIndex;
    int frameIndex = 0;
    //Only a single frame overlaps the range
    if (startLoopIndex == endLoopIndex && startFrameIndex == endFrameIndex)
    {
        frameIndex = startFrameIndex;
    }
    //The time range is not looping, so we have a single range to check
    else if (startLoopIndex == endLoopIndex)
    {
        //search in [startFrame, endFrame]
        frameIndex = INDEX_NONE;
        FindMaxOverlapingFrame(startTime, endTime, &frameIndex);
    }
    //The time range is looping enough to cover the whole animation duration,
    //so check a single time range covering the whole animation duration.
    else if (controls->IsLooping())
    {
        resultingLoopIndex = startLoopIndex;
        if ( startTime <= endTime || endLoopIndex - startLoopIndex >= 2 )
        {
            frameIndex = INDEX_NONE;
            FindMaxOverlapingFrame(FTimespan(0), controls->GetDuration(), &frameIndex);
        }
        else
        {
            //The time range is looping, but not enough to cover the whole animation duration
            //so we have to check two ranges
            //search in [0, endFrame]
            //search in [startFrame, animation->lastFrame]
            int frameIndex1 = INDEX_NONE;
            int frameIndex2 = INDEX_NONE;
            FTimespan overlap1 = FindMaxOverlapingFrame(0, endTime, &frameIndex1);
            FTimespan overlap2 = FindMaxOverlapingFrame(startTime, controls->GetDuration(), &frameIndex2);
            frameIndex = overlap1 > overlap2 ? frameIndex1 : frameIndex2;
            resultingLoopIndex = overlap1 > overlap2 ? endLoopIndex : startLoopIndex;
            resultingSequenceIndex = overlap1 > overlap2 ? endSequenceIndex : startSequenceIndex;
        }
    }

    OutSample = mSample;
    Update(frameIndex, resultingSequenceIndex, resultingLoopIndex);
    controls->SetTime(mAnimation->GetFrameTimeRange(frameIndex).GetLowerBoundValue());

    //It can sound weird, but this is also the place where we detect that the play needs to stop
    if (isAtEnd)
    {
        // Stop the player.
        //So in the future, translate all this system in our own system with tracks, animated textures, players and everything
        player->GetEventSink().ReceiveMediaEvent(EMediaEvent::PlaybackEndReached);
        controls->Pause();
        controls->SetState(EMediaState::Stopped);
    }

    //UE_LOG(LogTemp, Warning, TEXT("FetchBestVideoSampleForTimeRange End %d %d %d"), mSample->GetTime().Time.GetTicks(), resultingSequenceIndex, resultingLoopIndex);
    return EFetchBestSampleResult::Ok;
}

bool
FOdysseyAnimationMediaSamples::PeekVideoSampleTime(FMediaTimeStamp & TimeStamp)
{
    //ES: The purpose of this function is to provide a time to the playerfacade.
    //That time will be used as the start time when playing (i know it's weird)
    //It is called on the first play and after a seek.
    //It must represent the start time of a sample
    //The way it is usually done is by giving the start time of the first sample in the queue.
    //But we don't have a queue.
    //So we should just return the first frame which overlaps CurrentTime.
    //It does not need to be as precise as FetchBestVideoSampleForTimeRange.

    TSharedPtr<FOdysseyAnimationMediaControls> controls = mControls.Pin();
    if (!controls || !controls->IsValid() || controls->GetState() == EMediaState::Closed )
        return false;

    TimeStamp.Time = controls->GetTime();
    TimeStamp.SetSequenceIndex( controls->GetSequenceIndex() );

    if (controls->GetRate() >= 0.0f)
    {
        while(TimeStamp.Time >= controls->GetDuration())
        {
            TimeStamp.Time -= controls->GetDuration();
            TimeStamp.AdjustLoopIndex(1);
        }
    }
    else
    {
        while(TimeStamp.Time.GetTicks() < 0)
        {
            TimeStamp.Time += controls->GetDuration();
            TimeStamp.AdjustLoopIndex(-1);
        }
    }

    return true;
}

void
FOdysseyAnimationMediaSamples::Update(int iFrameIndex, int64 iSequenceIndex, int64 iLoopIndex)
{
    TSharedPtr<FOdysseyAnimationMediaControls> controls = mControls.Pin();
    if (!controls || !controls->IsValid() || controls->GetState() == EMediaState::Closed )
        return;

    TRange<FTimespan> timeRange = mAnimation->GetFrameTimeRange(iFrameIndex);
    FMediaTimeStamp frameTime = FMediaTimeStamp(timeRange.GetLowerBoundValue(), iSequenceIndex, iLoopIndex);
    FTimespan frameDuration = timeRange.Size<FTimespan>();

    mSample->SetTime(frameTime);
    mSample->SetDuration(frameDuration);

    int controlsStartFrame = controls->GetFrameRange().GetLowerBoundValue();
    mCurrentFrameIndex = iFrameIndex + controlsStartFrame;
    const TArray<FOdysseyRenderingCompositionEntry> renderingComposition = mAnimation->GetRenderingComposition(mRenderType, mCurrentFrameIndex);
    TArray<FGuid> imageRenderingComposition = UE::OdysseyRendering::GetRenderingIds(renderingComposition);

    if ( imageRenderingComposition == mImageRenderingComposition )
        return;

    FOdysseyRenderContext RenderContext = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(mCurrentFrameIndex));
    if (!AcquireCookedImage(RenderContext))
    {
        // The composition is not recorded: the next sample finds the frame still to render.
        return;
    }

    mImageRenderingComposition = imageRenderingComposition;
    mAnimation->Render_GameThread(mRenderTarget.Get(), EOdysseyRenderingType::Render, &RenderContext);
}

bool
FOdysseyAnimationMediaSamples::AcquireCookedImage(FOdysseyRenderContext& InOutRenderContext)
{
    const FOdysseyAnimationCookedImages& CookedImages = mAnimation->GetCookedImages();
    const int32 NumCookedImages = CookedImages.Num();
    if (!ImageStream.IsValid() || NumCookedImages == 0)
    {
        // The animation renders its editable content.
        return true;
    }

    EOdysseyAnimationReadDirection Direction = EOdysseyAnimationReadDirection::Forward;
    const TSharedPtr<FOdysseyAnimationMediaControls> Controls = mControls.Pin();
    if (Controls.IsValid() && Controls->GetRate() < 0.f)
    {
        Direction = EOdysseyAnimationReadDirection::Backward;
    }
    const FInt32Range ReadRange = mAnimation->GetFrameRange();
    const int32 Capacity = ImageStream->GetCapacity();
    const FOdysseyAnimationRunTable& RunTable = mAnimation->GetRunTable();
    const TArray<int32> UpcomingImages = RunTable.FindUpcomingImages(mCurrentFrameIndex, Direction, ReadRange, Capacity);
    // A sample past the last frame shows no image: the stream keeps those it holds for the samples that follow.
    if (!UpcomingImages.IsEmpty())
    {
        ImageStream->Request(UpcomingImages);
    }

    const int32 ImageIndex = mAnimation->GetFrameIndexAtFrame(mCurrentFrameIndex);
    if (ImageIndex < 0 || ImageIndex >= NumCookedImages)
    {
        return true;
    }

    const TSharedPtr<const FOdysseyAnimationImageTexture> CookedImage = ImageStream->Acquire(ImageIndex, EOdysseyAnimationLateImageBehaviour::Wait);
    if (!CookedImage.IsValid())
    {
        return false;
    }

    FOdysseyAnimationRenderContext& AnimationContext = InOutRenderContext.FindOrAddExtension<FOdysseyAnimationRenderContext>();
    AnimationContext.CookedImage = CookedImage;
    return true;
}

void
FOdysseyAnimationMediaSamples::OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent)
{
    if ( !mAnimation )
        return;

    if (!mImageRenderingComposition.Contains(iEvent.GetId()) )
        return;

    if (iEvent.GetType() == FOdysseyRenderingChangedEvent::eEventType::kCompositionChange)
    {
        const TArray<FOdysseyRenderingCompositionEntry> renderingComposition = mAnimation->GetRenderingComposition(mRenderType, mCurrentFrameIndex);
        TArray<FGuid> imageRenderingComposition = UE::OdysseyRendering::GetRenderingIds(renderingComposition);
        if ( imageRenderingComposition == mImageRenderingComposition )
            return;

        mInvalidTileMap.Invalidate();
        mImageRenderingComposition = imageRenderingComposition;
    }
    else if (iEvent.GetType() == FOdysseyRenderingChangedEvent::eEventType::kValueChange)
    {
        //delay rects update to tick
        mInvalidTileMap.Invalidate(iEvent.GetRects());
    }
}

void
FOdysseyAnimationMediaSamples::Tick(float DeltaTime)
{
    Render();
}

void
FOdysseyAnimationMediaSamples::Render()
{
    if ( !mAnimation )
        return;

    if ( mInvalidTileMap.InvalidTiles().IsEmpty() )
        return;

    FOdysseyRenderContext RenderContext = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(mCurrentFrameIndex));
    if (!AcquireCookedImage(RenderContext))
    {
        // The tiles stay invalid: the next tick renders them.
        return;
    }

    for (const FIntRect& rect : mInvalidTileMap.InvalidRects())
    {
        mAnimation->Render_GameThread(mRenderTarget.Get(), EOdysseyRenderingType::Render, rect, &RenderContext);
    }

    mInvalidTileMap.Clear();
}
