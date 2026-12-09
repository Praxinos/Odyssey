// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardSceneNodeUtils.h"

#include "BlueprintActionDatabaseRegistrar.h"
#include "BlueprintNodeSpawner.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "K2Node.h"
#include "K2Node_AssignmentStatement.h"
#include "K2Node_CreateDelegate.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Self.h"
#include "K2Node_SwitchName.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "KismetCompiler.h"

#include "InteractiveStoryboardScene.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardSceneNodeUtils"

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace SceneNodeUtils
{

//--- Pins

FName
GetScenePinName()
{
    return FName( TEXT( "Scene" ) );
}

FName
GetSceneOutputPinName()
{
    // Displayed as "Scene", but named differently from the input pin
    return FName( TEXT( "SceneOutput" ) );
}

FName
GetOutputPinName( FName OutputValue )
{
    // Prefixed, so an output value never collides with the other pins of the node
    return FName( *FString::Printf( TEXT( "Output_%s" ), *OutputValue.ToString() ) );
}

UClass*
GetSceneClassFromPinType( const FEdGraphPinType& PinType, const UEdGraphNode& Node )
{
    UClass* Class = nullptr;
    if( PinType.PinSubCategory == UEdGraphSchema_K2::PSC_Self )
    {
        // Self pin: the class of the blueprint holding the node
        const UBlueprint* Blueprint = Node.GetTypedOuter<UBlueprint>();
        Class = Blueprint ? Blueprint->GeneratedClass.Get() : nullptr;
    }
    else
    {
        Class = Cast<UClass>( PinType.PinSubCategoryObject.Get() );
    }

    if( !Class || !Class->IsChildOf<UInteractiveStoryboardScene>() )
        return nullptr;

    // Use the generated class of a blueprint, never its skeleton class
    if( const UBlueprint* SceneBlueprint = Cast<UBlueprint>( Class->ClassGeneratedBy ) )
    {
        if( SceneBlueprint->GeneratedClass )
        {
            Class = SceneBlueprint->GeneratedClass;
        }
    }

    return Class;
}

bool
IsSceneClassValid( const UClass* SceneClass )
{
    return SceneClass && SceneClass != UInteractiveStoryboardScene::StaticClass();
}

TArray<FName>
GetSceneOutputValues( const UClass* SceneClass )
{
    TArray<FName> OutputValues;
    if( !IsSceneClassValid( SceneClass ) )
        return OutputValues;

    const UInteractiveStoryboardScene* SceneDefaults = SceneClass->GetDefaultObject<UInteractiveStoryboardScene>();
    if( !SceneDefaults )
        return OutputValues;

    for( const FName& OutputValue : SceneDefaults->GetOutputValues() )
    {
        if( !OutputValue.IsNone() )
        {
            OutputValues.AddUnique( OutputValue );
        }
    }

    return OutputValues;
}

void
CreateScenePin( UEdGraphNode& Node, const FText& Tooltip )
{
    // Typed with the base class, so a scene of any class can be connected (and its class deduced)
    UEdGraphPin* ScenePin = Node.CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Object, UInteractiveStoryboardScene::StaticClass(), GetScenePinName() );
    ScenePin->PinToolTip = Tooltip.ToString();
}

void
CreateSceneOutputPin( UEdGraphNode& Node, UClass* SceneClass, const FText& Tooltip )
{
    // Typed with the scene class, so its variables and functions are reachable without cast
    UClass* SceneOutputClass = IsSceneClassValid( SceneClass ) ? SceneClass : UInteractiveStoryboardScene::StaticClass();
    UEdGraphPin* SceneOutputPin = Node.CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Object, SceneOutputClass, GetSceneOutputPinName() );
    SceneOutputPin->PinFriendlyName = LOCTEXT( "scene-output-pin.name", "Scene" );
    SceneOutputPin->PinToolTip = Tooltip.ToString();
}

void
CreateOutputValuePins( UEdGraphNode& Node, UClass* SceneClass, const FText& TooltipFormat )
{
    for( const FName& OutputValue : GetSceneOutputValues( SceneClass ) )
    {
        UEdGraphPin* OutputPin = Node.CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, GetOutputPinName( OutputValue ) );
        OutputPin->PinFriendlyName = FText::FromName( OutputValue );
        OutputPin->PinToolTip = FText::Format( TooltipFormat, FText::FromName( OutputValue ) ).ToString();
    }
}

TArray<UEdGraphPin*>
RemoveSceneClassPins( UEdGraphNode& Node )
{
    TArray<UEdGraphPin*> RemovedPins;
    for( UEdGraphPin* Pin : Node.Pins )
    {
        const bool bIsKept = !Pin->bOrphanedPin
                          && ( Pin->Direction == EGPD_Input || Pin->PinName == UEdGraphSchema_K2::PN_Then );
        if( !bIsKept )
        {
            RemovedPins.Add( Pin );
        }
    }

    for( UEdGraphPin* RemovedPin : RemovedPins )
    {
        Node.Pins.Remove( RemovedPin );
    }

    return RemovedPins;
}

