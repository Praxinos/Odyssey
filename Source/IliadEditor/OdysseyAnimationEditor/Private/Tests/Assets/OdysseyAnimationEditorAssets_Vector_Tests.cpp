// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageVector.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyPaletteReferencer.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorContent.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** The scene of a vector cell is what a package saves and loads; the images of the animation are rendered from it at each save. */
namespace Odyssey::AnimationEditorAssetsVectorTests
{
using Odyssey::AnimationEditorTests::CheckUniform;
using Odyssey::AnimationEditorTests::FirstVectorCell;
using Odyssey::AnimationEditorTests::MakeVectorAnimation;
using Odyssey::AnimationEditorTests::Monochrome;
using Odyssey::AnimationEditorTests::Render;
using Odyssey::AnimationEditorTests::VectorFill;
using Odyssey::AnimationEditorTests::VectorLinear;
using Odyssey::AnimationEditorTests::VectorTolerance;

/**
 * A vector animation of MakeVectorAnimation(), whose scene fills the canvas with VectorFill, in a package of its own
 * of a sandbox of its own, that a test saves and loads again.
 */
struct FSavedVectorAnimation
{
    /** Creates the animation in a new package of the sandbox. */
    FSavedVectorAnimation()
        : Saved(Sandbox, [](UPackage* Package) -> UOdysseyAnimation*
        {
            return MakeVectorAnimation(Package, Format, VectorFill);
        })
    {
    }

    /** The format of the animation. */
    static constexpr EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;

    /** Keeps the validators of the editor out of the saves of the test. */
    FScopedDisableValidateOnSave DisableValidation;

    /** The folder the package is saved in, emptied and unmounted after Saved is destroyed. */
    Odyssey::AnimationEditorTests::FTestAssetSandbox Sandbox;

