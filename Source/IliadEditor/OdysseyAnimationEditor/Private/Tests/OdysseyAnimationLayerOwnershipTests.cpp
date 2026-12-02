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
#include "OdysseyAnimationLayerStackUserData.h"
#include "OdysseyAnimationToolCollectionsUserData.h"
#include "OdysseyAnimationPalettesUserData.h"
#include "OdysseyAnimationEditorData.h"

namespace Odyssey::AnimationLayerOwnershipTests
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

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
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(OutFixture.Animation.Get());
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationRedirectsTest, "Odyssey.Animation.Redirects.CoreRedirects", Odyssey::AnimationLayerOwnershipTests::Flags)

/** The types moved out of the runtime animation module or renamed are redirected, so that assets saved before the move load them. */
// Remove a row with its redirect, when no asset saved before the move can be opened any more.
bool FOdysseyAnimationRedirectsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationLayerOwnershipTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationSoftClassRedirectTest, "Odyssey.Animation.Redirects.SoftClassPath", Odyssey::AnimationLayerOwnershipTests::Flags)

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationPackagingTest, "Odyssey.Animation.Packaging.EditorOnlyModules", Odyssey::AnimationLayerOwnershipTests::Flags)

/** The layer stack, the animation cells and the editor user data of the animations live in editor modules, which are not cooked. */
bool FOdysseyAnimationPackagingTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Layer stack classes are not cooked"), UOdysseyLayerStack::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation cell classes are not cooked"), UOdysseyAnimationCell::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation layer stack user data is not cooked"), UOdysseyAnimationLayerStackUserData::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation palettes user data is not cooked"), UOdysseyAnimationPalettesUserData::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    TestTrue(TEXT("Animation tool collections user data is not cooked"), UOdysseyAnimationToolCollectionsUserData::StaticClass()->GetOutermost()->HasAnyPackageFlags(PKG_EditorOnly));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellOwnersTest, "Odyssey.Animation.Cell.ResolvesOwners", Odyssey::AnimationLayerOwnershipTests::Flags)

/** A cell resolves the layer and the animation it belongs to, whatever its class; a detached cell has no animation. */
bool FOdysseyAnimationCellOwnersTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 2))
    {
        return false;
    }

    TestEqual(TEXT("Raster cell resolves its animation"), Fixture.First->GetAnimation(), Fixture.Animation.Get());
    TestEqual(TEXT("Stagger inherits the merged animation cell API"), Fixture.Second->GetAnimation(), Fixture.Animation.Get());
    TestEqual(TEXT("Cell resolves its animation layer"), Fixture.First->GetLayer(), Fixture.Layer);
    TStrongObjectPtr<UOdysseyAnimationCellImageStagger> Detached(NewObject<UOdysseyAnimationCellImageStagger>(GetTransientPackage()));
    TestNull(TEXT("Detached cell has no animation"), Detached->GetAnimation());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerCellRangesTest, "Odyssey.Animation.Layer.CellRanges", Odyssey::AnimationLayerOwnershipTests::Flags)

/** The cells of a layer follow each other from its cells offset, each for its exposure, and follow the edits of the exposures. */
bool FOdysseyAnimationLayerCellRangesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    if (!MakeTwoLayerAnimation(*this, Fixture, 2))
    {
        return false;
    }

    TestEqual(TEXT("Frame before layer is empty"), Fixture.Layer->GetCellIndexAtFrame(4), INDEX_NONE);
    TestTrue(TEXT("Exposures contribute to layer range"), Fixture.Layer->GetFrameRange() == FInt32Range::Inclusive(5, 9));
    TestTrue(TEXT("Second cell follows first exposure"), Fixture.Second->GetFrameRange() == FInt32Range::Inclusive(7, 9));
    Fixture.First->SetExposure(4);
    TestTrue(TEXT("Exposure edit invalidates cached cell ranges"), Fixture.Second->GetFrameRange() == FInt32Range::Inclusive(9, 11));
    TestNull(TEXT("Frame after layer is empty"), Fixture.Layer->GetCellAtFrame(12));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerBehaviourFramesTest, "Odyssey.Animation.Layer.BehaviourFrames", Odyssey::AnimationLayerOwnershipTests::Flags)

/** The pre and post behaviours of a layer map a frame outside the range of its cells to a frame of this range. */
bool FOdysseyAnimationLayerBehaviourFramesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationLayerOwnershipTests;
    FTwoLayerAnimation Fixture;
    // The cells cover frames 5 to 11.
    if (!MakeTwoLayerAnimation(*this, Fixture, 4))
    {
        return false;
    }

    TestEqual(TEXT("Hold before animation"), Fixture.Layer->GetPreBehaviourFrame(EOdysseyLayerImagePostBehaviour::Hold, 4), 5);
    TestEqual(TEXT("Loop after animation"), Fixture.Layer->GetPostBehaviourFrame(EOdysseyLayerImagePostBehaviour::Loop, 12), 5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerCopyCellTest, "Odyssey.Animation.Layer.CopyCellToLayer", Odyssey::AnimationLayerOwnershipTests::Flags)

/** Copying a cell to another layer gives that layer a cell of the same exposure. */
bool FOdysseyAnimationLayerCopyCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationLayerOwnershipTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerLockTest, "Odyssey.Animation.Layer.LockedRejectsCells", Odyssey::AnimationLayerOwnershipTests::Flags)

/** A locked layer rejects the creation of cells. */
bool FOdysseyAnimationLayerLockTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationLayerOwnershipTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerRemoveCellTest, "Odyssey.Animation.Layer.RemoveCell", Odyssey::AnimationLayerOwnershipTests::Flags)

/** Removing the last cell of a layer leaves it without cells, and with an empty frame range. */
bool FOdysseyAnimationLayerRemoveCellTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationLayerOwnershipTests;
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
