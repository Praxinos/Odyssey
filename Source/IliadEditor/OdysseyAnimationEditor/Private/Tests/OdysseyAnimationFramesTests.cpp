// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "EditorValidatorSubsystem.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/LinkerLoad.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationImageState.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationLayerFolder.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationRunTable.h"

#include "OdysseyAnimationEditorTestUtils.h"

/** A save stores the distinct images of an animation with the runs of frames showing them, rendering only the images that changed. */
namespace Odyssey::AnimationFramesTests
{
using namespace Odyssey::AnimationEditorTests;

/** How a save is expected to get the image of a run. */
enum class EExpectedImage : uint8
{
    /** The image of the previous save is reused. */
    Reused,
    /** The image is rendered again. */
    Rendered
};

/** Returns the address of the pixels of the image of each run of an animation: a run reusing an image keeps its pixels. */
TArray<const void*> RunPixelAddresses(const TNotNull<const UOdysseyAnimation*> Animation)
{
    const FOdysseyAnimationRunTable& RunTable = Animation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    TArray<const void*> Addresses;
    Addresses.Reserve(Runs.Num());
    for (int32 RunIndex = 0; RunIndex < Runs.Num(); ++RunIndex)
    {
        const FOdysseyAnimationImage* const Image = RunImage(Animation, RunIndex);
        if (!Image)
        {
            Addresses.Add(nullptr);
            continue;
        }

        const FSharedBuffer Pixels = Image->GetPixels();
        Addresses.Add(Pixels.GetData());
    }
    return Addresses;
}

/** Saves an animation and checks how each of its runs got its image. */
void SaveAndCheckReuse(FAutomationTestBase& Test, const FSavedAnimation& Animation, const TCHAR* What, const TConstArrayView<EExpectedImage> Expected)
{
    const TArray<const void*> Before = RunPixelAddresses(Animation.Get());
    const bool bSaved = Animation.Save();
    if (!Test.TestTrue(FString(What) + TEXT(": save"), bSaved))
    {
        return;
    }

    const TArray<const void*> After = RunPixelAddresses(Animation.Get());
    const int32 AfterCount = After.Num();
    const int32 BeforeCount = Before.Num();
    const int32 ExpectedCount = Expected.Num();
    const FString RunCountLabel = FString(What) + TEXT(": run count");
    const FString PreviousRunCountLabel = FString(What) + TEXT(": previous run count");
    const bool bRunCountMatches = Test.TestEqual(RunCountLabel, AfterCount, ExpectedCount);
    const bool bPreviousRunCountMatches = Test.TestEqual(PreviousRunCountLabel, BeforeCount, ExpectedCount);
    if (!bRunCountMatches || !bPreviousRunCountMatches)
    {
        return;
    }

    for (int32 RunIndex = 0; RunIndex < ExpectedCount; ++RunIndex)
    {
        const FString Label = FString::Printf(TEXT("%s: run %d keeps its image"), What, RunIndex);
        const bool bKept = After[RunIndex] == Before[RunIndex];
        const bool bExpectedKept = Expected[RunIndex] == EExpectedImage::Reused;
        Test.TestEqual(Label, bKept, bExpectedKept);
    }
}

/** Checks that the image of each run of an animation holds what the frames of the run render. */
void CheckImagePixels(FAutomationTestBase& Test, const TNotNull<UOdysseyAnimation*> Animation, const TCHAR* What)
{
    const FOdysseyAnimationRunTable& RunTable = Animation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    const FInt32Range FrameRange = Animation->GetFrameRange();
    int32 Frame = FrameRange.GetLowerBoundValue();
    for (int32 RunIndex = 0; RunIndex < Runs.Num(); ++RunIndex)
    {
        const FString Label = FString::Printf(TEXT("%s: image of run %d"), What, RunIndex);
        const FOdysseyAnimationImage* const Image = RunImage(Animation, RunIndex);
        if (Test.TestNotNull(Label, Image))
        {
            const TArray<FLinearColor> Expected = Render(Animation, Frame, EOdysseyRenderingType::Render);
            const TArray<FLinearColor> Saved = DecodedPixels(*Image);
            ComparePixels(Test, Label, Expected, Saved, 0.01f);
        }

        Frame += Runs[RunIndex].Exposure;
    }
}

/** Adds, over the layer of MakeAnimation(), a raster layer of one cell shown on every frame and filled with a seed. */
UOdysseyAnimationCellImageRaster* AddSecondLayerCell(const TNotNull<UOdysseyAnimation*> Animation, const uint8 Seed)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
    UOdysseyAnimationLayer* const Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const AddedCell = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* const LayerCell = CastChecked<UOdysseyAnimationCellImageRaster>(AddedCell);
    LayerCell->SetExposure(5);
    Fill(LayerCell, Seed);
    return LayerCell;
}

/** Adds, after the cells of a layer, a raster cell exposed on one frame and filled with a seed. */
UOdysseyAnimationCellImageRaster* AddOneFrameCell(const TNotNull<UOdysseyAnimationLayer*> Layer, const uint8 Seed)
{
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const AddedCell = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* const Third = CastChecked<UOdysseyAnimationCellImageRaster>(AddedCell);
    Third->SetExposure(1);
    Fill(Third, Seed);
    return Third;
}

