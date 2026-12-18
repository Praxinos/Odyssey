// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Engine/TextureDefines.h"
#include "Misc/Attribute.h"
#include "Misc/FrameTime.h"
#include "Tickable.h"

#if WITH_EDITOR
#include "TickableEditorObject.h"
#endif

#include "OdysseyAnimationImageStream.h"
#include "OdysseyAnimationLateImageBehaviour.h"
#include "OdysseyAnimationViewers.h"
#include "OdysseyInvalidTileMap.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingFlags.h"
#include "OdysseyRenderingType.h"

#include "OdysseyAnimationPlayer.generated.h"

class FOdysseyRenderPreview;
class UOdysseyAnimation;
struct FOdysseyRenderContext;

UENUM()
enum class EOdysseyAnimationPlayerStatus
{
    Playing,
    Paused,
    Stopped,
    Scrubbing
};



UENUM(BlueprintType)
enum class EOdysseyAnimationPlayerPostBehaviour : uint8
{
    Hold,
    Loop
};

UENUM(BlueprintType)
enum class EOdysseyAnimationPlayerPlayRange : uint8
{
    AnimationBounds,
    Infinite,
    Custom
};

UENUM(BlueprintType)
enum class EOdysseyAnimationPlayerStopBehaviour : uint8
{
    SeekToStart,
    SeekToDisplayedFrame,
    SeekToCurrentFrame
};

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

UCLASS()
class ODYSSEYANIMATION_API UOdysseyAnimationPlayer
    : public UObject
    , public FOdysseyTickClass
{
    GENERATED_BODY()

public:
    UOdysseyAnimationPlayer();

public:
    DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSimpleDynamicMulticastDelegate);

    //C++ Events
    FSimpleMulticastDelegate& OnAnimationChanged();
    FSimpleMulticastDelegate& OnRenderTargetChanged();
    FSimpleMulticastDelegate& OnCursorFrameChanged();
    FSimpleMulticastDelegate& OnDisplayedFrameChanged();
    FSimpleMulticastDelegate& OnCurrentFrameChanged();
    FSimpleMulticastDelegate& OnStatusChanged();

protected:
    virtual void PostInitProperties() override;
    virtual void PostReinitProperties() override;
    virtual void PostLoad() override;
    virtual void PostDuplicate(EDuplicateMode::Type iDuplicateMode) override;
    virtual void Serialize(FArchive& Ar) override;
    /** Stops ticking and listening to rendering changes. */
    virtual void BeginDestroy() override;

#if WITH_EDITOR
    virtual void PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent) override;
    virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
    virtual void PostEditImport() override;
    virtual void PostTransacted(const FTransactionObjectEvent& iTransactionEvent) override;
    void PropertyChanged(const FName& iPropertyName);
#endif

    void AnimationChanged();
    void LODGroupChanged();

