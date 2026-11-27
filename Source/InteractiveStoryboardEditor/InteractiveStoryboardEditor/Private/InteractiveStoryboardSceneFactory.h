// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"

#include "InteractiveStoryboardSceneFactory.generated.h"

/**
 * Factory of the Widget Blueprints deriving from
 * UInteractiveStoryboardScene.
 *
 * Add an "Interactive Storyboard Scene" entry in the Odyssey category
 * of the Content Browser. The default scene hierarchy is built by
 * FInteractiveStoryboardEditorModule when the blueprint is created.
 *
 * @note UHT does not support reflected types inside C++ namespaces, so
 *       this class stays in the global namespace.
 */
UCLASS( HideCategories = Object )
class UInteractiveStoryboardSceneFactory
    : public UFactory
{
    GENERATED_BODY()

public:
    UInteractiveStoryboardSceneFactory( const FObjectInitializer& ObjectInitializer );

public:
    //~ Begin UFactory
    virtual UObject* FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn, FName CallingContext ) override;
    virtual UObject* FactoryCreateNew( UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn ) override;
    virtual FText GetDisplayName() const override;
    virtual FText GetToolTip() const override;
    virtual uint32 GetMenuCategories() const override;
    virtual const TArray<FText>& GetMenuCategorySubMenus() const override;
    virtual FString GetDefaultNewAssetName() const override;
    //~ End UFactory
};
