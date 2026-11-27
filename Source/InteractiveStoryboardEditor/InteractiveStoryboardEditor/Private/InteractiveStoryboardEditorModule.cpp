// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardEditorModule.h"

#include "PropertyEditorModule.h"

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
}

void
FInteractiveStoryboardEditorModule::ShutdownModule()
{
    if( FPropertyEditorModule* PropertyEditorModule = FModuleManager::GetModulePtr<FPropertyEditorModule>( "PropertyEditor" ) )
    {
        PropertyEditorModule->UnregisterCustomClassLayout( UInteractiveStoryboardScene::StaticClass()->GetFName() );
        PropertyEditorModule->NotifyCustomizationModuleChanged();
    }
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

IMPLEMENT_MODULE( Odyssey::InteractiveStoryboard::FInteractiveStoryboardEditorModule, InteractiveStoryboardEditor )
