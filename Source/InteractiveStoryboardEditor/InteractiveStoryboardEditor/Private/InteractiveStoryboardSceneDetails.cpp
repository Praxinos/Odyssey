// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardSceneDetails.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "IDetailGroup.h"
#include "ObjectEditorUtils.h"
#include "PropertyHandle.h"
#include "UObject/UnrealType.h"

#include "InteractiveStoryboardScene.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

//static
FName
FInteractiveStoryboardSceneDetails::GetCategoryName()
{
    return FName( TEXT( "Interactive Storyboard" ) );
}

//static
TSharedRef<IDetailCustomization>
FInteractiveStoryboardSceneDetails::MakeInstance()
{
    return MakeShared<FInteractiveStoryboardSceneDetails>();
}

void
FInteractiveStoryboardSceneDetails::CustomizeDetails( IDetailLayoutBuilder& DetailBuilder ) //override
{
    const FName CategoryName = GetCategoryName();
    const FString CategoryPrefix = CategoryName.ToString() + TEXT( "|" );

    // Important is the highest priority available to a class category, so it comes before the UMG categories
    IDetailCategoryBuilder& Category = DetailBuilder.EditCategory( CategoryName, FText::GetEmpty(), ECategoryPriority::Important );
    Category.InitiallyCollapsed( false );

    // Subcategories are collapsed by default: replace each of them by a group expanded by default
    TMap<FString, IDetailGroup*> Groups;
    UClass* SceneClass = UInteractiveStoryboardScene::StaticClass();
    for( TFieldIterator<FProperty> PropertyIterator( SceneClass ); PropertyIterator; ++PropertyIterator )
    {
        const FProperty* Property = *PropertyIterator;
        const FString PropertyCategory = FObjectEditorUtils::GetCategory( Property );
        if( !PropertyCategory.StartsWith( CategoryPrefix ) )
            continue;

        // Properties not shown in the details (like events) have no valid handle
        TSharedRef<IPropertyHandle> PropertyHandle = DetailBuilder.GetProperty( Property->GetFName(), SceneClass );
        if( !PropertyHandle->IsValidHandle() )
            continue;

        const FString SubCategory = PropertyCategory.RightChop( CategoryPrefix.Len() );
        IDetailGroup*& Group = Groups.FindOrAdd( SubCategory );
        if( !Group )
        {
            Group = &Category.AddGroup( FName( *SubCategory ), FText::FromString( SubCategory ), /* bForAdvanced */ false, /* bStartExpanded */ true );
        }

        Group->AddPropertyRow( PropertyHandle );
    }
}

} // namespace InteractiveStoryboard
} // namespace Odyssey
