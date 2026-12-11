// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "PrimitiveSceneInfoData.h"
#include "Tickable.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationOffScreenBehaviour.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyAnimationViewerState.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationOffScreenTests
{
using namespace Odyssey::AnimationEditorTests;

/** The largest difference between a rendered component and the fill it shows. */
constexpr float FillTolerance = 0.002f;

/** A frame of the first cell of MakeAnimation(), which the second cell does not cover. */
constexpr int32 FirstCellFrame = 0;

/** A frame of the second cell of MakeAnimation(), which the first cell does not cover. */
constexpr int32 SecondCellFrame = 2;

/** Creates the animation of MakeAnimation(), 8 bits per channel, kept alive by the returned pointer. */
TStrongObjectPtr<UOdysseyAnimation> MakeTwoCellAnimation()
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    return TStrongObjectPtr<UOdysseyAnimation>(NewAnimation);
}

/** Creates a player of an animation; it has no render target yet. */
TStrongObjectPtr<UOdysseyAnimationPlayer> MakePlayer(const TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationPlayer* const NewPlayer = NewObject<UOdysseyAnimationPlayer>();
    TStrongObjectPtr<UOdysseyAnimationPlayer> Player(NewPlayer);
    Player->SetAnimation(Animation);
    return Player;
}

/** Creates a player of an animation whose render target shows the first frame. */
TStrongObjectPtr<UOdysseyAnimationPlayer> MakeShowingPlayer(const TNotNull<UOdysseyAnimation*> Animation)
{
    TStrongObjectPtr<UOdysseyAnimationPlayer> Player = MakePlayer(Animation);
    // The first call creates the render target and renders the frame of the player.
    Player->GetRenderTarget();
    return Player;
}

/** Updates a player as the engine does at each frame, without advancing its time. */
void UpdatePlayer(const TNotNull<UOdysseyAnimationPlayer*> Player)
{
    FTickableObjectBase* const Tickable = Player;
    Tickable->Tick(0.0f);
}

/** Makes a component show an animation with its own player; returns that player, or null when it has none. */
UOdysseyAnimationPlayer* ShowAnimation(const TNotNull<UOdysseyAnimationComponent*> Component, const TNotNull<UOdysseyAnimation*> Animation)
{
    Component->SetAnimation(Animation);
    return Component->GetPlayer();
}

/** Makes a component show a player it does not own. */
void ShowPlayer(const TNotNull<UOdysseyAnimationComponent*> Component, const TNotNull<UOdysseyAnimationPlayer*> Player)
{
    Component->SetMode(EOdysseyAnimationComponentMode::Player);
    Component->SetPlayer(Player);
}

/** Returns the pixels the render target of a player shows; empty, with the reason logged, when it has none. */
TArray<FLinearColor> ReadShownPixels(const TNotNull<UOdysseyAnimationPlayer*> Player)
{
    UTextureRenderTarget2D* const Target = Player->GetRenderTarget();
    if (Target == nullptr)
    {
        UE_LOGF(LogTemp, Error, "The player of %ls has no render target.", *GetNameSafe(Player->GetAnimation()));
        return {};
    }
    return ReadPixels(Target);
}

/** Checks that a player shows the cell of MakeAnimation() filled with Seed; returns whether it does. */
bool CheckShowsCell(FAutomationTestBase& Test, const FStringView What, const TNotNull<UOdysseyAnimationPlayer*> Player, const uint8 Seed)
{
    const TArray<FLinearColor> Expected = ExpectedFillPixels(Seed);
    const TArray<FLinearColor> Shown = ReadShownPixels(Player);
    return ComparePixels(Test, What, Expected, Shown, FillTolerance);
}

