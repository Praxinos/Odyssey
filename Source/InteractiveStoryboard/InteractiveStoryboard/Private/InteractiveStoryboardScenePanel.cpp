// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardScenePanel.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardErrors.h"
#include "InteractiveStoryboardModule.h"
#include "InteractiveStoryboardScene.h"

using Odyssey::InteractiveStoryboard::ReportError;

UInteractiveStoryboardScenePanel::UInteractiveStoryboardScenePanel( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
}

//static
FName
UInteractiveStoryboardScenePanel::GetEnterValue()
{
    static const FName EnterValue( TEXT( "Enter" ) );
    return EnterValue;
}

TSubclassOf<UInteractiveStoryboardScene>
UInteractiveStoryboardScenePanel::GetSceneClass() const
{
    return SceneClass;
}

void
UInteractiveStoryboardScenePanel::SetSceneClass( TSubclassOf<UInteractiveStoryboardScene> InSceneClass )
{
    SceneClass = InSceneClass;
}

UInteractiveStoryboardScene*
UInteractiveStoryboardScenePanel::CreateScene( UObject* WorldContextObject, APlayerController* OwningPlayer ) const
{
    UClass* Class = SceneClass.Get();
    if( !Class || Class->HasAnyClassFlags( CLASS_Abstract ) )
    {
        ReportError( FString::Printf( TEXT( "Scene panel '%s' cannot create its scene: it has no scene class, or an abstract one" ), *GetDisplayName().ToString() ), { GetTypedOuter<UInteractiveStoryboardBoard>(), Class } );
        return nullptr;
    }

    // Same creation as the Create Widget node: owned by the player if any, else by the world of the context
    return Cast<UInteractiveStoryboardScene>( UWidgetBlueprintLibrary::Create( WorldContextObject, Class, OwningPlayer ) );
}

UObject*
UInteractiveStoryboardScenePanel::GetContent() const //override
{
    return SceneClass.Get();
}

TArray<FName>
UInteractiveStoryboardScenePanel::GetInputValues() const //override
{
    return { GetEnterValue() };
}

TArray<FName>
UInteractiveStoryboardScenePanel::GetOutputValues() const //override
{
    const UInteractiveStoryboardScene* SceneDefaults = SceneClass ? SceneClass->GetDefaultObject<UInteractiveStoryboardScene>() : nullptr;
    return SceneDefaults ? SceneDefaults->GetOutputValues() : TArray<FName>();
}
