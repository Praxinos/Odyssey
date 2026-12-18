// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "TextureCompiler.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorContent.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::TextureAssetsVectorTests
{
namespace TextureTests = Odyssey::TextureTests;
using TextureTests::AddFilledVectorLayer;
using TextureTests::AddVectorLayer;
using TextureTests::CheckUniform;
using TextureTests::CheckUniformBytes;
using TextureTests::CompareImageBytesWithPattern;
using TextureTests::Fill;
using TextureTests::FindVectorLayer;
using TextureTests::GetLayerStack;
using TextureTests::MakeTexture;
using TextureTests::Monochrome;
using TextureTests::ReadDisplayedBytes;
using TextureTests::ReadNode;
using TextureTests::ReadSourceBytes;
using TextureTests::ReadTextureBytes;
using TextureTests::SetSceneColor;
using TextureTests::StackTolerance;
using TextureTests::Stacked;
using TextureTests::VectorPatternColor;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Creates the render texture a vector layer saved before the tiled image held its render owned, under its former name. */
UTexture2D* MakeLegacyRenderTexture(UObject* Layer, EObjectFlags ObjectFlags)
{
    UTexture2D* Texture = NewObject<UTexture2D>(Layer, TEXT("Texture"), ObjectFlags);
    FImage Image(4, 4, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
    for (FColor& Pixel : Image.AsBGRA8())
    {
        Pixel = Fill;
    }
    Texture->Source.Init(Image);
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->UpdateResource();
    FTextureCompilingManager::Get().FinishCompilation({ Texture });
    return Texture;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorRenderNotSavedTest, "Odyssey.Texture.Vector.RenderNotSaved", Odyssey::TextureAssetsVectorTests::Flags)

/** The render of a vector layer is not saved: a loaded layer renders its scene when displayed, without dirtying its package. */
bool FOdysseyTextureVectorRenderNotSavedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureAssetsVectorTests;
    // This temporary fixture tests persistence, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    const float Precision = StackTolerance(true);
    TextureTests::FTestAssetSandbox Sandbox;

    UPackage* const Package = Sandbox.CreatePackage();
    UTexture2D* const NewTexture = MakeTexture(Package, true);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    AddFilledVectorLayer(Texture.Get());
    UOdysseyTextureLayerStack* const Stack = GetLayerStack(Texture.Get());
    UOdysseyLayer* const LayerRoot = Stack->GetLayerRoot();
    const TArray<FLinearColor> Reference = ReadNode(LayerRoot);
    const FLinearColor ExpectedFill = Stacked(Fill);
    CheckUniform(*this, TEXT("The scene is rendered before saving"), Reference, ExpectedFill, Precision);
    const FString AssetName = Texture->GetName();
    const bool bSaved = Sandbox.Save(Package, Texture.Get());
    if (!TestTrue(TEXT("Save the texture"), bSaved))
    {
        return false;
    }

    // Keep the original alive under another name to force a real disk load.
    UPackage* const LoadedPackage = Sandbox.LoadFromDisk(Package, TEXT("_Original"));
    UTexture2D* LoadedTexture = nullptr;
    if (LoadedPackage)
    {
        LoadedTexture = FindObject<UTexture2D>(LoadedPackage, *AssetName);
    }

    if (!TestNotNull(TEXT("Load the texture"), LoadedTexture))
    {
        return false;
    }

    UOdysseyTextureLayerStack* const LoadedStack = GetLayerStack(LoadedTexture);
    UOdysseyTextureLayerImageVector* const LoadedLayer = FindVectorLayer(LoadedStack);
    if (!TestNotNull(TEXT("Load the vector layer"), LoadedLayer))
    {
        return false;
    }

    const FOdysseyVectorContent& LoadedContent = LoadedLayer->GetVectorContent();
    const UOdysseyTiledImage* const LoadedImage = LoadedContent.GetTiledImage();
    TestNull(TEXT("The render is not saved"), LoadedImage);
    TestFalse(TEXT("Loading does not dirty the package"), LoadedPackage->IsDirty());

    UOdysseyLayer* const LoadedLayerRoot = LoadedStack->GetLayerRoot();
    const TArray<FLinearColor> LoadedPixels = ReadNode(LoadedLayerRoot);
    CheckUniform(*this, TEXT("The loaded layer renders its scene"), LoadedPixels, ExpectedFill, Precision);
    const UOdysseyTiledImage* const RenderedImage = LoadedContent.GetTiledImage();
    TestNotNull(TEXT("The loaded layer renders into a tiled image"), RenderedImage);
    TestFalse(TEXT("Displaying the loaded vector layer does not dirty its package"), LoadedPackage->IsDirty());
    // Check that this package can be dirtied, so that the check above is meaningful.
    LoadedLayer->Modify();
    TestTrue(TEXT("Editing the loaded layer dirties its package"), LoadedPackage->IsDirty());
    LoadedPackage->SetDirtyFlag(false);
    return true;
}

// Remove this test when no shipped content holds legacy vector render textures any more.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorLegacyRenderTextureTest, "Odyssey.Texture.Vector.LegacyRenderTextureDroppedOnResave",
    Odyssey::TextureAssetsVectorTests::Flags)