void
NotifySceneClassPinsChanged( UK2Node& Node )
{
    if( UEdGraph* Graph = Node.GetGraph() )
    {
        Graph->NotifyGraphChanged();
    }

    FBlueprintEditorUtils::MarkBlueprintAsModified( Node.GetBlueprint() );
}

//--- Node behavior

bool
IsEventGraph( const UEdGraph* Graph )
{
    // The nodes are expanded into an event, which can only be placed in an event graph
    return Graph && Graph->GetSchema()->GetGraphType( Graph ) == EGraphType::GT_Ubergraph;
}

bool
AddSceneClassDependency( UClass* SceneClass, const UBlueprint* NodeBlueprint, TArray<UStruct*>* OptionalOutput )
{
    const UBlueprint* SceneBlueprint = SceneClass ? Cast<UBlueprint>( SceneClass->ClassGeneratedBy ) : nullptr;
    const bool bHasDependency = SceneBlueprint && SceneBlueprint != NodeBlueprint;
    if( bHasDependency && OptionalOutput )
    {
        OptionalOutput->AddUnique( SceneClass );
    }

    return bHasDependency;
}

void
RegisterMenuAction( const UEdGraphNode& Node, FBlueprintActionDatabaseRegistrar& ActionRegistrar )
{
    UClass* ActionKey = Node.GetClass();
    if( ActionRegistrar.IsOpenForRegistration( ActionKey ) )
    {
        UBlueprintNodeSpawner* NodeSpawner = UBlueprintNodeSpawner::Create( ActionKey );
        check( NodeSpawner );
        ActionRegistrar.AddBlueprintAction( ActionKey, NodeSpawner );
    }
}

FText
GetMenuCategory()
{
    return LOCTEXT( "menu-category", "Interactive Storyboard" );
}

FText
GetLatentToolTipHeading( const FText& SuperHeading )
{
    const FText LatentHeading = LOCTEXT( "tooltip-heading.latent", "Latent" );
    if( SuperHeading.IsEmpty() )
        return LatentHeading;

    return FText::Format( LOCTEXT( "tooltip-heading.format", "{0}\n{1}" ), LatentHeading, SuperHeading );
}

//--- Expansion

bool
CheckScenePin( FKismetCompilerContext& CompilerContext, const UK2Node& Node, UClass* SceneClass )
{
    // Checked at expansion, when the links of the node are still the ones of the user
    UEdGraphPin* ScenePin = Node.FindPin( GetScenePinName(), EGPD_Input );
    if( !ScenePin || ScenePin->LinkedTo.Num() == 0 )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.scene-not-connected", "@@ needs a scene connected to its Scene pin." ).ToString(), &Node );
        return false;
    }

    if( !IsSceneClassValid( SceneClass ) )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.base-class", "@@ needs a scene typed with a scene Blueprint: the base Interactive Storyboard Scene class is not allowed." ).ToString(), &Node );
        return false;
    }

    if( GetSceneClassFromPinType( ScenePin->LinkedTo[0]->PinType, Node ) != SceneClass )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.class-mismatch", "@@ was built for another scene class: reconnect its Scene pin or refresh the node." ).ToString(), &Node );
        return false;
    }

    return true;
}

UK2Node_AssignmentStatement*
SpawnAssignment( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UEdGraphPin& VariablePin, bool& bIsErrorFree )
{
    UK2Node_AssignmentStatement* AssignmentNode = CompilerContext.SpawnIntermediateNode<UK2Node_AssignmentStatement>( &Node, SourceGraph );
    AssignmentNode->AllocateDefaultPins();

    // Connected first, so the value pin takes the type of the variable
    bIsErrorFree &= CompilerContext.GetSchema()->TryCreateConnection( &VariablePin, AssignmentNode->GetVariablePin() );
    AssignmentNode->NotifyPinConnectionListChanged( AssignmentNode->GetVariablePin() );

    return AssignmentNode;
}

