// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "IDetailTreeNode.h"
#include "IPropertyRowGenerator.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditor.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneDetails.h"
#include "InteractiveStoryboardSceneFactory.h"
#include "Tests/InteractiveStoryboardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Return the only child of a Slate widget, or nullptr if it has not exactly one child. */
static TSharedPtr<SWidget>
GetOnlyChild( const TSharedPtr<SWidget>& Widget )
{
    if( !Widget )
        return nullptr;

    FChildren* Children = Widget->GetChildren();
    if( !Children || Children->Num() != 1 )
        return nullptr;

    return Children->GetChildAt( 0 );
}

/** Check if a Slate widget exists and is of a type. */
static bool
IsSlateType( const TSharedPtr<SWidget>& Widget, const TCHAR* Type )
{
    return Widget && Widget->GetType() == FName( Type );
}

/** Slate widgets built natively by a scene. */
struct FSceneSlateHierarchy
{
    TSharedPtr<SBorder> Border;
    TSharedPtr<SWidget> ScaleBox;
    TSharedPtr<SWidget> SizeBox;
    TSharedPtr<SWidget> Overlay;
    TSharedPtr<SImage> Image;
    TSharedPtr<SWidget> Content;
};

/** Find the Slate widgets built by a scene, under its root Slate widget (the user widget wrapper). */
static FSceneSlateHierarchy
FindSceneSlateHierarchy( const TSharedPtr<SWidget>& SceneWidget )
{
    FSceneSlateHierarchy Hierarchy;

    TSharedPtr<SWidget> Border = GetOnlyChild( SceneWidget );
    if( !IsSlateType( Border, TEXT( "SBorder" ) ) )
        return Hierarchy;
    Hierarchy.Border = StaticCastSharedPtr<SBorder>( Border );

    Hierarchy.ScaleBox = GetOnlyChild( Border );
    if( !IsSlateType( Hierarchy.ScaleBox, TEXT( "SScaleBox" ) ) )
        return Hierarchy;

    Hierarchy.SizeBox = GetOnlyChild( Hierarchy.ScaleBox );
    if( !IsSlateType( Hierarchy.SizeBox, TEXT( "SBox" ) ) )
        return Hierarchy;

    Hierarchy.Overlay = GetOnlyChild( Hierarchy.SizeBox );
    if( !IsSlateType( Hierarchy.Overlay, TEXT( "SOverlay" ) ) )
        return Hierarchy;

    FChildren* OverlayChildren = Hierarchy.Overlay->GetChildren();
    if( !OverlayChildren || OverlayChildren->Num() != 2 )
        return Hierarchy;

    TSharedPtr<SWidget> Image = OverlayChildren->GetChildAt( 0 );
    if( IsSlateType( Image, TEXT( "SImage" ) ) )
    {
        Hierarchy.Image = StaticCastSharedPtr<SImage>( Image );
    }
    Hierarchy.Content = OverlayChildren->GetChildAt( 1 );

    return Hierarchy;
}

/**
 * Open a widget blueprint in its editor, like a double click in the
 * Content Browser.
 *
 * Return the Widget Blueprint editor, or nullptr if it is not opened.
 */
static FWidgetBlueprintEditor*
OpenWidgetBlueprintEditor( UWidgetBlueprint& Blueprint )
{
    UAssetEditorSubsystem* AssetEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
    if( !AssetEditorSubsystem || !AssetEditorSubsystem->OpenEditorForAsset( &Blueprint ) )
        return nullptr;

    IAssetEditorInstance* AssetEditor = AssetEditorSubsystem->FindEditorForAsset( &Blueprint, /* bFocusIfOpen */ false );
    if( !AssetEditor || AssetEditor->GetEditorName() != FName( TEXT( "WidgetBlueprintEditor" ) ) )
        return nullptr;

    return static_cast<FWidgetBlueprintEditor*>( AssetEditor );
}

