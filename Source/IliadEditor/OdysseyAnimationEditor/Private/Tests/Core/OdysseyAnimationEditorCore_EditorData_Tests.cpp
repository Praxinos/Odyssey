// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/AssetUserData.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationPalettesUserData.h"
#include "OdysseyAnimationSource.h"
#include "OdysseyAnimationToolCollectionsUserData.h"
#include "OdysseyLayer.h"
#include "OdysseyPalette.h"
#include "OdysseyRenderingCompositionEntry.h"
#include "OdysseyRenderingType.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationEditorCoreEditorDataTests
{
    using namespace Odyssey::AnimationEditorTests;

    /** Writes a value in a legacy property of the animation, as loading an asset saved before the editor data existed would (UHT strips the _DEPRECATED suffix from property names) */
    template<typename T>
    bool SetLegacyProperty(FAutomationTestBase& Test, UOdysseyAnimation* Animation, const TCHAR* PropertyName, const T& Value)
    {
        FProperty* Property = FindFProperty<FProperty>(UOdysseyAnimation::StaticClass(), PropertyName);
        if (!Test.TestNotNull(FString::Printf(TEXT("Legacy property %s exists"), PropertyName), Property))
            return false;

        *Property->ContainerPtrToValuePtr<T>(Animation) = Value;
        return true;
    }

    /** Returns the rendering ids of the nodes the animation renders its frame 0 from, in order. */
    TArray<FGuid> GetRenderedIds(const TNotNull<const UOdysseyAnimation*> Animation)
    {
        const TArray<FOdysseyRenderingCompositionEntry> Composition = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
        return UE::OdysseyRendering::GetRenderingIds(Composition);
    }

    /**
     * Gives an animation without source a layer stack of one raster layer the way an asset saved before the animation had a source holds it:
     * in its legacy property, not as its source. Returns null, with an error added to the test, when the legacy property does not exist.
     */
    UOdysseyAnimationLayerStack* MakeLegacyLayerStack(FAutomationTestBase& Test, TNotNull<UOdysseyAnimation*> Animation)
    {
        UOdysseyAnimation* const Owner = Animation;
        UOdysseyAnimationLayerStack* LegacyLayerStack = NewObject<UOdysseyAnimationLayerStack>(Owner, TEXT("LayerStack"), RF_Public | RF_Transactional);
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        LegacyLayerStack->AddLayer(RasterLayerClass);
        if (!SetLegacyProperty<TObjectPtr<UObject>>(Test, Owner, TEXT("mLayerStack"), LegacyLayerStack))
        {
            return nullptr;
        }
        return LegacyLayerStack;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLegacyLayerStackSourceTest, "Odyssey.Animation.EditorData.Legacy.LayerStackBecomesSource",
    Odyssey::AnimationEditorTests::Flags)

/** Loads an animation holding its layer stack the legacy way: the layer stack becomes the source of the animation. */
// Remove with the loading of animations saved before the animation had a source.
bool FOdysseyAnimationEditorDataLegacyLayerStackSourceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimationLayerStack* LegacyLayerStack = MakeLegacyLayerStack(*this, Animation.Get());
    if (!LegacyLayerStack)
    {
        return false;
    }

    TestNull(TEXT("Legacy animation has no source yet"), Animation->GetSource());

    // Without legacy palettes nor tool collections, loading asks no other module for a migration
    Animation->PostLoad();
    TestTrue(TEXT("The legacy layer stack becomes the source of the animation"), Animation->GetSource() == LegacyLayerStack);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLegacyLayerStackRenderTest, "Odyssey.Animation.EditorData.Legacy.LoadedAnimationRendersThroughLayerStack",
    Odyssey::AnimationEditorTests::Flags)