/** Adds, after the cells of MakeAnimation(), a raster cell exposed on one frame and filled with a seed. */
UOdysseyAnimationCellImageRaster* AddThirdCell(const TNotNull<UOdysseyAnimation*> Animation, const uint8 Seed)
{
    UOdysseyAnimationCellImageRaster* const First = Cell(Animation, 0);
    UOdysseyAnimationLayer* const Layer = First->GetLayer();
    return AddOneFrameCell(Layer, Seed);
}

/** The seeds of the patterns AddSecondLayerCells() fills its two cells with. */
constexpr uint8 UpperFirstSeed = 23;
constexpr uint8 UpperSecondSeed = 229;

/**
 * Adds, over the layer of MakeAnimation(), a half transparent raster layer of two cells: the first exposed on frames
 * 0 to 2, the second on frames 3 to 6. The animation is bound to frames 0 to 6, which show four combinations of cells:
 * frames 0-1, 2, 3-4 and 5-6.
 */
UOdysseyAnimationLayer* AddSecondLayerCells(const TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
    UOdysseyAnimationLayer* const Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const FirstAdded = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* const First = CastChecked<UOdysseyAnimationCellImageRaster>(FirstAdded);
    First->SetExposure(3);
    Fill(First, UpperFirstSeed);
    UOdysseyAnimationCell* const SecondAdded = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* const Second = CastChecked<UOdysseyAnimationCellImageRaster>(SecondAdded);
    Second->SetExposure(4);
    Fill(Second, UpperSecondSeed);
    // The cells are opaque: the lower layer shows through a half transparent upper layer only.
    Layer->SetOpacity(0.5f);
    Animation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Manual);
    Animation->SetRightBoundMode(EOdysseyAnimationBoundMode::Manual);
    Animation->SetLeftBoundValue(0);
    Animation->SetRightBoundValue(6);
    return Layer;
}

/** Adds, over the layer of MakeAnimation(), an empty half transparent folder, and returns it. */
UOdysseyLayer* AddHalfTransparentFolder(const TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    UClass* const FolderClass = UOdysseyAnimationLayerFolder::StaticClass();
    UOdysseyLayer* const Folder = LayerStack->AddLayer(FolderClass);
    Folder->SetOpacity(0.5f);
    return Folder;
}

/** Returns the ids of the nodes the first frame of an animation is rendered from, each once, in the order they are first listed. */
TArray<FGuid> ListedNodeIds(const TNotNull<const UOdysseyAnimation*> Animation)
{
    const TArray<FOdysseyRenderingCompositionEntry> Composition = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    TArray<FGuid> Ids;
    for (const FOdysseyRenderingCompositionEntry& Entry : Composition)
    {
        Ids.AddUnique(Entry.Id);
    }
    return Ids;
}

/** Saves an animation and returns how many images the save rendered. */
int32 SaveAndCountRenderedImages(FAutomationTestBase& Test, const FSavedAnimation& Animation, const TCHAR* What)
{
    const UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const int32 NumRenderedBefore = SavedAnimation->GetNumRenderedImages();
    const bool bSaved = Animation.Save();
    Test.TestTrue(FString(What) + TEXT(": save"), bSaved);
    return SavedAnimation->GetNumRenderedImages() - NumRenderedBefore;
}

