// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/UserWidget.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Script.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardTestUtils.h"
#include "K2Node_InteractiveStoryboardOnSceneExited.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Name of the listening event of the listener blueprint. */
static const TCHAR* ListenFunctionName = TEXT( "Listen" );

/** Name of the variable set by the listener blueprint with the last output value. */
static const TCHAR* LastOutputVariableName = TEXT( "LastOutput" );

/** Name of the variable set by the listener blueprint with the Scene output pin, after Then. */
static const TCHAR* ListenedSceneVariableName = TEXT( "ListenedScene" );

/** Name of the variable set by the listener blueprint with the Scene output pin, after an output value pin. */
static const TCHAR* ExitedSceneVariableName = TEXT( "ExitedScene" );

/**
 * Actor blueprint listening to a scene with the On Scene Exited node.
 *
 * Its custom event Listen( Scene ) binds the node:
 * - after Then, ListenedScene = Scene output pin
 * - after an output value pin, LastOutput = output value, then
 *   ExitedScene = Scene output pin
 */
struct FListenerBlueprint
{
    UBlueprint* Blueprint = nullptr;
    UK2Node_InteractiveStoryboardOnSceneExited* Node = nullptr;
};

/** Create the listener blueprint, with a Scene parameter typed with a class. */
static FListenerBlueprint
CreateListenerBlueprint( UClass* ScenePinClass, bool bConnectScene = true )
{
    FListenerBlueprint Listener;
    Listener.Blueprint = FKismetEditorUtilities::CreateBlueprint( AActor::StaticClass(), CreateTestPackage( TEXT( "Listener" ) ), TEXT( "BP_TestListener" ), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass() );
    if( !Listener.Blueprint )
        return Listener;

    const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();

    FEdGraphPinType NamePinType;
    NamePinType.PinCategory = UEdGraphSchema_K2::PC_Name;
    FBlueprintEditorUtils::AddMemberVariable( Listener.Blueprint, LastOutputVariableName, NamePinType );

    FEdGraphPinType ScenePinType;
    ScenePinType.PinCategory = UEdGraphSchema_K2::PC_Object;
    ScenePinType.PinSubCategoryObject = ScenePinClass;
    FBlueprintEditorUtils::AddMemberVariable( Listener.Blueprint, ListenedSceneVariableName, ScenePinType );
    FBlueprintEditorUtils::AddMemberVariable( Listener.Blueprint, ExitedSceneVariableName, ScenePinType );

    // Custom event Listen( Scene ), in the event graph (the node expands into an event)
    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph( Listener.Blueprint );
    if( !Graph )
        return Listener;

    FGraphNodeCreator<UK2Node_CustomEvent> EventCreator( *Graph );
    UK2Node_CustomEvent* EntryNode = EventCreator.CreateNode();
    EntryNode->CustomFunctionName = ListenFunctionName;
    EventCreator.Finalize();

    UEdGraphPin* EntryScenePin = EntryNode->CreateUserDefinedPin( TEXT( "Scene" ), ScenePinType, EGPD_Output );

    // On Scene Exited node
    FGraphNodeCreator<UK2Node_InteractiveStoryboardOnSceneExited> NodeCreator( *Graph );
    Listener.Node = NodeCreator.CreateNode();
    NodeCreator.Finalize();

    Schema->TryCreateConnection( EntryNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ), Listener.Node->GetExecPin() );
    if( bConnectScene )
    {
        Schema->TryCreateConnection( EntryScenePin, Listener.Node->GetScenePin() );
    }

    // Variable set node, executed after an exec pin
    const auto CreateVariableSetNode = [ Graph, Schema ]( const TCHAR* VariableName, UEdGraphPin* PreviousExecPin )
    {
        FGraphNodeCreator<UK2Node_VariableSet> SetCreator( *Graph );
        UK2Node_VariableSet* SetNode = SetCreator.CreateNode();
        SetNode->VariableReference.SetSelfMember( VariableName );
        SetCreator.Finalize();

        Schema->TryCreateConnection( PreviousExecPin, SetNode->GetExecPin() );
        return SetNode;
    };

    // ListenedScene = Scene output pin, after Then
    UK2Node_VariableSet* SetListenedSceneNode = CreateVariableSetNode( ListenedSceneVariableName, Listener.Node->GetThenPin() );
    Schema->TryCreateConnection( Listener.Node->GetSceneOutputPin(), SetListenedSceneNode->FindPinChecked( ListenedSceneVariableName ) );

    // LastOutput = <output value>, then ExitedScene = Scene output pin, for each output pin
    for( const FName& OutputValue : Listener.Node->GetSceneOutputValues() )
    {
        UK2Node_VariableSet* SetLastOutputNode = CreateVariableSetNode( LastOutputVariableName, Listener.Node->GetOutputPin( OutputValue ) );
        Schema->TrySetDefaultValue( *SetLastOutputNode->FindPinChecked( LastOutputVariableName ), OutputValue.ToString() );

        UK2Node_VariableSet* SetExitedSceneNode = CreateVariableSetNode( ExitedSceneVariableName, SetLastOutputNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ) );
        Schema->TryCreateConnection( Listener.Node->GetSceneOutputPin(), SetExitedSceneNode->FindPinChecked( ExitedSceneVariableName ) );
    }

    return Listener;
}