/** Loads an animation holding its layer stack the legacy way: the animation, which rendered only itself, renders itself, then its layer stack and the layer of it. */
// Remove with the loading of animations saved before the animation had a source.
bool FOdysseyAnimationEditorDataLegacyLayerStackRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationPtr = Animation.Get();
    UOdysseyAnimationLayerStack* LegacyLayerStack = MakeLegacyLayerStack(*this, AnimationPtr);
    if (!LegacyLayerStack)
    {
        return false;
    }

    // Without source nor cooked image, an animation is the only node of its composition
    const FGuid AnimationId = Animation->GetRenderingId();
    const TArray<FGuid> OnlyAnimationId = { AnimationId };
    const TArray<FGuid> IdsWithoutSource = GetRenderedIds(AnimationPtr);
    TestTrue(TEXT("Without a source, the animation only renders its own id"), IdsWithoutSource == OnlyAnimationId);

    Animation->PostLoad();

    // MakeLegacyLayerStack() gives the layer stack one raster layer.
    const TArray<UOdysseyLayer*>& LegacyRootLayers = LegacyLayerStack->GetRootLayers();
    if (LegacyRootLayers.Num() != 1)
    {
        AddError(TEXT("The loaded legacy layer stack does not hold its one layer"));
        return false;
    }

    // An animation lists itself, then the nodes of its source; a layer stack lists itself first, then its activated layers,
    // and a layer lists itself even without cell: the animation is at index 0, the layer stack at index 1, and the layer is listed.
    const TArray<FGuid> IdsWithSource = GetRenderedIds(AnimationPtr);
    const FGuid LegacyLayerStackId = LegacyLayerStack->GetRenderingId();
    const FGuid LegacyLayerId = LegacyRootLayers[0]->GetRenderingId();
    const int32 AnimationIndex = IdsWithSource.IndexOfByKey(AnimationId);
    const int32 LegacyLayerStackIndex = IdsWithSource.IndexOfByKey(LegacyLayerStackId);
    const bool bRendersLegacyLayer = IdsWithSource.Contains(LegacyLayerId);
    TestEqual(TEXT("The animation lists itself before the migrated layer stack"), AnimationIndex, 0);
    TestEqual(TEXT("Animation renders through the migrated layer stack"), LegacyLayerStackIndex, 1);
    TestTrue(TEXT("The layer of the migrated layer stack is rendered"), bRendersLegacyLayer);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLegacySecondLoadTest, "Odyssey.Animation.EditorData.Legacy.SecondLoadKeepsSource",
    Odyssey::AnimationEditorTests::Flags)

/** Loads twice an animation that held its layer stack the legacy way: the second load keeps the layer stack as the source. */
// Remove with the loading of animations saved before the animation had a source.
bool FOdysseyAnimationEditorDataLegacySecondLoadTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimationLayerStack* LegacyLayerStack = MakeLegacyLayerStack(*this, Animation.Get());
    if (!LegacyLayerStack)
    {
        return false;
    }

    Animation->PostLoad();
    if (Animation->GetSource() != LegacyLayerStack)
    {
        AddError(TEXT("The first load did not make the legacy layer stack the source of the animation"));
        return false;
    }

    Animation->PostLoad();
    TestTrue(TEXT("Loading again keeps the source"), Animation->GetSource() == LegacyLayerStack);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLegacyLoadPalettesTest, "Odyssey.Animation.EditorData.Legacy.LoadCreatesPalettesUserData",
    Odyssey::AnimationEditorTests::Flags)

/** Loads an animation holding a palette set the legacy way: the load asks the OdysseyTiledImageMigration module, which creates the palettes user data. */
// Remove with the loading of animations saved before their palettes moved to asset user data.
bool FOdysseyAnimationEditorDataLegacyLoadPalettesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationPtr = Animation.Get();
    UOdysseyPaletteSet* LegacyPaletteSet = NewObject<UOdysseyPaletteSet>(AnimationPtr);
    if (!SetLegacyProperty<TArray<UOdysseyPaletteSet*>>(*this, AnimationPtr, TEXT("Palettes"), { LegacyPaletteSet }))
    {
        return false;
    }

    const UOdysseyAnimationPalettesUserData* const PalettesDataBeforeLoad = Animation->GetAssetUserData<UOdysseyAnimationPalettesUserData>();
    if (PalettesDataBeforeLoad)
    {
        AddError(TEXT("The animation has a palettes user data before it is loaded"));
        return false;
    }

    // PostLoad() broadcasts UOdysseyAnimation::OnLegacyEditorDataLoaded(), which FOdysseyLegacyAnimationLoadHandler
    // of the OdysseyTiledImageMigration module answers: nothing here asks for the user data.
    Animation->PostLoad();
    const UOdysseyAnimationPalettesUserData* const PalettesData = Animation->GetAssetUserData<UOdysseyAnimationPalettesUserData>();
    TestNotNull(TEXT("Loading creates the palettes user data"), PalettesData);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLegacyLoadToolCollectionsTest, "Odyssey.Animation.EditorData.Legacy.LoadCreatesToolCollectionsUserData",
    Odyssey::AnimationEditorTests::Flags)

