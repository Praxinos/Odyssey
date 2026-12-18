// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UObject/CoreRedirects.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLighttable.h"
#include "OdysseyAnimationCellImageStagger.h"
#include "OdysseyAnimationToolCollectionsUserData.h"
#include "OdysseyAnimationPalettesUserData.h"
#include "OdysseyAnimationEditorData.h"

#include "Tests/OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationEditorCoreLayerOwnershipTests
{
/** An animation of two raster layers: Layer holds a raster cell then a stagger cell, Destination holds no cell. */
struct FTwoLayerAnimation
{
    /** The animation, kept alive for the test. */
    TStrongObjectPtr<UOdysseyAnimation> Animation;
    /** The layer holding the two cells. */
    UOdysseyAnimationLayer* Layer = nullptr;
    /** The layer holding no cell, to copy or add cells to. */
    UOdysseyAnimationLayer* Destination = nullptr;
    /** The raster cell, first cell of Layer. */
    UOdysseyAnimationCell* First = nullptr;
    /** The stagger cell, second cell of Layer. */
    UOdysseyAnimationCell* Second = nullptr;
};

/**
 * Creates the animation, offsets the cells of Layer by 5 frames and exposes them for FirstExposure and 3 frames.
 * Reports an error and returns false when a cell cannot be created.
 */
bool MakeTwoLayerAnimation(FAutomationTestBase& Test, FTwoLayerAnimation& OutFixture, int32 FirstExposure)
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(TransientPackage);
    OutFixture.Animation.Reset(NewAnimation);
    OutFixture.Animation->Init(16, 16, EOdysseyAnimationFormat::BGRA8, 24.f);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(OutFixture.Animation.Get());
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
    OutFixture.Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    UOdysseyLayer* const AddedDestination = LayerStack->AddLayer(RasterLayerClass);
    OutFixture.Destination = CastChecked<UOdysseyAnimationLayer>(AddedDestination);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    OutFixture.First = OutFixture.Layer->AddCell(RasterCellClass);
    UClass* const StaggerCellClass = UOdysseyAnimationCellImageStagger::StaticClass();
    OutFixture.Second = OutFixture.Layer->AddCell(StaggerCellClass);
    const bool bFirst = Test.TestNotNull(TEXT("Raster cell"), OutFixture.First);
    const bool bSecond = Test.TestNotNull(TEXT("Stagger cell"), OutFixture.Second);
    if (!bFirst || !bSecond)
    {
        return false;
    }

    OutFixture.Layer->SetCellsOffset(5);
    OutFixture.First->SetExposure(FirstExposure);
    OutFixture.Second->SetExposure(3);
    return true;
}

/** A type moved to another module or renamed, which assets saved before the move reference by its former path. */
struct FRedirectCase
{
    /** The kind of the type: class, struct or enum. */
    ECoreRedirectFlags Flags;
    /** The former path of the type. */
    const TCHAR* OldPath;
    /** The type, whose path the former path must be redirected to. */
    const UField* NewType;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRedirectsTest, "Odyssey.Animation.Redirects.CoreRedirects", Odyssey::AnimationEditorTests::Flags)

/** The types moved out of the runtime animation module or renamed are redirected, so that assets saved before the move load them. */
// Remove a row with its redirect, when no asset saved before the move can be opened any more.
bool FOdysseyAnimationRedirectsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    const FRedirectCase Cases[] = {
        { ECoreRedirectFlags::Type_Class, TEXT("/Script/OdysseyAnimation.OdysseyAnimationLayerStack"), UOdysseyAnimationLayerStack::StaticClass() },
        { ECoreRedirectFlags::Type_Class, TEXT("/Script/OdysseyAnimation.OdysseyAnimationCellImageRaster"), UOdysseyAnimationCellImageRaster::StaticClass() },
        { ECoreRedirectFlags::Type_Struct, TEXT("/Script/OdysseyAnimation.OdysseyLighttable"), FOdysseyLighttable::StaticStruct() },
        { ECoreRedirectFlags::Type_Enum, TEXT("/Script/OdysseyAnimation.EOdysseyLayerImagePostBehaviour"), StaticEnum<EOdysseyLayerImagePostBehaviour>() },
        { ECoreRedirectFlags::Type_Class, TEXT("/Script/OdysseyLayerStack.OdysseyLayerCell"), UOdysseyAnimationCell::StaticClass() },
        { ECoreRedirectFlags::Type_Class, TEXT("/Script/OdysseyAnimation.OdysseyLayerCell"), UOdysseyAnimationCell::StaticClass() },
        { ECoreRedirectFlags::Type_Class, TEXT("/Script/OdysseyAnimation.OdysseyLayerCellImageStagger"), UOdysseyAnimationCellImageStagger::StaticClass() },
        { ECoreRedirectFlags::Type_Struct, TEXT("/Script/OdysseyAnimation.OdysseyLayerCellOutOfPegs"), FOdysseyAnimationCellOutOfPegs::StaticStruct() },
        { ECoreRedirectFlags::Type_Enum, TEXT("/Script/OdysseyAnimation.EOdysseyLayerCellImageStaggerBehaviour"), StaticEnum<EOdysseyAnimationCellImageStaggerBehaviour>() },
    };
    for (const FRedirectCase& Case : Cases)
    {
        const FString NewPath = Case.NewType->GetPathName();
        const FCoreRedirectObjectName OldName(Case.OldPath);
        const FCoreRedirectObjectName RedirectedName = FCoreRedirects::GetRedirectedName(Case.Flags, OldName);
        TestEqual(FString::Printf(TEXT("%s is redirected"), Case.OldPath), RedirectedName.ToString(), NewPath);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationSoftClassRedirectTest, "Odyssey.Animation.Redirects.SoftClassPath", Odyssey::AnimationEditorTests::Flags)

