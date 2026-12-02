// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneFactory.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Flags of the Interactive Storyboard automation tests. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Create an empty transient package for a test asset. */
inline UPackage*
CreateTestPackage( const TCHAR* BaseName )
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/InteractiveStoryboardTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    return Package;
}

/** Create a scene blueprint through the Content Browser factory, in an empty transient package. */
inline UWidgetBlueprint*
CreateSceneBlueprint()
{
    UInteractiveStoryboardSceneFactory* Factory = NewObject<UInteractiveStoryboardSceneFactory>();
    return Cast<UWidgetBlueprint>( Factory->FactoryCreateNew( UWidgetBlueprint::StaticClass(), CreateTestPackage( TEXT( "Scene" ) ), TEXT( "WBP_TestScene" ), RF_Public | RF_Standalone | RF_Transient, nullptr, GWarn ) );
}

/**
 * Set the output values of a scene, like the Details panel does.
 *
 * Return false if the OutputValues property is not found.
 */
inline bool
SetSceneOutputValues( UInteractiveStoryboardScene& Scene, const TArray<FName>& OutputValues )
{
    FArrayProperty* OutputValuesProperty = FindFProperty<FArrayProperty>( UInteractiveStoryboardScene::StaticClass(), TEXT( "OutputValues" ) );
    if( !OutputValuesProperty )
        return false;

    *OutputValuesProperty->ContainerPtrToValuePtr<TArray<FName>>( &Scene ) = OutputValues;
    return true;
}

/** Create a compiled scene blueprint with output values. */
inline UWidgetBlueprint*
CreateSceneBlueprintWithOutputs( const TArray<FName>& OutputValues )
{
    UWidgetBlueprint* SceneBlueprint = CreateSceneBlueprint();
    if( !SceneBlueprint )
        return nullptr;

    FKismetEditorUtilities::CompileBlueprint( SceneBlueprint );
    UInteractiveStoryboardScene* SceneDefaults = SceneBlueprint->GeneratedClass ? SceneBlueprint->GeneratedClass->GetDefaultObject<UInteractiveStoryboardScene>() : nullptr;
    if( !SceneDefaults || !SetSceneOutputValues( *SceneDefaults, OutputValues ) )
        return nullptr;

    // Compile again, so the instances get the new defaults (only the properties differing at compilation are copied)
    FKismetEditorUtilities::CompileBlueprint( SceneBlueprint );

    return SceneBlueprint;
}

/** Destroy a test blueprint and its generated class. */
inline void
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

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
