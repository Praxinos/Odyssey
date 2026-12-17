// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the scenes saved on disk, created by the factory of the
// scenes of the Content Browser.
//
// Unlike the Core tests of this module, these tests create real
// assets, in a folder of their own (see FTestAssets), save them and
// load them again: they are in the Assets folder, and their names
// start with Assets.

#include "AssetRegistry/AssetData.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Class.h"
#include "UObject/TopLevelAssetPath.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneFactory.h"
#include "Tests/InteractiveStoryboardEditorAssetTestUtils.h"
#include "Tests/InteractiveStoryboardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneFactoryCreatesModifiedSceneBlueprintAssetTest, "Odyssey.InteractiveStoryboard.Assets.SceneFactoryCreatesModifiedSceneBlueprintAsset", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneFactoryCreatesModifiedSceneBlueprintAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    UObject* Asset = Assets.CreateAssetWithFactory( TEXT( "Scene" ), UWidgetBlueprint::StaticClass(), NewObject<UInteractiveStoryboardSceneFactory>() );

    const UWidgetBlueprint* Scene = Cast<UWidgetBlueprint>( Asset );
    if( TestNotNull( TEXT( "The Content Browser creates a widget blueprint with the factory of the scenes" ), Scene ) )
    {
        TestTrue( TEXT( "The new scene blueprint is an asset" ), Scene->IsAsset() );
        TestTrue( TEXT( "The new scene blueprint is in the folder it is created in" ), Scene->GetPackage()->GetName().StartsWith( TEXT( "/Automation/InteractiveStoryboardTests/Scene_" ) ) );
        TestTrue( TEXT( "The new scene blueprint is to save: its package is modified" ), IsModified( Scene ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneCreatedByFactoryDerivesFromSceneClassTest, "Odyssey.InteractiveStoryboard.Assets.SceneCreatedByFactoryDerivesFromSceneClass", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneCreatedByFactoryDerivesFromSceneClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    const UWidgetBlueprint* Scene = Assets.CreateScene( TEXT( "Scene" ) );

    if( TestNotNull( TEXT( "The scene blueprint is created" ), Scene ) )
    {
        TestTrue( TEXT( "The new scene blueprint derives from the scene class" ), Scene->ParentClass == UInteractiveStoryboardScene::StaticClass() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneCreatedByFactoryHasCanvasPanelRootTest, "Odyssey.InteractiveStoryboard.Assets.SceneCreatedByFactoryHasCanvasPanelRoot", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneCreatedByFactoryHasCanvasPanelRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    const UWidgetBlueprint* Scene = Assets.CreateScene( TEXT( "Scene" ) );

    if( TestNotNull( TEXT( "The scene blueprint is created" ), Scene ) )
    {
        TestTrue( TEXT( "The root of the new scene blueprint is a canvas panel" ), Scene->WidgetTree && Scene->WidgetTree->RootWidget && Scene->WidgetTree->RootWidget->IsA<UCanvasPanel>() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneCreatedByFactoryCompilesWithoutErrorTest, "Odyssey.InteractiveStoryboard.Assets.SceneCreatedByFactoryCompilesWithoutError", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneCreatedByFactoryCompilesWithoutErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;
    UWidgetBlueprint* Scene = Assets.CreateScene( TEXT( "Scene" ) );
    if( TestNotNull( TEXT( "The scene blueprint is created" ), Scene ) )
    {
        const FBlueprintCompilation Compilation( *Scene );

        TestEqual( FString::Printf( TEXT( "The scene blueprint asset compiles without error: %s" ), *Compilation.Messages ), Compilation.ErrorCount, 0 );
        TestEqual( FString::Printf( TEXT( "The scene blueprint asset compiles without warning: %s" ), *Compilation.Messages ), Compilation.WarningCount, 0 );
        TestTrue( TEXT( "The scene blueprint asset is compiled" ), Scene->Status == BS_UpToDate );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSavedSceneIsKnownByAssetRegistryAsSceneBlueprintTest, "Odyssey.InteractiveStoryboard.Assets.SavedSceneIsKnownByAssetRegistryAsSceneBlueprint", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSavedSceneIsKnownByAssetRegistryAsSceneBlueprintTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;
    UWidgetBlueprint* Scene = Assets.CreateScene( TEXT( "Scene" ) );
    if( TestNotNull( TEXT( "The scene blueprint is created" ), Scene ) )
    {
        FKismetEditorUtilities::CompileBlueprint( Scene );
        TestTrue( TEXT( "The scene blueprint is saved" ), Assets.Save() );

        const FAssetData AssetData = GetSavedAssetData( Scene );

        // The pickers of the editor find the scenes by the native parent class the asset registry knows, without loading the blueprints
        TestTrue( TEXT( "The asset registry knows the saved scene blueprint" ), AssetData.IsValid() );
        TestTrue( TEXT( "The asset registry knows the saved scene blueprint as a widget blueprint" ), AssetData.AssetClassPath == FTopLevelAssetPath( TEXT( "/Script/UMGEditor" ), TEXT( "WidgetBlueprint" ) ) );
        TestEqual( TEXT( "The asset registry knows the saved scene blueprint derives from the scene class" ), AssetData.GetTagValueRef<FString>( FBlueprintTags::NativeParentClassPath ), FString( TEXT( "/Script/CoreUObject.Class'/Script/InteractiveStoryboard.InteractiveStoryboardScene'" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainAsSceneTest, "Odyssey.InteractiveStoryboard.Assets.SceneCreatedByFactoryIsLoadedAgainAsScene", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainAsSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    const UWidgetBlueprint* LoadedScene = CreateSceneLoadedAgain( Assets );

    if( TestNotNull( TEXT( "The scene blueprint is created, saved, unloaded and loaded again from its file" ), LoadedScene ) )
    {
        TestTrue( TEXT( "The scene blueprint loaded from its file derives from the scene class" ), LoadedScene->ParentClass == UInteractiveStoryboardScene::StaticClass() );
        TestTrue( TEXT( "The class generated by the scene blueprint loaded from its file is a scene class" ), LoadedScene->GeneratedClass && LoadedScene->GeneratedClass->IsChildOf( UInteractiveStoryboardScene::StaticClass() ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainWithCanvasPanelRootTest, "Odyssey.InteractiveStoryboard.Assets.SceneCreatedByFactoryIsLoadedAgainWithCanvasPanelRoot", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainWithCanvasPanelRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    const UWidgetBlueprint* LoadedScene = CreateSceneLoadedAgain( Assets );

    if( TestNotNull( TEXT( "The scene blueprint is created, saved, unloaded and loaded again from its file" ), LoadedScene ) )
    {
        TestTrue( TEXT( "The root of the scene blueprint loaded from its file is a canvas panel" ), LoadedScene->WidgetTree && LoadedScene->WidgetTree->RootWidget && LoadedScene->WidgetTree->RootWidget->IsA<UCanvasPanel>() );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainCompiledTest, "Odyssey.InteractiveStoryboard.Assets.SceneCreatedByFactoryIsLoadedAgainCompiled", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainCompiledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    const UWidgetBlueprint* LoadedScene = CreateSceneLoadedAgain( Assets );

    if( TestNotNull( TEXT( "The scene blueprint is created, saved, unloaded and loaded again from its file" ), LoadedScene ) )
    {
        TestTrue( TEXT( "The scene blueprint loaded from its file is compiled without error" ), LoadedScene->Status == BS_UpToDate );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainUnmodifiedTest, "Odyssey.InteractiveStoryboard.Assets.SceneCreatedByFactoryIsLoadedAgainUnmodified", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSceneCreatedByFactoryIsLoadedAgainUnmodifiedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    const UWidgetBlueprint* LoadedScene = CreateSceneLoadedAgain( Assets );

    if( TestNotNull( TEXT( "The scene blueprint is created, saved, unloaded and loaded again from its file" ), LoadedScene ) )
    {
        TestFalse( TEXT( "The scene blueprint loaded from its file is not modified" ), IsModified( LoadedScene ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsOutputValuesOfSceneAreLoadedAgainTest, "Odyssey.InteractiveStoryboard.Assets.OutputValuesOfSceneAreLoadedAgain", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsOutputValuesOfSceneAreLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;
    UWidgetBlueprint* Scene = Assets.CreateSceneWithOutputs( TEXT( "Scene" ), { TEXT( "Next" ), TEXT( "Skip" ) } );
    if( TestNotNull( TEXT( "The scene blueprint is created" ), Scene ) )
    {
        const FString ScenePath = Scene->GetPathName();
        TestTrue( TEXT( "The scene blueprint is saved" ), Assets.Save() );
        TestTrue( TEXT( "The scene blueprint is unloaded" ), Assets.Unload( { Scene } ) );

        const UWidgetBlueprint* LoadedScene = Assets.Load<UWidgetBlueprint>( ScenePath );

        const UInteractiveStoryboardScene* SceneDefaults = LoadedScene && LoadedScene->GeneratedClass ? Cast<UInteractiveStoryboardScene>( LoadedScene->GeneratedClass->GetDefaultObject() ) : nullptr;
        if( TestNotNull( TEXT( "The scene blueprint is loaded again from its file, with its scene class" ), SceneDefaults ) )
        {
            TestTrue( TEXT( "The scene loaded from its file has its output values" ), SceneDefaults->GetOutputValues() == TArray<FName> { TEXT( "Next" ), TEXT( "Skip" ) } );
        }
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
