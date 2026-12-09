// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "K2Node_InteractiveStoryboardPlayScene.h"

#include "EdGraphSchema_K2.h"
#include "K2Node_AssignmentStatement.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_TemporaryVariable.h"
#include "Kismet2/CompilerResultsLog.h"
#include "KismetCompiler.h"
#include "Styling/AppStyle.h"

#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneNodeUtils.h"
#include "InteractiveStoryboardSubsystem.h"

#define LOCTEXT_NAMESPACE "K2Node_InteractiveStoryboardPlayScene"

using namespace Odyssey::InteractiveStoryboard;

namespace
{

/** Name of the subsystem input pin. */
const FName SubsystemPinName( TEXT( "Subsystem" ) );

/** Name of the exec output pin fired when the scene is interrupted. */
const FName InterruptedPinName( TEXT( "Interrupted" ) );

} // namespace

UK2Node_InteractiveStoryboardPlayScene::UK2Node_InteractiveStoryboardPlayScene( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
    // Keep the links of the output pins of removed output values (exec pins are not saved by default)
    OrphanedPinSaveMode = ESaveOrphanPinMode::SaveAll;
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayScene::GetSubsystemPin() const
{
    return FindPin( SubsystemPinName, EGPD_Input );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayScene::GetScenePin() const
{
    return FindPin( SceneNodeUtils::GetScenePinName(), EGPD_Input );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayScene::GetSceneOutputPin() const
{
    return FindPin( SceneNodeUtils::GetSceneOutputPinName(), EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayScene::GetThenPin() const
{
    return FindPin( UEdGraphSchema_K2::PN_Then, EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayScene::GetOutputPin( FName OutputValue ) const
{
    return FindPin( SceneNodeUtils::GetOutputPinName( OutputValue ), EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayScene::GetInterruptedPin() const
{
    return FindPin( InterruptedPinName, EGPD_Output );
}

UClass*
UK2Node_InteractiveStoryboardPlayScene::GetSceneClass() const
{
    return SceneClass;
}

TArray<FName>
UK2Node_InteractiveStoryboardPlayScene::GetSceneOutputValues() const
{
    return SceneNodeUtils::GetSceneOutputValues( SceneClass );
}

void
UK2Node_InteractiveStoryboardPlayScene::AllocateDefaultPins() //override
{
    CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Execute );
    CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Then );

    UEdGraphPin* SubsystemPin = CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Object, UInteractiveStoryboardSubsystem::StaticClass(), SubsystemPinName );
    SubsystemPin->PinToolTip = LOCTEXT( "subsystem-pin.tooltip", "Subsystem playing the scene, given by Get Interactive Storyboard Subsystem." ).ToString();

    SceneNodeUtils::CreateScenePin( *this, LOCTEXT( "scene-pin.tooltip", "Scene to play. Its type must be a scene Blueprint, which gives the output pins." ) );
    CreateSceneClassPins();

    Super::AllocateDefaultPins();
}

FText
UK2Node_InteractiveStoryboardPlayScene::GetNodeTitle( ENodeTitleType::Type TitleType ) const //override
{
    const FText Title = LOCTEXT( "title", "Play Scene" );
    if( TitleType != ENodeTitleType::FullTitle || !SceneClass )
        return Title;

    return FText::Format( LOCTEXT( "full-title", "{0}\n{1}" ), Title, SceneClass->GetDisplayNameText() );
}

FText
UK2Node_InteractiveStoryboardPlayScene::GetTooltipText() const //override
{
    return LOCTEXT( "tooltip", "Play a scene with the Interactive Storyboard subsystem, in place of its current scene.\n\nWhen executed, play the scene and fire Then. When the scene ends, fire the pin of its output value, or Interrupted if it is replaced by another scene or the level changes.\n\nThe Scene output pin gives the scene played after Then, and the scene which ends after an output value pin or Interrupted." );
}

FSlateIcon
UK2Node_InteractiveStoryboardPlayScene::GetIconAndTint( FLinearColor& OutColor ) const //override
{
    // Like the latent function calls (Delay): the clock is the corner icon
    OutColor = FLinearColor::White;
    return FSlateIcon( FAppStyle::GetAppStyleSetName(), "Kismet.AllClasses.FunctionIcon" );
}

void
UK2Node_InteractiveStoryboardPlayScene::PinConnectionListChanged( UEdGraphPin* Pin ) //override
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
UK2Node_InteractiveStoryboardPlayScene::IsCompatibleWithGraph( const UEdGraph* TargetGraph ) const //override
{
    return SceneNodeUtils::IsEventGraph( TargetGraph ) && Super::IsCompatibleWithGraph( TargetGraph );
}

FName
UK2Node_InteractiveStoryboardPlayScene::GetCornerIcon() const //override
{
    // Clock of the latent nodes, like Delay: the output value pins and Interrupted are fired later, when the scene ends
    return TEXT( "Graph.Latent.LatentIcon" );
}

FText
UK2Node_InteractiveStoryboardPlayScene::GetToolTipHeading() const //override
{
    return SceneNodeUtils::GetLatentToolTipHeading( Super::GetToolTipHeading() );
}

void
UK2Node_InteractiveStoryboardPlayScene::ExpandNode( FKismetCompilerContext& CompilerContext, UEdGraph* SourceGraph ) //override
{
    Super::ExpandNode( CompilerContext, SourceGraph );

    if( !SceneNodeUtils::CheckScenePin( CompilerContext, *this, SceneClass ) )
    {
        BreakAllNodeLinks();
        return;
    }

    UEdGraphPin* SubsystemPin = GetSubsystemPin();
    if( !SubsystemPin || SubsystemPin->LinkedTo.Num() == 0 )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.subsystem-not-connected", "@@ needs the Interactive Storyboard subsystem connected to its Subsystem pin." ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    UFunction* PlaySceneFunction = UInteractiveStoryboardSubsystem::StaticClass()->FindFunctionByName( GET_FUNCTION_NAME_CHECKED( UInteractiveStoryboardSubsystem, PlayScene ) );
    FDelegateProperty* EventParameter = PlaySceneFunction ? FindFProperty<FDelegateProperty>( PlaySceneFunction, TEXT( "OnSceneExited" ) ) : nullptr;
    if( !EventParameter )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.no-function", "ICE: PlayScene of the subsystem not found for @@" ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    const UEdGraphSchema_K2* Schema = CompilerContext.GetSchema();
    bool bIsErrorFree = true;

    // Variable behind the Scene output pin: persistent in the event graph, like the outputs of asynchronous nodes
    UK2Node_TemporaryVariable* SceneVariable = CompilerContext.SpawnInternalVariable( this, UEdGraphSchema_K2::PC_Object, NAME_None, SceneClass.Get() );
    UEdGraphPin* SceneVariablePin = SceneVariable->GetVariablePin();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetSceneOutputPin(), *SceneVariablePin ).CanSafeConnect();

    // Played = Scene: the scene variable is changed during PlayScene, if the previous scene of this node is interrupted
    UK2Node_TemporaryVariable* PlayedSceneVariable = CompilerContext.SpawnInternalVariable( this, UEdGraphSchema_K2::PC_Object, NAME_None, SceneClass.Get() );
    UEdGraphPin* PlayedSceneVariablePin = PlayedSceneVariable->GetVariablePin();
    UK2Node_AssignmentStatement* AssignPlayedScene = SceneNodeUtils::SpawnAssignment( CompilerContext, *this, SourceGraph, *PlayedSceneVariablePin, bIsErrorFree );
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetExecPin(), *AssignPlayedScene->GetExecPin() ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetScenePin(), *AssignPlayedScene->GetValuePin() ).CanSafeConnect();

    // Subsystem.PlayScene( Played, exit event )
    UK2Node_CallFunction* PlaySceneNode = CompilerContext.SpawnIntermediateNode<UK2Node_CallFunction>( this, SourceGraph );
    PlaySceneNode->SetFromFunction( PlaySceneFunction );
    PlaySceneNode->AllocateDefaultPins();
    UEdGraphPin* PlaySceneSelfPin = Schema->FindSelfPin( *PlaySceneNode, EGPD_Input );
    UEdGraphPin* PlaySceneScenePin = PlaySceneNode->FindPin( TEXT( "Scene" ), EGPD_Input );
    UEdGraphPin* PlaySceneEventPin = PlaySceneNode->FindPin( EventParameter->GetFName(), EGPD_Input );
    if( PlaySceneSelfPin && PlaySceneScenePin && PlaySceneEventPin )
    {
        bIsErrorFree &= Schema->TryCreateConnection( AssignPlayedScene->FindPinChecked( UEdGraphSchema_K2::PN_Then ), PlaySceneNode->GetExecPin() );
        bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *SubsystemPin, *PlaySceneSelfPin ).CanSafeConnect();
        bIsErrorFree &= Schema->TryCreateConnection( PlayedSceneVariablePin, PlaySceneScenePin );
    }
    else
    {
        bIsErrorFree = false;
    }

    // Scene variable = Played -> Then, so the Scene output pin is the played scene after Then
    UK2Node_AssignmentStatement* AssignSceneVariable = SceneNodeUtils::SpawnAssignment( CompilerContext, *this, SourceGraph, *SceneVariablePin, bIsErrorFree );
    bIsErrorFree &= Schema->TryCreateConnection( PlaySceneNode->GetThenPin(), AssignSceneVariable->GetExecPin() );
    bIsErrorFree &= Schema->TryCreateConnection( PlayedSceneVariablePin, AssignSceneVariable->GetValuePin() );
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetThenPin(), *AssignSceneVariable->FindPinChecked( UEdGraphSchema_K2::PN_Then ) ).CanSafeConnect();

    // Event receiving the end of the scene -> Scene variable = ending scene
    UK2Node_CustomEvent* EventNode = PlaySceneEventPin ? SceneNodeUtils::SpawnExitEvent( CompilerContext, *this, SourceGraph, EventParameter->SignatureFunction, *PlaySceneEventPin, TEXT( "OnSceneExited" ), bIsErrorFree ) : nullptr;
    UEdGraphPin* AfterAssignPin = EventNode ? SceneNodeUtils::AssignEventScene( CompilerContext, *this, SourceGraph, *EventNode, *SceneVariablePin, SceneClass, bIsErrorFree ) : nullptr;
    UEdGraphPin* EventValidPin = EventNode ? EventNode->FindPin( TEXT( "bIsOutputValueValid" ), EGPD_Output ) : nullptr;
    if( AfterAssignPin && EventValidPin )
    {
        // -> Branch on IsOutputValueValid: true goes to the switch on the output value, false to Interrupted
        UK2Node_IfThenElse* BranchNode = CompilerContext.SpawnIntermediateNode<UK2Node_IfThenElse>( this, SourceGraph );
        BranchNode->AllocateDefaultPins();
        bIsErrorFree &= Schema->TryCreateConnection( AfterAssignPin, BranchNode->GetExecPin() );
        bIsErrorFree &= Schema->TryCreateConnection( EventValidPin, BranchNode->GetConditionPin() );
        bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetInterruptedPin(), *BranchNode->GetElsePin() ).CanSafeConnect();

        SceneNodeUtils::ExpandSwitchOnOutputValue( CompilerContext, *this, SourceGraph, *BranchNode->GetThenPin(), *EventNode, SceneClass, bIsErrorFree );
    }
    else
    {
        bIsErrorFree = false;
    }

    if( !bIsErrorFree )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.expansion", "ICE: @@ could not be expanded" ).ToString(), this );
    }

    BreakAllNodeLinks();
}

