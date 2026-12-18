// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"

#include "Editing/OdysseyRasterBlockEdit.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyLayer.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/**
 * The tiled images of the raster cells of an animation saved to a package and loaded again,
 * and the animation saved as the fixture of the cooked playback tests.
 */
namespace Odyssey::AnimationEditorAssetsTiledImageTests
{
using namespace Odyssey::AnimationEditorTests;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledPersistenceTest, "Odyssey.Animation.TiledImage.Persistence.ReloadedCellsRenderSavedPixels", Odyssey::AnimationEditorTests::Flags)
/** A saved animation loads with its layer stack, whose cells hold their tiled image and render the pixels they were saved with. */
bool FOdysseyAnimationTiledPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsTiledImageTests;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Saved(Sandbox);
    const bool bSaved = Saved.Save();
    if (!TestTrue(TEXT("Save animation package"), bSaved))
    {
        return false;
    }

    // The animation is null when either its package or the animation itself does not load.
    UOdysseyAnimation* const SavedAnimation = Saved.Get();
    const FReloadedAnimation Reloaded(SavedAnimation);
    UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload animation"), Loaded))
    {
        return false;
    }

    const UOdysseyAnimationLayerStack* LoadedLayerStack = OdysseyAnimationEditor::GetLayerStack(Loaded);
    if (!TestNotNull(TEXT("The source is saved with the animation"), LoadedLayerStack)) { return false; }
    // Cell() reads the cells of the first layer.
    const TConstArrayView<UOdysseyLayer*> LoadedRootLayers = LoadedLayerStack->GetRootLayers();
    if (!TestEqual(TEXT("Saved layer stack keeps its layers"), LoadedRootLayers.Num(), 1))
    {
        return false;
    }

    for (int32 Index = 0; Index < 2; ++Index)
    {
        UOdysseyAnimationCellImageRaster* const LoadedCell = Cell(Loaded, Index);
        const UOdysseyTiledImage* const LoadedImage = LoadedCell->GetTiledImage();
        TestNotNull(TEXT("Image is saved with the cell"), LoadedImage);
        const UObject* const SavedRenderTexture = LegacyRenderTexture(*this, LoadedCell);
        TestNull(TEXT("No render texture is saved with the cell"), SavedRenderTexture);
    }

    // The cells were filled with FirstSeed and SecondSeed before the save: the oracle is the fill, not a render of the code under test.
    const TArray<FLinearColor> ExpectedFirst = ExpectedFillPixels(FirstSeed);
    const TArray<FLinearColor> ReloadedFirst = Render(Loaded, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Reloaded first image"), ExpectedFirst, ReloadedFirst, FillTolerance);
    const TArray<FLinearColor> ExpectedSecond = ExpectedFillPixels(SecondSeed);
    const TArray<FLinearColor> ReloadedSecond = Render(Loaded, 2, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Reloaded second image"), ExpectedSecond, ReloadedSecond, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledReloadedUncommittedEditTest, "Odyssey.Animation.TiledImage.SessionRender.ReloadedCellShowsUncommittedEdit", Odyssey::AnimationEditorTests::Flags)
/** A cell of a saved animation loaded again can be edited: the render of the loaded animation shows its uncommitted edit over the pixels it was saved with. */
// Remove with FOdysseyRasterBlockEdit.
bool FOdysseyAnimationTiledReloadedUncommittedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsTiledImageTests;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Saved(Sandbox);
    const bool bSaved = Saved.Save();
    if (!bSaved)
    {
        AddError(TEXT("The animation package was not saved"));
        return false;
    }

    // The animation is null when either its package or the animation itself does not load.
    UOdysseyAnimation* const SavedAnimation = Saved.Get();
    const FReloadedAnimation Reloaded(SavedAnimation);
    UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!Loaded)
    {
        AddError(TEXT("The saved animation was not loaded again"));
        return false;
    }

    // RasterCells() reads the layers of the layer stack.
    const UOdysseyAnimationLayerStack* const LoadedLayerStack = OdysseyAnimationEditor::GetLayerStack(Loaded);
    if (!LoadedLayerStack)
    {
        AddError(TEXT("The loaded animation has no layer stack"));
        return false;
    }

    const TArray<UOdysseyAnimationCellImageRaster*> LoadedCells = RasterCells(Loaded);
    if (LoadedCells.Num() != 2)
    {
        AddError(TEXT("The loaded animation does not hold its two raster cells"));
        return false;
    }

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, LoadedCells[0]);
    if (!Edit.IsValid())
    {
        return false;
    }

    // The first cell was filled with FirstSeed before the save: the oracle is that fill with the erased pixels transparent, not a render.
    const TArray<FLinearColor> Expected = ExpectedErasedPixels();
    const TArray<FLinearColor> Shown = Render(Loaded, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Uncommitted edits of a reloaded cell are rendered"), Expected, Shown, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookWriteFixtureTest, "Odyssey.Animation.Cook.WriteCookedPlaybackFixture", Odyssey::AnimationEditorTests::Flags)
/**
 * With -OdysseyCookFixtureId=<id>, saves the animation of MakeAnimation() as /Odyssey/Automation/Generated/<id>/CookFixture,
 * the fixture the Odyssey.Animation.Cooked.* tests load once cooked. Skipped without the switch.
 */
bool FOdysseyAnimationCookWriteFixtureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsTiledImageTests;
    FString FixtureId;
    const TCHAR* const CommandLine = FCommandLine::Get();
    if (!FParse::Value(CommandLine, TEXT("OdysseyCookFixtureId="), FixtureId))
    {
        AddWarning(TEXT("SKIPPED: no -OdysseyCookFixtureId=<id> supplied"));
        return true;
    }

    FScopedDisableValidateOnSave DisableValidation;
    // The cooked test loads <package>.CookFixture.
    const FString FixtureName = TEXT("CookFixture");
    const FString FixturePackage = TEXT("/Odyssey/Automation/Generated/") + FixtureId + TEXT("/") + FixtureName;
    const FString CookFilename = FPackageName::LongPackageNameToFilename(FixturePackage, TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    if (FileManager.FileExists(*CookFilename))
    {
        AddError(TEXT("Cook fixture already exists"));
        return false;
    }

    // MakeAnimation() names its animation itself: the fixture is a duplicate of it under the fixture name, whose first save renders its images.
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UPackage* const CookPackage = CreatePackage(*FixturePackage);
    UOdysseyAnimation* const CookAnimation = DuplicateObject<UOdysseyAnimation>(NewAnimation, CookPackage, *FixtureName);
    const FString CookDirectory = FPaths::GetPath(CookFilename);
    FileManager.MakeDirectory(*CookDirectory, true);
    const FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(CookPackage, CookAnimation, *CookFilename, Args);
    TestTrue(TEXT("Write cook fixture"), bSaved);
    AddInfo(TEXT("Cook fixture: ") + FixturePackage + TEXT(".") + FixtureName);
    return true;
}

#endif
