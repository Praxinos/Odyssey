// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationComponent.h"
#include "OdysseyAnimationPlayer.h"

namespace Odyssey::AnimationRuntimeUpdateTests
{
/** The wall-clock time a playing player is given to advance; several game frames at any frame rate a test client runs at. */
constexpr double PlaySeconds = 0.5;

/** Returns a runtime animation of two baked frames, held for two and three frames, or nullptr, with a test error, when the baked frames property is missing. */
UOdysseyAnimation* CreateAnimation(FAutomationTestBase& Test)
{
    UOdysseyAnimation* const Animation = NewObject<UOdysseyAnimation>();
    // Writes the private baked frames: a runtime animation has no other way to get them than a cooked asset.
    const FArrayProperty* const FramesProperty = FindFProperty<FArrayProperty>(Animation->GetClass(), TEXT("Frames"));
    if (!Test.TestNotNull(TEXT("Runtime baked frames property"), FramesProperty))
    {
        return nullptr;
    }

    TArray<FOdysseyAnimationFrame>& Frames = *FramesProperty->ContainerPtrToValuePtr<TArray<FOdysseyAnimationFrame>>(Animation);
    Frames.SetNum(2);
    Frames[0].Exposure = 2;
    Frames[1].Exposure = 3;
    return Animation;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimePlayerTickTest, "Odyssey.Animation.Runtime.PlayerTicks",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, players are constructed without ticking: once played, a player ticks and its cursor advances with time. */
bool FOdysseyAnimationRuntimePlayerTickTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationRuntimeUpdateTests;
    UOdysseyAnimation* const Animation = CreateAnimation(*this);
    if (!Animation)
    {
        return false;
    }

    const TSharedRef<TStrongObjectPtr<UOdysseyAnimation>> KeptAnimation = MakeShared<TStrongObjectPtr<UOdysseyAnimation>>(Animation);
    UOdysseyAnimationPlayer* const NewPlayer = NewObject<UOdysseyAnimationPlayer>();
    const TSharedRef<TStrongObjectPtr<UOdysseyAnimationPlayer>> Player = MakeShared<TStrongObjectPtr<UOdysseyAnimationPlayer>>(NewPlayer);
    // An infinite range without looping keeps the cursor moving past the last frame, whatever the time the test client takes per frame.
    (*Player)->SetPlayRange(EOdysseyAnimationPlayerPlayRange::Infinite);
    (*Player)->SetIsLoopingInPlayRange(false);
    (*Player)->SetAnimation(Animation);
    const FFrameTime StartFrame = (*Player)->GetCursorFrame();
    (*Player)->Play(false);

    const double Deadline = FPlatformTime::Seconds() + PlaySeconds;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, KeptAnimation, Player, StartFrame, Deadline]() -> bool
    {
        if (FPlatformTime::Seconds() < Deadline)
        {
            return false;
        }

        const FFrameTime EndFrame = (*Player)->GetCursorFrame();
        TestTrue(TEXT("The playing player cursor advances"), EndFrame > StartFrame);
        (*Player)->Stop();
        return true;
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimeComponentDefaultsTest, "Odyssey.Animation.Runtime.ComponentDefaults",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, the class default component, new components and the loaded ones display on the default mesh with the default material. */
bool FOdysseyAnimationRuntimeComponentDefaultsTest::RunTest(const FString& Parameters)
{
    const UOdysseyAnimationComponent* const DefaultComponent = GetDefault<UOdysseyAnimationComponent>();
    const UStaticMesh* const DefaultMesh = DefaultComponent->GetStaticMesh().Get();
    const UMaterialInterface* const DefaultMaterial = DefaultComponent->GetAnimationMaterial();
    TestNotNull(TEXT("Class default component mesh"), DefaultMesh);
    TestNotNull(TEXT("Class default component material"), DefaultMaterial);

    UOdysseyAnimationComponent* const CreatedComponent = NewObject<UOdysseyAnimationComponent>();
    const TStrongObjectPtr<UOdysseyAnimationComponent> NewComponent(CreatedComponent);
    const UStaticMesh* const NewMesh = NewComponent->GetStaticMesh().Get();
    const UMaterialInterface* const NewMaterial = NewComponent->GetAnimationMaterial();
    TestEqual(TEXT("New component mesh"), NewMesh, DefaultMesh);
    TestEqual(TEXT("New component material"), NewMaterial, DefaultMaterial);

    int32 LoadedCount = 0;
    for (TObjectIterator<UOdysseyAnimationComponent> It; It; ++It)
    {
        const UOdysseyAnimationComponent* const Component = *It;
        if (Component->IsTemplate() || Component == NewComponent.Get() || !Component->HasAnyFlags(RF_WasLoaded))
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
        AddInfo(TEXT("No loaded animation component: run this test with a map holding an animation actor to check loaded components."));
    }
    return true;
}
#endif
