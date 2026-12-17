// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/BlueprintExceptionInfo.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameFramework/Actor.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetDebugUtilities.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Script.h"
#include "UObject/Stack.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardEditorTestUtils.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSubsystem.h"
#include "K2Node_InteractiveStoryboardPlayScene.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Name of the listening event of the listener blueprint. */
inline const TCHAR* ListenFunctionName = TEXT( "Listen" );

/** Name of the variable set by the listener blueprint with the last output value. */
inline const TCHAR* LastOutputVariableName = TEXT( "LastOutput" );

/** Name of the variable set by the listener blueprint with the Scene output pin, after Then. */
inline const TCHAR* ListenedSceneVariableName = TEXT( "ListenedScene" );

/** Name of the variable set by the listener blueprint with the Scene output pin, after an output value pin. */
inline const TCHAR* ExitedSceneVariableName = TEXT( "ExitedScene" );

/** Name of the variable set by the listener blueprint with the Scene output pin, after Interrupted (Play Scene node only). */
inline const TCHAR* InterruptedSceneVariableName = TEXT( "InterruptedScene" );

/**
 * Actor blueprint with a scene exits node (On Scene Exited, Play Scene).
 *
 * Its custom event Listen( Scene ), or Listen( Scene, Subsystem ) with
 * a Play Scene node, executes the node:
 * - after Then, ListenedScene = Scene output pin
 * - after an output value pin, LastOutput = output value, then
 *   ExitedScene = Scene output pin
 * - after Interrupted (Play Scene node), InterruptedScene = Scene
 *   output pin
 */
template<typename TNode>
struct TListenerBlueprint
{
    UBlueprint* Blueprint = nullptr;
    TNode* Node = nullptr;
};

/**
 * Create the listener blueprint with a node of type TNode, and a Scene
 * parameter typed with a class.
 *
 * The Scene and Subsystem (Play Scene node) parameters are connected to
 * the node, unless asked otherwise.
 */
template<typename TNode>
TListenerBlueprint<TNode>
CreateListenerBlueprint( UClass* ScenePinClass, bool bConnectScene = true, bool bConnectSubsystem = true )
{
    TListenerBlueprint<TNode> Listener;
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
    FBlueprintEditorUtils::AddMemberVariable( Listener.Blueprint, InterruptedSceneVariableName, ScenePinType );

    // Custom event Listen( Scene ), in the event graph (the node expands into an event)
    UEdGraph* Graph = FBlueprintEditorUtils::FindEventGraph( Listener.Blueprint );
    if( !Graph )
        return Listener;

    FGraphNodeCreator<UK2Node_CustomEvent> EventCreator( *Graph );
    UK2Node_CustomEvent* EntryNode = EventCreator.CreateNode();
    EntryNode->CustomFunctionName = ListenFunctionName;
    EventCreator.Finalize();

    UEdGraphPin* EntryScenePin = EntryNode->CreateUserDefinedPin( TEXT( "Scene" ), ScenePinType, EGPD_Output );

    // Scene exits node
    FGraphNodeCreator<TNode> NodeCreator( *Graph );
    Listener.Node = NodeCreator.CreateNode();
    NodeCreator.Finalize();

    Schema->TryCreateConnection( EntryNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ), Listener.Node->GetExecPin() );
    if( bConnectScene )
    {
        Schema->TryCreateConnection( EntryScenePin, Listener.Node->GetScenePin() );
    }

    // Play Scene node, or nullptr for another node type (chosen at compilation, the node types are not related)
    UK2Node_InteractiveStoryboardPlayScene* PlaySceneNode = nullptr;
    if constexpr( std::is_same_v<TNode, UK2Node_InteractiveStoryboardPlayScene> )
    {
        PlaySceneNode = Listener.Node;
    }

    // Subsystem parameter, for the Play Scene node
    if( PlaySceneNode )
    {
        FEdGraphPinType SubsystemPinType;
        SubsystemPinType.PinCategory = UEdGraphSchema_K2::PC_Object;
        SubsystemPinType.PinSubCategoryObject = UInteractiveStoryboardSubsystem::StaticClass();
        UEdGraphPin* EntrySubsystemPin = EntryNode->CreateUserDefinedPin( TEXT( "Subsystem" ), SubsystemPinType, EGPD_Output );
        if( bConnectSubsystem )
        {
            Schema->TryCreateConnection( EntrySubsystemPin, PlaySceneNode->GetSubsystemPin() );
        }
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

    // InterruptedScene = Scene output pin, after Interrupted
    if( PlaySceneNode )
    {
        UK2Node_VariableSet* SetInterruptedSceneNode = CreateVariableSetNode( InterruptedSceneVariableName, PlaySceneNode->GetInterruptedPin() );
        Schema->TryCreateConnection( PlaySceneNode->GetSceneOutputPin(), SetInterruptedSceneNode->FindPinChecked( InterruptedSceneVariableName ) );
    }

    return Listener;
}