/** Checks that the world of a component ticks it; returns whether it does. */
bool CheckTicks(FAutomationTestBase& Test, const TNotNull<const UOdysseyAnimationComponent*> Component)
{
    const bool bIsTickRegistered = Component->PrimaryComponentTick.IsTickFunctionRegistered();
    const bool bIsTickEnabled = Component->IsComponentTickEnabled();
    const bool bRegistered = Test.TestTrue(TEXT("The tick of the component is registered"), bIsTickRegistered);
    const bool bEnabled = Test.TestTrue(TEXT("The tick of the component is enabled"), bIsTickEnabled);
    return bRegistered && bEnabled;
}

/**
 * Makes the engine render in real time as long as this object lives: with a fixed time step or in a benchmark, a
 * player takes the render for an offline one and never suspends.
 */
class FScopedRealTimeRender
{
public:
    /** Restores the time step and the benchmark state of the engine. */
    ~FScopedRealTimeRender()
    {
        FApp::SetUseFixedTimeStep(bUsedFixedTimeStep);
        FApp::SetBenchmarking(bWasBenchmarking);
    }

    /** Records the time step and the benchmark state of the engine, then disables both. */
    FScopedRealTimeRender()
        : bUsedFixedTimeStep(FApp::UseFixedTimeStep())
        , bWasBenchmarking(FApp::IsBenchmarking())
    {
        FApp::SetUseFixedTimeStep(false);
        FApp::SetBenchmarking(false);
    }

    /** The recorded state is restored once. */
    FScopedRealTimeRender(const FScopedRealTimeRender&) = delete;

    /** Deleted for the reason given on the copy constructor. */
    FScopedRealTimeRender& operator=(const FScopedRealTimeRender&) = delete;

private:
    /** Whether the engine used a fixed time step before this object. */
    const bool bUsedFixedTimeStep;

    /** Whether the engine was benchmarking before this object. */
    const bool bWasBenchmarking;
};

/**
 * A world no view draws, alive as long as this object: the renderer never tells its components they are on screen.
 */
class FScopedUndrawnWorld
{
public:
    /** Ends the play of the world when it began, then destroys the world and its actors. */
    ~FScopedUndrawnWorld()
    {
        if (World->GetBegunPlay())
        {
            World->EndPlay(EEndPlayReason::Quit);
        }
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    }

    /** Creates the world; a game world begins its play, so that it ticks the components of the actors spawned in it. */
    explicit FScopedUndrawnWorld(const EWorldType::Type WorldType)
    {
        World = UWorld::CreateWorld(WorldType, false);
        FWorldContext& Context = GEngine->CreateNewWorldContext(WorldType);
        Context.SetCurrentWorld(World);
        if (WorldType != EWorldType::Game)
        {
            return;
        }

        const FURL Url;
        World->InitializeActorsForPlay(Url);
        // UWorld::BeginPlay() begins the play of the actors through a game mode, which this world has not.
        AWorldSettings* const Settings = World->GetWorldSettings();
        Settings->NotifyBeginPlay();
    }

    /** A world belongs to one scope. */
    FScopedUndrawnWorld(const FScopedUndrawnWorld&) = delete;

    /** Deleted for the reason given on the copy constructor. */
    FScopedUndrawnWorld& operator=(const FScopedUndrawnWorld&) = delete;

    /** Spawns an animation actor; returns its component, or null, with the reason logged, when it cannot be spawned. */
    UOdysseyAnimationComponent* SpawnComponent()
    {
        AOdysseyAnimationActor* const Actor = World->SpawnActor<AOdysseyAnimationActor>();
        if (Actor == nullptr)
        {
            UE_LOGF(LogTemp, Error, "The animation actor cannot be spawned in %ls.", *GetNameSafe(World));
            return nullptr;
        }

        UOdysseyAnimationComponent* const Component = Actor->GetAnimationComponent();
        if (Component == nullptr)
        {
            UE_LOGF(LogTemp, Error, "%ls has no animation component.", *GetNameSafe(Actor));
        }
        return Component;
    }