/** Close the editors of a blueprint. */
static void
CloseBlueprintEditors( UBlueprint& Blueprint )
{
    if( UAssetEditorSubsystem* AssetEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr )
    {
        AssetEditorSubsystem->CloseAllEditorsForAsset( &Blueprint );
    }
}

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSceneAssetContentTest, "Odyssey.InteractiveStoryboard.Scene.AssetContent", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSceneAssetContentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    UWidgetBlueprint* Blueprint = Tests::CreateSceneBlueprint();
    if( !TestNotNull( TEXT( "The factory creates a widget blueprint" ), Blueprint ) )
        return false;

    TestTrue( TEXT( "The blueprint derives from the scene class" ), Blueprint->ParentClass == UInteractiveStoryboardScene::StaticClass() );

    // The asset only holds the content of the user: the scene hierarchy is native
    TArray<UWidget*> Widgets;
    Blueprint->WidgetTree->GetAllWidgets( Widgets );
    TestEqual( TEXT( "The asset holds a single widget" ), Widgets.Num(), 1 );
    TestTrue( TEXT( "The root of the asset is a canvas panel" ), Blueprint->WidgetTree->RootWidget && Blueprint->WidgetTree->RootWidget->IsA<UCanvasPanel>() );

    FKismetEditorUtilities::CompileBlueprint( Blueprint );
    TestEqual( TEXT( "The scene blueprint compiles without error" ), static_cast<int32>( Blueprint->Status.GetValue() ), static_cast<int32>( BS_UpToDate ) );

    Tests::DestroyTestBlueprint( Blueprint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSceneHierarchyTest, "Odyssey.InteractiveStoryboard.Scene.NativeHierarchy", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSceneHierarchyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if( !TestNotNull( TEXT( "An editor world exists" ), World ) )
        return false;

    UWidgetBlueprint* Blueprint = Tests::CreateSceneBlueprint();
    if( !TestNotNull( TEXT( "The factory creates a widget blueprint" ), Blueprint ) )
        return false;

    FKismetEditorUtilities::CompileBlueprint( Blueprint );
    TSubclassOf<UInteractiveStoryboardScene> SceneClass = Blueprint->GeneratedClass.Get();
    UInteractiveStoryboardScene* Scene = SceneClass ? CreateWidget<UInteractiveStoryboardScene>( World, SceneClass ) : nullptr;
    if( TestNotNull( TEXT( "A scene widget is created from the blueprint" ), Scene ) )
    {
        // A widget of the user, added at runtime in the canvas
        UCanvasPanel* Canvas = Cast<UCanvasPanel>( Scene->WidgetTree->RootWidget );
        if( TestNotNull( TEXT( "The scene instance has its canvas" ), Canvas ) )
        {
            UTextBlock* Text = Scene->WidgetTree->ConstructWidget<UTextBlock>();
            Canvas->AddChildToCanvas( Text );

            // A widget of the user moved out of the scene, anchored top-left (the default)
            UTextBlock* OutsideText = Scene->WidgetTree->ConstructWidget<UTextBlock>();
            UCanvasPanelSlot* OutsideSlot = Canvas->AddChildToCanvas( OutsideText );
            OutsideSlot->SetPosition( UInteractiveStoryboardScene::GetDefaultSceneSize() * 2.f );
        }

        // Keep the root Slate widget alive, otherwise the scene releases its Slate resources
        const TSharedRef<SWidget> SceneWidget = Scene->TakeWidget();
        const Tests::FSceneSlateHierarchy Hierarchy = Tests::FindSceneSlateHierarchy( SceneWidget );
        TestTrue( TEXT( "The scene starts with a border" ), Hierarchy.Border.IsValid() );
        TestTrue( TEXT( "The border contains a scale box" ), Hierarchy.ScaleBox.IsValid() );
        TestTrue( TEXT( "The scale box contains a size box" ), Hierarchy.SizeBox.IsValid() );
        TestTrue( TEXT( "The size box contains an overlay" ), Hierarchy.Overlay.IsValid() );
        TestTrue( TEXT( "The overlay contains the background image first" ), Hierarchy.Image.IsValid() );
        TestTrue( TEXT( "The overlay contains the canvas of the asset over the image" ), Canvas && Hierarchy.Content.IsValid() && Hierarchy.Content == Canvas->GetCachedWidget() );
        if( Canvas )
        {
            TestEqual( TEXT( "The widgets of the user stay in the canvas" ), Canvas->GetChildrenCount(), 2 );
        }

        // The canvas grows with the widget out of the scene, not the scene
        if( Hierarchy.SizeBox && Hierarchy.Content )
        {
            SceneWidget->SlatePrepass( 1.f );
            TestTrue( TEXT( "The canvas grows with the widget out of the scene" ), Hierarchy.Content->GetDesiredSize().X > UInteractiveStoryboardScene::GetDefaultSceneSize().X );
            TestTrue( TEXT( "The scene keeps the size of the background" ), Hierarchy.SizeBox->GetDesiredSize() == UInteractiveStoryboardScene::GetDefaultSceneSize() );
        }

        Scene->RemoveFromParent();
        Scene->MarkAsGarbage();
    }

    Tests::DestroyTestBlueprint( Blueprint );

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

    UWidgetBlueprint* Blueprint = Tests::CreateSceneBlueprint();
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

    // Keep the root Slate widget alive, otherwise the scene releases its Slate resources
    const TSharedRef<SWidget> SceneWidget = Scene->TakeWidget();
    const Tests::FSceneSlateHierarchy Hierarchy = Tests::FindSceneSlateHierarchy( SceneWidget );
    if( TestTrue( TEXT( "The scene has its border, its size box and its image" ), Hierarchy.Border.IsValid() && Hierarchy.SizeBox.IsValid() && Hierarchy.Image.IsValid() ) )
    {
        const TSharedRef<SImage> Image = Hierarchy.Image.ToSharedRef();

        // Without texture
        TestEqual( TEXT( "The default background color is black" ), Hierarchy.Border->GetBorderBackgroundColor().GetSpecifiedColor(), FLinearColor::Black );
        const FSlateBrush* Brush = &Scene->GetBackgroundBrush();
        TestTrue( TEXT( "The image has no texture by default" ), Brush && !Brush->GetResourceObject() );
        Image->SlatePrepass( 1.f );
        TestTrue( TEXT( "Without texture, the scene has the default size" ), Image->GetDesiredSize() == UInteractiveStoryboardScene::GetDefaultSceneSize() );

        // Background texture
        UTexture2D* Texture = LoadObject<UTexture2D>( nullptr, TEXT( "/Engine/EngineResources/DefaultTexture.DefaultTexture" ) );
        if( TestNotNull( TEXT( "The engine default texture is loaded" ), Texture ) )
        {
            Scene->SetBackgroundTexture( Texture );
            Brush = &Scene->GetBackgroundBrush();
            TestTrue( TEXT( "The image displays the background texture" ), Brush && Brush->GetResourceObject() == Texture );
            Image->SlatePrepass( 1.f );
            TestTrue( TEXT( "The image takes the size of the background texture" ), Image->GetDesiredSize() == FVector2D( Texture->GetSizeX(), Texture->GetSizeY() ) );
            if( Hierarchy.SizeBox )
            {
                Hierarchy.SizeBox->SlatePrepass( 1.f );
                TestTrue( TEXT( "The scene takes the size of the background texture" ), Hierarchy.SizeBox->GetDesiredSize() == FVector2D( Texture->GetSizeX(), Texture->GetSizeY() ) );
            }
            TestTrue( TEXT( "The getter returns the background texture" ), Scene->GetBackgroundTexture() == Texture );
        }

        Scene->SetBackgroundTexture( nullptr );
        Brush = &Scene->GetBackgroundBrush();
        TestTrue( TEXT( "The image displays no texture once it is cleared" ), Brush && !Brush->GetResourceObject() );
        if( Hierarchy.SizeBox )
        {
            Hierarchy.SizeBox->SlatePrepass( 1.f );
            TestTrue( TEXT( "The scene takes back the default size once the texture is cleared" ), Hierarchy.SizeBox->GetDesiredSize() == UInteractiveStoryboardScene::GetDefaultSceneSize() );
        }

        // Background color
        Scene->SetBackgroundColor( FLinearColor::Red );
        TestEqual( TEXT( "The border takes the background color" ), Hierarchy.Border->GetBorderBackgroundColor().GetSpecifiedColor(), FLinearColor::Red );
        TestEqual( TEXT( "The getter returns the background color" ), Scene->GetBackgroundColor(), FLinearColor::Red );
    }

    // Output values (protected, set through reflection like the Details panel does)
    const FName LeftValue( TEXT( "Left" ) );
    const FName RightValue( TEXT( "Right" ) );
    TestTrue( TEXT( "The output values are set" ), Tests::SetSceneOutputValues( *Scene, { LeftValue, RightValue } ) );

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
    AddExpectedMessage( TEXT( "is not one of its output values" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 2 );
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

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSceneDetailsTest, "Odyssey.InteractiveStoryboard.Scene.DetailsLayout", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSceneDetailsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    UWidgetBlueprint* Blueprint = Tests::CreateSceneBlueprint();
    if( !TestNotNull( TEXT( "The factory creates a widget blueprint" ), Blueprint ) )
        return false;

    FKismetEditorUtilities::CompileBlueprint( Blueprint );
    UObject* SceneDefaults = Blueprint->GeneratedClass ? Blueprint->GeneratedClass->GetDefaultObject() : nullptr;
    if( TestNotNull( TEXT( "The scene blueprint has class defaults" ), SceneDefaults ) )
    {
        // Same layout as a details panel, with the registered customizations
        FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( "PropertyEditor" );
        TSharedRef<IPropertyRowGenerator> RowGenerator = PropertyEditorModule.CreatePropertyRowGenerator( FPropertyRowGeneratorArgs() );
        RowGenerator->SetObjects( { SceneDefaults } );

        const TArray<TSharedRef<IDetailTreeNode>>& RootNodes = RowGenerator->GetRootTreeNodes();
        TSharedPtr<IDetailTreeNode> FirstCategory;
        for( const TSharedRef<IDetailTreeNode>& RootNode : RootNodes )
        {
            if( RootNode->GetNodeType() == EDetailNodeType::Category )
            {
                FirstCategory = RootNode;
                break;
            }
        }

        if( TestTrue( TEXT( "The details have categories" ), FirstCategory.IsValid() ) )
        {
            TestEqual( TEXT( "The Interactive Storyboard category comes first" ), FirstCategory->GetNodeName(), FInteractiveStoryboardSceneDetails::GetCategoryName() );

            TArray<TSharedRef<IDetailTreeNode>> CategoryChildren;
            FirstCategory->GetChildren( CategoryChildren );
            const TSharedRef<IDetailTreeNode>* SceneGroup = CategoryChildren.FindByPredicate( []( const TSharedRef<IDetailTreeNode>& Node ) { return Node->GetNodeName() == FName( TEXT( "Scene" ) ); } );
            if( TestNotNull( TEXT( "The category contains the Scene group" ), SceneGroup ) )
            {
                TArray<TSharedRef<IDetailTreeNode>> GroupChildren;
                ( *SceneGroup )->GetChildren( GroupChildren );

                TArray<FName> GroupPropertyNames;
                for( const TSharedRef<IDetailTreeNode>& Node : GroupChildren )
                {
                    GroupPropertyNames.Add( Node->GetNodeName() );
                }

                const FName ExpectedNames[] = { TEXT( "OutputValues" ), TEXT( "BackgroundTexture" ), TEXT( "BackgroundColor" ) };
                for( const FName& ExpectedName : ExpectedNames )
                {
                    TestTrue( FString::Printf( TEXT( "The Scene group contains %s" ), *ExpectedName.ToString() ), GroupPropertyNames.Contains( ExpectedName ) );
                }
            }
        }
    }

    Tests::DestroyTestBlueprint( Blueprint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSceneEditorSelectionTest, "Odyssey.InteractiveStoryboard.Scene.EditorSelection", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSceneEditorSelectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    // A scene opens with its root selected, so the Details panel displays the scene settings
    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprint();
    if( !TestNotNull( TEXT( "The factory creates a widget blueprint" ), SceneBlueprint ) )
        return false;

    FKismetEditorUtilities::CompileBlueprint( SceneBlueprint );
    if( FWidgetBlueprintEditor* Editor = Tests::OpenWidgetBlueprintEditor( *SceneBlueprint ) )
    {
        UUserWidget* Preview = Editor->GetPreview();
        if( TestNotNull( TEXT( "The editor of the scene has a preview" ), Preview ) )
        {
            TestTrue( TEXT( "The preview of the scene is a scene" ), Preview->IsA<UInteractiveStoryboardScene>() );
            TestEqual( TEXT( "Only the root of the scene is selected" ), Editor->GetSelectedObjects().Num(), 1 );
            TestTrue( TEXT( "The root of the scene is selected" ), Editor->GetSelectedObjects().Contains( Preview ) );
            TestEqual( TEXT( "No widget of the scene is selected" ), Editor->GetSelectedWidgets().Num(), 0 );
        }
    }
    else
    {
        AddError( TEXT( "The scene opens in the Widget Blueprint editor" ) );
    }

    Tests::CloseBlueprintEditors( *SceneBlueprint );
    Tests::DestroyTestBlueprint( SceneBlueprint );

    // Another widget blueprint keeps the default selection of the editor
    UWidgetBlueprint* WidgetBlueprint = Cast<UWidgetBlueprint>( FKismetEditorUtilities::CreateBlueprint( UUserWidget::StaticClass(), Tests::CreateTestPackage( TEXT( "Widget" ) ), TEXT( "WBP_TestWidget" ), BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass() ) );
    if( !TestNotNull( TEXT( "A widget blueprint is created" ), WidgetBlueprint ) )
        return false;

    if( FWidgetBlueprintEditor* Editor = Tests::OpenWidgetBlueprintEditor( *WidgetBlueprint ) )
    {
        TestEqual( TEXT( "Nothing is selected in another widget blueprint" ), Editor->GetSelectedObjects().Num(), 0 );
    }
    else
    {
        AddError( TEXT( "The widget blueprint opens in the Widget Blueprint editor" ) );
    }

    Tests::CloseBlueprintEditors( *WidgetBlueprint );
    Tests::DestroyTestBlueprint( WidgetBlueprint );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
