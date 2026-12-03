// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Algo/AllOf.h"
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
#include "OdysseyAnimationBakedFrame.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationIncrementalBakeTests
{
using namespace Odyssey::AnimationEditorTests;

/** A seed no cell of MakeAnimation() is filled with. */
inline constexpr uint8 EditSeed = 113;

/** An animation of MakeAnimation() in a package of its own, which the test saves to a file deleted afterwards. */
class FSavedAnimation
{
public:
    /** Creates the animation in a new package of a test content root. */
    explicit FSavedAnimation(const FScopedTestMountPoint& MountPoint)
        : Id(FGuid::NewGuid().ToString(EGuidFormats::Digits))
        , Filename(MountPoint.Directory / (Id + TEXT(".uasset")))
        , Package(CreatePackage(*(MountPoint.Mount + Id)))
        , Animation(MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8))
    {
        IFileManager::Get().MakeDirectory(*MountPoint.Directory, true);
    }

    /** Deletes the saved file. */
    ~FSavedAnimation()
    {
        IFileManager::Get().Delete(*Filename);
    }

    FSavedAnimation(const FSavedAnimation&) = delete;
    FSavedAnimation& operator=(const FSavedAnimation&) = delete;

    /** Returns the animation. */
    UOdysseyAnimation* Get() const
    {
        return Animation.Get();
    }

    /** Saves the package, which bakes the animation; false when the save fails. */
    bool Save() const
    {
        const FSavePackageArgs Args = MakeTestSaveArgs();
        return UPackage::SavePackage(Package, Animation.Get(), *Filename, Args);
    }

private:
    /** The name of the package. */
    const FString Id;

    /** The file the package is saved to. */
    const FString Filename;

    /** The package of the animation, kept alive by the animation. */
    UPackage* const Package;

    /** The animation under test, kept alive for the lifetime of this object. */
    const TStrongObjectPtr<UOdysseyAnimation> Animation;
};

/** How a save is expected to bake the image of a frame. */
enum class EExpectedImage : uint8
{
    /** The image of the previous save is reused. */
    Reused,
    /** The image is rendered again. */
    Rendered
};

/** Returns the address of the pixels of each baked frame of an animation: a frame reusing an image shares its pixels. */
TArray<const void*> PixelAddresses(const TNotNull<const UOdysseyAnimation*> Animation)
{
    TArray<const void*> Addresses;
    const TConstArrayView<FOdysseyAnimationBakedFrame> BakedFrames = Animation->GetBakedFrames();
    Addresses.Reserve(BakedFrames.Num());
    for (const FOdysseyAnimationBakedFrame& BakedFrame : BakedFrames)
    {
        const FSharedBuffer Pixels = BakedFrame.GetPixels();
        Addresses.Add(Pixels.GetData());
    }
    return Addresses;
}

/** Saves an animation and checks how each of its two baked frames got its image. */
void SaveAndCheckReuse(FAutomationTestBase& Test, const FSavedAnimation& Animation, const TCHAR* What, const EExpectedImage First, const EExpectedImage Second)
{
    const TArray<const void*> Before = PixelAddresses(Animation.Get());
    const bool bSaved = Animation.Save();
    if (!Test.TestTrue(FString(What) + TEXT(": save"), bSaved))
    {
        return;
    }

    const TArray<const void*> After = PixelAddresses(Animation.Get());
    const int32 AfterCount = After.Num();
    const int32 BeforeCount = Before.Num();
    if (!Test.TestEqual(FString(What) + TEXT(": baked frame count"), AfterCount, 2) || !Test.TestEqual(FString(What) + TEXT(": previous baked frame count"), BeforeCount, 2))
    {
        return;
    }

    Test.TestEqual(FString(What) + TEXT(": the first frame keeps or renders its image as expected"), After[0] == Before[0], First == EExpectedImage::Reused);
    Test.TestEqual(FString(What) + TEXT(": the second frame keeps or renders its image as expected"), After[1] == Before[1], Second == EExpectedImage::Reused);
}