/**
 * The render texture of a vector layer saved before the tiled image held the render still loads, without dirtying the package,
 * and the next save drops it: the layer saved again renders its scene.
 */
bool FOdysseyTextureVectorLegacyRenderTextureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureAssetsVectorTests;
    // This temporary fixture tests persistence, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    const float Precision = StackTolerance(true);
    TextureTests::FTestAssetSandbox Sandbox;

    UPackage* const Package = Sandbox.CreatePackage();
    UTexture2D* const NewTexture = MakeTexture(Package, true);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageVector* const Layer = AddFilledVectorLayer(Texture.Get());
    // Renders the scene, as a layer displayed before it is saved.
    ReadNode(Layer);
    // Public, so that the save writes it as the former render texture was: referenced by a property that no longer exists.
    MakeLegacyRenderTexture(Layer, RF_Public);
    const FString AssetName = Texture->GetName();
    const bool bSaved = Sandbox.Save(Package, Texture.Get());
    if (!TestTrue(TEXT("Save the texture"), bSaved))
    {
        return false;
    }

    // Keep the original alive under another name to force a real disk load.
    UPackage* const LoadedPackage = Sandbox.LoadFromDisk(Package, TEXT("_Original"));
    UTexture2D* LoadedTexture = nullptr;
    if (LoadedPackage)
    {
        LoadedTexture = FindObject<UTexture2D>(LoadedPackage, *AssetName);
    }

    if (!TestNotNull(TEXT("Load the texture"), LoadedTexture))
    {
        return false;
    }

    UOdysseyTextureLayerStack* const LoadedStack = GetLayerStack(LoadedTexture);
    UOdysseyTextureLayerImageVector* const LoadedLayer = FindVectorLayer(LoadedStack);
    if (!TestNotNull(TEXT("Load the vector layer"), LoadedLayer))
    {
        return false;
    }

    UTexture2D* const LoadedLegacyTexture = FindObject<UTexture2D>(LoadedLayer, TEXT("Texture"));
    if (!TestNotNull(TEXT("The former render texture is loaded with the layer"), LoadedLegacyTexture))
    {
        return false;
    }

    const bool bDirty = LoadedPackage->IsDirty();
    TestFalse(TEXT("Loading a layer with its former render texture does not dirty the package"), bDirty);

    // Renders the scene, as a loaded layer displayed before it is saved again.
    ReadNode(LoadedLayer);
    // Once loaded, nothing references the former render texture: the next save drops it.
    LoadedLegacyTexture->ClearFlags(RF_Public);
    const bool bResaved = Sandbox.Save(LoadedPackage, LoadedTexture);
    if (!TestTrue(TEXT("Save the loaded texture"), bResaved))
    {
        return false;
    }

    UPackage* const ReloadedPackage = Sandbox.LoadFromDisk(LoadedPackage, TEXT("_Loaded"));
    UTexture2D* ReloadedTexture = nullptr;
    if (ReloadedPackage)
    {
        ReloadedTexture = FindObject<UTexture2D>(ReloadedPackage, *AssetName);
    }

    if (!TestNotNull(TEXT("Reload the texture"), ReloadedTexture))
    {
        return false;
    }

    UOdysseyTextureLayerStack* const ReloadedStack = GetLayerStack(ReloadedTexture);
    UOdysseyTextureLayerImageVector* const ReloadedLayer = FindVectorLayer(ReloadedStack);
    if (!TestNotNull(TEXT("Reload the vector layer"), ReloadedLayer))
    {
        return false;
    }

    UTexture2D* const ResavedLegacyTexture = FindObject<UTexture2D>(ReloadedLayer, TEXT("Texture"));
    TestNull(TEXT("The former render texture is not saved again"), ResavedLegacyTexture);
    UOdysseyLayer* const ReloadedLayerRoot = ReloadedStack->GetLayerRoot();
    const TArray<FLinearColor> ReloadedPixels = ReadNode(ReloadedLayerRoot);
    const FLinearColor ExpectedFill = Stacked(Fill);
    CheckUniform(*this, TEXT("The resaved layer renders its scene"), ReloadedPixels, ExpectedFill, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorReloadBytesTest, "Odyssey.Texture.Vector.ReloadWritesRenderBytes", Odyssey::TextureAssetsVectorTests::Flags)

/**
 * A vector layer loaded from disk writes the bytes of its render into the texture, as a new one does, whether the texture
 * is sRGB or linear: a reloaded vector layer is not shown brighter nor darker.
 */
bool FOdysseyTextureVectorReloadBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureAssetsVectorTests;
    // This temporary fixture tests persistence, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    TextureTests::FTestAssetSandbox Sandbox;
    for (const bool bSRGB : { true, false })
    {
        FString Encoding;
        if (bSRGB)
        {
            Encoding = TEXT("sRGB texture");
        }
        else
        {
            Encoding = TEXT("linear texture");
        }

        UPackage* Package = Sandbox.CreatePackage();
        UTexture2D* const NewTexture = MakeTexture(Package, bSRGB);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
        UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
        SetSceneColor(Layer, Fill);
        const FString AssetName = Texture->GetName();
        const bool bSaved = Sandbox.Save(Package, Texture.Get());
        if (!TestTrue(Encoding + TEXT(": save the texture"), bSaved))
        {
            return false;
        }
        // Keep the original alive under another name to force a real disk load.
        UPackage* LoadedPackage = Sandbox.LoadFromDisk(Package, TEXT("_Original"));
        UTexture2D* LoadedTexture = nullptr;
        if (LoadedPackage)
        {
            LoadedTexture = FindObject<UTexture2D>(LoadedPackage, *AssetName);
        }

        if (!TestNotNull(Encoding + TEXT(": load the texture"), LoadedTexture))
        {
            return false;
        }

        UOdysseyTextureLayerStack* LoadedStack = GetLayerStack(LoadedTexture);
        UOdysseyTextureLayerImageVector* LoadedLayer = FindVectorLayer(LoadedStack);
        if (!TestNotNull(Encoding + TEXT(": load the vector layer"), LoadedLayer))
        {
            return false;
        }

        const TArray<FColor> LoadedBytes = ReadTextureBytes(LoadedTexture);
        CheckUniformBytes(*this, Encoding + TEXT(": a reloaded vector layer writes the bytes of its render"), LoadedBytes, Fill);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorDisplayOptionsSourceTest, "Odyssey.Texture.Vector.DisplayOptionsStayOutOfSource", Odyssey::TextureAssetsVectorTests::Flags)

/**
 * While the texture is edited with the colors of a vector layer off, its displayed pixels show the scene in its monochrome color,
 * whereas its source, written when it is saved, shows the scene in its colors; the save keeps the displayed pixels.
 */
bool FOdysseyTextureVectorDisplayOptionsSourceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureAssetsVectorTests;
    // This temporary fixture tests the saved source, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    TextureTests::FTestAssetSandbox Sandbox;
    UPackage* const Package = Sandbox.CreatePackage();
    UTexture2D* const NewTexture = MakeTexture(Package, false);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    Stack->SetTextureUpdateMode(EOdysseyTexture2DUpdateMode::Instantaneous);
    Stack->ActivateTextureFastUpdate();
    ON_SCOPE_EXIT { Stack->InactivateTextureFastUpdate(); };
    // Edited once the edition started: only the save writes the scene into the source.
    SetSceneColor(Layer, Fill);
    Layer->SetIsColored(false);

    // The vector layer, opaque on the whole canvas, hides the pattern of the texture.
    Stack->UpdateTexture(true);
    const TArray<FColor> Displayed = ReadDisplayedBytes(Stack);
    if (!TestFalse(TEXT("The edited texture has a surface, whose pixels are read"), Displayed.IsEmpty()))
    {
        return false;
    }
    CheckUniformBytes(*this, TEXT("The displayed texture shows the scene without its colors"), Displayed, Monochrome);

    const TArray<FColor> EditedBytes = ReadSourceBytes(NewTexture);
    const bool bEditedSourceUnread = EditedBytes.IsEmpty();
    if (!TestFalse(TEXT("Read the source of the edited texture"), bEditedSourceUnread))
    {
        return false;
    }
    // Before the save, nothing writes the scene into the source: while the texture is edited, an update only writes its displayed
    // pixels. The source holds the pattern the texture was created with; if the layer stack wrote it before the edition started,
    // the vector layer was still empty, so transparent, over the raster layer holding the bytes of the pattern: they come back
    // within one rounding (1 unit), opaque (exact alpha).
    CompareImageBytesWithPattern(*this, TEXT("Before the save, the source holds the pattern of the texture, not the scene"), VectorPatternColor,
        EditedBytes, FIntPoint(TextureTests::PatternWidth, TextureTests::PatternHeight), 1, 0);

    const bool bSaved = Sandbox.Save(Package, Texture.Get());
    if (!TestTrue(TEXT("Save the texture"), bSaved))
    {
        return false;
    }
    const TArray<FColor> Bytes = ReadSourceBytes(NewTexture);
    const bool bSourceUnread = Bytes.IsEmpty();
    if (!TestFalse(TEXT("Read the source of the texture"), bSourceUnread))
    {
        return false;
    }
    CheckUniformBytes(*this, TEXT("A save writes the scene in its colors into the texture source"), Bytes, Fill);
    const TArray<FColor> DisplayedAfterSave = ReadDisplayedBytes(Stack);
    CheckUniformBytes(*this, TEXT("The displayed texture still shows the scene without its colors after the save"), DisplayedAfterSave, Monochrome);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorLegacyAssetTest, "Odyssey.Texture.Vector.LegacyAsset", Odyssey::TextureAssetsVectorTests::Flags)