/** Loads an animation holding a tool collection the legacy way: the load asks the OdysseyTiledImageMigration module, which creates the tool collections user data. */
// Remove with the loading of animations saved before their tool collections moved to asset user data.
bool FOdysseyAnimationEditorDataLegacyLoadToolCollectionsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationPtr = Animation.Get();
    const FSoftObjectPath LegacyToolCollection(TEXT("/Odyssey/Tools/LegacyToolCollection.LegacyToolCollection"));
    if (!SetLegacyProperty<TArray<FSoftObjectPath>>(*this, AnimationPtr, TEXT("ToolCollections"), { LegacyToolCollection }))
    {
        return false;
    }

    const UOdysseyAnimationToolCollectionsUserData* const ToolCollectionsDataBeforeLoad = Animation->GetAssetUserData<UOdysseyAnimationToolCollectionsUserData>();
    if (ToolCollectionsDataBeforeLoad)
    {
        AddError(TEXT("The animation has a tool collections user data before it is loaded"));
        return false;
    }

    // PostLoad() broadcasts UOdysseyAnimation::OnLegacyEditorDataLoaded(), which FOdysseyLegacyAnimationLoadHandler
    // of the OdysseyTiledImageMigration module answers: nothing here asks for the user data.
    Animation->PostLoad();
    const UOdysseyAnimationToolCollectionsUserData* const ToolCollectionsData = Animation->GetAssetUserData<UOdysseyAnimationToolCollectionsUserData>();
    TestNotNull(TEXT("Loading creates the tool collections user data"), ToolCollectionsData);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLegacyPalettesTest, "Odyssey.Animation.EditorData.Legacy.PalettesMoveToUserData",
    Odyssey::AnimationEditorTests::Flags)

/** Asks for the palettes user data of an animation holding a palette set the legacy way: the palette set moves, once, to the user data. */
// Remove with the loading of animations saved before their palettes moved to asset user data.
bool FOdysseyAnimationEditorDataLegacyPalettesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationPtr = Animation.Get();
    UOdysseyPaletteSet* LegacyPaletteSet = NewObject<UOdysseyPaletteSet>(AnimationPtr);
    if (!SetLegacyProperty<TArray<UOdysseyPaletteSet*>>(*this, AnimationPtr, TEXT("Palettes"), { LegacyPaletteSet }))
    {
        return false;
    }

    TestTrue(TEXT("Animation holds legacy palettes"), Animation->HasLegacyEditorData());

    UOdysseyAnimationPalettesUserData* PalettesData = UOdysseyAnimationPalettesUserData::FindOrCreate(AnimationPtr);
    if (!PalettesData)
    {
        AddError(TEXT("The animation got no palettes user data"));
        return false;
    }

    TestFalse(TEXT("Legacy palettes are moved out of the animation"), Animation->HasLegacyEditorData());
    if (TestEqual(TEXT("Legacy palette sets are moved"), PalettesData->Palettes.Num(), 1))
    {
        TestTrue(TEXT("The moved palette set is the legacy one"), PalettesData->Palettes[0] == LegacyPaletteSet);
    }

    // A second access must neither duplicate the user data nor its content
    UOdysseyAnimationPalettesUserData* const PalettesDataAgain = UOdysseyAnimationPalettesUserData::FindOrCreate(AnimationPtr);
    TestTrue(TEXT("Accessing the palettes user data again returns the same one"), PalettesDataAgain == PalettesData);
    TestEqual(TEXT("Accessing the palettes user data again keeps the moved palette set alone"), PalettesData->Palettes.Num(), 1);
    // The animation is new: its palettes user data is the only one
    const TArray<UAssetUserData*>* const UserData = Animation->GetAssetUserDataArray();
    TestEqual(TEXT("Animation has one asset user data for its palettes"), UserData->Num(), 1);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLegacyToolCollectionsTest, "Odyssey.Animation.EditorData.Legacy.ToolCollectionsMoveToUserData",
    Odyssey::AnimationEditorTests::Flags)