UK2Node_CustomEvent*
SpawnExitEvent( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UFunction* Signature, UEdGraphPin& DelegateInputPin, const TCHAR* EventNamePrefix, bool& bIsErrorFree )
{
    const UEdGraphSchema_K2* Schema = CompilerContext.GetSchema();

    // Event with the parameters of the signature
    UK2Node_CustomEvent* EventNode = CompilerContext.SpawnIntermediateNode<UK2Node_CustomEvent>( &Node, SourceGraph );
    EventNode->CustomFunctionName = FName( *FString::Printf( TEXT( "%s_%s" ), EventNamePrefix, *CompilerContext.GetGuid( &Node ) ) );
    EventNode->AllocateDefaultPins();
    if( Signature )
    {
        for( TFieldIterator<FProperty> ParameterIterator( Signature ); ParameterIterator && ParameterIterator->HasAnyPropertyFlags( CPF_Parm ); ++ParameterIterator )
        {
            const FProperty* Parameter = *ParameterIterator;
            FEdGraphPinType ParameterPinType;
            bIsErrorFree &= Schema->ConvertPropertyToPinType( Parameter, ParameterPinType );
            bIsErrorFree &= EventNode->CreateUserDefinedPin( Parameter->GetFName(), ParameterPinType, EGPD_Output ) != nullptr;
        }
    }
    else
    {
        bIsErrorFree = false;
    }

    // Delegate of the event, like UK2Node_BaseAsyncTask (a direct link to the event delegate pin is checked too early)
    UK2Node_Self* SelfNode = CompilerContext.SpawnIntermediateNode<UK2Node_Self>( &Node, SourceGraph );
    SelfNode->AllocateDefaultPins();
    UK2Node_CreateDelegate* CreateDelegateNode = CompilerContext.SpawnIntermediateNode<UK2Node_CreateDelegate>( &Node, SourceGraph );
    CreateDelegateNode->AllocateDefaultPins();
    bIsErrorFree &= Schema->TryCreateConnection( CreateDelegateNode->GetDelegateOutPin(), &DelegateInputPin );
    bIsErrorFree &= Schema->TryCreateConnection( SelfNode->FindPinChecked( UEdGraphSchema_K2::PN_Self ), CreateDelegateNode->GetObjectInPin() );

    // Set once the delegate is connected, which gives the signature to check
    CreateDelegateNode->SetFunction( EventNode->GetFunctionName() );

    return EventNode;
}

UEdGraphPin*
AssignEventScene( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UK2Node_CustomEvent& EventNode, UEdGraphPin& VariablePin, UClass* SceneClass, bool& bIsErrorFree )
{
    UEdGraphPin* EventScenePin = EventNode.FindPin( TEXT( "Scene" ), EGPD_Output );
    if( !EventScenePin )
    {
        bIsErrorFree = false;
        return nullptr;
    }

    const UEdGraphSchema_K2* Schema = CompilerContext.GetSchema();

    // Pure cast, the parameter of the event is typed with the base scene class
    UK2Node_DynamicCast* CastNode = CompilerContext.SpawnIntermediateNode<UK2Node_DynamicCast>( &Node, SourceGraph );
    CastNode->TargetType = SceneClass;
    CastNode->SetPurity( true );
    CastNode->AllocateDefaultPins();
    bIsErrorFree &= Schema->TryCreateConnection( EventScenePin, CastNode->GetCastSourcePin() );

    UK2Node_AssignmentStatement* AssignmentNode = SpawnAssignment( CompilerContext, Node, SourceGraph, VariablePin, bIsErrorFree );
    bIsErrorFree &= Schema->TryCreateConnection( EventNode.FindPinChecked( UEdGraphSchema_K2::PN_Then ), AssignmentNode->GetExecPin() );
    bIsErrorFree &= Schema->TryCreateConnection( CastNode->GetCastResultPin(), AssignmentNode->GetValuePin() );

    return AssignmentNode->FindPinChecked( UEdGraphSchema_K2::PN_Then );
}

void
ExpandSwitchOnOutputValue( FKismetCompilerContext& CompilerContext, UK2Node& Node, UEdGraph* SourceGraph, UEdGraphPin& ExecSourcePin, UK2Node_CustomEvent& EventNode, UClass* SceneClass, bool& bIsErrorFree )
{
    UEdGraphPin* EventOutputValuePin = EventNode.FindPin( TEXT( "OutputValue" ), EGPD_Output );
    if( !EventOutputValuePin )
    {
        bIsErrorFree = false;
        return;
    }

    const UEdGraphSchema_K2* Schema = CompilerContext.GetSchema();
    const TArray<FName> OutputValues = GetSceneOutputValues( SceneClass );

    // One case per output value, without default case
    UK2Node_SwitchName* SwitchNode = CompilerContext.SpawnIntermediateNode<UK2Node_SwitchName>( &Node, SourceGraph );
    SwitchNode->bHasDefaultPin = false;
    SwitchNode->PinNames = OutputValues;
    SwitchNode->AllocateDefaultPins();
    bIsErrorFree &= Schema->TryCreateConnection( &ExecSourcePin, SwitchNode->GetExecPin() );
    bIsErrorFree &= Schema->TryCreateConnection( EventOutputValuePin, SwitchNode->GetSelectionPin() );

    for( const FName& OutputValue : OutputValues )
    {
        UEdGraphPin* OutputPin = Node.FindPin( GetOutputPinName( OutputValue ), EGPD_Output );
        UEdGraphPin* CasePin = SwitchNode->FindPin( OutputValue, EGPD_Output );
        if( OutputPin && CasePin )
        {
            bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *OutputPin, *CasePin ).CanSafeConnect();
        }
    }
}

} // namespace SceneNodeUtils
} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
