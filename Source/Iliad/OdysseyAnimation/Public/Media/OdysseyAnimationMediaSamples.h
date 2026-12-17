// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "IMediaSamples.h"
#include "Tickable.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_EDITOR
#include "TickableEditorObject.h"
#endif

#include "OdysseyAnimationImageStream.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyInvalidTileMap.h"

class FOdysseyAnimationMediaPlayer;
class FOdysseyAnimationMediaControls;
class UOdysseyAnimation;
class UTextureRenderTarget2D;
struct FOdysseyRenderContext;

#if WITH_EDITOR
    /*
    * Allows us to react to Tick events at runtime
    *
    * We expplicitely use FTickableEditorObject here because
    * using only FTickableEditorObject and setting IsTickableInEditor()
    * would prevent ticking while dragging sliders or while in a blocking window
    */
    using FOdysseyTickClass = FTickableEditorObject;
#else
    //Allows us to react to Tick events at runtime
    using FOdysseyTickClass = FTickableGameObject;
#endif

class ODYSSEYANIMATION_API FOdysseyAnimationMediaSamples
    : public IMediaSamples
    , public FOdysseyTickClass //Allows us to react to Tick events
{
public:
    FOdysseyAnimationMediaSamples();

public:
    void Init(TSharedPtr<FOdysseyAnimationMediaPlayer> iPlayer, TSharedPtr<FOdysseyAnimationMediaControls> iControls);
    void OnOpen(UOdysseyAnimation* iAnimation);
    void OnClose();

protected:
    //~ IMediaSamples interface
    virtual void FlushSamples() override;

    virtual EFetchBestSampleResult FetchBestVideoSampleForTimeRange(const TRange<FMediaTimeStamp>& TimeRange, TSharedPtr<IMediaTextureSample, ESPMode::ThreadSafe>& OutSample, bool bReverse, bool bConsistentResult) override;
    virtual bool PeekVideoSampleTime(FMediaTimeStamp & TimeStamp) override;

private:
    FTimespan FindMaxOverlapingFrame(FTimespan iStartTime, FTimespan iEndTime, int* oIndex);
    bool SanitizeTimeRange(TRange<FMediaTimeStamp>* oTimeRange, bool bReverse);

public:
    void Render();
    void Update(int iFrameIndex, int64 iSequenceIndex, int64 iLoopIndex);
    EOdysseyRenderingType GetRenderType() const;
    void SetRenderType(EOdysseyRenderingType iRenderType);

protected:
    // FTickableGameObject implementation
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FOdysseyAnimationMediaTextureSample, STATGROUP_Tickables); }

private:
    //Events
    void OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent);
    int GetFrameIndexAtTime(FTimespan iTime) const;

    /**
     * @brief Gives a render request the cooked image its frame shows, read ahead with the next images of the animation
     *
     * Waits for the image: a sample shows the image of its time.
     *
     * @param InOutRenderContext The request, which names its frame; it receives the texture of the image
     * @return False when the image cannot be read: the request is not to be rendered, and the render target keeps
     *         the image it shows. True otherwise, also for a frame that shows no cooked image
     */
    bool AcquireCookedImage(FOdysseyRenderContext& InOutRenderContext);

private:
    UOdysseyAnimation* mAnimation;
    TWeakPtr<FOdysseyAnimationMediaPlayer> mPlayer;
    TWeakPtr<FOdysseyAnimationMediaControls> mControls;
    TSharedPtr<class FOdysseyAnimationMediaTextureSample> mSample;
    int mCurrentFrameIndex;
    TArray<FGuid> mImageRenderingComposition;
    TStrongObjectPtr<UTextureRenderTarget2D> mRenderTarget; //PATCH: Needs to be in this class, otherwise gets destriyed on the wrong thread
    FOdysseyInvalidTileMap mInvalidTileMap;
    EOdysseyRenderingType mRenderType = EOdysseyRenderingType::Render;

    /** The stream of the cooked images of the animation; valid between OnOpen() and OnClose(). */
    TUniquePtr<FOdysseyAnimationImageStream> ImageStream;
};