/** Asks for the tool collections user data of an animation holding a tool collection the legacy way: the tool collection moves, once, to the user data. */
// Remove with the loading of animations saved before their tool collections moved to asset user data.
bool FOdysseyAnimationEditorDataLegacyToolCollectionsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationPtr = Animation.Get();
    const FSoftObjectPath LegacyToolCollection(TEXT("/Odyssey/Tools/LegacyToolCollection.LegacyToolCollection"));
    if (!SetLegacyProperty<TArray<FSoftObjectPath>>(*this, AnimationPtr, TEXT("ToolCollections"), { LegacyToolCollection }))
    {
        return false;
    }

    TestTrue(TEXT("Animation holds legacy tool collections"), Animation->HasLegacyEditorData());

    UOdysseyAnimationToolCollectionsUserData* ToolCollectionsData = UOdysseyAnimationToolCollectionsUserData::FindOrCreate(AnimationPtr);
    if (!ToolCollectionsData)
    {
        AddError(TEXT("The animation got no tool collections user data"));
        return false;
    }

    TestFalse(TEXT("Legacy tool collections are moved out of the animation"), Animation->HasLegacyEditorData());
    if (TestEqual(TEXT("Legacy tool collections are moved"), ToolCollectionsData->ToolCollections.Num(), 1))
    {
        TestTrue(TEXT("The moved tool collection is the legacy one"), ToolCollectionsData->ToolCollections[0] == LegacyToolCollection);
    }

    // A second access must neither duplicate the user data nor its content
    UOdysseyAnimationToolCollectionsUserData* const ToolCollectionsDataAgain = UOdysseyAnimationToolCollectionsUserData::FindOrCreate(AnimationPtr);
    TestTrue(TEXT("Accessing the tool collections user data again returns the same one"), ToolCollectionsDataAgain == ToolCollectionsData);
    TestEqual(TEXT("Accessing the tool collections user data again keeps the moved tool collection alone"), ToolCollectionsData->ToolCollections.Num(), 1);
    // The animation is new: its tool collections user data is the only one
    const TArray<UAssetUserData*>* const UserData = Animation->GetAssetUserDataArray();
    TestEqual(TEXT("Animation has one asset user data for its tool collections"), UserData->Num(), 1);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataNoAnimationLayerStackTest, "Odyssey.Animation.EditorData.LayerStack.NoAnimationHasNone",
    Odyssey::AnimationEditorTests::Flags)

/** Asks for the layer stack of no animation: there is none to find and none is created. */
bool FOdysseyAnimationEditorDataNoAnimationLayerStackTest::RunTest(const FString& Parameters)
{
    TestNull(TEXT("No layer stack without animation"), OdysseyAnimationEditor::GetOrCreateLayerStack(nullptr));
    TestNull(TEXT("No layer stack to find without animation"), OdysseyAnimationEditor::GetLayerStack(nullptr));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataFindLayerStackTest, "Odyssey.Animation.EditorData.LayerStack.FindDoesNotCreate",
    Odyssey::AnimationEditorTests::Flags)

/** Finds the layer stack of a new animation: it has none, and finding it gives the animation no source. */
bool FOdysseyAnimationEditorDataFindLayerStackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    TestNull(TEXT("A new animation has no source until the editor creates its layer stack"), Animation->GetSource());
    TestNull(TEXT("Finding the layer stack does not create it"), OdysseyAnimationEditor::GetLayerStack(Animation.Get()));
    TestNull(TEXT("Finding the layer stack leaves the animation without source"), Animation->GetSource());

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataUserDataSourceTest, "Odyssey.Animation.EditorData.Source.UserDataAreNotASource",
    Odyssey::AnimationEditorTests::Flags)