public:
    /** Start playing the animation, backward if requested. */
    UFUNCTION(BlueprintCallable, Category="Odyssey|AnimationPlayer")
    void Play(bool iBackward = false);

    /** Pause the playback on the displayed frame. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void Pause();

    /**
     * Stop the playback.
     *
     * The frame shown after stopping depends on the Stop Behaviour.
     */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void Stop();

    /** Move the player cursor to the given frame. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SeekToFrame(FFrameTime iFrame);

    /** Return the render target in which the animation is rendered. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    UTextureRenderTarget2D* GetRenderTarget();

    /** Return the player status: Playing, Paused, Stopped or Scrubbing. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    EOdysseyAnimationPlayerStatus GetStatus() const;

    /**
     * Return the frame on which the player cursor is.
     *
     * It may be outside the animation bounds,
     * in the Pre/Post Behaviour range.
     */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    FFrameTime GetCursorFrame() const;

    /** Return the current frame of the player when it is stopped. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    FFrameTime GetCurrentFrame() const;

    /**
     * Return the animation frame currently displayed.
     *
     * It is always within the animation bounds.
     */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    FFrameTime GetDisplayedFrame() const;

    /** Set the Animation 2D to play. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SetAnimation(UOdysseyAnimation* iAnimation);

    /** Return the Animation 2D played by this player. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    UOdysseyAnimation* GetAnimation() const;

    /**
     * Convert a frame to the animation frame to display.
     *
     * Apply the Pre Behaviour or Post Behaviour when the given frame is
     * before or after the animation bounds.
     */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    FFrameTime ApplyPrePostBehaviour(FFrameTime iFrame) const;

    /** Set the behaviour used when playing before the animation start. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SetPreBehaviour(EOdysseyAnimationPlayerPostBehaviour iValue);

    /** Set the behaviour used when playing after the animation end. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SetPostBehaviour(EOdysseyAnimationPlayerPostBehaviour iValue);

    /** Return whether the animation is played backward. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    bool IsBackward() const;

    /** Start scrubbing: the status becomes Scrubbing until End Scrub. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void BeginScrub();

    /** End scrubbing and stop the player on the cursor frame. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void EndScrub();

    /** Set whether the playback loops within the play range. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer", meta = (DisplayName = "Set IsLooping"))
    void SetIsLoopingInPlayRange(bool IsLooping);

    /** Return whether the playback loops within the play range. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer", meta = (DisplayName = "Get IsLooping"))
    bool GetIsLoopingInPlayRange() const;

    /** Set the frame range to play: animation bounds, infinite, custom. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SetPlayRange(EOdysseyAnimationPlayerPlayRange PlayRange);

    /** Return the frame range to play: animation bounds, infinite, custom. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    EOdysseyAnimationPlayerPlayRange GetPlayRange() const;

    /** Set the start and end frames used when Play Range is Custom. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SetCustomPlayRange(FFrameNumber StartFrame, FFrameNumber EndFrame);

    /** Return the start and end frames used when Play Range is Custom. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    void GetCustomPlayRange(FFrameNumber& StartFrame, FFrameNumber& EndFrame);

    /** Set what the player does when the image of its frame is not loaded yet. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SetLateImageBehaviour(EOdysseyAnimationLateImageBehaviour InLateImageBehaviour);

    /** Return what the player does when the image of its frame is not loaded yet. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    EOdysseyAnimationLateImageBehaviour GetLateImageBehaviour() const;

    UE_DEPRECATED( 5.8, "Function has been deprecated, Please use SetStopBehaviour" )
    /** Deprecated: use SetStopBehaviour instead. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer", meta=(DeprecatedFunction, DeprecationMessage="Function has been deprecated, Please use SetStopBehaviour"))
    void SetRewindOnStop(bool Rewind);

    UE_DEPRECATED( 5.8, "Function has been deprecated, Please use GetStopBehaviour" )
    /** Deprecated: use GetStopBehaviour instead. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer", meta=(DeprecatedFunction, DeprecationMessage="Function has been deprecated, Please use GetStopBehaviour"))
    bool GetRewindOnStop() const;

    /** Set which frame the player seeks to when the playback stops. */
    UFUNCTION(BlueprintCallable, Category = "Odyssey|AnimationPlayer")
    void SetStopBehaviour(EOdysseyAnimationPlayerStopBehaviour Value);

    /** Return which frame the player seeks to when the playback stops. */
    UFUNCTION(BlueprintPure, Category = "Odyssey|AnimationPlayer")
    EOdysseyAnimationPlayerStopBehaviour GetStopBehaviour() const;

    void SetLODGroup(enum TextureGroup iTextureGroup);
    enum TextureGroup GetLODGroup() const;

    /**
     * @brief Records whether an object that shows the render target is on screen
     *
     * While viewers are recorded and none is on screen, the player keeps its time, its frame and its events, but
     * renders no image: its render target keeps the image it shows. It renders its frame again as soon as a viewer
     * is on screen. A player with no recorded viewer always renders, and so does an offline render, such as Movie
     * Render Queue, and a render target that shows no image yet. Must be called on the game thread.
     *
     * @param Viewer The object showing the render target; recorded until RemoveViewer() or its destruction
     * @param State Whether the viewer is on screen
     */
    void SetViewerState(TNotNull<const UObject*> Viewer, EOdysseyAnimationViewerState State);

    /**
     * Forgets a viewer recorded by SetViewerState(); does nothing for another object. When this ends a suspension,
     * the player renders its current frame at its next update, not during this call. Must be called on the game thread.
     */
    void RemoveViewer(TNotNull<const UObject*> Viewer);

#if WITH_EDITOR
    void SetRenderType(TAttribute<EOdysseyRenderingType> iRenderType);
    EOdysseyRenderingType GetRenderType() const;
    /** Sets the options of the renders of the player, read at each update: a change renders the whole frame again. */
    void SetRenderFlags(TAttribute<EOdysseyRenderingFlags> InRenderFlags);
    /** Returns the options of the renders of the player. */
    EOdysseyRenderingFlags GetRenderFlags() const;
    void SetIgnorePrePostBehaviour(bool iValue);
    bool GetIgnorePrePostBehaviour() const;
#endif

protected:
    // FTickableGameObject implementation
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UOdysseyAnimation, STATGROUP_Tickables); }

