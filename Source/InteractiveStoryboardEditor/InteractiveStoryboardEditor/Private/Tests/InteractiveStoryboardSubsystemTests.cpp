// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "WidgetBlueprint.h"
#include "Widgets/SOverlay.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSubsystem.h"
#include "InteractiveStoryboardSubsystemTestListener.h"
#include "InteractiveStoryboardTestUtils.h"

FInteractiveStoryboardSceneExitedEvent
UInteractiveStoryboardSubsystemTestListener::MakeSubsystemEvent()
{
    FInteractiveStoryboardSceneExitedEvent Event;
    Event.BindDynamic( this, &UInteractiveStoryboardSubsystemTestListener::HandleSubsystemExit );
    return Event;
}

void
UInteractiveStoryboardSubsystemTestListener::HandleSubsystemExit( UInteractiveStoryboardScene* Scene, FName OutputValue, bool bIsOutputValueValid )
{
    SubsystemExits.Add( MakeExit( Scene, OutputValue, bIsOutputValueValid ) );

    if( bPlayAgainOnExit && bIsOutputValueValid && Subsystem )
    {
        Subsystem->PlayScene( Scene, MakeSubsystemEvent() );
    }
}

void
UInteractiveStoryboardSubsystemTestListener::HandleSceneExit( UInteractiveStoryboardScene* Scene, FName OutputValue )
{
    SceneExits.Add( MakeExit( Scene, OutputValue, /* bIsOutputValueValid */ true ) );
}

UInteractiveStoryboardSubsystemTestListener::FExit
UInteractiveStoryboardSubsystemTestListener::MakeExit( UInteractiveStoryboardScene* Scene, FName OutputValue, bool bIsOutputValueValid ) const
{
    FExit Exit;
    Exit.Scene = Scene;
    Exit.OutputValue = OutputValue;
    Exit.bIsOutputValueValid = bIsOutputValueValid;
    Exit.bWasInViewport = Scene && Scene->IsInViewport();
    Exit.CurrentScene = Subsystem ? Subsystem->GetCurrentScene() : nullptr;

    return Exit;
}

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/**
 * Standalone game instance, with a game world and a game viewport.
 *
 * The viewport has no window: its overlay receives the widgets added to
 * the viewport, so the test can count them.
 */
struct FTestGame
{
    /** Create the game instance, its world and its viewport. Return false on failure. */
    bool Create()
    {
        GameInstance = NewObject<UGameInstance>( GEngine );
        GameInstance->InitializeStandalone();

        FWorldContext* WorldContext = GameInstance->GetWorldContext();
        if( !WorldContext || !GameInstance->GetWorld() )
            return false;

        ViewportOverlay = SNew( SOverlay );
        ViewportClient = NewObject<UGameViewportClient>( GEngine );
        ViewportClient->SetViewportOverlayWidget( nullptr, ViewportOverlay.ToSharedRef() );
        WorldContext->GameViewport = ViewportClient;

        Subsystem = GameInstance->GetSubsystem<UInteractiveStoryboardSubsystem>();
        return Subsystem != nullptr;
    }

    /** Destroy the world, like a level change does. */
    void DestroyWorld()
    {
        if( DestroyedWorld )
            return;

        if( UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr )
        {
            World->DestroyWorld( /* bInformEngineOfWorld */ false );
            DestroyedWorld = World;
        }
    }

    /** Destroy the world, the viewport and the game instance. */
    void Destroy()
    {
        if( !GameInstance )
            return;

        DestroyWorld();

        if( FWorldContext* WorldContext = GameInstance->GetWorldContext() )
        {
            WorldContext->GameViewport = nullptr;
        }
        GameInstance->Shutdown();
        if( DestroyedWorld )
        {
            GEngine->DestroyWorldContext( DestroyedWorld );
        }

        ViewportClient->MarkAsGarbage();
        GameInstance->MarkAsGarbage();
        GameInstance = nullptr;
        Subsystem = nullptr;
    }

    /** Return the number of widgets added to the viewport. */
    int32 GetViewportWidgetCount() const
    {
        return ViewportOverlay ? ViewportOverlay->GetNumWidgets() : 0;
    }

