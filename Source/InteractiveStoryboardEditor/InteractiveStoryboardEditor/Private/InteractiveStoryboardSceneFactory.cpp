// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardSceneFactory.h"

#include "AssetTypeCategories.h"
#include "Components/CanvasPanel.h"
#include "IAssetTools.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditorSubsystem.h"

#include "InteractiveStoryboardScene.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardSceneFactory"

UInteractiveStoryboardSceneFactory::UInteractiveStoryboardSceneFactory( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
    SupportedClass = UWidgetBlueprint::StaticClass();
    bCreateNew = true;
    bEditAfterNew = true;
}

UObject*
UInteractiveStoryboardSceneFactory::FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn, FName CallingContext ) //override
{
    // The hierarchy around the content is built natively by the scene: the content only needs a canvas root
    // The registration and the compilation are handled by the calling framework, like for UWidgetBlueprintFactory
    UWidgetBlueprint* Blueprint = UWidgetBlueprintEditorSubsystem::CreateWidgetBlueprint( InParent, Name, BPTYPE_Normal, UInteractiveStoryboardScene::StaticClass(), UCanvasPanel::StaticClass(), CallingContext, /* bRegisterAndCompile */ false );
    if( Blueprint )
    {
        Blueprint->SetFlags( Flags );
    }

    return Blueprint;
}

UObject*
UInteractiveStoryboardSceneFactory::FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn ) //override
{
    return FactoryCreateNew( Class, InParent, Name, Flags, Context, Warn, NAME_None );
}

FText
UInteractiveStoryboardSceneFactory::GetDisplayName() const //override
{
    return LOCTEXT( "display-name", "Interactive Storyboard Scene" );
}

FText
UInteractiveStoryboardSceneFactory::GetToolTip() const //override
{
    return LOCTEXT( "tooltip", "Create a Widget Blueprint used as a scene of an interactive storyboard" );
}

uint32
UInteractiveStoryboardSceneFactory::GetMenuCategories() const //override
{
    // Same category as the other Odyssey assets (registered if needed)
    return IAssetTools::Get().RegisterAdvancedAssetCategory( FName( TEXT( "Odyssey" ) ), LOCTEXT( "asset-category.name", "Odyssey" ) );
}

const TArray<FText>&
UInteractiveStoryboardSceneFactory::GetMenuCategorySubMenus() const //override
{
    static const TArray<FText> SubMenus { LOCTEXT( "sub-menu.interactive-storyboard", "Interactive Storyboard" ) };
    return SubMenus;
}

FString
UInteractiveStoryboardSceneFactory::GetDefaultNewAssetName() const //override
{
    return TEXT( "NewScene" );
}

#undef LOCTEXT_NAMESPACE
