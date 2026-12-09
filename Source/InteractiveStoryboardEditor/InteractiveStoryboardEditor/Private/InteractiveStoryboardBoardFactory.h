// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"

#include "InteractiveStoryboardBoardFactory.generated.h"

/**
 * Factory of the boards of interactive storyboards.
 *
 * Add an "Interactive Storyboard Board" entry in the Odyssey category
 * of the Content Browser, next to the scenes.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( HideCategories = Object )
class UInteractiveStoryboardBoardFactory
    : public UFactory
{
    GENERATED_BODY()

public:
    UInteractiveStoryboardBoardFactory( const FObjectInitializer& ObjectInitializer );

public:
    virtual UObject* FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn ) override;
    virtual FText GetDisplayName() const override;
    virtual FText GetToolTip() const override;
    virtual uint32 GetMenuCategories() const override;
    virtual const TArray<FText>& GetMenuCategorySubMenus() const override;
    virtual FString GetDefaultNewAssetName() const override;
};
