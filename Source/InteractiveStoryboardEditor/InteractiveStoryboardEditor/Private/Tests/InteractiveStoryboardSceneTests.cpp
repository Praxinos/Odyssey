// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintOperationUtils.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneFactory.h"
#include "InteractiveStoryboardSceneTreeBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

static constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Create an empty transient package for a test blueprint. */
static UPackage*
CreateTestPackage( const TCHAR* BaseName )
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/InteractiveStoryboardTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    return Package;
}

/** Destroy a test blueprint and its generated class. */
static void
DestroyTestBlueprint( UBlueprint* Blueprint )
{
    if( !Blueprint )
        return;

    if( UClass* GeneratedClass = Blueprint->GeneratedClass )
    {
        GeneratedClass->ClassFlags |= CLASS_NewerVersionExists;
        GeneratedClass->MarkAsGarbage();
    }

    Blueprint->MarkAsGarbage();
}

/** Create a scene blueprint through the Content Browser factory. */
static UWidgetBlueprint*
CreateSceneBlueprintWithFactory()
{
    UInteractiveStoryboardSceneFactory* Factory = NewObject<UInteractiveStoryboardSceneFactory>();
    UPackage* Package = CreateTestPackage( TEXT( "Scene" ) );

    return Cast<UWidgetBlueprint>( Factory->FactoryCreateNew( UWidgetBlueprint::StaticClass(), Package, TEXT( "WBP_TestScene" ), RF_Public | RF_Standalone | RF_Transient, nullptr, GWarn ) );
}

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSceneDefaultTreeTest, "Odyssey.InteractiveStoryboard.Scene.DefaultWidgetTree", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSceneDefaultTreeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    UWidgetBlueprint* Blueprint = Tests::CreateSceneBlueprintWithFactory();
    if( !TestNotNull( TEXT( "The factory creates a widget blueprint" ), Blueprint ) )
        return false;

    TestTrue( TEXT( "The blueprint derives from the scene class" ), Blueprint->ParentClass == UInteractiveStoryboardScene::StaticClass() );

    UWidgetTree* WidgetTree = Blueprint->WidgetTree;

    // Border
    UBorder* Border = Cast<UBorder>( WidgetTree->RootWidget );
    if( TestNotNull( TEXT( "The root is a border" ), Border ) )
    {
        TestEqual( TEXT( "The border is named for its binding" ), Border->GetFName(), FName( SceneWidgetNames::Border ) );
        TestEqual( TEXT( "The border is black" ), Border->GetBrushColor(), FLinearColor::Black );
        TestEqual( TEXT( "The border has no padding" ), Border->GetPadding(), FMargin( 0.f ) );
        TestEqual( TEXT( "The border fills horizontally" ), Border->GetHorizontalAlignment(), EHorizontalAlignment::HAlign_Fill );
        TestEqual( TEXT( "The border fills vertically" ), Border->GetVerticalAlignment(), EVerticalAlignment::VAlign_Fill );
    }

    // Scale box
    UScaleBox* ScaleBox = Border ? Cast<UScaleBox>( Border->GetContent() ) : nullptr;
    if( TestNotNull( TEXT( "The border contains a scale box" ), ScaleBox ) )
    {
        TestEqual( TEXT( "The scale box is named for its binding" ), ScaleBox->GetFName(), FName( SceneWidgetNames::ScaleBox ) );
        UBorderSlot* ScaleBoxSlot = Cast<UBorderSlot>( ScaleBox->Slot );
        if( TestNotNull( TEXT( "The scale box is in a border slot" ), ScaleBoxSlot ) )
        {
            TestEqual( TEXT( "The scale box has no padding" ), ScaleBoxSlot->GetPadding(), FMargin( 0.f ) );
            TestEqual( TEXT( "The scale box fills horizontally" ), ScaleBoxSlot->GetHorizontalAlignment(), EHorizontalAlignment::HAlign_Fill );
            TestEqual( TEXT( "The scale box fills vertically" ), ScaleBoxSlot->GetVerticalAlignment(), EVerticalAlignment::VAlign_Fill );
        }
    }

    // Overlay
    UOverlay* Overlay = ScaleBox ? Cast<UOverlay>( ScaleBox->GetContent() ) : nullptr;
    if( TestNotNull( TEXT( "The scale box contains an overlay" ), Overlay ) )
    {
        TestEqual( TEXT( "The overlay is named for its binding" ), Overlay->GetFName(), FName( SceneWidgetNames::Overlay ) );
        UScaleBoxSlot* OverlaySlot = Cast<UScaleBoxSlot>( Overlay->Slot );
        if( TestNotNull( TEXT( "The overlay is in a scale box slot" ), OverlaySlot ) )
        {
            TestEqual( TEXT( "The overlay is centered horizontally" ), OverlaySlot->GetHorizontalAlignment(), EHorizontalAlignment::HAlign_Center );
            TestEqual( TEXT( "The overlay is centered vertically" ), OverlaySlot->GetVerticalAlignment(), EVerticalAlignment::VAlign_Center );
        }

        TestEqual( TEXT( "The overlay contains 2 widgets" ), Overlay->GetChildrenCount(), 2 );
    }

    // Image, then canvas over it
    UImage* Image = Overlay ? Cast<UImage>( Overlay->GetChildAt( 0 ) ) : nullptr;
    UCanvasPanel* Canvas = Overlay ? Cast<UCanvasPanel>( Overlay->GetChildAt( 1 ) ) : nullptr;
    const TPair<UWidget*, const TCHAR*> OverlayChildren[] = { { Image, SceneWidgetNames::Image }, { Canvas, SceneWidgetNames::Canvas } };
    for( const TPair<UWidget*, const TCHAR*>& OverlayChild : OverlayChildren )
    {
        if( !TestNotNull( FString::Printf( TEXT( "The overlay contains %s" ), OverlayChild.Value ), OverlayChild.Key ) )
            continue;

        TestEqual( TEXT( "The overlay child is named for its binding" ), OverlayChild.Key->GetFName(), FName( OverlayChild.Value ) );
        UOverlaySlot* ChildSlot = Cast<UOverlaySlot>( OverlayChild.Key->Slot );
        if( TestNotNull( TEXT( "The overlay child is in an overlay slot" ), ChildSlot ) )
        {
            TestEqual( TEXT( "The overlay child has no padding" ), ChildSlot->GetPadding(), FMargin( 0.f ) );
            TestEqual( TEXT( "The overlay child fills horizontally" ), ChildSlot->GetHorizontalAlignment(), EHorizontalAlignment::HAlign_Fill );
            TestEqual( TEXT( "The overlay child fills vertically" ), ChildSlot->GetVerticalAlignment(), EVerticalAlignment::VAlign_Fill );
        }
    }

    // All the BindWidget properties are satisfied
    FKismetEditorUtilities::CompileBlueprint( Blueprint );
    TestEqual( TEXT( "The scene blueprint compiles without error" ), Blueprint->Status.GetValue(), EBlueprintStatus::BS_UpToDate );

    // The tree is not rebuilt once it has a hierarchy
    TestFalse( TEXT( "An existing hierarchy is kept" ), BuildDefaultSceneWidgetTree( *Blueprint ) );
    TestTrue( TEXT( "The root is unchanged" ), WidgetTree->RootWidget == Border );

    Tests::DestroyTestBlueprint( Blueprint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSceneDefaultRootTest, "Odyssey.InteractiveStoryboard.Scene.ReplaceDefaultRoot", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSceneDefaultRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    // Created like with the standard Widget Blueprint dialog, which adds an empty root panel
    UWidgetBlueprint* SceneBlueprint = FWidgetBlueprintOperationUtils::CreateWidgetBlueprint( Tests::CreateTestPackage( TEXT( "SceneWithRoot" ) ), TEXT( "WBP_TestSceneWithRoot" ), BPTYPE_Normal, UInteractiveStoryboardScene::StaticClass(), UCanvasPanel::StaticClass(), NAME_None, /* bRegisterAndCompile */ false );
    if( TestNotNull( TEXT( "A scene blueprint is created with a default root" ), SceneBlueprint ) )
    {
        UWidget* RootWidget = SceneBlueprint->WidgetTree->RootWidget;
        TestTrue( TEXT( "The empty default root is replaced by the scene border" ), RootWidget && RootWidget->IsA<UBorder>() && RootWidget->GetFName() == FName( SceneWidgetNames::Border ) );

        TArray<UWidget*> Widgets;
        SceneBlueprint->WidgetTree->GetAllWidgets( Widgets );
        TestEqual( TEXT( "Only the scene widgets remain in the tree" ), Widgets.Num(), 5 );
    }

    // Other widget blueprints are not modified
    UWidgetBlueprint* OtherBlueprint = FWidgetBlueprintOperationUtils::CreateWidgetBlueprint( Tests::CreateTestPackage( TEXT( "OtherWidget" ) ), TEXT( "WBP_TestOtherWidget" ), BPTYPE_Normal, UUserWidget::StaticClass(), UCanvasPanel::StaticClass(), NAME_None, /* bRegisterAndCompile */ false );
    if( TestNotNull( TEXT( "A regular widget blueprint is created" ), OtherBlueprint ) )
    {
        UWidget* RootWidget = OtherBlueprint->WidgetTree->RootWidget;
        TestTrue( TEXT( "The regular widget blueprint keeps its canvas root" ), RootWidget && RootWidget->IsA<UCanvasPanel>() );
    }

    Tests::DestroyTestBlueprint( SceneBlueprint );
    Tests::DestroyTestBlueprint( OtherBlueprint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSceneRuntimeTest, "Odyssey.InteractiveStoryboard.Scene.BackgroundAndExit", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSceneRuntimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if( !TestNotNull( TEXT( "An editor world exists" ), World ) )
        return false;

    UWidgetBlueprint* Blueprint = Tests::CreateSceneBlueprintWithFactory();
    if( !TestNotNull( TEXT( "The factory creates a widget blueprint" ), Blueprint ) )
        return false;

    FKismetEditorUtilities::CompileBlueprint( Blueprint );
    TSubclassOf<UInteractiveStoryboardScene> SceneClass = Blueprint->GeneratedClass.Get();
    UInteractiveStoryboardScene* Scene = SceneClass ? CreateWidget<UInteractiveStoryboardScene>( World, SceneClass ) : nullptr;
    if( !TestNotNull( TEXT( "A scene widget is created from the blueprint" ), Scene ) )
    {
        Tests::DestroyTestBlueprint( Blueprint );
        return false;
    }

    // Build the Slate widgets, which synchronizes the properties
    Scene->TakeWidget();

    UBorder* Border = Cast<UBorder>( Scene->WidgetTree->FindWidget( FName( SceneWidgetNames::Border ) ) );
    UImage* Image = Cast<UImage>( Scene->WidgetTree->FindWidget( FName( SceneWidgetNames::Image ) ) );
    if( TestNotNull( TEXT( "The scene has its border" ), Border ) && TestNotNull( TEXT( "The scene has its image" ), Image ) )
    {
        TestEqual( TEXT( "The default background color is black" ), Border->GetBrushColor(), FLinearColor::Black );
        TestNull( TEXT( "The image has no texture by default" ), Image->GetBrush().GetResourceObject() );

        // Background texture
        UTexture2D* Texture = LoadObject<UTexture2D>( nullptr, TEXT( "/Engine/EngineResources/DefaultTexture.DefaultTexture" ) );
        if( TestNotNull( TEXT( "The engine default texture is loaded" ), Texture ) )
        {
            Scene->SetBackgroundTexture( Texture );
            TestTrue( TEXT( "The image displays the background texture" ), Image->GetBrush().GetResourceObject() == Texture );
            TestTrue( TEXT( "The image takes the size of the background texture" ), Image->GetBrush().GetImageSize() == FVector2D( Texture->GetSizeX(), Texture->GetSizeY() ) );
            TestTrue( TEXT( "The getter returns the background texture" ), Scene->GetBackgroundTexture() == Texture );
        }

        Scene->SetBackgroundTexture( nullptr );
        TestNull( TEXT( "The image displays no texture once it is cleared" ), Image->GetBrush().GetResourceObject() );

        // Background color
        Scene->SetBackgroundColor( FLinearColor::Red );
        TestEqual( TEXT( "The border takes the background color" ), Border->GetBrushColor(), FLinearColor::Red );
        TestEqual( TEXT( "The getter returns the background color" ), Scene->GetBackgroundColor(), FLinearColor::Red );
    }

    // Output values (protected, set through reflection like the Details panel does)
    const FName LeftValue( TEXT( "Left" ) );
    const FName RightValue( TEXT( "Right" ) );
    FArrayProperty* OutputValuesProperty = FindFProperty<FArrayProperty>( UInteractiveStoryboardScene::StaticClass(), TEXT( "OutputValues" ) );
    if( TestNotNull( TEXT( "The OutputValues property exists" ), OutputValuesProperty ) )
    {
        TArray<FName>* OutputValues = OutputValuesProperty->ContainerPtrToValuePtr<TArray<FName>>( Scene );
        *OutputValues = { LeftValue, RightValue };
    }

    int32 AnyExitCount = 0;
    UInteractiveStoryboardScene* ExitedScene = nullptr;
    FName ExitedValue;
    FDelegateHandle Handle = UInteractiveStoryboardScene::OnAnySceneExited().AddLambda(
        [&]( UInteractiveStoryboardScene* InScene, FName InOutputValue )
        {
            ++AnyExitCount;
            ExitedScene = InScene;
            ExitedValue = InOutputValue;
        } );

    // Invalid values are refused
    AddExpectedMessage( TEXT( "is not one of its output values" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2 );
    TestFalse( TEXT( "An unknown output value is refused" ), Scene->ExitScene( TEXT( "Up" ) ) );
    TestFalse( TEXT( "None is refused" ), Scene->ExitScene( NAME_None ) );
    TestEqual( TEXT( "Nothing is broadcast for refused values" ), AnyExitCount, 0 );

    // Valid value
    TestTrue( TEXT( "The scene exits with a valid output value" ), Scene->IsOutputValue( RightValue ) && Scene->ExitScene( RightValue ) );
    TestEqual( TEXT( "The exit is broadcast once" ), AnyExitCount, 1 );
    TestTrue( TEXT( "The exit is broadcast with the scene" ), ExitedScene == Scene );
    TestEqual( TEXT( "The exit is broadcast with the output value" ), ExitedValue, RightValue );

    UInteractiveStoryboardScene::OnAnySceneExited().Remove( Handle );

    Scene->RemoveFromParent();
    Scene->MarkAsGarbage();
    Tests::DestroyTestBlueprint( Blueprint );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