/** Returns how many runs of frames an animation is saved with. */
int32 NumRuns(const TNotNull<const UOdysseyAnimation*> Animation)
{
    const FOdysseyAnimationRunTable& RunTable = Animation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    return Runs.Num();
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveUnchangedTest, "Odyssey.Animation.Frames.Save.Unchanged", Odyssey::AnimationEditorTests::Flags)
/** A second save with no change in between reuses every image of the first. */
bool FOdysseyAnimationFramesSaveUnchangedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    SaveAndCheckReuse(*this, Animation, TEXT("Unchanged"), {EExpectedImage::Reused, EExpectedImage::Reused});
    CheckImagePixels(*this, SavedAnimation, TEXT("Unchanged"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveEditedCellTest, "Odyssey.Animation.Frames.Save.EditedCell", Odyssey::AnimationEditorTests::Flags)
/** Painting a cell renders the image of the frames showing it again, and only that one. */
bool FOdysseyAnimationFramesSaveEditedCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    Fill(EditedCell, EditSeed);
    SaveAndCheckReuse(*this, Animation, TEXT("Edited cell"), {EExpectedImage::Rendered, EExpectedImage::Reused});
    CheckImagePixels(*this, SavedAnimation, TEXT("Edited cell"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveUnchangedPixelsTest, "Odyssey.Animation.Frames.Save.UnchangedPixelsKeepImage", Odyssey::AnimationEditorTests::Flags)
/** A cell revised without a change of its pixels keeps its saved image instead of storing a second one. */
bool FOdysseyAnimationFramesSaveUnchangedPixelsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const RevisedCell = Cell(SavedAnimation, 1);
    RevisedCell->RenderingChanged(EOdysseyRenderingChangeType::Pixels);
    SaveAndCheckReuse(*this, Animation, TEXT("Unchanged pixels"), {EExpectedImage::Reused, EExpectedImage::Reused});
    const TConstArrayView<FOdysseyAnimationImage> Images = SavedAnimation->GetImages();
    TestEqual(TEXT("Saved image count"), Images.Num(), 2);
    CheckImagePixels(*this, SavedAnimation, TEXT("Unchanged pixels"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveAnimationChangeTest, "Odyssey.Animation.Frames.Save.AnimationChange", Odyssey::AnimationEditorTests::Flags)
/** A change of the animation itself, which every frame shows, renders every image again. */
bool FOdysseyAnimationFramesSaveAnimationChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    // A half transparent layer over another one blends differently with linear and with encoded colors.
    UOdysseyAnimationCellImageRaster* const UpperCell = AddSecondLayerCell(SavedAnimation, EditSeed);
    UOdysseyAnimationLayer* const UpperLayer = UpperCell->GetLayer();
    UpperLayer->SetOpacity(0.5f);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    const bool bLinearCompositing = SavedAnimation->UsesLinearCompositing();
    SavedAnimation->SetLinearCompositing(!bLinearCompositing);
    SaveAndCheckReuse(*this, Animation, TEXT("Animation change"), {EExpectedImage::Rendered, EExpectedImage::Rendered});
    CheckImagePixels(*this, SavedAnimation, TEXT("Animation change"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveInactiveLayerTest, "Odyssey.Animation.Frames.Save.InactiveLayer", Odyssey::AnimationEditorTests::Flags)
/** A layer painted while inactive renders its frames again once active, although their ids are those of the previous save. */
bool FOdysseyAnimationFramesSaveInactiveLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const LayerCell = AddSecondLayerCell(SavedAnimation, FirstSeed);
    UOdysseyAnimationLayer* const Layer = LayerCell->GetLayer();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    Layer->SetIsActivated(false);
    Fill(LayerCell, EditSeed);
    Layer->SetIsActivated(true);
    SaveAndCheckReuse(*this, Animation, TEXT("Inactive layer"), {EExpectedImage::Rendered, EExpectedImage::Rendered});
    CheckImagePixels(*this, SavedAnimation, TEXT("Inactive layer"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveReactivatedLayerTest, "Odyssey.Animation.Frames.Save.ReactivatedLayerRendersNothing", Odyssey::AnimationEditorTests::Flags)
/** A layer hidden then shown again, unchanged, leaves every frame as saved: no image is rendered. */
bool FOdysseyAnimationFramesSaveReactivatedLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const LayerCell = AddSecondLayerCell(SavedAnimation, FirstSeed);
    UOdysseyAnimationLayer* const Layer = LayerCell->GetLayer();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    Layer->SetIsActivated(false);
    Layer->SetIsActivated(true);
    const int32 NumRendered = SaveAndCountRenderedImages(*this, Animation, TEXT("Reactivated layer"));
    TestEqual(TEXT("Images rendered after the layer is shown again"), NumRendered, 0);
    CheckImagePixels(*this, SavedAnimation, TEXT("Reactivated layer"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveLayerIntoFolderTest, "Odyssey.Animation.Frames.Save.LayerMovedIntoFolderRendersItsFrames", Odyssey::AnimationEditorTests::Flags)
/** A layer moved into a folder is composited with the folder, although the frames show the same nodes in the same order: its frames are rendered. */
bool FOdysseyAnimationFramesSaveLayerIntoFolderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const LayerCell = Cell(SavedAnimation, 0);
    UOdysseyAnimationLayer* const Layer = LayerCell->GetLayer();
    UOdysseyLayer* const Folder = AddHalfTransparentFolder(SavedAnimation);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    const TArray<FGuid> IdsBefore = ListedNodeIds(SavedAnimation);
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(SavedAnimation);
    LayerStack->MoveLayer(Layer, Folder);
    const TArray<FGuid> IdsAfter = ListedNodeIds(SavedAnimation);
    TestEqual(TEXT("The frame shows the same nodes in the same order"), IdsAfter, IdsBefore);
    TestEqual(TEXT("The layer is in the folder"), Layer->GetParent(), Folder);
    SaveAndCheckReuse(*this, Animation, TEXT("Layer moved into a folder"), {EExpectedImage::Rendered, EExpectedImage::Rendered});
    CheckImagePixels(*this, SavedAnimation, TEXT("Layer moved into a folder"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveLayerMovedBackTest, "Odyssey.Animation.Frames.Save.LayerMovedBackRendersNothing", Odyssey::AnimationEditorTests::Flags)
/** A layer moved into a folder then back to its place leaves every frame as saved: no image is rendered. */
bool FOdysseyAnimationFramesSaveLayerMovedBackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const LayerCell = Cell(SavedAnimation, 0);
    UOdysseyAnimationLayer* const Layer = LayerCell->GetLayer();
    UOdysseyLayer* const Folder = AddHalfTransparentFolder(SavedAnimation);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(SavedAnimation);
    LayerStack->MoveLayer(Layer, Folder);
    // Back under the folder, where the layer was.
    LayerStack->MoveLayer(Layer, nullptr, 1);
    TestNotEqual(TEXT("The layer is out of the folder"), Layer->GetParent(), Folder);
    const int32 NumRendered = SaveAndCountRenderedImages(*this, Animation, TEXT("Layer moved back"));
    TestEqual(TEXT("Images rendered after the layer is moved back"), NumRendered, 0);
    CheckImagePixels(*this, SavedAnimation, TEXT("Layer moved back"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveLongerCellTest, "Odyssey.Animation.Frames.Save.LongerCellRendersOnlyNewCombination", Odyssey::AnimationEditorTests::Flags)
/** A cell exposed on more frames moves the cells after it: only the frames showing cells no saved frame showed together are rendered. */
bool FOdysseyAnimationFramesSaveLongerCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const LongerCell = Cell(SavedAnimation, 0);
    AddSecondLayerCells(SavedAnimation);
    const int32 NumRenderedByFirstSave = SaveAndCountRenderedImages(*this, Animation, TEXT("First save"));
    if (!TestEqual(TEXT("Images rendered by the first save"), NumRenderedByFirstSave, 4))
    {
        return false;
    }

    // The first cell goes from frames 0-1 to frames 0-3, the second from frames 2-4 to frames 4-6: frame 3 alone shows
    // the first cell of each layer together, which no saved frame did.
    LongerCell->SetExposure(4);
    const int32 NumRendered = SaveAndCountRenderedImages(*this, Animation, TEXT("Longer cell"));
    TestEqual(TEXT("Images rendered after the exposure change"), NumRendered, 1);
    const int32 NumSavedRuns = NumRuns(SavedAnimation);
    TestEqual(TEXT("Runs after the exposure change"), NumSavedRuns, 3);
    CheckImagePixels(*this, SavedAnimation, TEXT("Longer cell"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveAddedCellTest, "Odyssey.Animation.Frames.Save.AddedCellRendersOnlyItsFrames", Odyssey::AnimationEditorTests::Flags)
/** A cell added after the cells of a layer renders the frames showing it, and no other. */
bool FOdysseyAnimationFramesSaveAddedCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const LowerCell = Cell(SavedAnimation, 0);
    UOdysseyAnimationLayer* const LowerLayer = LowerCell->GetLayer();
    AddSecondLayerCells(SavedAnimation);
    const int32 NumRenderedByFirstSave = SaveAndCountRenderedImages(*this, Animation, TEXT("First save"));
    if (!TestEqual(TEXT("Images rendered by the first save"), NumRenderedByFirstSave, 4))
    {
        return false;
    }

    // The added cell is shown on frame 5, which splits the frames 5-6 of the first save.
    AddOneFrameCell(LowerLayer, EditSeed);
    const int32 NumRendered = SaveAndCountRenderedImages(*this, Animation, TEXT("Added cell"));
    TestEqual(TEXT("Images rendered after the cell is added"), NumRendered, 1);
    const int32 NumSavedRuns = NumRuns(SavedAnimation);
    TestEqual(TEXT("Runs after the cell is added"), NumSavedRuns, 5);
    CheckImagePixels(*this, SavedAnimation, TEXT("Added cell"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveMovedCellsTest, "Odyssey.Animation.Frames.Save.MovedCellsRenderOnlyNewCombination", Odyssey::AnimationEditorTests::Flags)
/** The cells of a layer moved by one frame render the frames showing cells no saved frame showed together, and no other. */
bool FOdysseyAnimationFramesSaveMovedCellsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const LowerCell = Cell(SavedAnimation, 0);
    UOdysseyAnimationLayer* const LowerLayer = LowerCell->GetLayer();
    AddSecondLayerCells(SavedAnimation);
    const int32 NumRenderedByFirstSave = SaveAndCountRenderedImages(*this, Animation, TEXT("First save"));
    if (!TestEqual(TEXT("Images rendered by the first save"), NumRenderedByFirstSave, 4))
    {
        return false;
    }

    // The lower cells go from frames 0-1 and 2-4 to frames 1-2 and 3-5. Frame 0 shows the first upper cell alone,
    // which no saved frame did; frames 1-2, 3-5 and 6 show saved combinations.
    LowerLayer->SetCellsOffset(1);
    const int32 NumRendered = SaveAndCountRenderedImages(*this, Animation, TEXT("Moved cells"));
    TestEqual(TEXT("Images rendered after the cells are moved"), NumRendered, 1);
    const int32 NumSavedRuns = NumRuns(SavedAnimation);
    TestEqual(TEXT("Runs after the cells are moved"), NumSavedRuns, 4);
    CheckImagePixels(*this, SavedAnimation, TEXT("Moved cells"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveUndoTest, "Odyssey.Animation.Frames.Save.Undo", Odyssey::AnimationEditorTests::Flags)
/** Undoing the edit of a cell after a save renders the frames showing it again, with the pixels from before the edit. */
bool FOdysseyAnimationFramesSaveUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    FScopedTestTransactionBuffer TransactionBuffer;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    // Clear() opens its own transaction.
    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    EditedCell->Clear();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the clear"), bUndone))
    {
        return false;
    }

    SaveAndCheckReuse(*this, Animation, TEXT("Undo"), {EExpectedImage::Rendered, EExpectedImage::Reused});
    CheckImagePixels(*this, SavedAnimation, TEXT("Undo"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesSaveOtherAnimationTest, "Odyssey.Animation.Frames.Save.OtherAnimation", Odyssey::AnimationEditorTests::Flags)
/** Painting another animation keeps every image of an animation. */
bool FOdysseyAnimationFramesSaveOtherAnimationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewOther = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Other(NewOther);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(NewOther, 0);
    Fill(EditedCell, EditSeed);
    SaveAndCheckReuse(*this, Animation, TEXT("Other animation"), {EExpectedImage::Reused, EExpectedImage::Reused});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesShareIdenticalImagesTest, "Odyssey.Animation.Frames.Share.IdenticalImages", Odyssey::AnimationEditorTests::Flags)
/** Runs of frames rendering the same pixels share one saved image. */
bool FOdysseyAnimationFramesShareIdenticalImagesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    AddThirdCell(SavedAnimation, FirstSeed);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const FOdysseyAnimationRunTable& RunTable = SavedAnimation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    if (!TestEqual(TEXT("Run count"), Runs.Num(), 3))
    {
        return false;
    }

    TestEqual(TEXT("Image of the first run"), Runs[0].ImageIndex, 0);
    TestEqual(TEXT("Image of the second run"), Runs[1].ImageIndex, 1);
    TestEqual(TEXT("Image of the third run"), Runs[2].ImageIndex, 0);
    const TConstArrayView<FOdysseyAnimationImage> Images = SavedAnimation->GetImages();
    if (!TestEqual(TEXT("Saved image count"), Images.Num(), 2))
    {
        return false;
    }

    const TArray<FLinearColor> ExpectedFirst = ExpectedFillPixels(FirstSeed);
    const TArray<FLinearColor> ExpectedSecond = ExpectedFillPixels(SecondSeed);
    const TArray<FLinearColor> SavedFirst = DecodedPixels(Images[0]);
    const TArray<FLinearColor> SavedSecond = DecodedPixels(Images[1]);
    ComparePixels(*this, TEXT("The first image shows the first and third cells"), ExpectedFirst, SavedFirst, 0.01f);
    ComparePixels(*this, TEXT("The second image shows the second cell"), ExpectedSecond, SavedSecond, 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesShareReusedTest, "Odyssey.Animation.Frames.Share.SharedImageIsReused", Odyssey::AnimationEditorTests::Flags)
/** A second save with no change in between reuses an image shared by two runs for both. */
bool FOdysseyAnimationFramesShareReusedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    AddThirdCell(SavedAnimation, FirstSeed);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    SaveAndCheckReuse(*this, Animation, TEXT("Shared image"), {EExpectedImage::Reused, EExpectedImage::Reused, EExpectedImage::Reused});
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesShareUnusedImageTest, "Odyssey.Animation.Frames.Share.UnusedImageIsRemoved", Odyssey::AnimationEditorTests::Flags)
/** An image no frame shows anymore is removed at the next save. */
bool FOdysseyAnimationFramesShareUnusedImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    // Both cells now render the pixels of the second one.
    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    Fill(EditedCell, SecondSeed);
    const bool bSavedAgain = Animation.Save();
    if (!TestTrue(TEXT("Second save"), bSavedAgain))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationImage> Images = SavedAnimation->GetImages();
    if (!TestEqual(TEXT("Saved image count"), Images.Num(), 1))
    {
        return false;
    }

    const TArray<FLinearColor> Expected = ExpectedFillPixels(SecondSeed);
    const TArray<FLinearColor> Saved = DecodedPixels(Images[0]);
    ComparePixels(*this, TEXT("The kept image shows the second cell"), Expected, Saved, 0.01f);
    const FOdysseyAnimationRunTable& RunTable = SavedAnimation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    if (TestEqual(TEXT("Run count"), Runs.Num(), 2))
    {
        TestEqual(TEXT("Image of the first run"), Runs[0].ImageIndex, 0);
        TestEqual(TEXT("Image of the second run"), Runs[1].ImageIndex, 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesRangeFirstFrameTest, "Odyssey.Animation.Frames.Range.FirstFrameIsSaved", Odyssey::AnimationEditorTests::Flags)
/** The saved runs start at the first frame of the animation, not at frame 0. */
bool FOdysseyAnimationFramesRangeFirstFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    // Frames 1 to 3 of the cells exposed on frames 0-1 and 2-4.
    SavedAnimation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Manual);
    SavedAnimation->SetRightBoundMode(EOdysseyAnimationBoundMode::Manual);
    SavedAnimation->SetLeftBoundValue(1);
    SavedAnimation->SetRightBoundValue(3);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const FOdysseyAnimationRunTable& RunTable = SavedAnimation->GetRunTable();
    const FInt32Range SavedRange = RunTable.GetFrameRange();
    TestTrue(TEXT("The saved runs cover frames 1 to 3"), SavedRange == FInt32Range::Inclusive(1, 3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesShareOrderTest, "Odyssey.Animation.Frames.Share.OrderedByFirstRun", Odyssey::AnimationEditorTests::Flags)
/** The saved images are ordered by the first run showing them, whichever was rendered first. */
bool FOdysseyAnimationFramesShareOrderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    // The image of the first run is rendered after the image of the second run was saved.
    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    Fill(EditedCell, EditSeed);
    const bool bSavedAgain = Animation.Save();
    if (!TestTrue(TEXT("Second save"), bSavedAgain))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationImage> Images = SavedAnimation->GetImages();
    if (!TestEqual(TEXT("Saved image count"), Images.Num(), 2))
    {
        return false;
    }

    const TArray<FLinearColor> ExpectedFirst = ExpectedFillPixels(EditSeed);
    const TArray<FLinearColor> ExpectedSecond = ExpectedFillPixels(SecondSeed);
    const TArray<FLinearColor> SavedFirst = DecodedPixels(Images[0]);
    const TArray<FLinearColor> SavedSecond = DecodedPixels(Images[1]);
    ComparePixels(*this, TEXT("The first image shows the edited first cell"), ExpectedFirst, SavedFirst, 0.01f);
    ComparePixels(*this, TEXT("The second image shows the second cell"), ExpectedSecond, SavedSecond, 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesLoadRunsTest, "Odyssey.Animation.Frames.Load.KeepsRuns", Odyssey::AnimationEditorTests::Flags)
/** A saved animation loads with the runs of frames of its save, ready to find the run of a frame. */
bool FOdysseyAnimationFramesLoadRunsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    const FOdysseyAnimationRunTable& RunTable = Loaded->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    if (!TestEqual(TEXT("Loaded run count"), Runs.Num(), 2))
    {
        return false;
    }

    TestEqual(TEXT("Exposure of the first run"), Runs[0].Exposure, 2);
    TestEqual(TEXT("Exposure of the second run"), Runs[1].Exposure, 3);
    TestEqual(TEXT("Run of frame 1"), RunTable.FindRun(1), 0);
    TestEqual(TEXT("Run of frame 4"), RunTable.FindRun(4), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesLoadImagesTest, "Odyssey.Animation.Frames.Load.KeepsImages", Odyssey::AnimationEditorTests::Flags)
/** A saved animation loads with the up to date image of each of its runs. */
bool FOdysseyAnimationFramesLoadImagesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    const FOdysseyAnimationRunTable& RunTable = Loaded->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    if (!TestEqual(TEXT("Loaded run count"), Runs.Num(), 2))
    {
        return false;
    }

    const FOdysseyAnimationImage* const FirstImage = RunImage(Loaded, 0);
    const FOdysseyAnimationImage* const SecondImage = RunImage(Loaded, 1);
    const bool bHasFirstImage = TestNotNull(TEXT("Image of the first run"), FirstImage);
    const bool bHasSecondImage = TestNotNull(TEXT("Image of the second run"), SecondImage);
    if (!bHasFirstImage || !bHasSecondImage)
    {
        return false;
    }

    const TArray<FLinearColor> ExpectedFirst = ExpectedFillPixels(FirstSeed);
    const TArray<FLinearColor> ExpectedSecond = ExpectedFillPixels(SecondSeed);
    const TArray<FLinearColor> LoadedFirst = DecodedPixels(*FirstImage);
    const TArray<FLinearColor> LoadedSecond = DecodedPixels(*SecondImage);
    ComparePixels(*this, TEXT("The first loaded image shows the first cell"), ExpectedFirst, LoadedFirst, 0.01f);
    ComparePixels(*this, TEXT("The second loaded image shows the second cell"), ExpectedSecond, LoadedSecond, 0.01f);
    const EOdysseyAnimationImageState FirstState = FirstImage->GetState();
    TestTrue(TEXT("The first loaded image is up to date"), FirstState == EOdysseyAnimationImageState::UpToDate);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesDuplicateImagesTest, "Odyssey.Animation.Frames.Duplicate.DropsImages", Odyssey::AnimationEditorTests::Flags)
/** A duplicated animation has none of the images of the original. */
bool FOdysseyAnimationFramesDuplicateImagesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationImage> OriginalImages = SavedAnimation->GetImages();
    if (!TestEqual(TEXT("Image count of the original"), OriginalImages.Num(), 2))
    {
        return false;
    }

    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewDuplicate = DuplicateObject<UOdysseyAnimation>(SavedAnimation, TransientPackage);
    const TStrongObjectPtr<UOdysseyAnimation> Duplicate(NewDuplicate);
    const TConstArrayView<FOdysseyAnimationImage> DuplicateImages = NewDuplicate->GetImages();
    TestEqual(TEXT("Image count of the duplicate"), DuplicateImages.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesDuplicateRunsTest, "Odyssey.Animation.Frames.Duplicate.DropsRuns", Odyssey::AnimationEditorTests::Flags)
/** A duplicated animation has none of the runs of the original, which index images it does not have. */
bool FOdysseyAnimationFramesDuplicateRunsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const FOdysseyAnimationRunTable& OriginalRunTable = SavedAnimation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> OriginalRuns = OriginalRunTable.GetRuns();
    if (!TestEqual(TEXT("Run count of the original"), OriginalRuns.Num(), 2))
    {
        return false;
    }

    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewDuplicate = DuplicateObject<UOdysseyAnimation>(SavedAnimation, TransientPackage);
    const TStrongObjectPtr<UOdysseyAnimation> Duplicate(NewDuplicate);
    const FOdysseyAnimationRunTable& DuplicateRunTable = NewDuplicate->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> DuplicateRuns = DuplicateRunTable.GetRuns();
    TestEqual(TEXT("Run count of the duplicate"), DuplicateRuns.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesLoadTrustTest, "Odyssey.Animation.Frames.Load.TrustsSavedImages", Odyssey::AnimationEditorTests::Flags)
/** Saving a loaded animation nothing edited renders no image. */
bool FOdysseyAnimationFramesLoadTrustTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    // The save of the original renders: a save that renders nothing after the load is not one that cannot render.
    if (!TestEqual(TEXT("Images rendered by the save of the original"), SavedAnimation->GetNumRenderedImages(), 2))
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesLoadSharedTest, "Odyssey.Animation.Frames.Load.SharedImageStaysTrusted", Odyssey::AnimationEditorTests::Flags)
/** Saving a loaded animation whose two cells share one image, for they hold the same pixels, renders no image. */
bool FOdysseyAnimationFramesLoadSharedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* const SecondCell = Cell(SavedAnimation, 1);
    Fill(SecondCell, FirstSeed);
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    // The save of the original renders each of the two runs, which then share one image: a save that renders nothing
    // after the load is not one that cannot render.
    if (!TestEqual(TEXT("Images rendered by the save of the original"), SavedAnimation->GetNumRenderedImages(), 2))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationImage> LoadedImages = Loaded->GetImages();
    if (!TestEqual(TEXT("Loaded image count"), LoadedImages.Num(), 1))
    {
        return false;
    }

    const FString& Filename = Animation.GetFilename();
    const bool bSavedAgain = Reloaded.Save(Filename);
    TestTrue(TEXT("Save the loaded animation"), bSavedAgain);
    TestEqual(TEXT("Images rendered by the save of the loaded animation"), Loaded->GetNumRenderedImages(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesLoadEditTest, "Odyssey.Animation.Frames.Load.EditedCellIsRendered", Odyssey::AnimationEditorTests::Flags)
/** Painting a cell of a loaded animation renders, at the next save, the image of the frames showing it and no other. */
bool FOdysseyAnimationFramesLoadEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(Loaded, 0);
    Fill(EditedCell, EditSeed);
    const FString& Filename = Animation.GetFilename();
    const bool bSavedAgain = Reloaded.Save(Filename);
    TestTrue(TEXT("Save the loaded animation"), bSavedAgain);
    TestEqual(TEXT("Images rendered by the save of the loaded animation"), Loaded->GetNumRenderedImages(), 1);
    CheckImagePixels(*this, Loaded, TEXT("Edited after load"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesLoadExposureTest, "Odyssey.Animation.Frames.Load.ExposureEditIsSaved", Odyssey::AnimationEditorTests::Flags)
/** Changing the exposure of a cell of a loaded animation gives, at the next save, runs of the new exposures showing what their frames render. */
bool FOdysseyAnimationFramesLoadExposureTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const FirstCell = Cell(Loaded, 0);
    FirstCell->SetExposure(4);
    const FString& Filename = Animation.GetFilename();
    const bool bSavedAgain = Reloaded.Save(Filename);
    TestTrue(TEXT("Save the loaded animation"), bSavedAgain);
    const FOdysseyAnimationRunTable& RunTable = Loaded->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    if (!TestEqual(TEXT("Run count"), Runs.Num(), 2))
    {
        return false;
    }

    TestEqual(TEXT("Exposure of the first run"), Runs[0].Exposure, 4);
    TestEqual(TEXT("Exposure of the second run"), Runs[1].Exposure, 3);
    CheckImagePixels(*this, Loaded, TEXT("Exposure edited after load"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesAutosaveRenderTest, "Odyssey.Animation.Frames.Save.AutosaveRendersEditedImage", Odyssey::AnimationEditorTests::Flags)
/** An autosave of an animation with one edited cell renders the image of that cell, and no other. */
bool FOdysseyAnimationFramesAutosaveRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    Fill(EditedCell, EditSeed);
    const int32 NumRenderedBefore = SavedAnimation->GetNumRenderedImages();
    const FSavePackageArgs AutosaveArgs = MakeTestAutosaveArgs();
    const bool bAutosaved = Animation.Save(AutosaveArgs);
    TestTrue(TEXT("Autosave"), bAutosaved);
    const int32 NumRenderedByAutosave = SavedAnimation->GetNumRenderedImages() - NumRenderedBefore;
    TestEqual(TEXT("Images rendered by the autosave"), NumRenderedByAutosave, 1);
    CheckImagePixels(*this, SavedAnimation, TEXT("After the autosave"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesAutosaveUpToDateTest, "Odyssey.Animation.Frames.Save.AutosaveWritesUpToDateImages", Odyssey::AnimationEditorTests::Flags)
/** An autosave writes the image of an edited cell up to date, as it writes the image of the other cell. */
bool FOdysseyAnimationFramesAutosaveUpToDateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    Fill(EditedCell, EditSeed);
    const FSavePackageArgs AutosaveArgs = MakeTestAutosaveArgs();
    const bool bAutosaved = Animation.Save(AutosaveArgs);
    if (!TestTrue(TEXT("Autosave"), bAutosaved))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the autosaved animation"), Loaded))
    {
        return false;
    }

    const FOdysseyAnimationRunTable& RunTable = Loaded->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    if (!TestEqual(TEXT("Loaded run count"), Runs.Num(), 2))
    {
        return false;
    }

    const FOdysseyAnimationImage* const EditedImage = RunImage(Loaded, 0);
    const FOdysseyAnimationImage* const OtherImage = RunImage(Loaded, 1);
    const bool bHasEditedImage = TestNotNull(TEXT("Image of the edited run"), EditedImage);
    const bool bHasOtherImage = TestNotNull(TEXT("Image of the other run"), OtherImage);
    if (!bHasEditedImage || !bHasOtherImage)
    {
        return false;
    }

    TestTrue(TEXT("The image of the edited run is up to date"), EditedImage->GetState() == EOdysseyAnimationImageState::UpToDate);
    TestTrue(TEXT("The image of the other run is up to date"), OtherImage->GetState() == EOdysseyAnimationImageState::UpToDate);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesAfterAutosaveTest, "Odyssey.Animation.Frames.Save.SaveAfterAutosaveRendersNothing", Odyssey::AnimationEditorTests::Flags)
/** The save that follows an autosave renders nothing: the autosave rendered the edited image. */
bool FOdysseyAnimationFramesAfterAutosaveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(SavedAnimation, 0);
    Fill(EditedCell, EditSeed);
    const int32 NumRenderedBeforeAutosave = SavedAnimation->GetNumRenderedImages();
    const FSavePackageArgs AutosaveArgs = MakeTestAutosaveArgs();
    const bool bAutosaved = Animation.Save(AutosaveArgs);
    if (!TestTrue(TEXT("Autosave"), bAutosaved))
    {
        return false;
    }

    const int32 NumRenderedBefore = SavedAnimation->GetNumRenderedImages();
    // The autosave renders: a save that renders nothing after it is not a save that cannot render.
    if (!TestEqual(TEXT("Images rendered by the autosave"), NumRenderedBefore - NumRenderedBeforeAutosave, 1))
    {
        return false;
    }

    const bool bSavedAgain = Animation.Save();
    TestTrue(TEXT("Save after the autosave"), bSavedAgain);
    const int32 NumRenderedBySave = SavedAnimation->GetNumRenderedImages() - NumRenderedBefore;
    TestEqual(TEXT("Images rendered by the save after the autosave"), NumRenderedBySave, 0);
    CheckImagePixels(*this, SavedAnimation, TEXT("After the autosave"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesCompressedFileTest, "Odyssey.Animation.Frames.Save.FileCompressesImagePixels", Odyssey::AnimationEditorTests::Flags)
/** The file of a saved animation is smaller than the pixels of its image: the pixels are compressed. */
bool FOdysseyAnimationFramesCompressedFileTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    // One empty cell of 1024 x 1024: its image is 4194304 bytes of transparent BGRA8 pixels.
    const FSavedAnimation Animation(MountPoint, [](UPackage* InPackage) -> UOdysseyAnimation*
    {
        UOdysseyAnimation* const LargeAnimation = NewObject<UOdysseyAnimation>(InPackage, NAME_None, RF_Public | RF_Transactional);
        LargeAnimation->Init(1024, 1024, EOdysseyAnimationFormat::BGRA8, 24.0f);
        UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(LargeAnimation);
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
        UOdysseyAnimationLayer* const Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
        UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
        Layer->AddCell(RasterCellClass);
        return LargeAnimation;
    });
    const UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    // The file holds the image: a small file is not the file of an animation without an image.
    const TConstArrayView<FOdysseyAnimationImage> SavedImages = SavedAnimation->GetImages();
    if (!TestEqual(TEXT("Saved image count"), SavedImages.Num(), 1))
    {
        return false;
    }

    const FString& Filename = Animation.GetFilename();
    const int64 FileSize = IFileManager::Get().FileSize(*Filename);
    TestTrue(TEXT("The file is written"), FileSize > 0);
    TestTrue(TEXT("The file is smaller than a quarter of the pixels of its image"), FileSize < 1048576);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesMarkImagesDirtyTest, "Odyssey.Animation.Frames.MarkImagesDirty.RendersEveryImage", Odyssey::AnimationEditorTests::Flags)
/** Asking an unchanged animation to render its images again makes the next save render each of them. */
bool FOdysseyAnimationFramesMarkImagesDirtyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    SavedAnimation->MarkImagesDirty();
    const int32 NumRenderedBefore = SavedAnimation->GetNumRenderedImages();
    const bool bSavedAgain = Animation.Save();
    TestTrue(TEXT("Second save"), bSavedAgain);
    const int32 NumRenderedBySave = SavedAnimation->GetNumRenderedImages() - NumRenderedBefore;
    TestEqual(TEXT("Images rendered by the second save"), NumRenderedBySave, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesUnchangedRenderTest, "Odyssey.Animation.Frames.Save.UnchangedRendersNothing", Odyssey::AnimationEditorTests::Flags)
/** A second save with no change in between renders no image. */
bool FOdysseyAnimationFramesUnchangedRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    const int32 NumRenderedByFirstSave = SavedAnimation->GetNumRenderedImages();
    const bool bSavedAgain = Animation.Save();
    TestTrue(TEXT("Second save"), bSavedAgain);
    const int32 NumRenderedBySecondSave = SavedAnimation->GetNumRenderedImages() - NumRenderedByFirstSave;
    TestEqual(TEXT("Images rendered by the first save"), NumRenderedByFirstSave, 2);
    TestEqual(TEXT("Images rendered by the second save"), NumRenderedBySecondSave, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesDuplicateRenderTest, "Odyssey.Animation.Frames.Duplicate.RendersAtFirstSave", Odyssey::AnimationEditorTests::Flags)
/** The first save of a duplicated animation renders each of its images. */
bool FOdysseyAnimationFramesDuplicateRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save the original"), bSaved))
    {
        return false;
    }

    const FSavedAnimation Duplicate(MountPoint, [SavedAnimation](UPackage* DuplicatePackage) -> UOdysseyAnimation*
    {
        return DuplicateObject<UOdysseyAnimation>(SavedAnimation, DuplicatePackage);
    });
    UOdysseyAnimation* const DuplicateAnimation = Duplicate.Get();
    const bool bDuplicateSaved = Duplicate.Save();
    TestTrue(TEXT("Save the duplicate"), bDuplicateSaved);
    TestEqual(TEXT("Images rendered by the save of the duplicate"), DuplicateAnimation->GetNumRenderedImages(), 2);
    CheckImagePixels(*this, DuplicateAnimation, TEXT("Duplicate"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationFramesMarkImagesDirtyModifiesPackageTest, "Odyssey.Animation.Frames.MarkImagesDirty.DirtiesPackage", Odyssey::AnimationEditorTests::Flags)
/** Asking a saved animation to render its images again leaves its package to save. */
bool FOdysseyAnimationFramesMarkImagesDirtyModifiesPackageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationFramesTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationFramesTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("First save"), bSaved))
    {
        return false;
    }

    const UPackage* const Package = SavedAnimation->GetPackage();
    if (!TestFalse(TEXT("The saved package is not dirty"), Package->IsDirty()))
    {
        return false;
    }

    SavedAnimation->MarkImagesDirty();
    TestTrue(TEXT("The package is dirty after the request"), Package->IsDirty());
    return true;
}
#endif