    /** The animation and the file of the sandbox it is saved to. */
    const Odyssey::AnimationEditorTests::FSavedAnimation Saved;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorSavesSceneTest, "Odyssey.Animation.Vector.Persistence.SavesSceneNotRender", Odyssey::AnimationEditorTests::Flags)

/** The scene of a vector cell is saved, not its render: a loaded cell has no render before it is displayed, and then renders its saved scene. */
bool FOdysseyAnimationVectorSavesSceneTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsVectorTests;
    using Odyssey::AnimationEditorTests::FReloadedAnimation;
    const EOdysseyAnimationFormat Format = FSavedVectorAnimation::Format;
    const float Precision = VectorTolerance(Format);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    const FSavedVectorAnimation Fixture;
    UOdysseyAnimation* const Animation = Fixture.Saved.Get();
    const TArray<FLinearColor> RenderedBeforeSave = Render(Animation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The scene is rendered before saving"), RenderedBeforeSave, ExpectedFill, Precision);
    const bool bSaved = Fixture.Saved.Save();
    if (!TestTrue(TEXT("Save the animation"), bSaved))
    {
        return false;
    }

    // The original stays alive under another name, which forces a real disk load.
    const FReloadedAnimation LoadedAnimation(Animation);
    UOdysseyAnimation* const Loaded = LoadedAnimation.Get();
    if (!TestNotNull(TEXT("Load the animation"), Loaded))
    {
        return false;
    }

    const UOdysseyAnimationCellImageVector* const LoadedCell = FirstVectorCell(Loaded);
    const FOdysseyVectorContent& LoadedContent = LoadedCell->GetVectorContent();
    const UOdysseyTiledImage* const SavedRender = LoadedContent.GetTiledImage();
    TestNull(TEXT("The render is not saved"), SavedRender);

    const TArray<FLinearColor> LoadedPixels = Render(Loaded, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The loaded cell renders its saved scene"), LoadedPixels, ExpectedFill, Precision);
    // Read again: the render is created by the display.
    const FOdysseyVectorContent& DisplayedContent = LoadedCell->GetVectorContent();
    const UOdysseyTiledImage* const DisplayedRender = DisplayedContent.GetTiledImage();
    TestNotNull(TEXT("The loaded cell renders into a tiled image"), DisplayedRender);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorLoadCleanTest, "Odyssey.Animation.Vector.Persistence.LoadKeepsPackageClean", Odyssey::AnimationEditorTests::Flags)

/** Loading a vector cell requests a redraw of its scene, which tells the layer stack: it does not dirty the package. */
bool FOdysseyAnimationVectorLoadCleanTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsVectorTests;
    using Odyssey::AnimationEditorTests::FReloadedAnimation;
    const EOdysseyAnimationFormat Format = FSavedVectorAnimation::Format;
    const float Precision = VectorTolerance(Format);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    const FSavedVectorAnimation Fixture;
    UOdysseyAnimation* const Animation = Fixture.Saved.Get();
    const TArray<FLinearColor> RenderedBeforeSave = Render(Animation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The scene is rendered before saving"), RenderedBeforeSave, ExpectedFill, Precision);
    const bool bSaved = Fixture.Saved.Save();
    if (!TestTrue(TEXT("Save the animation"), bSaved))
    {
        return false;
    }

    // The original stays alive under another name, which forces a real disk load.
    const FReloadedAnimation LoadedAnimation(Animation);
    UOdysseyAnimation* const Loaded = LoadedAnimation.Get();
    if (!TestNotNull(TEXT("Load the animation"), Loaded))
    {
        return false;
    }

    const UPackage* const LoadedPackage = Loaded->GetPackage();
    const bool bDirtyAfterLoad = LoadedPackage->IsDirty();
    TestFalse(TEXT("Loading does not dirty the package"), bDirtyAfterLoad);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorDisplayCleanTest, "Odyssey.Animation.Vector.Persistence.DisplayKeepsPackageClean", Odyssey::AnimationEditorTests::Flags)

/** Displaying a loaded vector cell, which renders its scene, does not dirty its package. */
bool FOdysseyAnimationVectorDisplayCleanTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsVectorTests;
    using Odyssey::AnimationEditorTests::FReloadedAnimation;
    const EOdysseyAnimationFormat Format = FSavedVectorAnimation::Format;
    const float Precision = VectorTolerance(Format);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    const FSavedVectorAnimation Fixture;
    UOdysseyAnimation* const Animation = Fixture.Saved.Get();
    const TArray<FLinearColor> RenderedBeforeSave = Render(Animation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The scene is rendered before saving"), RenderedBeforeSave, ExpectedFill, Precision);
    const bool bSaved = Fixture.Saved.Save();
    if (!TestTrue(TEXT("Save the animation"), bSaved))
    {
        return false;
    }

    // The original stays alive under another name, which forces a real disk load.
    const FReloadedAnimation LoadedAnimation(Animation);
    UOdysseyAnimation* const Loaded = LoadedAnimation.Get();
    if (!TestNotNull(TEXT("Load the animation"), Loaded))
    {
        return false;
    }

    UPackage* const LoadedPackage = Loaded->GetPackage();
    UOdysseyAnimationCellImageVector* const LoadedCell = FirstVectorCell(Loaded);
    // Whatever the load did, which LoadKeepsPackageClean checks: only the display is observed.
    LoadedPackage->SetDirtyFlag(false);

    Render(Loaded, 0, EOdysseyRenderingType::Render);

    // A display that renders nothing would leave the package clean too.
    const FOdysseyVectorContent& DisplayedContent = LoadedCell->GetVectorContent();
    const UOdysseyTiledImage* const DisplayedRender = DisplayedContent.GetTiledImage();
    if (DisplayedRender == nullptr)
    {
        AddError(TEXT("The loaded cell was not displayed: it has no render."));
        return false;
    }
    const bool bDirtyAfterDisplay = LoadedPackage->IsDirty();
    TestFalse(TEXT("Displaying the loaded vector cell does not dirty its package"), bDirtyAfterDisplay);
    // Check that this package can be dirtied, so that the check above is meaningful.
    LoadedCell->Modify();
    const bool bDirtyAfterEdit = LoadedPackage->IsDirty();
    TestTrue(TEXT("Editing the loaded cell dirties its package"), bDirtyAfterEdit);
    LoadedPackage->SetDirtyFlag(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorResaveTest, "Odyssey.Animation.Vector.Persistence.ResavedLoadedCellKeepsScene", Odyssey::AnimationEditorTests::Flags)

/** Saving a loaded vector cell again writes its scene again: the cell loaded from this second save renders the scene. */
bool FOdysseyAnimationVectorResaveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsVectorTests;
    using Odyssey::AnimationEditorTests::FReloadedAnimation;
    const EOdysseyAnimationFormat Format = FSavedVectorAnimation::Format;
    const float Precision = VectorTolerance(Format);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    const FSavedVectorAnimation Fixture;
    UOdysseyAnimation* const Animation = Fixture.Saved.Get();
    const TArray<FLinearColor> RenderedBeforeSave = Render(Animation, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The scene is rendered before saving"), RenderedBeforeSave, ExpectedFill, Precision);
    const bool bSaved = Fixture.Saved.Save();
    if (!TestTrue(TEXT("Save the animation"), bSaved))
    {
        return false;
    }

    // The original stays alive under another name, which forces a real disk load.
    const FReloadedAnimation LoadedAnimation(Animation);
    UOdysseyAnimation* const Loaded = LoadedAnimation.Get();
    if (!TestNotNull(TEXT("Load the animation"), Loaded))
    {
        return false;
    }

    const FString& Filename = Fixture.Saved.GetFilename();
    const bool bSavedAgain = LoadedAnimation.Save(Filename);
    if (!TestTrue(TEXT("Save the loaded animation"), bSavedAgain))
    {
        return false;
    }

    // The loaded animation stays alive under another name in turn; the file is released before it is deleted.
    const FReloadedAnimation ReloadedAnimation(Loaded);
    UOdysseyAnimation* const Reloaded = ReloadedAnimation.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Reloaded))
    {
        return false;
    }

    const TArray<FLinearColor> ReloadedPixels = Render(Reloaded, 0, EOdysseyRenderingType::Render);
    CheckUniform(*this, TEXT("The resaved cell renders its scene"), ReloadedPixels, ExpectedFill, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorDisplayOptionsImageTest, "Odyssey.Animation.Vector.DisplayOptionsStayOutOfImages", Odyssey::AnimationEditorTests::Flags)

/**
 * The colors off and the wireframe of a vector layer are display options: the editor shows the scene drawn with them,
 * whereas the images rendered when the animation is saved, and so cooked, show the scene in its colors.
 */
bool FOdysseyAnimationVectorDisplayOptionsImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsVectorTests;
    using Odyssey::AnimationEditorTests::FSavedAnimation;
    using Odyssey::AnimationEditorTests::FTestAssetSandbox;
    FScopedDisableValidateOnSave DisableValidation;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = VectorTolerance(Format);
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Saved(Sandbox, [](UPackage* Package) -> UOdysseyAnimation*
    {
        return MakeVectorAnimation(Package, EOdysseyAnimationFormat::BGRA8, VectorFill);
    });
    UOdysseyAnimation* const Animation = Saved.Get();
    UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation);
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    Layer->SetIsColored(false);
    // The scene has no path: the wireframe draws nothing over the monochrome background.
    Layer->SetIsWireframe(true);
    const FLinearColor ExpectedMonochrome = VectorLinear(Monochrome, Format);
    const TArray<FLinearColor> EditorPixels = Render(Animation, 0, EOdysseyRenderingType::Editor);
    CheckUniform(*this, TEXT("The editor shows the scene without its colors"), EditorPixels, ExpectedMonochrome, Precision);