/** Checks that the baked frames of an animation hold what its frames render. */
void CheckBakedPixels(FAutomationTestBase& Test, const TNotNull<UOdysseyAnimation*> Animation, const TCHAR* What)
{
    const TConstArrayView<FOdysseyAnimationBakedFrame> BakedFrames = Animation->GetBakedFrames();
    const FInt32Range FrameRange = Animation->GetFrameRange();
    int32 Frame = FrameRange.GetLowerBoundValue();
    for (int32 Index = 0; Index < BakedFrames.Num(); ++Index)
    {
        const TArray<FLinearColor> Expected = Render(Animation, Frame, EOdysseyRenderingType::Render);
        const TArray<FLinearColor> Baked = DecodedPixels(BakedFrames[Index]);
        const FString Label = FString::Printf(TEXT("%s: baked frame %d"), What, Index);
        ComparePixels(Test, Label, Expected, Baked, 0.01f);
        Frame += BakedFrames[Index].GetExposure();
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeUnchangedTest, "Odyssey.Animation.IncrementalBake.Unchanged", Odyssey::AnimationEditorTests::Flags)
/** A second save with no change in between reuses every image of the first. */
bool FOdysseyAnimationIncrementalBakeUnchangedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    if (!TestTrue(TEXT("First save"), Animation.Save()))
    {
        return false;
    }

    SaveAndCheckReuse(*this, Animation, TEXT("Unchanged"), EExpectedImage::Reused, EExpectedImage::Reused);
    CheckBakedPixels(*this, Animation.Get(), TEXT("Unchanged"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeEditedCellTest, "Odyssey.Animation.IncrementalBake.EditedCell", Odyssey::AnimationEditorTests::Flags)
/** Painting a cell renders the frames showing it again, and only those. */
bool FOdysseyAnimationIncrementalBakeEditedCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    if (!TestTrue(TEXT("First save"), Animation.Save()))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(Animation.Get(), 0);
    Fill(EditedCell, EditSeed);
    SaveAndCheckReuse(*this, Animation, TEXT("Edited cell"), EExpectedImage::Rendered, EExpectedImage::Reused);
    CheckBakedPixels(*this, Animation.Get(), TEXT("Edited cell"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeAnnouncedChangeTest, "Odyssey.Animation.IncrementalBake.AnnouncedChange", Odyssey::AnimationEditorTests::Flags)
/** A change announced after a save gives its node a new revision: the frames showing the node render again at the next save. */
bool FOdysseyAnimationIncrementalBakeAnnouncedChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    if (!TestTrue(TEXT("First save"), Animation.Save()))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(Animation.Get(), 1);
    EditedCell->RenderingChanged();
    SaveAndCheckReuse(*this, Animation, TEXT("Announced change"), EExpectedImage::Reused, EExpectedImage::Rendered);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeAnimationChangeTest, "Odyssey.Animation.IncrementalBake.AnimationChange", Odyssey::AnimationEditorTests::Flags)
/** A change of the animation itself, which every frame shows, renders every frame again. */
bool FOdysseyAnimationIncrementalBakeAnimationChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    if (!TestTrue(TEXT("First save"), Animation.Save()))
    {
        return false;
    }

    const bool bLinearCompositing = Animation.Get()->UsesLinearCompositing();
    Animation.Get()->SetLinearCompositing(!bLinearCompositing);
    SaveAndCheckReuse(*this, Animation, TEXT("Animation change"), EExpectedImage::Rendered, EExpectedImage::Rendered);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeInactiveLayerTest, "Odyssey.Animation.IncrementalBake.InactiveLayer", Odyssey::AnimationEditorTests::Flags)
/** A layer painted while inactive renders its frames again once active, although their ids are those of the previous save. */
bool FOdysseyAnimationIncrementalBakeInactiveLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation.Get());
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const AddedCell = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* LayerCell = CastChecked<UOdysseyAnimationCellImageRaster>(AddedCell);
    LayerCell->SetExposure(5);
    if (!TestTrue(TEXT("First save"), Animation.Save()))
    {
        return false;
    }

    Layer->SetIsActivated(false);
    Fill(LayerCell, EditSeed);
    Layer->SetIsActivated(true);
    SaveAndCheckReuse(*this, Animation, TEXT("Inactive layer"), EExpectedImage::Rendered, EExpectedImage::Rendered);
    CheckBakedPixels(*this, Animation.Get(), TEXT("Inactive layer"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeUndoTest, "Odyssey.Animation.IncrementalBake.Undo", Odyssey::AnimationEditorTests::Flags)
/** Undoing the edit of a cell after a save renders the frames showing it again, with the pixels from before the edit. */
bool FOdysseyAnimationIncrementalBakeUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    FScopedTestTransactionBuffer TransactionBuffer;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    // Clear() opens its own transaction.
    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(Animation.Get(), 0);
    EditedCell->Clear();
    if (!TestTrue(TEXT("First save"), Animation.Save()))
    {
        return false;
    }

    if (!TestTrue(TEXT("Undo the clear"), GEditor->UndoTransaction()))
    {
        return false;
    }

    SaveAndCheckReuse(*this, Animation, TEXT("Undo"), EExpectedImage::Rendered, EExpectedImage::Reused);
    CheckBakedPixels(*this, Animation.Get(), TEXT("Undo"));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeOtherAnimationTest, "Odyssey.Animation.IncrementalBake.OtherAnimation", Odyssey::AnimationEditorTests::Flags)
