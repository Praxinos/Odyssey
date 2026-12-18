// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR
#include "CoreGlobals.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameTime.h"
#include "Misc/NotNull.h"
#include "Tests/AutomationCommon.h"
#include "Tickable.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationPlayer.h"
#include "Tests/OdysseyAnimationTestUtils.h"

namespace Odyssey::AnimationRuntimeUpdateTests
{
/** The number of game frames a playing player is given to tick: the frame that runs the test may already have ticked its players. */
constexpr uint64 NumWaitedFrames = 2;

/** The path of the mesh a component displays on by default. */
const TCHAR* const ExpectedDefaultMeshPath = TEXT("/Odyssey/Meshes/S_1_Unit_Plane.S_1_Unit_Plane");

/** The path of the material a component renders with by default. */
const TCHAR* const ExpectedDefaultMaterialPath = TEXT("/Odyssey/Animation2D/DefaultAnimationMaterial.DefaultAnimationMaterial");

/** Returns a runtime animation of two runs, of two and three frames. */
UOdysseyAnimation* CreateAnimation()
{
    UOdysseyAnimation* const Animation = NewObject<UOdysseyAnimation>();
    Odyssey::AnimationTests::SetTwoRuns(Animation);
    return Animation;
}

/**
 * Checks that a component displays on the default mesh of the plugin, with its default material.
 *
 * @param Test The running test
 * @param Component The component to check
 * @return False, with a test error, when the component has no mesh, no material, or other ones than the default ones
 */
bool TestHasDefaultAssets(FAutomationTestBase& Test, const TNotNull<const UOdysseyAnimationComponent*> Component)
{
    const UStaticMesh* const Mesh = Component->GetStaticMesh().Get();
    if (!Test.TestNotNull(TEXT("Component mesh"), Mesh))
    {
        return false;
    }

    const UMaterialInterface* const Material = Component->GetAnimationMaterial();
    if (!Test.TestNotNull(TEXT("Component material"), Material))
    {
        return false;
    }

    const FString MeshPath = Mesh->GetPathName();
    const FString MaterialPath = Material->GetPathName();
    const bool bIsDefaultMesh = Test.TestEqual(TEXT("Component mesh path"), *MeshPath, ExpectedDefaultMeshPath);
    const bool bIsDefaultMaterial = Test.TestEqual(TEXT("Component material path"), *MaterialPath, ExpectedDefaultMaterialPath);
    return bIsDefaultMesh && bIsDefaultMaterial;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimePlayEnablesPlayerTickTest, "Odyssey.Animation.Runtime.PlayEnablesPlayerTick",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, players are constructed without ticking: once played, a player is ticked by the engine, which moves its cursor. */
bool FOdysseyAnimationRuntimePlayEnablesPlayerTickTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationRuntimeUpdateTests;
    UOdysseyAnimation* const Animation = CreateAnimation();
    const TSharedRef<TStrongObjectPtr<UOdysseyAnimation>> KeptAnimation = MakeShared<TStrongObjectPtr<UOdysseyAnimation>>(Animation);
    UOdysseyAnimationPlayer* const NewPlayer = NewObject<UOdysseyAnimationPlayer>();
    const TSharedRef<TStrongObjectPtr<UOdysseyAnimationPlayer>> Player = MakeShared<TStrongObjectPtr<UOdysseyAnimationPlayer>>(NewPlayer);
    // An infinite range without looping never brings the cursor back on its start frame: each tick puts it after the displayed
    // frame, which is at or after the start frame, whatever the time the engine gives the tick.
    NewPlayer->SetPlayRange(EOdysseyAnimationPlayerPlayRange::Infinite);
    NewPlayer->SetIsLoopingInPlayRange(false);
    NewPlayer->SetAnimation(Animation);
    const FFrameTime StartFrame = NewPlayer->GetCursorFrame();
    NewPlayer->Play(false);

    // The engine ticks each ticking player once per game frame.
    const uint64 LastWaitedFrame = GFrameCounter + NumWaitedFrames;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, KeptAnimation, Player, StartFrame, LastWaitedFrame]() -> bool
    {
        if (GFrameCounter < LastWaitedFrame)
        {
            return false;
        }

        // The engine chooses the time of its ticks: that the cursor moved is all this level can tell.
        // Odyssey.Animation.Player.TickAdvancesCursorByDeltaTime checks by how much a tick moves it.
        UOdysseyAnimationPlayer* const PlayingPlayer = Player->Get();
        const FFrameTime EndFrame = PlayingPlayer->GetCursorFrame();
        TestNotEqual(TEXT("The cursor of the playing player moved"), EndFrame, StartFrame);
        PlayingPlayer->Stop();
        return true;
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPlayerTickAdvancesCursorTest, "Odyssey.Animation.Player.TickAdvancesCursorByDeltaTime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** A tick moves the cursor of a playing player forward by its delta time, counted in frames of the animation at the play rate. */
bool FOdysseyAnimationPlayerTickAdvancesCursorTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationRuntimeUpdateTests;
    UOdysseyAnimation* const NewAnimation = CreateAnimation();
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    // Set here rather than read from the animation: the expected frame must not depend on the default rate.
    NewAnimation->FramesPerSecond = 24.0f;
    UOdysseyAnimationPlayer* const NewPlayer = NewObject<UOdysseyAnimationPlayer>();
    const TStrongObjectPtr<UOdysseyAnimationPlayer> Player(NewPlayer);
    NewPlayer->PlayRate = 1.0f;
    NewPlayer->SetAnimation(NewAnimation);
    NewPlayer->Play(false);

    // Tick() is public in the tickable base only.
    FTickableObjectBase& Tickable = *NewPlayer;
    Tickable.Tick(0.125f);

    // The player starts on frame 0, and 0.125 s at 24 frames per second and a play rate of 1 are 0.125 * 24 = 3 frames, exact in
    // float: the cursor is on frame 3, inside the five frames [0, 4] of the animation, so that neither the loop nor the post
    // behaviour changes it.
    const FFrameTime CursorFrame = NewPlayer->GetCursorFrame();
    const int32 CursorFrameNumber = CursorFrame.GetFrame().Value;
    const float CursorSubFrame = CursorFrame.GetSubFrame();
    TestEqual(TEXT("Frame of the cursor after a tick of 0.125 s"), CursorFrameNumber, 3);
    TestEqual(TEXT("Subframe of the cursor after a tick of 0.125 s"), CursorSubFrame, 0.0f, 0.0f);
    NewPlayer->Stop();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimeClassDefaultComponentAssetsTest, "Odyssey.Animation.Runtime.ClassDefaultComponentHasDefaultAssets",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, the class default component displays on the default mesh with the default material. */
bool FOdysseyAnimationRuntimeClassDefaultComponentAssetsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationRuntimeUpdateTests;
    const UOdysseyAnimationComponent* const DefaultComponent = GetDefault<UOdysseyAnimationComponent>();
    return TestHasDefaultAssets(*this, DefaultComponent);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimeNewComponentAssetsTest, "Odyssey.Animation.Runtime.NewComponentHasDefaultAssets",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, a new component displays on the default mesh with the default material. */
bool FOdysseyAnimationRuntimeNewComponentAssetsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationRuntimeUpdateTests;
    UOdysseyAnimationComponent* const CreatedComponent = NewObject<UOdysseyAnimationComponent>();
    const TStrongObjectPtr<UOdysseyAnimationComponent> NewComponent(CreatedComponent);
    return TestHasDefaultAssets(*this, CreatedComponent);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimeLoadedComponentsAssetsTest, "Odyssey.Animation.Runtime.LoadedComponentsHaveDisplayAssets",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, every loaded component has a mesh and a material. Skipped when the client has loaded no animation component. */
bool FOdysseyAnimationRuntimeLoadedComponentsAssetsTest::RunTest(const FString& Parameters)
{
    int32 LoadedCount = 0;
    for (TObjectIterator<UOdysseyAnimationComponent> It; It; ++It)
    {
        const UOdysseyAnimationComponent* const Component = *It;
        if (Component->IsTemplate() || !Component->HasAnyFlags(RF_WasLoaded))
        {
            continue;
        }

        ++LoadedCount;
        const FString Path = Component->GetPathName();
        const UStaticMesh* const LoadedMesh = Component->GetStaticMesh().Get();
        const UMaterialInterface* const LoadedMaterial = Component->GetAnimationMaterial();
        const FString MeshWhat = FString::Printf(TEXT("Loaded component %s mesh"), *Path);
        const FString MaterialWhat = FString::Printf(TEXT("Loaded component %s material"), *Path);
        TestNotNull(*MeshWhat, LoadedMesh);
        TestNotNull(*MaterialWhat, LoadedMaterial);
    }

    if (LoadedCount == 0)
    {
        AddWarning(TEXT("SKIPPED: no loaded animation component; run this test with a map holding an animation actor."));
    }
    return true;
}
#endif