private:
    /**
     * Starts ticking, in builds without the editor, and listening to rendering changes; does nothing for templates.
     * Must be called on the game thread, once construction is complete.
     */
    void StartUpdating();

    /** Stops what StartUpdating() started. */
    void StopUpdating();

    void InitializeRenderTarget();
    FFrameTime ApplyPreBehaviour(FFrameTime iFrame) const;
    FFrameTime ApplyPostBehaviour(FFrameTime iFrame) const;
    void UpdateTexture();

    /**
     * @brief Gives a render request the cooked image its frame shows, read ahead with the next images of the play range
     *
     * @param InOutRenderContext The request, which names its frame; it receives the texture of the image
     * @return False when the image is late or cannot be read: the request is not to be rendered, and the render
     *         target keeps the image it shows. True otherwise, also for a frame that shows no cooked image
     */
    bool AcquireCookedImage(FOdysseyRenderContext& InOutRenderContext);

    /** Returns the stream of the cooked images of the animation, created at the first call and when the animation changed. */
    FOdysseyAnimationImageStream& FindOrCreateImageStream();

    /** Returns the frames of the animation the player shows, both bounds included. */
    FInt32Range GetReadRange() const;

    /** Returns whether the engine renders offline, e.g. for Movie Render Queue. */
    static bool IsOfflineRender();

    /** Returns whether the player renders no image for now, as SetViewerState() describes. */
    bool IsRenderSuspended() const;

    void OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent);
    void OnRenderPreviewInvalidated(const TArray<FIntRect>& Rects);

public:
    /**
     * Sets the view preview rendered by this player, e.g. the uncommitted edits of a tool.
     *
     * @param Preview The preview; null to render without preview.
     */
    void SetRenderPreview(TSharedPtr<FOdysseyRenderPreview> Preview);
    FFrameTime ClampFrameToPlayRange(FFrameTime InFrame) const;

private:
    /**
     * The animation to play
     */
    UPROPERTY( EditAnywhere, Category="Animation" )
    TObjectPtr<UOdysseyAnimation> Animation;

    /*
    * Are we looping ?
    * If PlayRange is EOdysseyAnimationPlayerPlayRange::Custom, loop between the defined custom start and end frame
    * Otherwise, loop between the animation bounds (even if PlayRange is EOdysseyAnimationPlayerPlayRange::Infinite)
    */
    UPROPERTY( EditAnywhere, Category="Animation" )
    bool IsLoopingInPlayRange = true;

    /**
     * Defines the frame Range to play
     */
    UPROPERTY( EditAnywhere, Category="Animation" )
    EOdysseyAnimationPlayerPlayRange PlayRange = EOdysseyAnimationPlayerPlayRange::AnimationBounds; //Infinite, Custom

    /**
     * If PlayRange is EOdysseyAnimationPlayerPlayRange::Custom
     * defines the frame the Play should start at
     */
    UPROPERTY( EditAnywhere, Category="Animation", meta=(EditConditionHides, EditCondition="PlayRange==EOdysseyAnimationPlayerPlayRange::Custom") )
    FFrameNumber CustomPlayRangeStartFrame;

    /**
     * If PlayRange is EOdysseyAnimationPlayerPlayRange::Custom
     * defines the end frame the Play should end at
     */
    UPROPERTY( EditAnywhere, Category="Animation", meta=(EditConditionHides, EditCondition="PlayRange==EOdysseyAnimationPlayerPlayRange::Custom") )
    FFrameNumber CustomPlayRangeEndFrame;

    /**
     * If PlayRange is not AnimationBound
     * Defines the behaviour to use when playing before the start of the Animation's bounds
     */
    UPROPERTY( EditAnywhere, Category="Animation" )
    EOdysseyAnimationPlayerPostBehaviour PreBehaviour = EOdysseyAnimationPlayerPostBehaviour::Loop;

    /**
     * If PlayRange is not AnimationBound
     * Defines the behaviour to use when playing after the end of the Animation's bounds
     */
    UPROPERTY( EditAnywhere, Category="Animation" )
    EOdysseyAnimationPlayerPostBehaviour PostBehaviour = EOdysseyAnimationPlayerPostBehaviour::Loop;

    /**
     * The LODGroup to use for the RenderTarget in which the animation is Rendered
     */
    UPROPERTY( EditAnywhere, Category="Animation", meta=(DisplayName="Texture Group"), AssetRegistrySearchable )
    TEnumAsByte<enum TextureGroup> LODGroup = TEXTUREGROUP_Pixels2D;

    /**
     * If true, when Play stops or Stop() is called, automatically seeks to the frame on which the Play started
     */
    UPROPERTY( EditAnywhere, Category="Animation" )
    EOdysseyAnimationPlayerStopBehaviour StopBehaviour = EOdysseyAnimationPlayerStopBehaviour::SeekToStart;

    /**
     * What the player does, in a packaged game, when the image of its frame is not loaded yet.
     *
     * Offline renders, such as Movie Render Queue, always wait.
     */
    UPROPERTY( EditAnywhere, Category="Animation" )
    EOdysseyAnimationLateImageBehaviour LateImageBehaviour = EOdysseyAnimationLateImageBehaviour::Wait;

