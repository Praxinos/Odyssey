// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardSubsystem.h"

#include "Engine/World.h"

#include "InteractiveStoryboardModule.h"
#include "InteractiveStoryboardScene.h"

void
UInteractiveStoryboardSubsystem::Initialize( FSubsystemCollectionBase& Collection )
{
    Super::Initialize( Collection );

    WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject( this, &UInteractiveStoryboardSubsystem::HandleWorldCleanup );
}

void
UInteractiveStoryboardSubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldCleanup.Remove( WorldCleanupHandle );
    InterruptCurrentScene();

    Super::Deinitialize();
}

void
UInteractiveStoryboardSubsystem::PlayScene( UInteractiveStoryboardScene* Scene, FInteractiveStoryboardSceneExitedEvent OnSceneExited )
{
    if( !Scene )
    {
        UE_LOG( LogInteractiveStoryboard, Warning, TEXT( "PlayScene: no scene to play" ) );
        return;
    }

    // Replaced scene, even if it is the same scene: its event is called as interrupted
    UInteractiveStoryboardScene* PreviousScene = CurrentScene.Get();
    FInteractiveStoryboardSceneExitedEvent PreviousEvent = CurrentSceneExitedEvent;
    if( PreviousScene )
    {
        ReleaseCurrentScene();
        PreviousScene->RemoveFromParent();
    }

    // The scene may be displayed elsewhere: a widget cannot be added twice
    Scene->RemoveFromParent();
    Scene->AddToViewport();

    CurrentScene = Scene;
    CurrentSceneExitedEvent = OnSceneExited;
    Scene->OnSceneExited.AddUniqueDynamic( this, &UInteractiveStoryboardSubsystem::HandleSceneExited );

    // Called once the new scene plays, so a scene played from the event wins
    if( PreviousScene )
    {
        PreviousEvent.ExecuteIfBound( PreviousScene, NAME_None, /* bIsOutputValueValid */ false );
    }
}

bool
UInteractiveStoryboardSubsystem::ExitScene( FName OutputValue )
{
    UInteractiveStoryboardScene* Scene = CurrentScene.Get();
    if( !Scene )
    {
        UE_LOG( LogInteractiveStoryboard, Warning, TEXT( "ExitScene: no scene is played, '%s' is ignored" ), *OutputValue.ToString() );
        return false;
    }

    // Checked first, so an invalid value leaves the scene displayed
    if( !Scene->IsOutputValue( OutputValue ) )
    {
        UE_LOG( LogInteractiveStoryboard, Warning, TEXT( "ExitScene: scene '%s' cannot exit with '%s': this value is not one of its output values" ), *Scene->GetName(), *OutputValue.ToString() );
        return false;
    }

    // Removed before the notification, so the listeners see the scene gone and can play it again
    Scene->RemoveFromParent();

    // Notify the listeners of the scene, then HandleSceneExited() calls the event of PlayScene()
    return Scene->ExitScene( OutputValue );
}

UInteractiveStoryboardScene*
UInteractiveStoryboardSubsystem::GetCurrentScene() const
{
    return CurrentScene.Get();
}

void
UInteractiveStoryboardSubsystem::HandleSceneExited( UInteractiveStoryboardScene* Scene, FName OutputValue )
{
    if( !Scene || Scene != CurrentScene.Get() )
        return;

    // Released before the event, so the event can play another scene, or the same one again
    FInteractiveStoryboardSceneExitedEvent Event = CurrentSceneExitedEvent;
    ReleaseCurrentScene();

    // Already done by ExitScene() of the subsystem, but not by ExitScene() of the scene
    Scene->RemoveFromParent();

    Event.ExecuteIfBound( Scene, OutputValue, /* bIsOutputValueValid */ true );
}

void
UInteractiveStoryboardSubsystem::HandleWorldCleanup( UWorld* World, bool bSessionEnded, bool bCleanupResources )
{
    UInteractiveStoryboardScene* Scene = CurrentScene.Get();
    if( Scene && Scene->GetWorld() == World )
    {
        InterruptCurrentScene();
    }
}

void
UInteractiveStoryboardSubsystem::InterruptCurrentScene()
{
    UInteractiveStoryboardScene* Scene = CurrentScene.Get();
    if( !Scene )
    {
        ReleaseCurrentScene();
        return;
    }

    // Released before the event, like an exit
    FInteractiveStoryboardSceneExitedEvent Event = CurrentSceneExitedEvent;
    ReleaseCurrentScene();

    Event.ExecuteIfBound( Scene, NAME_None, /* bIsOutputValueValid */ false );
}

void
UInteractiveStoryboardSubsystem::ReleaseCurrentScene()
{
    if( UInteractiveStoryboardScene* Scene = CurrentScene.Get() )
    {
        Scene->OnSceneExited.RemoveDynamic( this, &UInteractiveStoryboardSubsystem::HandleSceneExited );
    }

    CurrentScene.Reset();
    CurrentSceneExitedEvent.Unbind();
}
