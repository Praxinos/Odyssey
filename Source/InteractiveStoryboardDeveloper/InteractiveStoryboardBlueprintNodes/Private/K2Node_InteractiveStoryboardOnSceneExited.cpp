// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "K2Node_InteractiveStoryboardOnSceneExited.h"

#include "EdGraphSchema_K2.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_AssignmentStatement.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_TemporaryVariable.h"
#include "Kismet2/CompilerResultsLog.h"
#include "KismetCompiler.h"
#include "Styling/AppStyle.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneNodeUtils.h"

#define LOCTEXT_NAMESPACE "K2Node_InteractiveStoryboardOnSceneExited"

using namespace Odyssey::InteractiveStoryboard;

UK2Node_InteractiveStoryboardOnSceneExited::UK2Node_InteractiveStoryboardOnSceneExited( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
    // Keep the links of the output pins of removed output values (exec pins are not saved by default)
    OrphanedPinSaveMode = ESaveOrphanPinMode::SaveAll;
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetScenePin() const
{
    return FindPin( SceneNodeUtils::GetScenePinName(), EGPD_Input );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneOutputPin() const
{
    return FindPin( SceneNodeUtils::GetSceneOutputPinName(), EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetThenPin() const
{
    return FindPin( UEdGraphSchema_K2::PN_Then, EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetOutputPin( FName OutputValue ) const
{
    return FindPin( SceneNodeUtils::GetOutputPinName( OutputValue ), EGPD_Output );
}

UClass*
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneClass() const
{
    return SceneClass;
}

TArray<FName>
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneOutputValues() const
{
    return SceneNodeUtils::GetSceneOutputValues( SceneClass );
}

void
UK2Node_InteractiveStoryboardOnSceneExited::AllocateDefaultPins() //override
{
    CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Execute );
    CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Then );

    SceneNodeUtils::CreateScenePin( *this, LOCTEXT( "scene-pin.tooltip", "Scene to listen to. Its type must be a scene Blueprint, which gives the output pins." ) );
    CreateSceneClassPins();

    Super::AllocateDefaultPins();
}

FText
UK2Node_InteractiveStoryboardOnSceneExited::GetNodeTitle( ENodeTitleType::Type TitleType ) const //override
{
    const FText Title = LOCTEXT( "title", "On Scene Exited" );
    if( TitleType != ENodeTitleType::FullTitle || !SceneClass )
        return Title;

    return FText::Format( LOCTEXT( "full-title", "{0}\n{1}" ), Title, SceneClass->GetDisplayNameText() );
}

FText
UK2Node_InteractiveStoryboardOnSceneExited::GetTooltipText() const //override
{
    return LOCTEXT( "tooltip", "Listen to the exit of a scene.\n\nWhen executed, bind to the exit of the scene and fire Then. Each time the scene exits, fire the pin of its output value.\n\nThe Scene output pin gives the scene listened to after Then, and the scene which exits after an output value pin." );
}

FSlateIcon
UK2Node_InteractiveStoryboardOnSceneExited::GetIconAndTint( FLinearColor& OutColor ) const //override
{
    // Like the latent function calls (Delay): the clock is the corner icon
    OutColor = FLinearColor::White;
    return FSlateIcon( FAppStyle::GetAppStyleSetName(), "Kismet.AllClasses.FunctionIcon" );
}

void
UK2Node_InteractiveStoryboardOnSceneExited::PinConnectionListChanged( UEdGraphPin* Pin ) //override
{
    Super::PinConnectionListChanged( Pin );

    // Keep the current class when the scene pin is disconnected, so the output pins and their links are kept
    if( !Pin || Pin->PinName != SceneNodeUtils::GetScenePinName() || Pin->LinkedTo.Num() == 0 )
        return;

    UClass* NewSceneClass = SceneNodeUtils::GetSceneClassFromPinType( Pin->LinkedTo[0]->PinType, *this );
    if( NewSceneClass == SceneClass )
        return;

    Modify();
    SceneClass = NewSceneClass;

    // Rebuild the output pins in place: ReconstructNode() would destroy the Scene pin, still used by the caller (autowire of a drag and drop)
    RefreshSceneClassPins();
}

bool
UK2Node_InteractiveStoryboardOnSceneExited::IsCompatibleWithGraph( const UEdGraph* TargetGraph ) const //override
{
    return SceneNodeUtils::IsEventGraph( TargetGraph ) && Super::IsCompatibleWithGraph( TargetGraph );
}

FName
UK2Node_InteractiveStoryboardOnSceneExited::GetCornerIcon() const //override
{
    // Clock of the latent nodes, like Delay: the output value pins are fired later, when the scene exits
    return TEXT( "Graph.Latent.LatentIcon" );
}

FText
UK2Node_InteractiveStoryboardOnSceneExited::GetToolTipHeading() const //override
{
    return SceneNodeUtils::GetLatentToolTipHeading( Super::GetToolTipHeading() );
}

void
UK2Node_InteractiveStoryboardOnSceneExited::ExpandNode( FKismetCompilerContext& CompilerContext, UEdGraph* SourceGraph ) //override
{
    Super::ExpandNode( CompilerContext, SourceGraph );

    FMulticastDelegateProperty* DelegateProperty = FindFProperty<FMulticastDelegateProperty>( UInteractiveStoryboardScene::StaticClass(), GET_MEMBER_NAME_CHECKED( UInteractiveStoryboardScene, OnSceneExited ) );
    if( !SceneNodeUtils::CheckScenePin( CompilerContext, *this, SceneClass ) )
    {
        BreakAllNodeLinks();
        return;
    }

    if( !DelegateProperty )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.no-delegate", "ICE: OnSceneExited not found for @@" ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    const UEdGraphSchema_K2* Schema = CompilerContext.GetSchema();
    bool bIsErrorFree = true;

    // Variable behind the Scene output pin: persistent in the event graph, like the outputs of asynchronous nodes
    UK2Node_TemporaryVariable* SceneVariable = CompilerContext.SpawnInternalVariable( this, UEdGraphSchema_K2::PC_Object, NAME_None, SceneClass.Get() );
    UEdGraphPin* SceneVariablePin = SceneVariable->GetVariablePin();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetSceneOutputPin(), *SceneVariablePin ).CanSafeConnect();

    // Scene variable = connected scene, so the Scene output pin is valid after Then
    UK2Node_AssignmentStatement* AssignListenedScene = SceneNodeUtils::SpawnAssignment( CompilerContext, *this, SourceGraph, *SceneVariablePin, bIsErrorFree );
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetExecPin(), *AssignListenedScene->GetExecPin() ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.CopyPinLinksToIntermediate( *GetScenePin(), *AssignListenedScene->GetValuePin() ).CanSafeConnect();

    // Bind to OnSceneExited of the scene -> Then
    UK2Node_AddDelegate* AddDelegateNode = CompilerContext.SpawnIntermediateNode<UK2Node_AddDelegate>( this, SourceGraph );
    AddDelegateNode->SetFromProperty( DelegateProperty, /* bSelfContext */ false, DelegateProperty->GetOwnerClass() );
    AddDelegateNode->AllocateDefaultPins();
    bIsErrorFree &= Schema->TryCreateConnection( AssignListenedScene->FindPinChecked( UEdGraphSchema_K2::PN_Then ), AddDelegateNode->GetExecPin() );
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetScenePin(), *AddDelegateNode->FindPinChecked( UEdGraphSchema_K2::PN_Self ) ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetThenPin(), *AddDelegateNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ) ).CanSafeConnect();

    // Event receiving the exits -> Scene variable = exiting scene -> Switch on the output value -> output pins
    UK2Node_CustomEvent* EventNode = SceneNodeUtils::SpawnExitEvent( CompilerContext, *this, SourceGraph, DelegateProperty->SignatureFunction, *AddDelegateNode->GetDelegatePin(), TEXT( "OnSceneExited" ), bIsErrorFree );
    if( UEdGraphPin* AfterAssignPin = SceneNodeUtils::AssignEventScene( CompilerContext, *this, SourceGraph, *EventNode, *SceneVariablePin, SceneClass, bIsErrorFree ) )
    {
        SceneNodeUtils::ExpandSwitchOnOutputValue( CompilerContext, *this, SourceGraph, *AfterAssignPin, *EventNode, SceneClass, bIsErrorFree );
    }

    if( !bIsErrorFree )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.expansion", "ICE: @@ could not be expanded" ).ToString(), this );
    }

    BreakAllNodeLinks();
}

