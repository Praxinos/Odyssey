// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Script.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardScene.h"
#include "K2Node_InteractiveStoryboardOnSceneExited.h"
#include "Tests/InteractiveStoryboardEditorNodeTestUtils.h"
#include "Tests/InteractiveStoryboardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardOnSceneExitedPinsTest, "Odyssey.InteractiveStoryboard.OnSceneExited.Pins", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardOnSceneExitedPinsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName ToOutside( TEXT( "ToOutside" ) );
    const FName ToReserve( TEXT( "ToReserve" ) );
    const FName ToRoof( TEXT( "ToRoof" ) );

    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprintWithOutputs( { ToOutside, ToReserve, NAME_None, ToOutside } );
    if( !TestNotNull( TEXT( "The scene blueprint is created" ), SceneBlueprint ) )
        return false;

    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited> Listener = Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited>( SceneBlueprint->GeneratedClass );
    if( TestTrue( TEXT( "The listener blueprint is created" ), Listener.Blueprint && Listener.Node ) )
    {
        UK2Node_InteractiveStoryboardOnSceneExited* Node = Listener.Node;

        // Pins built from the connected scene class
        TestTrue( TEXT( "The scene class is deduced from the connected pin" ), Node->GetSceneClass() == SceneBlueprint->GeneratedClass );
        TestEqual( TEXT( "The node displays the latent clock in its corner" ), Node->GetCornerIcon(), FName( TEXT( "Graph.Latent.LatentIcon" ) ) );
        TestEqual( TEXT( "The tooltip heading of the node is Latent" ), Node->GetToolTipHeading().ToString(), FString( TEXT( "Latent" ) ) );
        TestTrue( TEXT( "The node is latent for the macros" ), Node->IsLatentForMacros() );
        TestEqual( TEXT( "None and duplicated output values are skipped" ), Node->GetSceneOutputValues().Num(), 2 );
        UEdGraphPin* ToOutsidePin = Node->GetOutputPin( ToOutside );
        if( TestNotNull( TEXT( "The node has a pin for ToOutside" ), ToOutsidePin ) )
        {
            TestTrue( TEXT( "The output pin is an exec pin" ), ToOutsidePin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec );
            TestEqual( TEXT( "The output pin displays its output value" ), ToOutsidePin->PinFriendlyName.ToString(), ToOutside.ToString() );
        }
        TestNotNull( TEXT( "The node has a pin for ToReserve" ), Node->GetOutputPin( ToReserve ) );
        TestTrue( TEXT( "The scene pin stays linked" ), Node->GetScenePin() && Node->GetScenePin()->LinkedTo.Num() == 1 );
        UEdGraphPin* SceneOutputPin = Node->GetSceneOutputPin();
        TestTrue( TEXT( "The scene output pin is typed with the scene class" ), SceneOutputPin && SceneOutputPin->PinType.PinSubCategoryObject.Get() == SceneBlueprint->GeneratedClass.Get() );

        FKismetEditorUtilities::CompileBlueprint( Listener.Blueprint );
        TestTrue( TEXT( "The listener blueprint compiles without error" ), Tests::IsCompiledWithoutError( *Listener.Blueprint ) );

        // A new output value adds a pin once the scene is compiled
        Tests::ChangeSceneOutputValues( *SceneBlueprint, { ToOutside, ToReserve, ToRoof } );
        TestNotNull( TEXT( "A new output value of the scene adds a pin" ), Node->GetOutputPin( ToRoof ) );
        TestTrue( TEXT( "The links of the kept pins are kept" ), Node->GetOutputPin( ToReserve ) && Node->GetOutputPin( ToReserve )->LinkedTo.Num() == 1 );

        // A removed output value keeps its links as an orphaned pin, which is a compilation error
        Tests::ChangeSceneOutputValues( *SceneBlueprint, { ToOutside, ToRoof } );
        UEdGraphPin* ToReservePin = Node->GetOutputPin( ToReserve );
        TestTrue( TEXT( "A removed output value which is linked becomes an orphaned pin" ), ToReservePin && ToReservePin->bOrphanedPin && ToReservePin->LinkedTo.Num() == 1 );

        AddExpectedError( TEXT( "no longer exists" ), EAutomationExpectedErrorFlags::Contains, 0 );
        FKismetEditorUtilities::CompileBlueprint( Listener.Blueprint );
        TestFalse( TEXT( "The listener blueprint does not compile with an orphaned pin" ), Tests::IsCompiledWithoutError( *Listener.Blueprint ) );
    }

    // Drag and drop of a scene variable onto the Scene pin: the output pins are rebuilt while the autowire uses the Scene pin
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited> AutowireListener = Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited>( SceneBlueprint->GeneratedClass, /* bConnectScene */ false );
    if( TestTrue( TEXT( "The listener blueprint without scene is created" ), AutowireListener.Blueprint && AutowireListener.Node ) )
    {
        if( Tests::ConnectSceneByAutowire( *this, AutowireListener, SceneBlueprint->GeneratedClass ) )
        {
            // The scene output values are { ToOutside, ToRoof } since the last change
            TestTrue( TEXT( "The autowire adds a pin per output value" ), AutowireListener.Node->GetOutputPin( ToOutside ) && AutowireListener.Node->GetOutputPin( ToRoof ) && !AutowireListener.Node->GetOutputPin( ToReserve ) );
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardOnSceneExitedErrorsTest, "Odyssey.InteractiveStoryboard.OnSceneExited.Errors", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardOnSceneExitedErrorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    AddExpectedError( TEXT( "base Interactive Storyboard Scene class is not allowed" ), EAutomationExpectedErrorFlags::Contains, 0 );
    AddExpectedError( TEXT( "needs a scene connected to its Scene pin" ), EAutomationExpectedErrorFlags::Contains, 0 );

    // Scene typed with the base class
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited> BaseClassListener = Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited>( UInteractiveStoryboardScene::StaticClass() );
    if( TestTrue( TEXT( "The listener blueprint of the base class is created" ), BaseClassListener.Blueprint && BaseClassListener.Node ) )
    {
        TestEqual( TEXT( "The base class gives no output pin" ), BaseClassListener.Node->GetSceneOutputValues().Num(), 0 );

        FKismetEditorUtilities::CompileBlueprint( BaseClassListener.Blueprint );
        TestFalse( TEXT( "The base class is a compilation error" ), Tests::IsCompiledWithoutError( *BaseClassListener.Blueprint ) );
    }

    // Scene not connected
    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprintWithOutputs( { TEXT( "ToOutside" ) } );
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited> UnconnectedListener = SceneBlueprint ? Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited>( SceneBlueprint->GeneratedClass, /* bConnectScene */ false ) : Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited>();
    if( TestTrue( TEXT( "The listener blueprint without scene is created" ), UnconnectedListener.Blueprint && UnconnectedListener.Node ) )
    {
        FKismetEditorUtilities::CompileBlueprint( UnconnectedListener.Blueprint );
        TestFalse( TEXT( "A scene pin not connected is a compilation error" ), Tests::IsCompiledWithoutError( *UnconnectedListener.Blueprint ) );
    }

    Tests::DestroyTestBlueprint( BaseClassListener.Blueprint );
    Tests::DestroyTestBlueprint( UnconnectedListener.Blueprint );
    Tests::DestroyTestBlueprint( SceneBlueprint );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardOnSceneExitedExecutionTest, "Odyssey.InteractiveStoryboard.OnSceneExited.Execution", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardOnSceneExitedExecutionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if( !TestNotNull( TEXT( "An editor world exists" ), World ) )
        return false;

    const FName ToOutside( TEXT( "ToOutside" ) );
    const FName ToReserve( TEXT( "ToReserve" ) );

    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprintWithOutputs( { ToOutside, ToReserve } );
    Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited> Listener = SceneBlueprint ? Tests::CreateListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited>( SceneBlueprint->GeneratedClass ) : Tests::TListenerBlueprint<UK2Node_InteractiveStoryboardOnSceneExited>();
    if( !TestTrue( TEXT( "The scene and listener blueprints are created" ), SceneBlueprint && Listener.Blueprint ) )
    {
        Tests::DestroyTestBlueprint( Listener.Blueprint );
        Tests::DestroyTestBlueprint( SceneBlueprint );
        return false;
    }

    FKismetEditorUtilities::CompileBlueprint( Listener.Blueprint );
    TestTrue( TEXT( "The listener blueprint compiles without error" ), Tests::IsCompiledWithoutError( *Listener.Blueprint ) );

    TSubclassOf<UInteractiveStoryboardScene> SceneClass = SceneBlueprint->GeneratedClass.Get();
    UInteractiveStoryboardScene* Scene = CreateWidget<UInteractiveStoryboardScene>( World, SceneClass );
    UInteractiveStoryboardScene* OtherScene = CreateWidget<UInteractiveStoryboardScene>( World, SceneClass );

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.ObjectFlags = RF_Transient;
    AActor* ListenerActor = World->SpawnActor<AActor>( Listener.Blueprint->GeneratedClass, SpawnParameters );

    UFunction* ListenFunction = ListenerActor ? ListenerActor->FindFunction( Tests::ListenFunctionName ) : nullptr;
    FNameProperty* LastOutputProperty = ListenerActor ? FindFProperty<FNameProperty>( ListenerActor->GetClass(), Tests::LastOutputVariableName ) : nullptr;
    FObjectProperty* ListenedSceneProperty = ListenerActor ? FindFProperty<FObjectProperty>( ListenerActor->GetClass(), Tests::ListenedSceneVariableName ) : nullptr;
    FObjectProperty* ExitedSceneProperty = ListenerActor ? FindFProperty<FObjectProperty>( ListenerActor->GetClass(), Tests::ExitedSceneVariableName ) : nullptr;
    if( TestTrue( TEXT( "The scenes are created" ), Scene && OtherScene )
        && TestNotNull( TEXT( "The listener function exists" ), ListenFunction )
        && TestTrue( TEXT( "The listener variables exist" ), LastOutputProperty && ListenedSceneProperty && ExitedSceneProperty ) )
    {
        // Blueprint scripts of actors only run in an editor world under this guard
        FEditorScriptExecutionGuard ScriptExecutionGuard;

        // Listen( Scene )
        struct FListenParameters
        {
            UInteractiveStoryboardScene* Scene;
        };
        FListenParameters ListenParameters { Scene };
        ListenerActor->ProcessEvent( ListenFunction, &ListenParameters );

        TestTrue( TEXT( "After Then, the Scene output pin is the scene listened to" ), ListenedSceneProperty->GetObjectPropertyValue_InContainer( ListenerActor ) == Scene );
        TestTrue( TEXT( "Nothing is fired before the scene exits" ), LastOutputProperty->GetPropertyValue_InContainer( ListenerActor ).IsNone() );

        // Listen( OtherScene ), with the same node
        ListenParameters.Scene = OtherScene;
        ListenerActor->ProcessEvent( ListenFunction, &ListenParameters );
        TestTrue( TEXT( "After Then, the Scene output pin is the last scene listened to" ), ListenedSceneProperty->GetObjectPropertyValue_InContainer( ListenerActor ) == OtherScene );

        // The first scene exits: the Scene output pin is the exiting scene, not the last one listened to
        TestTrue( TEXT( "The scene exits with ToReserve" ), Scene->ExitScene( ToReserve ) );
        TestEqual( TEXT( "The ToReserve pin is fired" ), LastOutputProperty->GetPropertyValue_InContainer( ListenerActor ), ToReserve );
        TestTrue( TEXT( "After an output value pin, the Scene output pin is the exiting scene" ), ExitedSceneProperty->GetObjectPropertyValue_InContainer( ListenerActor ) == Scene );

        TestTrue( TEXT( "The other scene exits with ToOutside" ), OtherScene->ExitScene( ToOutside ) );
        TestEqual( TEXT( "The ToOutside pin is fired" ), LastOutputProperty->GetPropertyValue_InContainer( ListenerActor ), ToOutside );
        TestTrue( TEXT( "After an output value pin, the Scene output pin is the other exiting scene" ), ExitedSceneProperty->GetObjectPropertyValue_InContainer( ListenerActor ) == OtherScene );
    }

    if( ListenerActor )
    {
        ListenerActor->Destroy();
    }
    if( Scene )
    {
        Scene->MarkAsGarbage();
    }
    if( OtherScene )
    {
        OtherScene->MarkAsGarbage();
    }
    Tests::DestroyTestBlueprint( Listener.Blueprint );
    Tests::DestroyTestBlueprint( SceneBlueprint );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
