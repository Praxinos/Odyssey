// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardFactory.h"

#include "AssetTypeCategories.h"
#include "IAssetTools.h"

#include "InteractiveStoryboardBoard.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardFactory"

UInteractiveStoryboardBoardFactory::UInteractiveStoryboardBoardFactory( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
    SupportedClass = UInteractiveStoryboardBoard::StaticClass();
    bCreateNew = true;
    bEditAfterNew = true;
}

UObject*
UInteractiveStoryboardBoardFactory::FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn ) //override
{
    return NewObject<UInteractiveStoryboardBoard>( InParent, Class, Name, Flags );
}

FText
UInteractiveStoryboardBoardFactory::GetDisplayName() const //override
{
    return LOCTEXT( "display-name", "Interactive Storyboard Board" );
}

FText
UInteractiveStoryboardBoardFactory::GetToolTip() const //override
{
    return LOCTEXT( "tooltip", "Create a board of an interactive storyboard, linking scenes and other boards" );
}

uint32
UInteractiveStoryboardBoardFactory::GetMenuCategories() const //override
{
    // Same category as the other Odyssey assets (registered if needed)
    return IAssetTools::Get().RegisterAdvancedAssetCategory( FName( TEXT( "Odyssey" ) ), LOCTEXT( "asset-category.name", "Odyssey" ) );
}

const TArray<FText>&
UInteractiveStoryboardBoardFactory::GetMenuCategorySubMenus() const //override
{
    static const TArray<FText> SubMenus { LOCTEXT( "sub-menu.interactive-storyboard", "Interactive Storyboard" ) };
    return SubMenus;
}

FString
UInteractiveStoryboardBoardFactory::GetDefaultNewAssetName() const //override
{
    return TEXT( "NewBoard" );
}

#undef LOCTEXT_NAMESPACE