/** A serialized class path of the stagger cell, from before it moved out of the layer stack module, loads the moved class. */
// Remove with the redirect of /Script/OdysseyLayerStack.OdysseyLayerCellImageStagger.
bool FOdysseyAnimationSoftClassRedirectTest::RunTest(const FString& Parameters)
{
    FSoftClassPath LegacyStaggerPath(TEXT("/Script/OdysseyLayerStack.OdysseyLayerCellImageStagger"));
    LegacyStaggerPath.FixupCoreRedirects();
    UClass* const LoadedClass = LegacyStaggerPath.TryLoadClass<UOdysseyAnimationCell>();
    UClass* const StaggerClass = UOdysseyAnimationCellImageStagger::StaticClass();
    TestTrue(TEXT("Serialized Stagger class path loads the moved class"), LoadedClass == StaggerClass);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPackagingTest, "Odyssey.Animation.Packaging.EditorOnlyModules", Odyssey::AnimationEditorTests::Flags)

/** The layer stack that is the source of an animation, its cells and its editor user data live in editor modules, which are not cooked. */
bool FOdysseyAnimationPackagingTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Layer stack classes are not cooked"), UOdysseyLayerStack::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation cell classes are not cooked"), UOdysseyAnimationCell::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation layer stack is not cooked"), UOdysseyAnimationLayerStack::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation palettes user data is not cooked"), UOdysseyAnimationPalettesUserData::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation tool collections user data is not cooked"), UOdysseyAnimationToolCollectionsUserData::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellOwnersTest, "Odyssey.Animation.Cell.ResolvesOwners", Odyssey::AnimationEditorTests::Flags)

/** A cell resolves the layer and the animation it belongs to. */
bool FOdysseyAnimationCellOwnersTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 2))
    {
        return false;
    }

    TestEqual(TEXT("Raster cell resolves its animation"), Fixture.First->GetAnimation(), Fixture.Animation.Get());
    TestEqual(TEXT("Cell resolves its animation layer"), Fixture.First->GetLayer(), Fixture.Layer);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationDetachedCellTest, "Odyssey.Animation.Cell.DetachedCellHasNoAnimation", Odyssey::AnimationEditorTests::Flags)

/** A cell that belongs to no layer has no animation. */
bool FOdysseyAnimationDetachedCellTest::RunTest(const FString& Parameters)
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimationCellImageStagger* const NewCell = NewObject<UOdysseyAnimationCellImageStagger>(TransientPackage);
    const TStrongObjectPtr<UOdysseyAnimationCellImageStagger> Detached(NewCell);

    const UOdysseyAnimation* const Animation = Detached->GetAnimation();

    TestNull(TEXT("Detached cell has no animation"), Animation);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerNoCellOutsideTest, "Odyssey.Animation.Layer.FrameOutsideCellsFindsNoCell", Odyssey::AnimationEditorTests::Flags)

/** A layer finds no cell at a frame before its cells offset, nor at a frame after its last cell. */
bool FOdysseyAnimationLayerNoCellOutsideTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    // The cells cover frames 5 to 9: an offset of 5, then exposures of 2 and 3 frames.
    if (!MakeTwoLayerAnimation(*this, Fixture, 2))
    {
        return false;
    }

    const int32 IndexBefore = Fixture.Layer->GetCellIndexAtFrame(4);
    const UOdysseyAnimationCell* const CellAfter = Fixture.Layer->GetCellAtFrame(10);

    TestEqual(TEXT("Frame before layer is empty"), IndexBefore, INDEX_NONE);
    TestNull(TEXT("Frame after layer is empty"), CellAfter);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerCellRangesTest, "Odyssey.Animation.Layer.CellRangesFollowOffsetThenExposures", Odyssey::AnimationEditorTests::Flags)