    /** Ticks the world for FrameCount frames of FrameSeconds, each one a new frame of the engine. */
    void Tick(const int32 FrameCount)
    {
        for (int32 FrameIndex = 0; FrameIndex < FrameCount; ++FrameIndex)
        {
            // A world ticks a component once per frame of the engine.
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, FrameSeconds);
        }
    }

    /** Tells a component a view draws it on screen now, as the renderer does. */
    void DrawOnScreen(const TNotNull<UOdysseyAnimationComponent*> Component)
    {
        const float NowSeconds = World->GetTimeSeconds();
        const FPrimitiveSceneInfoData& SceneData = Component->GetSceneData();
        SceneData.SetLastRenderTime(NowSeconds, true);
    }

    /** More frames of FrameSeconds than a component drawn once still counts as on screen: half a second or 3 frames. */
    static constexpr int32 OffScreenFrameCount = 8;

private:
    /** The duration of a frame of Tick(), in seconds. */
    static constexpr float FrameSeconds = 0.1f;

    /** The world; rooted by its context. */
    UWorld* World = nullptr;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerOffScreenKeepsImageTest, "Odyssey.Animation.Player.OffScreenViewerKeepsShownImage", Odyssey::AnimationEditorTests::Flags)

/** A player whose only viewer is off screen renders no image: its render target keeps the image it showed. */
bool FOdysseyAnimationPlayerOffScreenKeepsImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> PlayerOwner = MakeShowingPlayer(Animation.Get());
    UOdysseyAnimationPlayer* const Player = PlayerOwner.Get();
    if (!CheckShowsCell(*this, TEXT("The player shows the first cell before its viewer is off screen"), Player, FirstSeed))
    {
        return false;
    }
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    CheckShowsCell(*this, TEXT("The player still shows the first cell on a frame of the second"), Player, FirstSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerOffScreenChangesFrameTest, "Odyssey.Animation.Player.OffScreenViewerLetsFrameChange", Odyssey::AnimationEditorTests::Flags)

/** A player whose only viewer is off screen still changes frame. */
bool FOdysseyAnimationPlayerOffScreenChangesFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> Player = MakeShowingPlayer(Animation.Get());
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    const FFrameTime DisplayedFrame = Player->GetDisplayedFrame();
    const int32 DisplayedFrameNumber = DisplayedFrame.GetFrame().Value;
    TestEqual(TEXT("Displayed frame of the player"), DisplayedFrameNumber, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerBackOnScreenTest, "Odyssey.Animation.Player.ViewerBackOnScreenShowsCurrentFrame", Odyssey::AnimationEditorTests::Flags)