bool
UK2Node_InteractiveStoryboardOnSceneExited::HasExternalDependencies( TArray<UStruct*>* OptionalOutput ) const //override
{
    const bool bHasDependency = SceneNodeUtils::AddSceneClassDependency( SceneClass, GetBlueprint(), OptionalOutput );
    const bool bSuperHasDependencies = Super::HasExternalDependencies( OptionalOutput );
    return bHasDependency || bSuperHasDependencies;
}

void
UK2Node_InteractiveStoryboardOnSceneExited::GetMenuActions( FBlueprintActionDatabaseRegistrar& ActionRegistrar ) const //override
{
    SceneNodeUtils::RegisterMenuAction( *this, ActionRegistrar );
}

FText
UK2Node_InteractiveStoryboardOnSceneExited::GetMenuCategory() const //override
{
    return SceneNodeUtils::GetMenuCategory();
}

bool
UK2Node_InteractiveStoryboardOnSceneExited::IsLatentForMacros() const //override
{
    // A macro using the node is latent: it cannot be placed in a function graph
    return true;
}

void
UK2Node_InteractiveStoryboardOnSceneExited::CreateSceneClassPins()
{
    SceneNodeUtils::CreateSceneOutputPin( *this, SceneClass, LOCTEXT( "scene-output-pin.tooltip", "After Then: the scene listened to.\nAfter an output value pin: the scene which exits." ) );
    SceneNodeUtils::CreateOutputValuePins( *this, SceneClass, LOCTEXT( "output-pin.tooltip", "Fired each time the scene exits with {0}." ) );
}

void
UK2Node_InteractiveStoryboardOnSceneExited::RefreshSceneClassPins()
{
    TArray<UEdGraphPin*> OldPins = SceneNodeUtils::RemoveSceneClassPins( *this );
    CreateSceneClassPins();

    // Move the links of the old pins to the new pins of the same name (links of removed pins are kept as orphaned pins)
    RewireOldPinsToNewPins( OldPins, Pins, nullptr );

    SceneNodeUtils::NotifySceneClassPinsChanged( *this );
}

#undef LOCTEXT_NAMESPACE