/** Creates the palettes and tool collections user data of a new animation: the animation still has no source and no legacy content. */
bool FOdysseyAnimationEditorDataUserDataSourceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimationPalettesUserData::FindOrCreate(Animation.Get());
    UOdysseyAnimationToolCollectionsUserData::FindOrCreate(Animation.Get());
    TestNull(TEXT("Palettes and tool collections are not a source"), Animation->GetSource());
    TestFalse(TEXT("A new animation has no legacy content"), Animation->HasLegacyEditorData());

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataCreateLayerStackTest, "Odyssey.Animation.EditorData.LayerStack.GetOrCreateMakesItTheSource",
    Odyssey::AnimationEditorTests::Flags)

/** Creates the layer stack of a new animation: it becomes the source of the animation, resolves it and is found from it. */
bool FOdysseyAnimationEditorDataCreateLayerStackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation.Get());
    if (!TestNotNull(TEXT("The editor creates an empty layer stack"), LayerStack))
    {
        return false;
    }

    TestTrue(TEXT("Layer stack resolves its animation"), LayerStack->GetAnimation() == Animation.Get());
    TestTrue(TEXT("The layer stack is the source of the animation"), Animation->GetSource() == LayerStack);
    TestTrue(TEXT("The created layer stack is found"), OdysseyAnimationEditor::GetLayerStack(Animation.Get()) == LayerStack);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataExistingLayerStackTest, "Odyssey.Animation.EditorData.LayerStack.GetOrCreateReturnsExisting",
    Odyssey::AnimationEditorTests::Flags)

/** Asks twice for the layer stack of an animation: the second call returns the layer stack the first one created. */
bool FOdysseyAnimationEditorDataExistingLayerStackTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation.Get());
    if (!LayerStack)
    {
        AddError(TEXT("The editor created no layer stack for the animation"));
        return false;
    }

    TestTrue(TEXT("Asking for the layer stack again returns the same one"), OdysseyAnimationEditor::GetOrCreateLayerStack(Animation.Get()) == LayerStack);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataRendersThroughSourceTest, "Odyssey.Animation.EditorData.Source.AnimationRendersThroughIt",
    Odyssey::AnimationEditorTests::Flags)

/** Gives an animation a layer stack with a layer as source: the animation renders itself, then its layer stack and the layer of it. */
bool FOdysseyAnimationEditorDataRendersThroughSourceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationPtr = Animation.Get();
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(AnimationPtr);
    if (!LayerStack)
    {
        AddError(TEXT("The editor created no layer stack for the animation"));
        return false;
    }

    UOdysseyLayer* Layer = LayerStack->AddLayer(UOdysseyAnimationLayerImageRaster::StaticClass());
    if (!Layer)
    {
        AddError(TEXT("The layer stack got no layer"));
        return false;
    }

    LayerStack->SetCurrentLayer(Layer);

    // An animation lists itself, then the nodes of its source; a layer stack lists itself first, then its activated layers,
    // and a layer lists itself even without cell: the animation is at index 0, the layer stack at index 1, and the layer is listed.
    const TArray<FGuid> Ids = GetRenderedIds(AnimationPtr);
    const FGuid AnimationId = Animation->GetRenderingId();
    const FGuid LayerStackId = LayerStack->GetRenderingId();
    const FGuid LayerId = Layer->GetRenderingId();
    const int32 AnimationIndex = Ids.IndexOfByKey(AnimationId);
    const int32 LayerStackIndex = Ids.IndexOfByKey(LayerStackId);
    const bool bRendersLayer = Ids.Contains(LayerId);
    TestEqual(TEXT("The animation lists itself before its layer stack"), AnimationIndex, 0);
    TestEqual(TEXT("Animation renders through its layer stack"), LayerStackIndex, 1);
    TestTrue(TEXT("The layer of the source is rendered"), bRendersLayer);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataRemovedSourceTest, "Odyssey.Animation.EditorData.Source.RemovedSourceLeavesOnlyAnimation",
    Odyssey::AnimationEditorTests::Flags)