public:
    /**
     * Defines the speed of the animation in percentage of the animation framerate
     * 1.0 = 100% speed
     */
    UPROPERTY( EditAnywhere, BlueprintReadWrite, Category="Animation" )
    float PlayRate = 1.0f; //1.0f means 100% of the animation framepersecond

    /**
     * The RenderTarget in which the animation is Rendered
     */
    UPROPERTY( Transient, DuplicateTransient )
    TObjectPtr<UTextureRenderTarget2D> RenderTarget;

public:
    //Blueprint Events

    /**
     * Fired when the player current frame changes (ex: when seeking or when playing)
     */
    UPROPERTY(BlueprintAssignable, Category = Events, meta = (DisplayName = "On Frame Changed"))
    FSimpleDynamicMulticastDelegate BP_OnFrameChanged;

    /**
     * Fired when the player status changes (ex: when paused or when stopped)
     */
    UPROPERTY(BlueprintAssignable, Category = Events, meta = (DisplayName = "On Status Changed"))
    FSimpleDynamicMulticastDelegate BP_OnStatusChanged;

private:
    //DEPRECATED
    UPROPERTY()
    bool bRewindOnStop_DEPRECATED = false;

#if WITH_EDITOR
    //Allows to have Infinite Animation Scrubbing in Editor
    bool mIgnorePrePostBehaviour = false;
#endif

    TAttribute<EOdysseyRenderingType> mRenderType = EOdysseyRenderingType::Render;
    /** Set by SetRenderFlags(); read at each update into the render request and compared with RenderedFlags. */
    TAttribute<EOdysseyRenderingFlags> RenderFlags = EOdysseyRenderingFlags::None;
    bool mIsBackward = false;
    FFrameTime mCursorFrame; //The frame on which the player cursor is (does not correspond to timeline cursor when cursorframe is in Pre/PostBehaviour range)
    FFrameTime mCurrentFrame; //Current frame when stopped (also the frame currently edited by the editor)
    FFrameTime mDisplayedFrame; //Displayed frame when playing / Scrubbing / Paused (always in animation bounds)
    TArray<FGuid>   mImageRenderingComposition;
    /** The type of the render the render target holds: a render of another type renders the whole frame again. */
    EOdysseyRenderingType RenderedType = EOdysseyRenderingType::Render;
    /** The options of the render the render target holds: a render with other options renders the whole frame again. */
    EOdysseyRenderingFlags RenderedFlags = EOdysseyRenderingFlags::None;
    FOdysseyInvalidTileMap mInvalidTileMap;
    TSharedPtr<FOdysseyRenderPreview> RenderPreview;
    FDelegateHandle RenderPreviewInvalidatedHandle;

    /** The binding of OnRenderingChanged() to IOdysseyRenderingAbility::OnRenderingChangedDelegate(); valid between StartUpdating() and StopUpdating(). */
    FDelegateHandle RenderingChangedHandle;

    /** The stream of the cooked images of ImageStreamAnimation; null until the player shows a cooked image. */
    TUniquePtr<FOdysseyAnimationImageStream> ImageStream;

    /** The animation whose cooked images ImageStream reads. */
    TWeakObjectPtr<const UOdysseyAnimation> ImageStreamAnimation;

    /** Whether the render target shows a cooked image of the animation, which the player can keep when the next one is late. */
    bool bShowsCookedImage = false;

    /** The objects that told the player whether they show its render target on screen. */
    FOdysseyAnimationViewers Viewers;

    EOdysseyAnimationPlayerStatus Status = EOdysseyAnimationPlayerStatus::Stopped;

private:
    //C++ Events
    FSimpleMulticastDelegate mOnAnimationChanged;
    FSimpleMulticastDelegate mOnRenderTargetChanged;
    FSimpleMulticastDelegate mOnCurrentFrameChanged;
    FSimpleMulticastDelegate mOnDisplayedFrameChanged;
    FSimpleMulticastDelegate mOnCursorFrameChanged;
    FSimpleMulticastDelegate mOnStatusChanged;
};