    UGameInstance* GameInstance = nullptr;
    UGameViewportClient* ViewportClient = nullptr;
    TSharedPtr<SOverlay> ViewportOverlay;
    UInteractiveStoryboardSubsystem* Subsystem = nullptr;
    UWorld* DestroyedWorld = nullptr;
};

/** Output values of the test scenes. */
static const FName ToOutside( TEXT( "ToOutside" ) );
static const FName ToReserve( TEXT( "ToReserve" ) );

/**
 * Test game with a scene blueprint and a listener.
 *
 * The scenes are created by the game instance, like CreateWidget() in a
 * game Blueprint.
 */
struct FSubsystemTestContext
{
    /** Create the game, the scene blueprint and the listener. Return false on failure. */
    bool Create()
    {
        SceneBlueprint = CreateSceneBlueprintWithOutputs( { ToOutside, ToReserve } );
        if( !SceneBlueprint || !Game.Create() )
            return false;

        Listener = NewObject<UInteractiveStoryboardSubsystemTestListener>();
        Listener->Subsystem = Game.Subsystem;
        return true;
    }

    /** Create a scene of the scene blueprint. */
    UInteractiveStoryboardScene* CreateScene()
    {
        TSubclassOf<UInteractiveStoryboardScene> SceneClass = SceneBlueprint->GeneratedClass.Get();
        UInteractiveStoryboardScene* Scene = CreateWidget<UInteractiveStoryboardScene>( Game.GameInstance, SceneClass );
        if( Scene )
        {
            Scenes.Add( Scene );
        }

        return Scene;
    }

    /** Destroy everything. */
    void Destroy()
    {
        for( UInteractiveStoryboardScene* Scene : Scenes )
        {
            Scene->RemoveFromParent();
            Scene->MarkAsGarbage();
        }
        Game.Destroy();
        if( Listener )
        {
            Listener->MarkAsGarbage();
        }
        DestroyTestBlueprint( SceneBlueprint );
    }

