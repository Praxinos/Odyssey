// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardAssetTypeActions.h"

#include "InteractiveStoryboardBoard.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardAssetTypeActions"

namespace Odyssey
{
namespace InteractiveStoryboard
{

FInteractiveStoryboardBoardAssetTypeActions::FInteractiveStoryboardBoardAssetTypeActions( EAssetTypeCategories::Type InAssetCategory )
    : AssetCategory( InAssetCategory )
{
}

FText
FInteractiveStoryboardBoardAssetTypeActions::GetName() const //override
{
    return LOCTEXT( "name", "Interactive Storyboard Board" );
}

FColor
FInteractiveStoryboardBoardAssetTypeActions::GetTypeColor() const //override
{
    return FColor( 70, 160, 200 );
}

UClass*
FInteractiveStoryboardBoardAssetTypeActions::GetSupportedClass() const //override
{
    return UInteractiveStoryboardBoard::StaticClass();
}

uint32
FInteractiveStoryboardBoardAssetTypeActions::GetCategories() //override
{
    return AssetCategory;
}

const TArray<FText>&
FInteractiveStoryboardBoardAssetTypeActions::GetSubMenus() const //override
{
    static const TArray<FText> SubMenus { LOCTEXT( "sub-menu.interactive-storyboard", "Interactive Storyboard" ) };
    return SubMenus;
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
