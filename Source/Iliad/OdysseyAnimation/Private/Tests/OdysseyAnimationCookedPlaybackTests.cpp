// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR
#include "Containers/ArrayView.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/AssetUserData.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationRenderContext.h"

namespace Odyssey::AnimationCookedTests
{
/** The size of the fixture animation, written by Odyssey.Animation.TiledImage.Persistence. */
constexpr int32 Width = 73;
constexpr int32 Height = 67;

/** The seeds the editor tests fill the first and the second cell of the fixture with. */
constexpr uint8 FirstSeed = 47;
constexpr uint8 SecondSeed = 191;

/** The number of frames of the fixture animation. */
constexpr int32 FrameCount = 5;

/** Returns the mean linear color the 8-bit fixture renders for a cell of the editor tests filled with a seed: the encoded pattern, decoded. */
FLinearColor ExpectedMeanFill(uint8 Seed)
{
    FLinearColor Sum = FLinearColor::Transparent;
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            const FColor Color(Seed, uint8((PixelX * 3 + PixelY * 5) % 251), uint8(255 - Seed), uint8(255));
            Sum += FLinearColor::FromSRGBColor(Color);
        }
    }
    return Sum / float(Width * Height);
}

/** Returns the average of the pixels; transparent black when there are none. */
FLinearColor Mean(TConstArrayView<FLinearColor> Pixels)
{
    FLinearColor Sum = FLinearColor::Transparent;
    for (const FLinearColor& Pixel : Pixels)
    {
        Sum += Pixel;
    }
    const int32 Count = FMath::Max(Pixels.Num(), 1);
    return Sum / float(Count);
}