bool
UK2Node_InteractiveStoryboardPlayScene::HasExternalDependencies( TArray<UStruct*>* OptionalOutput ) const //override
{
    const bool bHasDependency = SceneNodeUtils::AddSceneClassDependency( SceneClass, GetBlueprint(), OptionalOutput );
    const bool bSuperHasDependencies = Super::HasExternalDependencies( OptionalOutput );
    return bHasDependency || bSuperHasDependencies;
}

void
UK2Node_InteractiveStoryboardPlayScene::GetMenuActions( FBlueprintActionDatabaseRegistrar& ActionRegistrar ) const //override
{
    SceneNodeUtils::RegisterMenuAction( *this, ActionRegistrar );
}

FText
UK2Node_InteractiveStoryboardPlayScene::GetMenuCategory() const //override
{
    return SceneNodeUtils::GetMenuCategory();
}

bool
UK2Node_InteractiveStoryboardPlayScene::IsLatentForMacros() const //override
{
    // A macro using the node is latent: it cannot be placed in a function graph
    return true;
}

void
UK2Node_InteractiveStoryboardPlayScene::CreateSceneClassPins()
{
    SceneNodeUtils::CreateSceneOutputPin( *this, SceneClass, LOCTEXT( "scene-output-pin.tooltip", "After Then: the scene played.\nAfter an output value pin or Interrupted: the scene which ends." ) );
    SceneNodeUtils::CreateOutputValuePins( *this, SceneClass, LOCTEXT( "output-pin.tooltip", "Fired when the scene exits with {0}." ) );

    // After the output value pins
    UEdGraphPin* InterruptedPin = CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, InterruptedPinName );
    InterruptedPin->PinToolTip = LOCTEXT( "interrupted-pin.tooltip", "Fired when the scene ends without output value: it is replaced by another scene (even by itself), or the level changes." ).ToString();
}

void
UK2Node_InteractiveStoryboardPlayScene::RefreshSceneClassPins()
{
    TArray<UEdGraphPin*> OldPins = SceneNodeUtils::RemoveSceneClassPins( *this );
    CreateSceneClassPins();

    // Move the links of the old pins to the new pins of the same name (links of removed pins are kept as orphaned pins)
    RewireOldPinsToNewPins( OldPins, Pins, nullptr );

    SceneNodeUtils::NotifySceneClassPinsChanged( *this );
}

#undef LOCTEXT_NAMESPACE
