// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "K2Node_InteractiveStoryboardOnSceneExited.h"

#include "BlueprintActionDatabaseRegistrar.h"
#include "BlueprintNodeSpawner.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_AssignmentStatement.h"
#include "K2Node_CreateDelegate.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Self.h"
#include "K2Node_SwitchName.h"
#include "K2Node_TemporaryVariable.h"
#include "Kismet2/CompilerResultsLog.h"
#include "KismetCompiler.h"
#include "Styling/AppStyle.h"

#include "InteractiveStoryboardScene.h"

#define LOCTEXT_NAMESPACE "K2Node_InteractiveStoryboardOnSceneExited"

UK2Node_InteractiveStoryboardOnSceneExited::UK2Node_InteractiveStoryboardOnSceneExited( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
    // Keep the links of the output pins of removed output values (exec pins are not saved by default)
    OrphanedPinSaveMode = ESaveOrphanPinMode::SaveAll;
}

//static
FName
UK2Node_InteractiveStoryboardOnSceneExited::GetScenePinName()
{
    return FName( TEXT( "Scene" ) );
}

//static
FName
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneOutputPinName()
{
    // Displayed as "Scene", but named differently from the input pin
    return FName( TEXT( "SceneOutput" ) );
}

//static
FName
UK2Node_InteractiveStoryboardOnSceneExited::GetOutputPinName( FName OutputValue )
{
    // Prefixed, so an output value never collides with the other pins of the node
    return FName( *FString::Printf( TEXT( "Output_%s" ), *OutputValue.ToString() ) );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetScenePin() const
{
    return FindPin( GetScenePinName(), EGPD_Input );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneOutputPin() const
{
    return FindPin( GetSceneOutputPinName(), EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetThenPin() const
{
    return FindPin( UEdGraphSchema_K2::PN_Then, EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardOnSceneExited::GetOutputPin( FName OutputValue ) const
{
    return FindPin( GetOutputPinName( OutputValue ), EGPD_Output );
}

UClass*
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneClass() const
{
    return SceneClass;
}

TArray<FName>
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneOutputValues() const
{
    TArray<FName> OutputValues;
    if( !IsSceneClassValid() )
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
UK2Node_InteractiveStoryboardOnSceneExited::AllocateDefaultPins() //override
{
    CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Execute );
    CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Then );

    // Typed with the base class, so a scene of any class can be connected (and its class deduced)
    UEdGraphPin* ScenePin = CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Object, UInteractiveStoryboardScene::StaticClass(), GetScenePinName() );
    ScenePin->PinToolTip = LOCTEXT( "scene-pin.tooltip", "Scene to listen to. Its type must be a scene Blueprint, which gives the output pins." ).ToString();

    // Typed with the scene class, so its variables and functions are reachable without cast
    UClass* SceneOutputClass = IsSceneClassValid() ? SceneClass.Get() : UInteractiveStoryboardScene::StaticClass();
    UEdGraphPin* SceneOutputPin = CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Object, SceneOutputClass, GetSceneOutputPinName() );
    SceneOutputPin->PinFriendlyName = LOCTEXT( "scene-output-pin.name", "Scene" );
    SceneOutputPin->PinToolTip = LOCTEXT( "scene-output-pin.tooltip", "After Then: the scene listened to.\nAfter an output value pin: the scene which exits." ).ToString();

    for( const FName& OutputValue : GetSceneOutputValues() )
    {
        UEdGraphPin* OutputPin = CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, GetOutputPinName( OutputValue ) );
        OutputPin->PinFriendlyName = FText::FromName( OutputValue );
        OutputPin->PinToolTip = FText::Format( LOCTEXT( "output-pin.tooltip", "Fired each time the scene exits with {0}." ), FText::FromName( OutputValue ) ).ToString();
    }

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
    OutColor = FLinearColor::White;
    return FSlateIcon( FAppStyle::GetAppStyleSetName(), "GraphEditor.Event_16x" );
}

void
UK2Node_InteractiveStoryboardOnSceneExited::PinConnectionListChanged( UEdGraphPin* Pin ) //override
{
    Super::PinConnectionListChanged( Pin );

    // Keep the current class when the scene pin is disconnected, so the output pins and their links are kept
    if( !Pin || Pin->PinName != GetScenePinName() || Pin->LinkedTo.Num() == 0 )
        return;

    UClass* NewSceneClass = GetSceneClassFromPinType( Pin->LinkedTo[0]->PinType, *this );
    if( NewSceneClass == SceneClass )
        return;

    Modify();
    SceneClass = NewSceneClass;

    // Rebuild the output pins from the new class (links of removed pins are kept as orphaned pins)
    ReconstructNode();
}

bool
UK2Node_InteractiveStoryboardOnSceneExited::IsCompatibleWithGraph( const UEdGraph* TargetGraph ) const //override
{
    // The node is expanded into an event, which can only be placed in an event graph
    const EGraphType GraphType = TargetGraph->GetSchema()->GetGraphType( TargetGraph );
    return GraphType == EGraphType::GT_Ubergraph && Super::IsCompatibleWithGraph( TargetGraph );
}

void
UK2Node_InteractiveStoryboardOnSceneExited::ExpandNode( FKismetCompilerContext& CompilerContext, UEdGraph* SourceGraph ) //override
{
    Super::ExpandNode( CompilerContext, SourceGraph );

    const UEdGraphSchema_K2* Schema = CompilerContext.GetSchema();
    UEdGraphPin* ExecPin = GetExecPin();
    UEdGraphPin* ThenPin = GetThenPin();
    UEdGraphPin* ScenePin = GetScenePin();
    UEdGraphPin* SceneOutputPin = GetSceneOutputPin();

    // Checked at expansion, when the links of the node are still the ones of the user
    if( !ScenePin || ScenePin->LinkedTo.Num() == 0 )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.scene-not-connected", "@@ needs a scene connected to its Scene pin." ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    if( !IsSceneClassValid() )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.base-class", "@@ needs a scene typed with a scene Blueprint: the base Interactive Storyboard Scene class is not allowed." ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    if( GetSceneClassFromPinType( ScenePin->LinkedTo[0]->PinType, *this ) != SceneClass )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.class-mismatch", "@@ was built for another scene class: reconnect its Scene pin or refresh the node." ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    FMulticastDelegateProperty* DelegateProperty = FindFProperty<FMulticastDelegateProperty>( UInteractiveStoryboardScene::StaticClass(), GET_MEMBER_NAME_CHECKED( UInteractiveStoryboardScene, OnSceneExited ) );
    if( !DelegateProperty )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.no-delegate", "ICE: OnSceneExited not found for @@" ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    bool bIsErrorFree = true;

    // Variable behind the Scene output pin: persistent in the event graph, like the outputs of asynchronous nodes
    UK2Node_TemporaryVariable* SceneVariable = CompilerContext.SpawnInternalVariable( this, UEdGraphSchema_K2::PC_Object, NAME_None, SceneClass.Get() );
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *SceneOutputPin, *SceneVariable->GetVariablePin() ).CanSafeConnect();

    // Scene variable = connected scene, so the Scene output pin is valid after Then
    UK2Node_AssignmentStatement* AssignListenedScene = CompilerContext.SpawnIntermediateNode<UK2Node_AssignmentStatement>( this, SourceGraph );
    AssignListenedScene->AllocateDefaultPins();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *ExecPin, *AssignListenedScene->GetExecPin() ).CanSafeConnect();
    bIsErrorFree &= Schema->TryCreateConnection( SceneVariable->GetVariablePin(), AssignListenedScene->GetVariablePin() );
    AssignListenedScene->NotifyPinConnectionListChanged( AssignListenedScene->GetVariablePin() );
    bIsErrorFree &= CompilerContext.CopyPinLinksToIntermediate( *ScenePin, *AssignListenedScene->GetValuePin() ).CanSafeConnect();
    AssignListenedScene->NotifyPinConnectionListChanged( AssignListenedScene->GetValuePin() );

    // Bind to OnSceneExited of the scene
    UK2Node_AddDelegate* AddDelegateNode = CompilerContext.SpawnIntermediateNode<UK2Node_AddDelegate>( this, SourceGraph );
    AddDelegateNode->SetFromProperty( DelegateProperty, /* bSelfContext */ false, DelegateProperty->GetOwnerClass() );
    AddDelegateNode->AllocateDefaultPins();
    bIsErrorFree &= Schema->TryCreateConnection( AssignListenedScene->FindPinChecked( UEdGraphSchema_K2::PN_Then ), AddDelegateNode->GetExecPin() );
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *ThenPin, *AddDelegateNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ) ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *ScenePin, *AddDelegateNode->FindPinChecked( UEdGraphSchema_K2::PN_Self ) ).CanSafeConnect();

    // Event receiving the exit, with the signature of OnSceneExited
    UK2Node_CustomEvent* EventNode = CompilerContext.SpawnIntermediateNode<UK2Node_CustomEvent>( this, SourceGraph );
    EventNode->CustomFunctionName = FName( *FString::Printf( TEXT( "OnSceneExited_%s" ), *CompilerContext.GetGuid( this ) ) );
    EventNode->AllocateDefaultPins();

    if( UFunction* DelegateSignature = AddDelegateNode->GetDelegateSignature() )
    {
        for( TFieldIterator<FProperty> ParameterIterator( DelegateSignature ); ParameterIterator && ParameterIterator->HasAnyPropertyFlags( CPF_Parm ); ++ParameterIterator )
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
    UK2Node_Self* SelfNode = CompilerContext.SpawnIntermediateNode<UK2Node_Self>( this, SourceGraph );
    SelfNode->AllocateDefaultPins();
    UK2Node_CreateDelegate* CreateDelegateNode = CompilerContext.SpawnIntermediateNode<UK2Node_CreateDelegate>( this, SourceGraph );
    CreateDelegateNode->AllocateDefaultPins();
    bIsErrorFree &= Schema->TryCreateConnection( AddDelegateNode->GetDelegatePin(), CreateDelegateNode->GetDelegateOutPin() );
    bIsErrorFree &= Schema->TryCreateConnection( SelfNode->FindPinChecked( UEdGraphSchema_K2::PN_Self ), CreateDelegateNode->GetObjectInPin() );
    CreateDelegateNode->SetFunction( EventNode->GetFunctionName() );

    // Switch on the output value, with one case per output pin
    const TArray<FName> OutputValues = GetSceneOutputValues();
    UK2Node_SwitchName* SwitchNode = CompilerContext.SpawnIntermediateNode<UK2Node_SwitchName>( this, SourceGraph );
    SwitchNode->bHasDefaultPin = false;
    SwitchNode->PinNames = OutputValues;
    SwitchNode->AllocateDefaultPins();

    // Scene variable = exiting scene (cast to the scene class), so the Scene output pin is valid after an output value pin
    UEdGraphPin* EventScenePin = EventNode->FindPin( TEXT( "Scene" ), EGPD_Output );
    UEdGraphPin* EventOutputValuePin = EventNode->FindPin( TEXT( "OutputValue" ), EGPD_Output );
    if( EventScenePin && EventOutputValuePin )
    {
        UK2Node_DynamicCast* CastNode = CompilerContext.SpawnIntermediateNode<UK2Node_DynamicCast>( this, SourceGraph );
        CastNode->TargetType = SceneClass;
        CastNode->SetPurity( true );
        CastNode->AllocateDefaultPins();
        bIsErrorFree &= Schema->TryCreateConnection( EventScenePin, CastNode->GetCastSourcePin() );

        UK2Node_AssignmentStatement* AssignExitedScene = CompilerContext.SpawnIntermediateNode<UK2Node_AssignmentStatement>( this, SourceGraph );
        AssignExitedScene->AllocateDefaultPins();
        bIsErrorFree &= Schema->TryCreateConnection( EventNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ), AssignExitedScene->GetExecPin() );
        bIsErrorFree &= Schema->TryCreateConnection( SceneVariable->GetVariablePin(), AssignExitedScene->GetVariablePin() );
        AssignExitedScene->NotifyPinConnectionListChanged( AssignExitedScene->GetVariablePin() );
        bIsErrorFree &= Schema->TryCreateConnection( CastNode->GetCastResultPin(), AssignExitedScene->GetValuePin() );
        AssignExitedScene->NotifyPinConnectionListChanged( AssignExitedScene->GetValuePin() );

        bIsErrorFree &= Schema->TryCreateConnection( AssignExitedScene->FindPinChecked( UEdGraphSchema_K2::PN_Then ), SwitchNode->GetExecPin() );
        bIsErrorFree &= Schema->TryCreateConnection( EventOutputValuePin, SwitchNode->GetSelectionPin() );
    }
    else
    {
        bIsErrorFree = false;
    }

    for( const FName& OutputValue : OutputValues )
    {
        UEdGraphPin* OutputPin = GetOutputPin( OutputValue );
        UEdGraphPin* CasePin = SwitchNode->FindPin( OutputValue, EGPD_Output );
        if( OutputPin && CasePin )
        {
            bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *OutputPin, *CasePin ).CanSafeConnect();
        }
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
    // Depend on the scene class, so this node is reconstructed when the scene blueprint is compiled
    UClass* DependencyClass = SceneClass;
    const UBlueprint* SourceBlueprint = DependencyClass ? Cast<UBlueprint>( DependencyClass->ClassGeneratedBy ) : nullptr;
    const bool bHasDependency = SourceBlueprint && SourceBlueprint != GetBlueprint();
    if( bHasDependency && OptionalOutput )
    {
        OptionalOutput->AddUnique( DependencyClass );
    }

    const bool bSuperHasDependencies = Super::HasExternalDependencies( OptionalOutput );
    return bHasDependency || bSuperHasDependencies;
}

void
UK2Node_InteractiveStoryboardOnSceneExited::GetMenuActions( FBlueprintActionDatabaseRegistrar& ActionRegistrar ) const //override
{
    UClass* ActionKey = GetClass();
    if( ActionRegistrar.IsOpenForRegistration( ActionKey ) )
    {
        UBlueprintNodeSpawner* NodeSpawner = UBlueprintNodeSpawner::Create( ActionKey );
        check( NodeSpawner );
        ActionRegistrar.AddBlueprintAction( ActionKey, NodeSpawner );
    }
}

FText
UK2Node_InteractiveStoryboardOnSceneExited::GetMenuCategory() const //override
{
    return LOCTEXT( "menu-category", "Interactive Storyboard" );
}

//static
UClass*
UK2Node_InteractiveStoryboardOnSceneExited::GetSceneClassFromPinType( const FEdGraphPinType& PinType, const UEdGraphNode& Node )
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
UK2Node_InteractiveStoryboardOnSceneExited::IsSceneClassValid() const
{
    return SceneClass && SceneClass != UInteractiveStoryboardScene::StaticClass();
}

#undef LOCTEXT_NAMESPACE
