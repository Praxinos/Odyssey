// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardEditorModule.h"

#include "AssetToolsModule.h"
#include "Blueprint/UserWidget.h"
#include "EdGraphUtilities.h"
#include "Editor.h"
#include "IAssetTools.h"
#include "Misc/CoreDelegates.h"
#include "PropertyEditorModule.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "WidgetBlueprint.h"
#include "WidgetBlueprintEditor.h"

#include "InteractiveStoryboardBoardAssetTypeActions.h"
#include "InteractiveStoryboardBoardNodeRefresher.h"
#include "InteractiveStoryboardPinFactory.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneDetails.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

void
FInteractiveStoryboardEditorModule::StartupModule()
{
    FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( "PropertyEditor" );
    PropertyEditorModule.RegisterCustomClassLayout( UInteractiveStoryboardScene::StaticClass()->GetFName(), FOnGetDetailCustomizationInstance::CreateStatic( &FInteractiveStoryboardSceneDetails::MakeInstance ) );
    PropertyEditorModule.NotifyCustomizationModuleChanged();

    RegisterAssetTypeActions();

    PinFactory = MakeShared<FInteractiveStoryboardPinFactory>();
    FEdGraphUtilities::RegisterVisualPinFactory( PinFactory );

    BoardNodeRefresher = MakeShared<FInteractiveStoryboardBoardNodeRefresher>();
    BoardNodeRefresher->Register();

    // The module starts before the editor exists (Default loading phase)
    if( GEditor )
    {
        RegisterAssetEditorOpened();
    }
    else
    {
        PostEngineInitHandle = FCoreDelegates::GetOnPostEngineInit().AddRaw( this, &FInteractiveStoryboardEditorModule::RegisterAssetEditorOpened );
    }
}

void
FInteractiveStoryboardEditorModule::ShutdownModule()
{
    FCoreDelegates::GetOnPostEngineInit().Remove( PostEngineInitHandle );
    PostEngineInitHandle.Reset();

    if( UAssetEditorSubsystem* AssetEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr )
    {
        AssetEditorSubsystem->OnAssetEditorOpened().Remove( AssetEditorOpenedHandle );
    }
    AssetEditorOpenedHandle.Reset();

    BoardNodeRefresher.Reset();

    if( PinFactory.IsValid() )
    {
        FEdGraphUtilities::UnregisterVisualPinFactory( PinFactory );
        PinFactory.Reset();
    }

    UnregisterAssetTypeActions();

    if( FPropertyEditorModule* PropertyEditorModule = FModuleManager::GetModulePtr<FPropertyEditorModule>( "PropertyEditor" ) )
    {
        PropertyEditorModule->UnregisterCustomClassLayout( UInteractiveStoryboardScene::StaticClass()->GetFName() );
        PropertyEditorModule->NotifyCustomizationModuleChanged();
    }
}

void
FInteractiveStoryboardEditorModule::RegisterAssetTypeActions()
{
    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>( "AssetTools" ).Get();

    // Same category as the other Odyssey assets (registered if needed)
    const EAssetTypeCategories::Type AssetCategory = AssetTools.RegisterAdvancedAssetCategory( FName( TEXT( "Odyssey" ) ), NSLOCTEXT( "InteractiveStoryboardEditorModule", "asset-category.name", "Odyssey" ) );

    BoardAssetTypeActions = MakeShared<FInteractiveStoryboardBoardAssetTypeActions>( AssetCategory );
    AssetTools.RegisterAssetTypeActions( BoardAssetTypeActions.ToSharedRef() );
}

void
FInteractiveStoryboardEditorModule::UnregisterAssetTypeActions()
{
    if( !BoardAssetTypeActions.IsValid() )
        return;

    if( FAssetToolsModule* AssetToolsModule = FModuleManager::GetModulePtr<FAssetToolsModule>( "AssetTools" ) )
    {
        AssetToolsModule->Get().UnregisterAssetTypeActions( BoardAssetTypeActions.ToSharedRef() );
    }
    BoardAssetTypeActions.Reset();
}

void
FInteractiveStoryboardEditorModule::RegisterAssetEditorOpened()
{
    FCoreDelegates::GetOnPostEngineInit().Remove( PostEngineInitHandle );
    PostEngineInitHandle.Reset();

    UAssetEditorSubsystem* AssetEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
    if( !AssetEditorSubsystem || AssetEditorOpenedHandle.IsValid() )
        return;

    // Broadcast once the editor is fully initialized (OnAssetOpenedInEditor is broadcast before the Widget Blueprint editor creates its preview)
    AssetEditorOpenedHandle = AssetEditorSubsystem->OnAssetEditorOpened().AddRaw( this, &FInteractiveStoryboardEditorModule::OnAssetEditorOpened );
}

void
FInteractiveStoryboardEditorModule::OnAssetEditorOpened( UObject* Asset )
{
    const UWidgetBlueprint* WidgetBlueprint = Cast<UWidgetBlueprint>( Asset );
    if( !WidgetBlueprint || !WidgetBlueprint->GeneratedClass || !WidgetBlueprint->GeneratedClass->IsChildOf<UInteractiveStoryboardScene>() )
        return;

    UAssetEditorSubsystem* AssetEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
    IAssetEditorInstance* AssetEditor = AssetEditorSubsystem ? AssetEditorSubsystem->FindEditorForAsset( Asset, /* bFocusIfOpen */ false ) : nullptr;

    // No RTTI on the asset editors: the name tells the editor type (FWidgetBlueprintEditor::GetToolkitFName())
    // (Hardcoded value because FWidgetBlueprintEditor::GetToolkitFName() is not a static function)
    if( !AssetEditor || AssetEditor->GetEditorName() != FName( TEXT( "WidgetBlueprintEditor" ) ) )
        return;

    FWidgetBlueprintEditor* WidgetBlueprintEditor = static_cast<FWidgetBlueprintEditor*>( AssetEditor );
    UUserWidget* Preview = WidgetBlueprintEditor->GetPreview();
    if( !Preview || !WidgetBlueprintEditor->GetSelectedWidgets().IsEmpty() || !WidgetBlueprintEditor->GetSelectedObjects().IsEmpty() )
        return;

    // Like a click on the root of the Hierarchy panel (FHierarchyRoot::OnSelection())
    WidgetBlueprintEditor->SelectObjects( { Preview } );
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

IMPLEMENT_MODULE( Odyssey::InteractiveStoryboard::FInteractiveStoryboardEditorModule, InteractiveStoryboardEditor )
