// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "AssetTypeActions_Base.h"
#include "AssetTypeCategories.h"
#include "CoreMinimal.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

/**
 * Asset type actions of the boards of interactive storyboards.
 *
 * Give the boards a name, a color and a category in the Content
 * Browser. A board opens in the board editor (see
 * IInteractiveStoryboardBoardEditorModule).
 */
class FInteractiveStoryboardBoardAssetTypeActions
    : public FAssetTypeActions_Base
{
public:
    FInteractiveStoryboardBoardAssetTypeActions( EAssetTypeCategories::Type InAssetCategory );

public:
    //~ Begin IAssetTypeActions
    virtual FText GetName() const override;
    virtual FColor GetTypeColor() const override;
    virtual UClass* GetSupportedClass() const override;
    virtual uint32 GetCategories() override;
    virtual const TArray<FText>& GetSubMenus() const override;
    virtual void OpenAssetEditor( const TArray<UObject*>& InObjects, TSharedPtr<IToolkitHost> EditWithinLevelEditor = TSharedPtr<IToolkitHost>() ) override;
    //~ End IAssetTypeActions

private:
    /** Category of the boards in the Content Browser. */
    EAssetTypeCategories::Type AssetCategory;
};

} // namespace InteractiveStoryboard
} // namespace Odyssey
