// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::TextureAssetsTiledImageTests
{
using TextureTests::BeginDisplayOnlyEmptyCurrentLayer;
using TextureTests::CompareImageBytes;
using TextureTests::ComparePixels;
using TextureTests::CountLostOpaqueAlpha;
using TextureTests::CountRenderTextures;
using TextureTests::DimmedOpacity;
using TextureTests::DimmedTolerance;
using TextureTests::EComparedChannels;
using TextureTests::ExpectedPattern;
using TextureTests::ExpectedPatternBytes;
using TextureTests::MakePatternLayer;
using TextureTests::MakePatternTexture;
using TextureTests::PatternBytesTolerance;
using TextureTests::ReadDisplayedBytes;
using TextureTests::ReadPipeline;
using TextureTests::ReadSourceBytes;
using TextureTests::ReadTiledImage;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerTiledImagePackageTest, "Odyssey.Texture.TiledImage.PackagePersistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The tiled image is the only pixel storage saved with a raster layer. */
bool FOdysseyTextureLayerTiledImagePackageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureAssetsTiledImageTests;
    // This temporary fixture tests persistence, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    Odyssey::TextureTests::FTestAssetSandbox Sandbox;
    UPackage* Package = Sandbox.CreatePackage();
    UTexture2D* const NewTexture = MakePatternTexture(Package, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    MakePatternLayer(Texture.Get());
    const FString AssetName = Texture->GetName();
    const bool bSaved = Sandbox.Save(Package, Texture.Get());
    if (!TestTrue(TEXT("Save texture package"), bSaved))
    {
        return false;
    }
    // Keep the original alive under another name to force a real disk load.
    UPackage* LoadedPackage = Sandbox.LoadFromDisk(Package, TEXT("_Original"));
    if (!TestNotNull(TEXT("Reload texture package"), LoadedPackage))
    {
        return false;
    }
    UTexture2D* LoadedTexture = FindObject<UTexture2D>(LoadedPackage, *AssetName);
    if (!TestNotNull(TEXT("Reload texture asset"), LoadedTexture))
    {
        return false;
    }
    UOdysseyTextureLayerStackUserData* Data = CastChecked<UOdysseyTextureLayerStackUserData>(
        LoadedTexture->GetAssetUserDataOfClass(UOdysseyTextureLayerStackUserData::StaticClass()));
    UOdysseyTextureLayerImageRaster* LoadedLayer = CastChecked<UOdysseyTextureLayerImageRaster>(Data->LayerStack->GetCurrentLayer());
    TestEqual(TEXT("No render texture is saved with the layer"), CountRenderTextures(LoadedLayer), 0);
    const UOdysseyTiledImage* Persisted = LoadedLayer->GetTiledImage();
    if (!TestNotNull(TEXT("Image is saved with the layer"), Persisted))
    {
        return false;
    }
    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    const TArray<FLinearColor> PersistedPixels = ReadTiledImage(Persisted);
    ComparePixels(*this, TEXT("Reloaded image"), Pattern, PersistedPixels, Tolerance);
    ComparePixels(*this, TEXT("Reloaded layer"), Pattern, ReadPipeline(LoadedLayer), Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerStackDisplayOnlyCurrentLayerSaveTest,
    "Odyssey.Texture.TiledImage.DisplayOnlyCurrentLayerSaveWritesUndimmedSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A save of a texture edited with "display only current layer" on writes the undimmed pixels into its source,
 * and its displayed pixels dim the other layers again after the save.
 */
bool FOdysseyTextureLayerStackDisplayOnlyCurrentLayerSaveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureAssetsTiledImageTests;
    // This temporary fixture tests the saved source, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    Odyssey::TextureTests::FTestAssetSandbox Sandbox;
    UPackage* const Package = Sandbox.CreatePackage();
    UTexture2D* const NewTexture = MakePatternTexture(Package, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerStack* const Stack = BeginDisplayOnlyEmptyCurrentLayer(Texture.Get());
    ON_SCOPE_EXIT
    {
        Stack->InactivateTextureFastUpdate();
    };

    const bool bSaved = Sandbox.Save(Package, Texture.Get());
    if (!TestTrue(TEXT("Save texture package"), bSaved))
    {
        return false;
    }
    // Derived from the fixture, not from a render: the source holds the pattern of the other layer at its own opacity, whereas
    // the displayed texture multiplies its alpha by the opacity the other layers are dimmed to.
    const TArray<FColor> PatternBytes = ExpectedPatternBytes();
    const TArray<FColor> SavedSource = ReadSourceBytes(Texture.Get());
    CompareImageBytes(*this, TEXT("A save writes the undimmed pixels into the texture source"), PatternBytes, SavedSource, PatternBytesTolerance,
        PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);
    // An undimmed opaque pixel is written as the alpha 255 exactly, which the tolerance above does not establish.
    const int32 LostOpaqueCount = CountLostOpaqueAlpha(PatternBytes, SavedSource);
    TestEqual(TEXT("Opaque pixels of the pattern that a save writes not opaque into the texture source"), LostOpaqueCount, 0);
    const TArray<FColor> DimmedBytes = ExpectedPatternBytes(DimmedOpacity);
    const TArray<FColor> DisplayedAfterSave = ReadDisplayedBytes(Stack);
    CompareImageBytes(*this, TEXT("The displayed texture dims the other layers again after the save"), DimmedBytes, DisplayedAfterSave,
        DimmedTolerance, DimmedTolerance, EComparedChannels::Alpha);
    return true;
}

#endif