/** Create a compiled scene blueprint with output values. */
static UWidgetBlueprint*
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

/** Set the output values of a scene blueprint, then compile it like the editor does. */
static void
ChangeSceneOutputValues( UWidgetBlueprint& SceneBlueprint, const TArray<FName>& OutputValues )
{
    SetSceneOutputValues( *SceneBlueprint.GeneratedClass->GetDefaultObject<UInteractiveStoryboardScene>(), OutputValues );
    FKismetEditorUtilities::CompileBlueprint( &SceneBlueprint );
}

/** Check if a blueprint is compiled without error. */
static bool
IsCompiledWithoutError( const UBlueprint& Blueprint )
{
    return Blueprint.Status == BS_UpToDate || Blueprint.Status == BS_UpToDateWithWarnings;
}

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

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

    Tests::FListenerBlueprint Listener = Tests::CreateListenerBlueprint( SceneBlueprint->GeneratedClass );
    if( TestTrue( TEXT( "The listener blueprint is created" ), Listener.Blueprint && Listener.Node ) )
    {
        UK2Node_InteractiveStoryboardOnSceneExited* Node = Listener.Node;

        // Pins built from the connected scene class
        TestTrue( TEXT( "The scene class is deduced from the connected pin" ), Node->GetSceneClass() == SceneBlueprint->GeneratedClass );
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
    Tests::FListenerBlueprint BaseClassListener = Tests::CreateListenerBlueprint( UInteractiveStoryboardScene::StaticClass() );
    if( TestTrue( TEXT( "The listener blueprint of the base class is created" ), BaseClassListener.Blueprint && BaseClassListener.Node ) )
    {
        TestEqual( TEXT( "The base class gives no output pin" ), BaseClassListener.Node->GetSceneOutputValues().Num(), 0 );

        FKismetEditorUtilities::CompileBlueprint( BaseClassListener.Blueprint );
        TestFalse( TEXT( "The base class is a compilation error" ), Tests::IsCompiledWithoutError( *BaseClassListener.Blueprint ) );
    }

    // Scene not connected
    UWidgetBlueprint* SceneBlueprint = Tests::CreateSceneBlueprintWithOutputs( { TEXT( "ToOutside" ) } );
    Tests::FListenerBlueprint UnconnectedListener = SceneBlueprint ? Tests::CreateListenerBlueprint( SceneBlueprint->GeneratedClass, /* bConnectScene */ false ) : Tests::FListenerBlueprint();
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
    Tests::FListenerBlueprint Listener = SceneBlueprint ? Tests::CreateListenerBlueprint( SceneBlueprint->GeneratedClass ) : Tests::FListenerBlueprint();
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