    FTestGame Game;
    UWidgetBlueprint* SceneBlueprint = nullptr;
    UInteractiveStoryboardSubsystemTestListener* Listener = nullptr;
    TArray<UInteractiveStoryboardScene*> Scenes;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSubsystemPlaySceneTest, "Odyssey.InteractiveStoryboard.Subsystem.PlayScene", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSubsystemPlaySceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FSubsystemTestContext Context;
    if( !TestTrue( TEXT( "The game, the scene blueprint and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    UInteractiveStoryboardScene* Scene = Context.CreateScene();
    UInteractiveStoryboardScene* OtherScene = Context.CreateScene();
    if( TestTrue( TEXT( "The scenes are created" ), Scene && OtherScene ) )
    {
        TestNull( TEXT( "No scene is played at start" ), Subsystem->GetCurrentScene() );

        // Play a scene
        Subsystem->PlayScene( Scene, Context.Listener->MakeSubsystemEvent() );
        TestTrue( TEXT( "The played scene is the current scene" ), Subsystem->GetCurrentScene() == Scene );
        TestTrue( TEXT( "The played scene is in the viewport" ), Scene->IsInViewport() );
        TestEqual( TEXT( "The viewport displays one widget" ), Context.Game.GetViewportWidgetCount(), 1 );

        // Play another scene: it replaces the current scene
        Subsystem->PlayScene( OtherScene, Context.Listener->MakeSubsystemEvent() );
        TestTrue( TEXT( "The other scene is the current scene" ), Subsystem->GetCurrentScene() == OtherScene );
        TestFalse( TEXT( "The replaced scene is removed from the viewport" ), Scene->IsInViewport() );
        TestTrue( TEXT( "The other scene is in the viewport" ), OtherScene->IsInViewport() );
        TestEqual( TEXT( "The viewport still displays one widget" ), Context.Game.GetViewportWidgetCount(), 1 );

        // The replaced scene is notified as interrupted, once the other scene plays
        const TArray<UInteractiveStoryboardSubsystemTestListener::FExit>& Exits = Context.Listener->SubsystemExits;
        if( TestEqual( TEXT( "The replaced scene is notified once" ), Exits.Num(), 1 ) )
        {
            TestTrue( TEXT( "The replaced scene is notified as interrupted" ), Exits[0].Scene.Get() == Scene && Exits[0].OutputValue.IsNone() && !Exits[0].bIsOutputValueValid );
            TestTrue( TEXT( "The replaced scene is notified once the other scene plays" ), Exits[0].CurrentScene.Get() == OtherScene && !Exits[0].bWasInViewport );
        }

        // The replaced scene is no longer followed by the subsystem
        TestTrue( TEXT( "The replaced scene can still exit by itself" ), Scene->ExitScene( Tests::ToOutside ) );
        TestEqual( TEXT( "The exit of the replaced scene is not notified" ), Exits.Num(), 1 );
        TestTrue( TEXT( "The other scene stays the current scene" ), Subsystem->GetCurrentScene() == OtherScene );

        // Play the current scene again: it stays displayed once, and its previous event is interrupted
        Subsystem->PlayScene( OtherScene, Context.Listener->MakeSubsystemEvent() );
        TestTrue( TEXT( "The scene played again is the current scene" ), Subsystem->GetCurrentScene() == OtherScene && OtherScene->IsInViewport() );
        TestEqual( TEXT( "The viewport displays the scene played again once" ), Context.Game.GetViewportWidgetCount(), 1 );
        if( TestEqual( TEXT( "The scene played again is notified once" ), Exits.Num(), 2 ) )
        {
            TestTrue( TEXT( "The scene played again is notified as interrupted" ), Exits[1].Scene.Get() == OtherScene && !Exits[1].bIsOutputValueValid );
        }

        // No scene to play
        AddExpectedMessage( TEXT( "PlayScene: no scene to play" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1 );
        Subsystem->PlayScene( nullptr, Context.Listener->MakeSubsystemEvent() );
        TestTrue( TEXT( "Playing no scene keeps the current scene" ), Subsystem->GetCurrentScene() == OtherScene && OtherScene->IsInViewport() );
        TestEqual( TEXT( "Playing no scene interrupts nothing" ), Exits.Num(), 2 );

        // A level change interrupts the current scene
        Context.Game.DestroyWorld();
        TestNull( TEXT( "The current scene is forgotten with its world" ), Subsystem->GetCurrentScene() );
        if( TestEqual( TEXT( "The scene of the cleaned up world is notified once" ), Exits.Num(), 3 ) )
        {
            TestTrue( TEXT( "The scene of the cleaned up world is notified as interrupted" ), Exits[2].Scene.Get() == OtherScene && Exits[2].OutputValue.IsNone() && !Exits[2].bIsOutputValueValid );
        }
    }

    Context.Destroy();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardSubsystemExitSceneTest, "Odyssey.InteractiveStoryboard.Subsystem.ExitScene", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardSubsystemExitSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FSubsystemTestContext Context;
    if( !TestTrue( TEXT( "The game, the scene blueprint and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    UInteractiveStoryboardSubsystemTestListener* Listener = Context.Listener;
    UInteractiveStoryboardScene* Scene = Context.CreateScene();
    if( TestNotNull( TEXT( "The scene is created" ), Scene ) )
    {
        Scene->OnSceneExited.AddDynamic( Listener, &UInteractiveStoryboardSubsystemTestListener::HandleSceneExit );

        // No scene to exit
        AddExpectedMessage( TEXT( "ExitScene: no scene is played" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1 );
        TestFalse( TEXT( "Nothing exits without current scene" ), Subsystem->ExitScene( Tests::ToOutside ) );

        // Invalid output value: the scene stays displayed
        Subsystem->PlayScene( Scene, Listener->MakeSubsystemEvent() );
        AddExpectedMessage( TEXT( "is not one of its output values" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1 );
        TestFalse( TEXT( "The scene does not exit with an invalid value" ), Subsystem->ExitScene( TEXT( "ToNowhere" ) ) );
        TestTrue( TEXT( "After an invalid value, the scene stays current and displayed" ), Subsystem->GetCurrentScene() == Scene && Scene->IsInViewport() );
        TestEqual( TEXT( "After an invalid value, nothing is notified" ), Listener->SubsystemExits.Num() + Listener->SceneExits.Num(), 0 );

        // Exit through the subsystem
        TestTrue( TEXT( "The scene exits through the subsystem" ), Subsystem->ExitScene( Tests::ToReserve ) );
        if( TestEqual( TEXT( "The scene notifies its listeners once" ), Listener->SceneExits.Num(), 1 ) )
        {
            const UInteractiveStoryboardSubsystemTestListener::FExit& Exit = Listener->SceneExits[0];
            TestTrue( TEXT( "The scene notifies its exit with its output value" ), Exit.Scene.Get() == Scene && Exit.OutputValue == Tests::ToReserve );
            TestFalse( TEXT( "The scene is removed from the viewport before its listeners are notified" ), Exit.bWasInViewport );
        }
        if( TestEqual( TEXT( "The event of PlayScene is called once" ), Listener->SubsystemExits.Num(), 1 ) )
        {
            const UInteractiveStoryboardSubsystemTestListener::FExit& Exit = Listener->SubsystemExits[0];
            TestTrue( TEXT( "The event receives the scene and its output value" ), Exit.Scene.Get() == Scene && Exit.OutputValue == Tests::ToReserve );
            TestTrue( TEXT( "The event receives a valid output value" ), Exit.bIsOutputValueValid );
            TestFalse( TEXT( "The scene is removed from the viewport before the event" ), Exit.bWasInViewport );
            TestFalse( TEXT( "The scene is no longer current during the event" ), Exit.CurrentScene.IsValid() );
        }
        TestNull( TEXT( "No scene is current after the exit" ), Subsystem->GetCurrentScene() );
        TestEqual( TEXT( "The viewport is empty after the exit" ), Context.Game.GetViewportWidgetCount(), 0 );

        // Exit through the scene itself: the subsystem follows it the same way
        Subsystem->PlayScene( Scene, Listener->MakeSubsystemEvent() );
        TestTrue( TEXT( "The scene exits by itself" ), Scene->ExitScene( Tests::ToOutside ) );
        if( TestEqual( TEXT( "After an exit of the scene itself, the event of PlayScene is called" ), Listener->SubsystemExits.Num(), 2 ) )
        {
            TestTrue( TEXT( "The event receives the valid output value of the scene" ), Listener->SubsystemExits[1].OutputValue == Tests::ToOutside && Listener->SubsystemExits[1].bIsOutputValueValid );
            TestFalse( TEXT( "The scene is removed from the viewport before the event" ), Listener->SubsystemExits[1].bWasInViewport );
        }
        TestTrue( TEXT( "After an exit of the scene itself, no scene is current or displayed" ), !Subsystem->GetCurrentScene() && !Scene->IsInViewport() );

        // The exit event plays the same scene again
        Listener->bPlayAgainOnExit = true;
        Subsystem->PlayScene( Scene, Listener->MakeSubsystemEvent() );
        TestTrue( TEXT( "The scene exits, then is played again" ), Subsystem->ExitScene( Tests::ToOutside ) );
        TestEqual( TEXT( "The event is called once for this exit" ), Listener->SubsystemExits.Num(), 3 );
        TestTrue( TEXT( "The scene played again from the event is current and displayed" ), Subsystem->GetCurrentScene() == Scene && Scene->IsInViewport() );
        TestEqual( TEXT( "The scene played again is displayed once" ), Context.Game.GetViewportWidgetCount(), 1 );

        // The scene played again is followed once, by its new event
        Listener->bPlayAgainOnExit = false;
        TestTrue( TEXT( "The scene played again exits" ), Subsystem->ExitScene( Tests::ToReserve ) );
        TestEqual( TEXT( "The scene played again notifies its exit once" ), Listener->SubsystemExits.Num(), 4 );
        TestTrue( TEXT( "After the last exit, no scene is current or displayed" ), !Subsystem->GetCurrentScene() && Context.Game.GetViewportWidgetCount() == 0 );
    }

    Context.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