/** The cells of a layer follow each other from its cells offset, each for its exposure. */
bool FOdysseyAnimationLayerCellRangesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 2))
    {
        return false;
    }

    const FInt32Range LayerRange = Fixture.Layer->GetFrameRange();
    const FInt32Range SecondRange = Fixture.Second->GetFrameRange();

    // An offset of 5: the first cell, exposed 2 frames, covers 5 and 6; the second, exposed 3 frames, covers 7 to 9.
    TestTrue(TEXT("Exposures contribute to layer range"), LayerRange == FInt32Range::Inclusive(5, 9));
    TestTrue(TEXT("Second cell follows first exposure"), SecondRange == FInt32Range::Inclusive(7, 9));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerExposureEditTest, "Odyssey.Animation.Layer.ExposureEditMovesFollowingCells", Odyssey::AnimationEditorTests::Flags)

/** Changing the exposure of a cell moves the cells that follow it, though the layer already gave their ranges. */
bool FOdysseyAnimationLayerExposureEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 2))
    {
        return false;
    }

    // The layer keeps the ranges of its cells once asked for them: without this read, the edit would have nothing to invalidate.
    const FInt32Range RangeBefore = Fixture.Second->GetFrameRange();
    if (!TestTrue(TEXT("Second cell covers frames 7 to 9 before the edit"), RangeBefore == FInt32Range::Inclusive(7, 9)))
    {
        return false;
    }

    Fixture.First->SetExposure(4);

    // An offset of 5 and a first cell now exposed 4 frames, 5 to 8: the second cell, exposed 3 frames, covers 9 to 11.
    const FInt32Range RangeAfter = Fixture.Second->GetFrameRange();
    TestTrue(TEXT("Exposure edit invalidates cached cell ranges"), RangeAfter == FInt32Range::Inclusive(9, 11));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPreBehaviourFrameHoldTest, "Odyssey.Animation.Layer.PreBehaviourFrame.HoldGivesFirstFrame", Odyssey::AnimationEditorTests::Flags)

/** The Hold pre behaviour of a layer maps a frame before its cells to the first frame of its cells. */
bool FOdysseyAnimationLayerPreBehaviourFrameHoldTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    // The cells cover frames 5 to 11.
    if (!MakeTwoLayerAnimation(*this, Fixture, 4))
    {
        return false;
    }

    const int32 Frame = Fixture.Layer->GetPreBehaviourFrame(EOdysseyLayerImagePostBehaviour::Hold, 4);

    TestEqual(TEXT("Hold before animation"), Frame, 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourFrameLoopTest, "Odyssey.Animation.Layer.PostBehaviourFrame.LoopGivesFirstFrame", Odyssey::AnimationEditorTests::Flags)

/** The Loop post behaviour of a layer maps the frame that follows its cells to the first frame of its cells. */
bool FOdysseyAnimationLayerPostBehaviourFrameLoopTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    // The cells cover frames 5 to 11.
    if (!MakeTwoLayerAnimation(*this, Fixture, 4))
    {
        return false;
    }

    // Frame 12 is the first one after the cells: the loop starts again at their first frame.
    const int32 Frame = Fixture.Layer->GetPostBehaviourFrame(EOdysseyLayerImagePostBehaviour::Loop, 12);

    TestEqual(TEXT("Loop after animation"), Frame, 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerCopyCellTest, "Odyssey.Animation.Layer.CopyCellToLayer", Odyssey::AnimationEditorTests::Flags)

/** Copying a cell to another layer gives that layer a cell of the same exposure. */
bool FOdysseyAnimationLayerCopyCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 4))
    {
        return false;
    }

    UOdysseyAnimationCell* Copy = Fixture.Layer->CopyCellToLayer(Fixture.First, Fixture.Destination);
    if (!TestNotNull(TEXT("Copy to another animation layer"), Copy))
    {
        return false;
    }

    TestEqual(TEXT("Copied cell belongs to destination"), Copy->GetLayer(), Fixture.Destination);
    TestEqual(TEXT("Copied exposure is preserved"), Copy->GetExposure(), 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerLockTest, "Odyssey.Animation.Layer.LockedRejectsCells", Odyssey::AnimationEditorTests::Flags)

/** A locked layer rejects the creation of cells. */
bool FOdysseyAnimationLayerLockTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 2))
    {
        return false;
    }

    Fixture.Destination->SetIsLocked(true);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const Added = Fixture.Destination->AddCell(RasterCellClass);
    TestNull(TEXT("Locked layer rejects cell creation"), Added);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerRemoveCellTest, "Odyssey.Animation.Layer.RemoveCell", Odyssey::AnimationEditorTests::Flags)

/** Removing the last cell of a layer leaves it without cells, and with an empty frame range. */
bool FOdysseyAnimationLayerRemoveCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 4))
    {
        return false;
    }
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* Added = Fixture.Destination->AddCell(RasterCellClass);
    if (!TestNotNull(TEXT("Add a cell to the destination"), Added))
    {
        return false;
    }

    Fixture.Destination->RemoveCell(Added);
    TestTrue(TEXT("Removal updates destination cells"), Fixture.Destination->GetCells().IsEmpty());
    TestTrue(TEXT("Empty destination has an empty frame range"), Fixture.Destination->GetFrameRange().IsEmpty());
    return true;
}
#endif