/** Removes the source of an animation that had a layer stack: the animation has no source and renders only itself. */
bool FOdysseyAnimationEditorDataRemovedSourceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    UOdysseyAnimation* const AnimationPtr = Animation.Get();
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(AnimationPtr);
    if (!LayerStack)
    {
        AddError(TEXT("The editor created no layer stack for the animation"));
        return false;
    }

    Animation->SetSource(nullptr);
    TestNull(TEXT("The animation has no source once it is removed"), Animation->GetSource());

    // Without source nor cooked image, an animation is the only node of its composition
    const TArray<FGuid> OnlyAnimationId = { Animation->GetRenderingId() };
    const TArray<FGuid> Ids = GetRenderedIds(AnimationPtr);
    TestTrue(TEXT("Without a source, the animation only renders its own id"), Ids == OnlyAnimationId);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataAddPaletteTest, "Odyssey.Animation.EditorData.Palettes.AddLandsInUserData",
    Odyssey::AnimationEditorTests::Flags)

/** Adds a palette set to the palettes of a new animation through the editor accessor: the accessor creates the palettes user data, which holds the palette set. */
bool FOdysseyAnimationEditorDataAddPaletteTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    TestNull(TEXT("A new animation has no palettes user data"), Animation->GetAssetUserData<UOdysseyAnimationPalettesUserData>());

    UOdysseyPaletteSet* PaletteSet = NewObject<UOdysseyPaletteSet>(Animation.Get());
    TArray<UOdysseyPaletteSet*>& Palettes = OdysseyAnimationEditor::GetPalettes(*Animation);
    Palettes.Add(PaletteSet);

    UOdysseyAnimationPalettesUserData* PalettesData = Animation->GetAssetUserData<UOdysseyAnimationPalettesUserData>();
    if (!TestNotNull(TEXT("Palettes accessor creates its user data"), PalettesData))
    {
        return false;
    }

    if (TestEqual(TEXT("Palettes accessor edits the palettes user data"), PalettesData->Palettes.Num(), 1))
    {
        TestTrue(TEXT("The palettes user data holds the added palette set"), PalettesData->Palettes[0] == PaletteSet);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataAddToolCollectionTest, "Odyssey.Animation.EditorData.ToolCollections.AddLandsInUserData",
    Odyssey::AnimationEditorTests::Flags)

/** Adds a tool collection to those of a new animation through the editor accessor: the accessor creates the tool collections user data, which holds the tool collection. */
bool FOdysseyAnimationEditorDataAddToolCollectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    TestNull(TEXT("A new animation has no tool collections user data"), Animation->GetAssetUserData<UOdysseyAnimationToolCollectionsUserData>());

    const FSoftObjectPath ToolCollection(TEXT("/Odyssey/Tools/AccessorToolCollection.AccessorToolCollection"));
    TArray<FSoftObjectPath>& ToolCollections = OdysseyAnimationEditor::GetToolCollections(*Animation);
    ToolCollections.Add(ToolCollection);

    UOdysseyAnimationToolCollectionsUserData* ToolCollectionsData = Animation->GetAssetUserData<UOdysseyAnimationToolCollectionsUserData>();
    if (!TestNotNull(TEXT("Tool collections accessor creates its user data"), ToolCollectionsData))
    {
        return false;
    }

    if (TestEqual(TEXT("Tool collections accessor edits the tool collections user data"), ToolCollectionsData->ToolCollections.Num(), 1))
    {
        TestTrue(TEXT("The tool collections user data holds the added tool collection"), ToolCollectionsData->ToolCollections[0] == ToolCollection);
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationEditorDataLayerStackNotUserDataTest, "Odyssey.Animation.EditorData.LayerStack.IsNotAnAssetUserData",
    Odyssey::AnimationEditorTests::Flags)

/** Creates the layer stack of an animation: the animation gets no asset user data more. */
bool FOdysseyAnimationEditorDataLayerStackNotUserDataTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreEditorDataTests;

    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeAnimationWithoutSource();
    const TArray<UAssetUserData*>* const UserData = Animation->GetAssetUserDataArray();
    const int32 NumUserDataBefore = UserData->Num();

    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation.Get());
    if (!TestNotNull(TEXT("Layer stack accessor creates a layer stack"), LayerStack))
    {
        return false;
    }

    TestEqual(TEXT("The layer stack is not an asset user data"), UserData->Num(), NumUserDataBefore);

    return true;
}

#endif