/** Painting another animation keeps every image of an animation. */
bool FOdysseyAnimationIncrementalBakeOtherAnimationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewOther = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    const TStrongObjectPtr<UOdysseyAnimation> Other(NewOther);
    if (!TestTrue(TEXT("First save"), Animation.Save()))
    {
        return false;
    }

    UOdysseyAnimationCellImageRaster* const EditedCell = Cell(Other.Get(), 0);
    Fill(EditedCell, EditSeed);
    SaveAndCheckReuse(*this, Animation, TEXT("Other animation"), EExpectedImage::Reused, EExpectedImage::Reused);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationIncrementalBakeLoadedFrameTest, "Odyssey.Animation.IncrementalBake.LoadedFrame", Odyssey::AnimationEditorTests::Flags)
/** A baked frame loaded from disk keeps the ids of its composition at revision 0, which no live node has: it is never reused. */
bool FOdysseyAnimationIncrementalBakeLoadedFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationIncrementalBakeTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationIncrementalBakeTest/"));
    const FSavedAnimation Animation(MountPoint);
    if (!TestTrue(TEXT("Save"), Animation.Save()))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationBakedFrame> SavedFrames = Animation.Get()->GetBakedFrames();
    if (!TestEqual(TEXT("Saved baked frame count"), SavedFrames.Num(), 2))
    {
        return false;
    }
    const TConstArrayView<FOdysseyRenderingCompositionEntry> SavedComposition = SavedFrames[0].GetRenderingComposition();
    const TArray<FGuid> SavedIds = UE::OdysseyRendering::GetRenderingIds(SavedComposition);

    UPackage* const Package = Animation.Get()->GetPackage();
    const FString PackageName = Package->GetName();
    const FString AssetName = Animation.Get()->GetName();
    Package->Rename(*(PackageName + TEXT("_Original")), nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
    UPackage* const LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
    if (!TestNotNull(TEXT("Reload the animation package"), LoadedPackage))
    {
        return false;
    }

    ON_SCOPE_EXIT
    {
        ResetLoaders(LoadedPackage);
    };

    const UOdysseyAnimation* const Loaded = FindObject<UOdysseyAnimation>(LoadedPackage, *AssetName);
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    const TConstArrayView<FOdysseyAnimationBakedFrame> LoadedFrames = Loaded->GetBakedFrames();
    if (!TestEqual(TEXT("Loaded baked frame count"), LoadedFrames.Num(), 2))
    {
        return false;
    }

    const TConstArrayView<FOdysseyRenderingCompositionEntry> LoadedComposition = LoadedFrames[0].GetRenderingComposition();
    TestFalse(TEXT("The saved composition is not empty"), SavedIds.IsEmpty());
    const TArray<FGuid> LoadedIds = UE::OdysseyRendering::GetRenderingIds(LoadedComposition);
    TestTrue(TEXT("The loaded composition has the saved ids"), LoadedIds == SavedIds);
    const bool bUnrevised = Algo::AllOf(LoadedComposition, [](const FOdysseyRenderingCompositionEntry& Entry) -> bool
    {
        return Entry.Revision == 0;
    });
    TestTrue(TEXT("Every loaded revision is 0"), bUnrevised);
    return true;
}
#endif
