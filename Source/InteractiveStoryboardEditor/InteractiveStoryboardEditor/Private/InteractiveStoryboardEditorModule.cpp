// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardEditorModule.h"

#include "WidgetBlueprint.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneTreeBuilder.h"

namespace Odyssey
{
namespace InteractiveStoryboard
{

void
FInteractiveStoryboardEditorModule::StartupModule()
{
    IUMGEditorModule& UMGEditorModule = FModuleManager::LoadModuleChecked<IUMGEditorModule>( "UMGEditor" );
    WidgetBlueprintCreatedHandle = UMGEditorModule.OnWidgetBlueprintCreated().AddRaw( this, &FInteractiveStoryboardEditorModule::OnWidgetBlueprintCreated );
}

void
FInteractiveStoryboardEditorModule::ShutdownModule()
{
    if( IUMGEditorModule* UMGEditorModule = FModuleManager::GetModulePtr<IUMGEditorModule>( "UMGEditor" ) )
    {
        UMGEditorModule->OnWidgetBlueprintCreated().Remove( WidgetBlueprintCreatedHandle );
    }

    WidgetBlueprintCreatedHandle.Reset();
}

void
FInteractiveStoryboardEditorModule::OnWidgetBlueprintCreated( IUMGEditorModule::FWidgetBlueprintCreatedArgs Args )
{
    if( !Args.Blueprint || !Args.ParentClass || !Args.ParentClass->IsChildOf<UInteractiveStoryboardScene>() )
        return;

    BuildDefaultSceneWidgetTree( *Args.Blueprint );
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

IMPLEMENT_MODULE( Odyssey::InteractiveStoryboard::FInteractiveStoryboardEditorModule, InteractiveStoryboardEditor )