/**
 * A texture saved with a vector layer by a former version, with its former properties, loads and renders its scene, without
 * dirtying its package.
 */
bool FOdysseyTextureVectorLegacyAssetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureAssetsVectorTests;
    // TODO: load a dedicated read-only copy of the fixture under a test content folder: the shipped brush stops being legacy once resaved.
    const FString PackageName = TEXT("/Odyssey/Brushes/Vector_Tools/V_Pencil_0");

    // The fixture must still be in the former format: its vector layer holds the former property mVectorBlockId, which no class
    // declares any more and which the next save drops. Fail loudly rather than test an asset that is no longer legacy.
    FString Filename;
    const FString& AssetExtension = FPackageName::GetAssetPackageExtension();
    const bool bFound = FPackageName::TryConvertLongPackageNameToFilename(PackageName, Filename, AssetExtension);
    if (!TestTrue(TEXT("Find the file of the legacy fixture"), bFound))
    {
        return false;
    }
    TArray<uint8> FileBytes;
    const bool bRead = FFileHelper::LoadFileToArray(FileBytes, *Filename);
    if (!TestTrue(TEXT("Read the file of the legacy fixture"), bRead))
    {
        return false;
    }
    const FAnsiStringView FormerProperty("mVectorBlockId");
    bool bHoldsFormerProperty = false;
    for (int32 Index = 0; Index + FormerProperty.Len() <= FileBytes.Num() && !bHoldsFormerProperty; ++Index)
    {
        bHoldsFormerProperty = FMemory::Memcmp(FileBytes.GetData() + Index, FormerProperty.GetData(), FormerProperty.Len()) == 0;
    }

    if (!TestTrue(TEXT("The fixture is still saved by a former version, with the former property mVectorBlockId: restore a legacy copy if it was resaved"), bHoldsFormerProperty))
    {
        return false;
    }

    // Only a fresh load runs the migration of the former properties: record whether the editor already loaded the fixture.
    const bool bAlreadyLoaded = FindPackage(nullptr, *PackageName) != nullptr;
    const FString ObjectPath = PackageName + TEXT(".V_Pencil_0");
    UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath);
    if (!TestNotNull(TEXT("Load the texture saved by a former version"), Texture))
    {
        return false;
    }

    if (bAlreadyLoaded)
    {
        AddWarning(TEXT("SKIPPED: the load-dirty check, the legacy fixture was already loaded"));
    }
    else
    {
        TestFalse(TEXT("Loading the legacy asset does not dirty its package"), Texture->GetPackage()->IsDirty());
    }
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture);
    UOdysseyTextureLayerImageVector* Layer = FindVectorLayer(Stack);
    if (!TestNotNull(TEXT("The texture has a vector layer"), Layer))
    {
        return false;
    }

    // Display from a clean package, whatever the editor did with it before, then give the package its state back.
    UPackage* Package = Texture->GetPackage();
    const bool bWasDirty = Package->IsDirty();
    Package->SetDirtyFlag(false);
    ON_SCOPE_EXIT
    {
        Package->SetDirtyFlag(bWasDirty);
    };

    const FIntPoint Size(Texture->Source.GetSizeX(), Texture->Source.GetSizeY());
    UOdysseyLayer* const LayerRoot = Stack->GetLayerRoot();
    const TArray<FLinearColor> Pixels = ReadNode(LayerRoot, Size, TextureTests::EEditSessionDisplay::Hidden);
    TestNotNull(TEXT("The vector layer renders into a tiled image"), Layer->GetVectorContent().GetTiledImage());
    TestFalse(TEXT("Displaying the vector layer does not dirty its package"), Package->IsDirty());
    if (!TestEqual(TEXT("The layer stack renders the canvas"), Pixels.Num(), Size.X * Size.Y))
    {
        return false;
    }

    // TODO: compare with an expected image of a dedicated legacy fixture. The source of the shipped brush is not one: it does not
    // hold the render of its vector layer. Until then, the migrated layer is only checked to render its scene.
    int32 Drawn = 0;
    for (const FLinearColor& Pixel : Pixels)
    {
        if (Pixel.A > 0.0f)
        {
            ++Drawn;
        }
    }
    TestTrue(TEXT("The migrated vector layer renders its scene"), Drawn > 0);
    return true;
}

#endif