/**
 * Connect a scene to the Scene pin of a node like a drag and drop of a
 * variable onto the pin does: a variable get node is spawned, then
 * autowired from the Scene pin.
 *
 * The connection changes the scene class of the node, which rebuilds its
 * output pins while the autowire still uses the Scene pin.
 * Return true if the Scene pin is still valid and connected, and the
 * scene class deduced.
 */
template<typename TNode>
bool
ConnectSceneByAutowire( FAutomationTestBase& Test, TListenerBlueprint<TNode>& Listener, UClass* SceneClass )
{
    UEdGraphPin* ScenePin = Listener.Node->GetScenePin();
    UEdGraph* Graph = Listener.Node->GetGraph();
    if( !Test.TestTrue( TEXT( "The Scene pin is not connected before the autowire" ), ScenePin && ScenePin->LinkedTo.Num() == 0 && Graph ) )
        return false;

    FGraphNodeCreator<UK2Node_VariableGet> GetCreator( *Graph );
    UK2Node_VariableGet* GetNode = GetCreator.CreateNode();
    GetNode->VariableReference.SetSelfMember( ListenedSceneVariableName );
    GetCreator.Finalize();

    // Path of FKismetVariableDragDropAction::DroppedOnPin(): FromPin must stay valid during the whole autowire
    GetNode->AutowireNewNode( ScenePin );

    const bool bIsScenePinValid = Listener.Node->GetScenePin() == ScenePin && ScenePin->GetOwningNodeUnchecked() == Listener.Node;
    Test.TestTrue( TEXT( "The Scene pin is kept by the autowire" ), bIsScenePinValid );
    Test.TestTrue( TEXT( "The Scene pin is connected to the variable" ), bIsScenePinValid && ScenePin->LinkedTo.Num() == 1 && ScenePin->LinkedTo[0]->GetOwningNodeUnchecked() == GetNode );
    Test.TestTrue( TEXT( "The scene class is deduced from the variable" ), Listener.Node->GetSceneClass() == SceneClass );
    Test.TestTrue( TEXT( "The exec pins keep their links" ), Listener.Node->GetExecPin()->LinkedTo.Num() == 1 && Listener.Node->GetThenPin()->LinkedTo.Num() == 1 );

    return bIsScenePinValid && Listener.Node->GetSceneClass() == SceneClass;
}

/** Set the output values of a scene blueprint, then compile it like the editor does. */
inline void
ChangeSceneOutputValues( UWidgetBlueprint& SceneBlueprint, const TArray<FName>& OutputValues )
{
    SetSceneOutputValues( *SceneBlueprint.GeneratedClass->GetDefaultObject<UInteractiveStoryboardScene>(), OutputValues );
    FKismetEditorUtilities::CompileBlueprint( &SceneBlueprint );
}

/** Check if a blueprint is compiled without error. */
inline bool
IsCompiledWithoutError( const UBlueprint& Blueprint )
{
    return Blueprint.Status == BS_UpToDate || Blueprint.Status == BS_UpToDateWithWarnings;
}

/** Blueprint runtime errors raised while it listens. */
struct FScriptErrorListener
{
    /** A Blueprint runtime error. */
    struct FError
    {
        /** The node the error is attributed to. */
        UEdGraphNode* Node = nullptr;

        /** The kind of the error. */
        EBlueprintExceptionType::Type Type = EBlueprintExceptionType::Breakpoint;

        /** The message of the error. */
        FString Message;
    };

    FScriptErrorListener()
    {
        Handle = FBlueprintCoreDelegates::OnScriptException.AddLambda( [ this ]( const UObject* ActiveObject, const FFrame& Frame, const FBlueprintExceptionInfo& Info )
        {
            // The debugger also raises its tracepoints and breakpoints through this delegate
            const EBlueprintExceptionType::Type Type = Info.GetType();
            if( Type == EBlueprintExceptionType::Breakpoint || Type == EBlueprintExceptionType::Tracepoint || Type == EBlueprintExceptionType::WireTracepoint )
                return;

            FError& Error = Errors.AddDefaulted_GetRef();
            Error.Type = Type;
            Error.Message = Info.GetDescription().ToString();

            // Offset of the current opcode, like the Blueprint debugger
            const int32 CodeOffset = Frame.Code - Frame.Node->Script.GetData() - 1;
            Error.Node = FKismetDebugUtilities::FindSourceNodeForCodeLocation( ActiveObject, Frame.Node, CodeOffset, /* bAllowImpreciseHit */ true );
        } );
    }

    ~FScriptErrorListener()
    {
        FBlueprintCoreDelegates::OnScriptException.Remove( Handle );
    }

    TArray<FError> Errors;
    FDelegateHandle Handle;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