/** A player renders the frame it is on as soon as a viewer is back on screen. */
bool FOdysseyAnimationPlayerBackOnScreenTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> PlayerOwner = MakeShowingPlayer(Animation.Get());
    UOdysseyAnimationPlayer* const Player = PlayerOwner.Get();
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while its viewer is off screen"), Player, FirstSeed))
    {
        return false;
    }

    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OnScreen);

    CheckShowsCell(*this, TEXT("The player shows the second cell once its viewer is on screen"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerRemovedViewerNoImageTest, "Odyssey.Animation.Player.RemovedViewerRendersNoImage", Odyssey::AnimationEditorTests::Flags)

/** Removing the last viewer of a player, off screen, renders no image: a viewer destroyed with its player costs none. */
bool FOdysseyAnimationPlayerRemovedViewerNoImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> PlayerOwner = MakeShowingPlayer(Animation.Get());
    UOdysseyAnimationPlayer* const Player = PlayerOwner.Get();
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while its viewer is off screen"), Player, FirstSeed))
    {
        return false;
    }

    Player->RemoveViewer(Viewer);

    CheckShowsCell(*this, TEXT("The player still shows the first cell once its viewer is removed"), Player, FirstSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerRemovedViewerTest, "Odyssey.Animation.Player.RemovedViewerShowsCurrentFrameAtNextUpdate", Odyssey::AnimationEditorTests::Flags)

/** A player whose last viewer, off screen, is removed renders the frame it is on at its next update. */
bool FOdysseyAnimationPlayerRemovedViewerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> PlayerOwner = MakeShowingPlayer(Animation.Get());
    UOdysseyAnimationPlayer* const Player = PlayerOwner.Get();
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    UpdatePlayer(Player);
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while its viewer is off screen"), Player, FirstSeed))
    {
        return false;
    }
    Player->RemoveViewer(Viewer);

    UpdatePlayer(Player);

    CheckShowsCell(*this, TEXT("The player shows the second cell once its viewer is removed"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerOneOnScreenTest, "Odyssey.Animation.Player.OneOnScreenViewerShowsFrames", Odyssey::AnimationEditorTests::Flags)

/** A player with a viewer on screen renders its frames, whatever its other viewers. */
bool FOdysseyAnimationPlayerOneOnScreenTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const UObject* const OtherViewer = UObject::StaticClass();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> Player = MakeShowingPlayer(Animation.Get());
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    Player->SetViewerState(OtherViewer, EOdysseyAnimationViewerState::OnScreen);

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    CheckShowsCell(*this, TEXT("The player shows the second cell"), Player.Get(), SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerFirstImageTest, "Odyssey.Animation.Player.OffScreenViewerShowsFirstImage", Odyssey::AnimationEditorTests::Flags)

/** A player whose render target shows no image yet renders one, though its only viewer is off screen. */
bool FOdysseyAnimationPlayerFirstImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> Player = MakePlayer(Animation.Get());

    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);

    // The read creates the render target.
    CheckShowsCell(*this, TEXT("The player shows the first cell"), Player.Get(), FirstSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerOfflineRenderTest, "Odyssey.Animation.Player.OfflineRenderShowsFramesOffScreen", Odyssey::AnimationEditorTests::Flags)

/** An offline render, which uses a fixed time step, renders the frames of a player whose only viewer is off screen. */
bool FOdysseyAnimationPlayerOfflineRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> Player = MakeShowingPlayer(Animation.Get());
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    // Restored by RealTimeRender.
    FApp::SetUseFixedTimeStep(true);

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    CheckShowsCell(*this, TEXT("The player shows the second cell"), Player.Get(), SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerBenchmarkTest, "Odyssey.Animation.Player.BenchmarkShowsFramesOffScreen", Odyssey::AnimationEditorTests::Flags)

/** A benchmark renders the frames of a player whose only viewer is off screen. */
bool FOdysseyAnimationPlayerBenchmarkTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const UObject* const Viewer = GetTransientPackage();
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> Player = MakeShowingPlayer(Animation.Get());
    Player->SetViewerState(Viewer, EOdysseyAnimationViewerState::OffScreen);
    // Restored by RealTimeRender.
    FApp::SetBenchmarking(true);

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    CheckShowsCell(*this, TEXT("The player shows the second cell"), Player.Get(), SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentUndrawnSuspendsTest, "Odyssey.Animation.Component.UndrawnComponentKeepsShownImage", Odyssey::AnimationEditorTests::Flags)

/** In a game, the player of a component no view draws renders no image: its render target keeps the image it showed. */
bool FOdysseyAnimationComponentUndrawnSuspendsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    World.Tick(1);
    if (!CheckShowsCell(*this, TEXT("The player shows the first cell before the seek"), Player, FirstSeed))
    {
        return false;
    }

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    CheckShowsCell(*this, TEXT("The player still shows the first cell on a frame of the second"), Player, FirstSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentDrawnAgainTest, "Odyssey.Animation.Component.ComponentDrawnAgainShowsCurrentFrame", Odyssey::AnimationEditorTests::Flags)

/** In a game, the player of a component a view draws on screen again renders the frame it is on. */
bool FOdysseyAnimationComponentDrawnAgainTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    if (!CheckTicks(*this, Component))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    Player->GetRenderTarget();
    World.Tick(1);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while no view draws its component"), Player, FirstSeed))
    {
        return false;
    }
    World.DrawOnScreen(Component);

    World.Tick(1);

    CheckShowsCell(*this, TEXT("The player shows the second cell once a view draws its component"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentNoLongerDrawnTest, "Odyssey.Animation.Component.ComponentNoLongerDrawnKeepsShownImage", Odyssey::AnimationEditorTests::Flags)

/** In a game, the player of a component views no longer draw renders no image: its render target keeps the image it showed. */
bool FOdysseyAnimationComponentNoLongerDrawnTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    Player->GetRenderTarget();
    World.DrawOnScreen(Component);
    World.Tick(1);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    if (!CheckShowsCell(*this, TEXT("The player shows the second cell while its component is drawn"), Player, SecondSeed))
    {
        return false;
    }
    World.Tick(FScopedUndrawnWorld::OffScreenFrameCount);

    Player->SeekToFrame(FFrameTime(FirstCellFrame));

    CheckShowsCell(*this, TEXT("The player still shows the second cell on a frame of the first"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentUpdateBehaviourTest, "Odyssey.Animation.Component.UpdateBehaviourShowsFramesUndrawn", Odyssey::AnimationEditorTests::Flags)

/** In a game, the player of a component no view draws renders the frame it is on once the component updates off screen. */
bool FOdysseyAnimationComponentUpdateBehaviourTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    if (!CheckTicks(*this, Component))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    Player->GetRenderTarget();
    World.Tick(1);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while its component suspends it"), Player, FirstSeed))
    {
        return false;
    }

    Component->SetOffScreenBehaviour(EOdysseyAnimationOffScreenBehaviour::Update);

    CheckShowsCell(*this, TEXT("The player shows the second cell"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentEditorWorldTest, "Odyssey.Animation.Component.EditorWorldComponentShowsFramesUndrawn", Odyssey::AnimationEditorTests::Flags)

/** In an editor world, the player of a component no view draws renders its frames. */
bool FOdysseyAnimationComponentEditorWorldTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Editor);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    // A component whose tick is disabled shows its frames in any world: the test would prove nothing of this one.
    const bool bIsTickEnabled = Component->IsComponentTickEnabled();
    if (!TestTrue(TEXT("The tick of the component is enabled"), bIsTickEnabled))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    if (!CheckShowsCell(*this, TEXT("The player shows the first cell before the seek"), Player, FirstSeed))
    {
        return false;
    }
    // Makes the component tell its state again, now that its tick is enabled.
    Component->SetOffScreenBehaviour(EOdysseyAnimationOffScreenBehaviour::Suspend);

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    CheckShowsCell(*this, TEXT("The player shows the second cell"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentWithoutTickTest, "Odyssey.Animation.Component.ComponentWithoutTickShowsFramesUndrawn", Odyssey::AnimationEditorTests::Flags)

/** In a game, the player of a component no view draws renders the frame it is on once the component no longer ticks. */
bool FOdysseyAnimationComponentWithoutTickTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    if (!CheckTicks(*this, Component))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    Player->GetRenderTarget();
    World.Tick(1);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while its component ticks"), Player, FirstSeed))
    {
        return false;
    }

    Component->SetComponentTickEnabled(false);

    CheckShowsCell(*this, TEXT("The player shows the second cell"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentUnregisteredNoImageTest, "Odyssey.Animation.Component.UnregisteredComponentRendersNoImage", Odyssey::AnimationEditorTests::Flags)

/** In a game, unregistering a component no view draws renders no image of its player. */
bool FOdysseyAnimationComponentUnregisteredNoImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    Player->GetRenderTarget();
    World.Tick(1);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while its component is registered"), Player, FirstSeed))
    {
        return false;
    }

    Component->UnregisterComponent();

    CheckShowsCell(*this, TEXT("The player still shows the first cell once its component is unregistered"), Player, FirstSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentUnregisteredTest, "Odyssey.Animation.Component.UnregisteredComponentFreesPlayer", Odyssey::AnimationEditorTests::Flags)

/** In a game, a player whose component, which no view draws, is unregistered renders the frame it is on at its next update. */
bool FOdysseyAnimationComponentUnregisteredTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    UOdysseyAnimationPlayer* const Player = ShowAnimation(Component, Animation.Get());
    if (!TestNotNull(TEXT("Player of the component"), Player))
    {
        return false;
    }

    Player->GetRenderTarget();
    World.Tick(1);
    Player->SeekToFrame(FFrameTime(SecondCellFrame));
    UpdatePlayer(Player);
    if (!CheckShowsCell(*this, TEXT("The player still shows the first cell while its component is registered"), Player, FirstSeed))
    {
        return false;
    }
    Component->UnregisterComponent();

    UpdatePlayer(Player);

    CheckShowsCell(*this, TEXT("The player shows the second cell once its component is unregistered"), Player, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentChangedPlayerTest, "Odyssey.Animation.Component.ChangedPlayerFreesFormerPlayer", Odyssey::AnimationEditorTests::Flags)

/** In a game, a player a component, which no view draws, no longer shows renders the frame it is on at its next update. */
bool FOdysseyAnimationComponentChangedPlayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> FormerPlayerOwner = MakeShowingPlayer(Animation.Get());
    UOdysseyAnimationPlayer* const FormerPlayer = FormerPlayerOwner.Get();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> NewPlayer = MakePlayer(Animation.Get());
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const Component = World.SpawnComponent();
    if (!TestNotNull(TEXT("Spawned component"), Component))
    {
        return false;
    }

    ShowPlayer(Component, FormerPlayer);
    World.Tick(1);
    FormerPlayer->SeekToFrame(FFrameTime(SecondCellFrame));
    UpdatePlayer(FormerPlayer);
    if (!CheckShowsCell(*this, TEXT("The former player still shows the first cell while the component shows it"), FormerPlayer, FirstSeed))
    {
        return false;
    }
    Component->SetPlayer(NewPlayer.Get());

    UpdatePlayer(FormerPlayer);

    CheckShowsCell(*this, TEXT("The former player shows the second cell once the component shows another"), FormerPlayer, SecondSeed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationComponentSharedPlayerTest, "Odyssey.Animation.Component.UpdateComponentKeepsSharedPlayerRendering", Odyssey::AnimationEditorTests::Flags)

/** In a game, a player shown by a component that updates off screen renders its frames, though another of its components suspends it. */
bool FOdysseyAnimationComponentSharedPlayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationOffScreenTests;
    const FScopedRealTimeRender RealTimeRender;
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTwoCellAnimation();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> PlayerOwner = MakeShowingPlayer(Animation.Get());
    UOdysseyAnimationPlayer* const Player = PlayerOwner.Get();
    FScopedUndrawnWorld World(EWorldType::Game);
    UOdysseyAnimationComponent* const UpdatingComponent = World.SpawnComponent();
    UOdysseyAnimationComponent* const SuspendingComponent = World.SpawnComponent();
    if (!TestNotNull(TEXT("First spawned component"), UpdatingComponent))
    {
        return false;
    }

    if (!TestNotNull(TEXT("Second spawned component"), SuspendingComponent))
    {
        return false;
    }

    if (!CheckTicks(*this, SuspendingComponent))
    {
        return false;
    }

    ShowPlayer(UpdatingComponent, Player);
    ShowPlayer(SuspendingComponent, Player);
    UpdatingComponent->SetOffScreenBehaviour(EOdysseyAnimationOffScreenBehaviour::Update);
    World.Tick(1);

    Player->SeekToFrame(FFrameTime(SecondCellFrame));

    CheckShowsCell(*this, TEXT("The player shows the second cell"), Player, SecondSeed);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