    // The images are rendered in UOdysseyAnimation::PreSave(), which any save calls.
    const bool bSaved = Saved.Save();
    if (!TestTrue(TEXT("Save the animation"), bSaved))
    {
        return false;
    }
    const TConstArrayView<FOdysseyAnimationImage> SavedImages = Animation->GetImages();
    if (!TestEqual(TEXT("The cell shown on two frames is rendered once"), SavedImages.Num(), 1))
    {
        return false;
    }
    const TArray<FLinearColor> SavedPixels = Odyssey::AnimationEditorTests::DecodedPixels(SavedImages[0]);
    const FLinearColor ExpectedFill = VectorLinear(VectorFill, Format);
    CheckUniform(*this, TEXT("The saved image shows the scene in its colors"), SavedPixels, ExpectedFill, Precision);
    const TArray<FLinearColor> EditorPixelsAfterSave = Render(Animation, 0, EOdysseyRenderingType::Editor);
    CheckUniform(*this, TEXT("The editor still shows the scene without its colors"), EditorPixelsAfterSave, ExpectedMonochrome, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorLoadTrustTest, "Odyssey.Animation.Vector.LoadedCellStaysTrusted", Odyssey::AnimationEditorTests::Flags)
/** Saving a loaded animation of a vector cell nothing edited renders no image, although loading the cell redraws it. */
bool FOdysseyAnimationVectorLoadTrustTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsVectorTests;
    using Odyssey::AnimationEditorTests::FReloadedAnimation;
    using Odyssey::AnimationEditorTests::FSavedAnimation;
    using Odyssey::AnimationEditorTests::FTestAssetSandbox;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox, [](UPackage* Package) -> UOdysseyAnimation*
    {
        return MakeVectorAnimation(Package, EOdysseyAnimationFormat::BGRA8, VectorFill);
    });
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    // The save of the original renders: a save that renders nothing after the load is not one that cannot render.
    if (!TestEqual(TEXT("Images rendered by the save of the original"), SavedAnimation->GetNumRenderedImages(), 1))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    const FString& Filename = Animation.GetFilename();
    const bool bSavedAgain = Reloaded.Save(Filename);
    TestTrue(TEXT("Save the loaded animation"), bSavedAgain);
    TestEqual(TEXT("Images rendered by the save of the loaded animation"), Loaded->GetNumRenderedImages(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorPaletteRefreshTest, "Odyssey.Animation.Vector.PaletteRefreshSavesRedrawnImage", Odyssey::AnimationEditorTests::Flags)
/** Refreshing a palette saves the animation with the image of its redrawn vector cell rendered again, and leaves its package saved. */
bool FOdysseyAnimationVectorPaletteRefreshTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsVectorTests;
    using Odyssey::AnimationEditorTests::FSavedAnimation;
    using Odyssey::AnimationEditorTests::FTestAssetSandbox;
    FScopedDisableValidateOnSave DisableValidation;
    FTestAssetSandbox Sandbox;
    const FSavedAnimation Animation(Sandbox, [](UPackage* Package) -> UOdysseyAnimation*
    {
        return MakeVectorAnimation(Package, EOdysseyAnimationFormat::BGRA8, VectorFill);
    });
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    // The refresh saves the animation as the asset it is in a project: standalone.
    SavedAnimation->SetFlags(RF_Standalone);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearFlags(RF_Standalone);
    };
    const int32 NumRenderedBefore = SavedAnimation->GetNumRenderedImages();
    IOdysseyPaletteReferencer* const Referencer = Cast<IOdysseyPaletteReferencer>(SavedAnimation);
    if (!TestNotNull(TEXT("The animation references palettes"), Referencer))
    {
        return false;
    }

    // The cells redraw whichever palette is refreshed.
    Referencer->OnRefreshReferencedPalette(nullptr);
    const int32 NumRenderedByRefresh = SavedAnimation->GetNumRenderedImages() - NumRenderedBefore;
    const UPackage* const Package = SavedAnimation->GetPackage();
    TestEqual(TEXT("Images rendered by the save of the refresh"), NumRenderedByRefresh, 1);
    TestFalse(TEXT("The refresh leaves the package saved"), Package->IsDirty());
    return true;
}
#endif
