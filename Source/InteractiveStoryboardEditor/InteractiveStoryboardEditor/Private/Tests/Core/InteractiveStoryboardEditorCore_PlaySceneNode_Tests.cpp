// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/UserWidget.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSubsystem.h"
#include "K2Node_InteractiveStoryboardPlayScene.h"
#include "Tests/InteractiveStoryboardEditorNodeTestUtils.h"
#include "Tests/InteractiveStoryboardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlaySceneNodePinsTest, "Odyssey.InteractiveStoryboard.PlaySceneNode.Pins", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlaySceneNodePinsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName ToOutside( TEXT( "ToOutside" ) );
    const FName ToReserve( TEXT( "ToReserve" ) );

    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprintWithOutputs( { ToOutside, ToReserve } );
    if( !TestNotNull( TEXT( "The scene blueprint is created" ), SceneBlueprint ) )
        return false;

    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene> Listener = Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>( SceneBlueprint->GeneratedClass );
    UK2Node_InteractiveStoryboardPlayScene* Node = Listener.Node;
    if( TestTrue( TEXT( "The listener blueprint is created" ), Listener.Blueprint && Node ) )
    {
        TestTrue( TEXT( "The scene class is deduced from the connected pin" ), Node->GetSceneClass() == SceneBlueprint->GeneratedClass );
        TestEqual( TEXT( "The node displays the latent clock in its corner" ), Node->GetCornerIcon(), FName( TEXT( "Graph.Latent.LatentIcon" ) ) );
        TestEqual( TEXT( "The tooltip heading of the node is Latent" ), Node->GetToolTipHeading().ToString(), FString( TEXT( "Latent" ) ) );
        TestTrue( TEXT( "The node is latent for the macros" ), Node->IsLatentForMacros() );
        TestTrue( TEXT( "The node has a pin per output value" ), Node->GetOutputPin( ToOutside ) && Node->GetOutputPin( ToReserve ) );

        UEdGraphPin* SubsystemPin = Node->GetSubsystemPin();
        TestTrue( TEXT( "The node has a Subsystem input pin, before the Scene pin" ), SubsystemPin && SubsystemPin->LinkedTo.Num() == 1 && Node->Pins.IndexOfByKey( SubsystemPin ) < Node->Pins.IndexOfByKey( Node->GetScenePin() ) );

        UEdGraphPin* InterruptedPin = Node->GetInterruptedPin();
        TestTrue( TEXT( "The node has an Interrupted exec pin" ), InterruptedPin && InterruptedPin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec );
        TestTrue( TEXT( "The Interrupted pin is after the output value pins" ), InterruptedPin && Node->Pins.IndexOfByKey( InterruptedPin ) > Node->Pins.IndexOfByKey( Node->GetOutputPin( ToReserve ) ) );

        UEdGraphPin* SceneOutputPin = Node->GetSceneOutputPin();
        TestTrue( TEXT( "The scene output pin is typed with the scene class" ), SceneOutputPin && SceneOutputPin->PinType.PinSubCategoryObject.Get() == SceneBlueprint->GeneratedClass.Get() );

        FKismetEditorUtilities::CompileBlueprint( Listener.Blueprint );
        TestTrue( TEXT( "The listener blueprint compiles without error" ), Tests::IsCompiledWithoutError( *Listener.Blueprint ) );

        // A new output value adds a pin, before the Interrupted pin
        const FName ToRoof( TEXT( "ToRoof" ) );
        Tests::ChangeSceneOutputValues( *SceneBlueprint, { ToOutside, ToReserve, ToRoof } );
        TestNotNull( TEXT( "A new output value of the scene adds a pin" ), Node->GetOutputPin( ToRoof ) );
        TestTrue( TEXT( "The Interrupted pin keeps its link" ), Node->GetInterruptedPin() && Node->GetInterruptedPin()->LinkedTo.Num() == 1 );
    }

    // Drag and drop of a scene variable onto the Scene pin: the output pins are rebuilt while the autowire uses the Scene pin
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene> AutowireListener = Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>( SceneBlueprint->GeneratedClass, /* bConnectScene */ false );
    if( TestTrue( TEXT( "The listener blueprint without scene is created" ), AutowireListener.Blueprint && AutowireListener.Node ) )
    {
        if( Tests::ConnectSceneByAutowire( *this, AutowireListener, SceneBlueprint->GeneratedClass ) )
        {
            TestTrue( TEXT( "The autowire adds a pin per output value" ), AutowireListener.Node->GetOutputPin( ToOutside ) && AutowireListener.Node->GetOutputPin( ToReserve ) );
            UEdGraphPin* InterruptedPin = AutowireListener.Node->GetInterruptedPin();
            TestTrue( TEXT( "The Interrupted pin stays after the output value pins" ), InterruptedPin && AutowireListener.Node->Pins.IndexOfByKey( InterruptedPin ) > AutowireListener.Node->Pins.IndexOfByKey( AutowireListener.Node->GetOutputPin( ToReserve ) ) );
            TestTrue( TEXT( "The Interrupted pin keeps its link" ), InterruptedPin && InterruptedPin->LinkedTo.Num() == 1 );
            TestTrue( TEXT( "The Subsystem pin keeps its link" ), AutowireListener.Node->GetSubsystemPin()->LinkedTo.Num() == 1 );
            FKismetEditorUtilities::CompileBlueprint( AutowireListener.Blueprint );
            TestTrue( TEXT( "The autowired listener blueprint compiles without error" ), Tests::IsCompiledWithoutError( *AutowireListener.Blueprint ) );
        }
    }

    Tests::DestroyTestBlueprint( AutowireListener.Blueprint );
    Tests::DestroyTestBlueprint( Listener.Blueprint );
    Tests::DestroyTestBlueprint( SceneBlueprint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlaySceneNodeErrorsTest, "Odyssey.InteractiveStoryboard.PlaySceneNode.Errors", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlaySceneNodeErrorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    AddExpectedError( TEXT( "base Interactive Storyboard Scene class is not allowed" ), EAutomationExpectedErrorFlags::Contains, 0 );
    AddExpectedError( TEXT( "needs a scene connected to its Scene pin" ), EAutomationExpectedErrorFlags::Contains, 0 );
    AddExpectedError( TEXT( "needs the Interactive Storyboard subsystem connected to its Subsystem pin" ), EAutomationExpectedErrorFlags::Contains, 0 );

    // Scene typed with the base class
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene> BaseClassListener = Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>( UInteractiveStoryboardScene::StaticClass() );
    if( TestTrue( TEXT( "The listener blueprint of the base class is created" ), BaseClassListener.Blueprint && BaseClassListener.Node ) )
    {
        FKismetEditorUtilities::CompileBlueprint( BaseClassListener.Blueprint );
        TestFalse( TEXT( "The base class is a compilation error" ), Tests::IsCompiledWithoutError( *BaseClassListener.Blueprint ) );
    }

    // Scene not connected
    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprintWithOutputs( { TEXT( "ToOutside" ) } );
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene> UnconnectedListener = SceneBlueprint ? Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>( SceneBlueprint->GeneratedClass, /* bConnectScene */ false ) : Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>();
    if( TestTrue( TEXT( "The listener blueprint without scene is created" ), UnconnectedListener.Blueprint && UnconnectedListener.Node ) )
    {
        FKismetEditorUtilities::CompileBlueprint( UnconnectedListener.Blueprint );
        TestFalse( TEXT( "A scene pin not connected is a compilation error" ), Tests::IsCompiledWithoutError( *UnconnectedListener.Blueprint ) );
    }

    // Subsystem not connected
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene> NoSubsystemListener = SceneBlueprint ? Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>( SceneBlueprint->GeneratedClass, /* bConnectScene */ true, /* bConnectSubsystem */ false ) : Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>();
    if( TestTrue( TEXT( "The listener blueprint without subsystem is created" ), NoSubsystemListener.Blueprint && NoSubsystemListener.Node ) )
    {
        FKismetEditorUtilities::CompileBlueprint( NoSubsystemListener.Blueprint );
        TestFalse( TEXT( "A subsystem pin not connected is a compilation error" ), Tests::IsCompiledWithoutError( *NoSubsystemListener.Blueprint ) );
    }

    Tests::DestroyTestBlueprint( BaseClassListener.Blueprint );
    Tests::DestroyTestBlueprint( UnconnectedListener.Blueprint );
    Tests::DestroyTestBlueprint( NoSubsystemListener.Blueprint );
    Tests::DestroyTestBlueprint( SceneBlueprint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlaySceneNodeExecutionTest, "Odyssey.InteractiveStoryboard.PlaySceneNode.Execution", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlaySceneNodeExecutionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName ToOutside( TEXT( "ToOutside" ) );
    const FName ToReserve( TEXT( "ToReserve" ) );

    Tests::FTestGame Game;
    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprintWithOutputs( { ToOutside, ToReserve } );
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene> Listener = SceneBlueprint ? Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>( SceneBlueprint->GeneratedClass ) : Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardPlayScene>();
    if( !TestTrue( TEXT( "The game, the scene and listener blueprints are created" ), Game.Create() && SceneBlueprint && Listener.Blueprint ) )
    {
        Game.Destroy();
        Tests::DestroyTestBlueprint( Listener.Blueprint );
        Tests::DestroyTestBlueprint( SceneBlueprint );
        return false;
    }

    FKismetEditorUtilities::CompileBlueprint( Listener.Blueprint );
    TestTrue( TEXT( "The listener blueprint compiles without error" ), Tests::IsCompiledWithoutError( *Listener.Blueprint ) );

    UInteractiveStoryboardSubsystem* Subsystem = Game.Subsystem;
    UWorld* World = Game.GameInstance->GetWorld();
    TSubclassOf<UInteractiveStoryboardScene> SceneClass = SceneBlueprint->GeneratedClass.Get();
    UInteractiveStoryboardScene* Scene = CreateWidget<UInteractiveStoryboardScene>( Game.GameInstance, SceneClass );
    UInteractiveStoryboardScene* OtherScene = CreateWidget<UInteractiveStoryboardScene>( Game.GameInstance, SceneClass );

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.ObjectFlags = RF_Transient;
    AActor* ListenerActor = World->SpawnActor<AActor>( Listener.Blueprint->GeneratedClass, SpawnParameters );

    UFunction* ListenFunction = ListenerActor ? ListenerActor->FindFunction( Tests::ListenFunctionName ) : nullptr;
    UClass* ListenerClass = ListenerActor ? ListenerActor->GetClass() : nullptr;
    FNameProperty* LastOutputProperty = ListenerClass ? FindFProperty<FNameProperty>( ListenerClass, Tests::LastOutputVariableName ) : nullptr;
    FObjectProperty* ListenedSceneProperty = ListenerClass ? FindFProperty<FObjectProperty>( ListenerClass, Tests::ListenedSceneVariableName ) : nullptr;
    FObjectProperty* ExitedSceneProperty = ListenerClass ? FindFProperty<FObjectProperty>( ListenerClass, Tests::ExitedSceneVariableName ) : nullptr;
    FObjectProperty* InterruptedSceneProperty = ListenerClass ? FindFProperty<FObjectProperty>( ListenerClass, Tests::InterruptedSceneVariableName ) : nullptr;
    if( TestTrue( TEXT( "The scenes are created" ), Scene && OtherScene )
        && TestNotNull( TEXT( "The listener function exists" ), ListenFunction )
        && TestTrue( TEXT( "The listener variables exist" ), LastOutputProperty && ListenedSceneProperty && ExitedSceneProperty && InterruptedSceneProperty ) )
    {
        // Blueprint scripts of actors only run in a world initialized for play, or under this guard
        FEditorScriptExecutionGuard ScriptExecutionGuard;

        struct FListenParameters
        {
            UInteractiveStoryboardScene* Scene;
            UInteractiveStoryboardSubsystem* Subsystem;
        };
        FListenParameters ListenParameters { Scene, Subsystem };
        const auto GetSceneVariable = [ ListenerActor ]( FObjectProperty* Property )
        {
            return Property->GetObjectPropertyValue_InContainer( ListenerActor );
        };

        // Play Scene( Scene )
        ListenerActor->ProcessEvent( ListenFunction, &ListenParameters );
        TestTrue( TEXT( "The node plays the scene" ), Subsystem->GetCurrentScene() == Scene && Scene->IsInViewport() );
        TestTrue( TEXT( "After Then, the Scene output pin is the played scene" ), GetSceneVariable( ListenedSceneProperty ) == Scene );
        TestTrue( TEXT( "Nothing is fired before the scene ends" ), LastOutputProperty->GetPropertyValue_InContainer( ListenerActor ).IsNone() && !GetSceneVariable( InterruptedSceneProperty ) );

        // Exit through the subsystem
        TestTrue( TEXT( "The scene exits with ToReserve" ), Subsystem->ExitScene( ToReserve ) );
        TestEqual( TEXT( "The ToReserve pin is fired" ), LastOutputProperty->GetPropertyValue_InContainer( ListenerActor ), ToReserve );
        TestTrue( TEXT( "After an output value pin, the Scene output pin is the exiting scene" ), GetSceneVariable( ExitedSceneProperty ) == Scene );
        TestFalse( TEXT( "An exit does not fire Interrupted" ), GetSceneVariable( InterruptedSceneProperty ) != nullptr );

        // Play Scene( Scene ), then Play Scene( OtherScene ) with the same node: Scene is interrupted
        ListenerActor->ProcessEvent( ListenFunction, &ListenParameters );
        ListenParameters.Scene = OtherScene;
        ListenerActor->ProcessEvent( ListenFunction, &ListenParameters );
        TestTrue( TEXT( "The node plays the other scene" ), Subsystem->GetCurrentScene() == OtherScene && OtherScene->IsInViewport() && !Scene->IsInViewport() );
        TestTrue( TEXT( "After Interrupted, the Scene output pin is the interrupted scene" ), GetSceneVariable( InterruptedSceneProperty ) == Scene );
        TestTrue( TEXT( "After Then, the Scene output pin is the played scene, not the interrupted one" ), GetSceneVariable( ListenedSceneProperty ) == OtherScene );

        // Exit through the scene itself
        TestTrue( TEXT( "The other scene exits with ToOutside" ), OtherScene->ExitScene( ToOutside ) );
        TestEqual( TEXT( "The ToOutside pin is fired" ), LastOutputProperty->GetPropertyValue_InContainer( ListenerActor ), ToOutside );
        TestTrue( TEXT( "After an output value pin, the Scene output pin is the other exiting scene" ), GetSceneVariable( ExitedSceneProperty ) == OtherScene );
        TestNull( TEXT( "No scene is played after the exit" ), Subsystem->GetCurrentScene() );
    }

    if( ListenerActor )
    {
        ListenerActor->Destroy();
    }
    for( UInteractiveStoryboardScene* CreatedScene : { Scene, OtherScene } )
    {
        if( CreatedScene )
        {
            CreatedScene->RemoveFromParent();
            CreatedScene->MarkAsGarbage();
        }
    }
    Game.Destroy();
    Tests::DestroyTestBlueprint( Listener.Blueprint );
    Tests::DestroyTestBlueprint( SceneBlueprint );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
