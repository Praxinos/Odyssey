// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageCore.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyTexture2DUpdater.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTextureTestUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTexture2DUpdaterRenderTargetTest, "Odyssey.Texture.Texture2DUpdater.EndEditingReleasesRenderTarget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The render target a node is rendered into is as large as the texture: the updater holds it once the texture was
 * updated, and drops it when the edition ends.
 */
bool FOdysseyTexture2DUpdaterRenderTargetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    const UOdysseyTextureLayerImageRaster* const Layer = MakePatternLayer(NewTexture);
    const UOdysseyLayerStack* const Stack = Layer->GetLayerStack();

    // The updater of the test renders the stack of the fixture, whose own updater is manual and stays idle.
    FOdysseyTexture2DUpdater::FGetCompositingFormat GetFormat = []() -> ETextureRenderTargetFormat
    {
        return RTF_RGBA16f;
    };
    FOdysseyTexture2DUpdater Updater(*Stack, NewTexture, MoveTemp(GetFormat));
    Updater.SetUpdateMode(EOdysseyTexture2DUpdateMode::Manually);
    TestFalse(TEXT("An updater holds no render target before its first update"), Updater.HasRenderTarget());

    Updater.BeginEditing();
    bool bEditing = true;
    ON_SCOPE_EXIT
    {
        if (bEditing)
        {
            Updater.EndEditing();
        }
    };
    Updater.Invalidate({});
    Updater.Update();
    TestTrue(TEXT("Updating the texture creates the render target of the node"), Updater.HasRenderTarget());

    Updater.EndEditing();
    bEditing = false;
    TestFalse(TEXT("Leaving the edition releases the render target of the node"), Updater.HasRenderTarget());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureReplacedLayerStackTest, "Odyssey.Texture.LayerStack.ReplacedStackLeavesTextureUntouched",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A reimport replaces the layer stack of a texture; the replaced stack stays alive in the undo buffer, and a change
 * of its layers must not be rendered into the texture any more.
 */
bool FOdysseyTextureReplacedLayerStackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* const ReplacedLayer = MakePatternLayer(NewTexture);
    UOdysseyTextureLayerStack* const ReplacedStack = GetLayerStack(NewTexture);
    TStrongObjectPtr<UOdysseyTextureLayerStack> ReplacedStackKeeper(ReplacedStack);
    UOdysseyTextureLayerStackUserData* const UserData = NewTexture->GetAssetUserData<UOdysseyTextureLayerStackUserData>();
    if (!TestNotNull(TEXT("The texture has a layer stack"), UserData))
    {
        return false;
    }

    UserData->ResetLayerStack();
    UOdysseyTextureLayerStack* const NewStack = GetLayerStack(NewTexture);
    NewStack->SetTextureUpdateMode(EOdysseyTexture2DUpdateMode::Manually);
    if (!TestNotEqual(TEXT("Resetting the layer stack creates another stack"), NewStack, ReplacedStack))
    {
        return false;
    }
    const TArray<FColor> BytesBefore = ReadTextureBytes(NewTexture, NewStack);

    // The replaced stack now renders nothing: written into the texture, it would erase it.
    ReplacedLayer->SetIsActivated(false);
    ReplacedStack->UpdateTexture(true);

    FImage Image;
    if (!TestTrue(TEXT("The texture source is readable"), NewTexture->Source.GetMipImage(Image, 0)))
    {
        return false;
    }
    const TArrayView64<FColor> BytesAfter = Image.AsBGRA8();
    const bool bHasPixels = BytesBefore.ContainsByPredicate([](FColor Color) -> bool
    {
        return Color.A != 0;
    });
    TestTrue(TEXT("The fixture texture is not empty"), bHasPixels);
    const bool bSameBytes = BytesAfter.Num() == BytesBefore.Num()
        && FMemory::Memcmp(BytesAfter.GetData(), BytesBefore.GetData(), BytesBefore.Num() * sizeof(FColor)) == 0;
    TestTrue(TEXT("A replaced stack does not write the texture"), bSameBytes);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