/** Checks that two renders are the same, pixel by pixel. */
bool CheckSameImage(FAutomationTestBase& Test, const FString& What, TConstArrayView<FLinearColor> Expected, TConstArrayView<FLinearColor> Actual)
{
    if (!Test.TestEqual(What + TEXT(": pixel count"), Actual.Num(), Expected.Num()))
    {
        return false;
    }

    for (int32 Index = 0; Index < Actual.Num(); ++Index)
    {
        if (!Actual[Index].Equals(Expected[Index], 0.0001f))
        {
            Test.AddError(FString::Printf(TEXT("%s: pixel %d differs: %s vs %s"), *What, Index, *Expected[Index].ToString(), *Actual[Index].ToString()));
            return false;
        }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRuntimeBoundsTest, "Odyssey.Animation.Bounds.Runtime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** In a runtime build, the frame range, count and duration of an animation follow the exposures of its baked frames. */
bool FOdysseyAnimationRuntimeBoundsTest::RunTest(const FString& Parameters)
{
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>();
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    TestEqual(TEXT("Animation without baked images is empty"), Animation->GetFrameCount(), 0);
    // Writes the private baked frames: a runtime animation has no other way to get them than a cooked asset.
    const FArrayProperty* FramesProperty = FindFProperty<FArrayProperty>(Animation->GetClass(), TEXT("Frames"));
    if (!TestNotNull(TEXT("Runtime baked frames property"), FramesProperty)) { return false; }
    TArray<FOdysseyAnimationFrame>& Frames = *FramesProperty->ContainerPtrToValuePtr<TArray<FOdysseyAnimationFrame>>(Animation.Get());
    Frames.SetNum(2);
    Frames[0].Exposure = 2;
    Frames[1].Exposure = 3;
    TestTrue(TEXT("Runtime frame range follows baked exposures"), Animation->GetFrameRange() == FInt32Range::Inclusive(0, 4));
    TestEqual(TEXT("Runtime frame count follows baked exposures"), Animation->GetFrameCount(), 5);
    TestEqual(TEXT("Runtime duration follows baked exposures"), Animation->GetDuration(), FTimespan::FromSeconds(5.0 / Animation->GetFramesPerSecond()) - FTimespan(1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookedPlaybackTest, "Odyssey.Animation.Cooked.Playback",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/**
 * A cooked animation loads without its editor classes and data, and plays its baked frames: the first image for two frames,
 * the second for three, each showing the colors of its cell.
 * Needs a fixture: run Odyssey.Animation.TiledImage.Persistence in the editor with -OdysseyCookFixtureId=<id>, cook for Windows,
 * then run this test in the cooked client with the same -OdysseyCookFixtureId=<id>.
 */
bool FOdysseyAnimationCookedPlaybackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookedTests;
    FString Id;
    if (!FParse::Value(FCommandLine::Get(), TEXT("OdysseyCookFixtureId="), Id))
    {
        AddWarning(TEXT("SKIPPED: no cook fixture. Supply -OdysseyCookFixtureId=<id> generated by Odyssey.Animation.TiledImage.Persistence and cooked for Windows."));
        return true;
    }
    TestNull(TEXT("Animation cells are editor only"), FindObject<UClass>(nullptr, TEXT("/Script/OdysseyAnimationEditor.OdysseyAnimationCellImageRaster")));
    TestNull(TEXT("Layer stack is editor only"), FindObject<UClass>(nullptr, TEXT("/Script/OdysseyLayerStack.OdysseyLayerStack")));
    TestNull(TEXT("Editor imaging module is not loaded"), FindObject<UClass>(nullptr, TEXT("/Script/OdysseyImaging.OdysseyTiledImage")));
    const FString Name = TEXT("Baked");
    const FString Path = TEXT("/Odyssey/Automation/Generated/") + Id + TEXT("/") + Name + TEXT(".") + Name;
    TStrongObjectPtr<UOdysseyAnimation> Animation(LoadObject<UOdysseyAnimation>(nullptr, *Path));
    if (!TestNotNull(TEXT("Load cooked animation"), Animation.Get())) { return false; }
    TestEqual(TEXT("Cooked animation duration"), Animation->GetFrameCount(), 5);
    const TArray<UAssetUserData*>* UserData = Animation->GetAssetUserDataArray();
    if (UserData)
    {
        const bool bHasEditorData = UserData->ContainsByPredicate([](const UAssetUserData* Data) -> bool
        {
            return Data != nullptr;
        });
        TestFalse(TEXT("Cooked animation has no editor data"), bHasEditorData);
    }

    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>());
    Target->InitCustomFormat(Width, Height, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    TArray<TArray<FLinearColor>> FramePixels;
    FramePixels.Reserve(FrameCount);
    for (int32 Frame = 0; Frame < FrameCount; ++Frame)
    {
        FOdysseyRenderContext RenderContext = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(Frame));
        Animation->Render_GameThread(Target.Get(), EOdysseyRenderingType::Render, &RenderContext);
        FlushRenderingCommands();
        TArray<FLinearColor> Pixels;
        FReadSurfaceDataFlags ReadFlags(RCM_MinMax);
        ReadFlags.SetLinearToGamma(false);
        FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
        if (!TestNotNull(TEXT("Cooked frame render target resource"), Resource))
        {
            return false;
        }

        const bool bRead = Resource->ReadLinearColorPixels(Pixels, ReadFlags);
        TestTrue(TEXT("Read cooked frame pixels"), bRead);
        if (!TestEqual(TEXT("Cooked frame size"), Pixels.Num(), Width * Height))
        {
            return false;
        }

        FramePixels.Add(MoveTemp(Pixels));
    }

    CheckSameImage(*this, TEXT("First exposure holds two frames"), FramePixels[0], FramePixels[1]);
    CheckSameImage(*this, TEXT("Second exposure holds three frames, on frame 3"), FramePixels[2], FramePixels[3]);
    CheckSameImage(*this, TEXT("Second exposure holds three frames, on frame 4"), FramePixels[2], FramePixels[4]);
    // The baked textures may be block compressed: compare the mean colors, which tell the cells apart and catch swapped channels.
    const float MeanTolerance = 0.02f;
    const FLinearColor FirstMean = Mean(FramePixels[0]);
    const FLinearColor FirstExpected = ExpectedMeanFill(FirstSeed);
    const bool bFirstMatches = FirstMean.Equals(FirstExpected, MeanTolerance);
    TestTrue(TEXT("The first image shows the first cell"), bFirstMatches);
    const FLinearColor SecondMean = Mean(FramePixels[2]);
    const FLinearColor SecondExpected = ExpectedMeanFill(SecondSeed);
    const bool bSecondMatches = SecondMean.Equals(SecondExpected, MeanTolerance);
    TestTrue(TEXT("The second image shows the second cell"), bSecondMatches);
    TestEqual(TEXT("Negative frame is outside baked animation"), Animation->GetFrameIndexAtFrame(-1), INDEX_NONE);
    TestEqual(TEXT("Frame after the last exposure is outside baked animation"), Animation->GetFrameIndexAtFrame(5), INDEX_NONE);
    return true;
}
#endif
