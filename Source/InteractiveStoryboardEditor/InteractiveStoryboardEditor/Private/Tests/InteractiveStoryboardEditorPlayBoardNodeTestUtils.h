// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameFramework/Actor.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardEditorNodeTestUtils.h"
#include "InteractiveStoryboardEditorTestUtils.h"
#include "InteractiveStoryboardSubsystem.h"
#include "K2Node_InteractiveStoryboardPlayBoard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Name of the event of the player blueprint. */
inline const TCHAR* PlayFunctionName = TEXT( "Play" );

/** Name of the variable set by the player blueprint to 'Then', after Then. */
inline const TCHAR* ThenFiredVariableName = TEXT( "ThenFired" );

/** Name of the variable set by the player blueprint with the name of the pin fired when the board ends. */
inline const TCHAR* FiredVariableName = TEXT( "Fired" );

/** Name of the variable set by the player blueprint with the Output Value pin, after Exited. */
inline const TCHAR* ExitedValueVariableName = TEXT( "ExitedValue" );

/**
 * Actor blueprint with a Play Board node.
 *
 * Its custom event Play( Subsystem, Board ) executes the node:
 * - after Then, ThenFired = 'Then'
 * - after a pin depending on the board (see LinkBoardPins()), Fired =
 *   the name displayed for the pin: an output value, 'Exited' or
 *   'Interrupted'
 * - after Exited, ExitedValue = Output Value pin
 *
 * The Board parameter is only connected to the node by
 * ConnectBoardVariable().
 */
struct FPlayerBlueprint
{
    /**
     * Create the blueprint, with a board chosen on the Board pin of the
     * node if it is not null. Return false on failure.
     *
     * The blueprint is created in an empty transient package, unless
     * the package of an asset is given: the blueprint is then the
     * asset of this package, with its name.
     */
    bool Create( UInteractiveStoryboardBoard* LiteralBoard, bool bConnectSubsystem, UPackage* AssetPackage = nullptr )
    {
        UPackage* Package = AssetPackage ? AssetPackage : CreateTestPackage( TEXT( "Player" ) );
        const FName BlueprintName = AssetPackage ? FPackageName::GetShortFName( AssetPackage->GetFName() ) : FName( TEXT( "BP_TestPlayer" ) );
        Blueprint = FKismetEditorUtilities::CreateBlueprint( AActor::StaticClass(), Package, BlueprintName, BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass() );
        Graph = Blueprint ? FBlueprintEditorUtils::FindEventGraph( Blueprint ) : nullptr;
        if( !Graph )
            return false;

        const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();

        FEdGraphPinType NamePinType;
        NamePinType.PinCategory = UEdGraphSchema_K2::PC_Name;
        FBlueprintEditorUtils::AddMemberVariable( Blueprint, ThenFiredVariableName, NamePinType );
        FBlueprintEditorUtils::AddMemberVariable( Blueprint, FiredVariableName, NamePinType );
        FBlueprintEditorUtils::AddMemberVariable( Blueprint, ExitedValueVariableName, NamePinType );

        // Custom event Play( Subsystem, Board ), in the event graph (the node expands into an event)
        FGraphNodeCreator<UK2Node_CustomEvent> EventCreator( *Graph );
        EntryNode = EventCreator.CreateNode();
        EntryNode->CustomFunctionName = PlayFunctionName;
        EventCreator.Finalize();

        FEdGraphPinType SubsystemPinType;
        SubsystemPinType.PinCategory = UEdGraphSchema_K2::PC_Object;
        SubsystemPinType.PinSubCategoryObject = UInteractiveStoryboardSubsystem::StaticClass();
        UEdGraphPin* EntrySubsystemPin = EntryNode->CreateUserDefinedPin( TEXT( "Subsystem" ), SubsystemPinType, EGPD_Output );

        FEdGraphPinType BoardPinType;
        BoardPinType.PinCategory = UEdGraphSchema_K2::PC_Object;
        BoardPinType.PinSubCategoryObject = UInteractiveStoryboardBoard::StaticClass();
        EntryNode->CreateUserDefinedPin( TEXT( "Board" ), BoardPinType, EGPD_Output );

        FGraphNodeCreator<UK2Node_InteractiveStoryboardPlayBoard> NodeCreator( *Graph );
        Node = NodeCreator.CreateNode();
        NodeCreator.Finalize();

        Schema->TryCreateConnection( EntryNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ), Node->GetExecPin() );
        if( bConnectSubsystem )
        {
            Schema->TryCreateConnection( EntrySubsystemPin, Node->GetSubsystemPin() );
        }
        if( LiteralBoard )
        {
            SetLiteralBoard( LiteralBoard );
        }

        AddVariableSetNode( ThenFiredVariableName, Node->GetThenPin(), TEXT( "Then" ) );

        return true;
    }

    /**
     * Find the nodes of a blueprint created by Create(), once it is
     * loaded again from its file. Return false if its Play Board node
     * is not found.
     */
    bool Find( UBlueprint* LoadedBlueprint )
    {
        Blueprint = LoadedBlueprint;
        Graph = Blueprint ? FBlueprintEditorUtils::FindEventGraph( Blueprint ) : nullptr;
        EntryNode = nullptr;
        Node = nullptr;
        if( !Graph )
            return false;

        for( UEdGraphNode* GraphNode : Graph->Nodes )
        {
            if( UK2Node_CustomEvent* EventNode = Cast<UK2Node_CustomEvent>( GraphNode ) )
            {
                EntryNode = EventNode;
            }
            else if( UK2Node_InteractiveStoryboardPlayBoard* PlayBoardNode = Cast<UK2Node_InteractiveStoryboardPlayBoard>( GraphNode ) )
            {
                Node = PlayBoardNode;
            }
        }

        return Node != nullptr;
    }

    /** Choose a board on the Board pin of the node, like its asset picker does. */
    void SetLiteralBoard( UInteractiveStoryboardBoard* Board )
    {
        GetDefault<UEdGraphSchema_K2>()->TrySetDefaultObject( *Node->GetBoardPin(), Board );
    }

    /** Connect the Board parameter of the event to the Board pin of the node. */
    void ConnectBoardVariable()
    {
        GetDefault<UEdGraphSchema_K2>()->TryCreateConnection( EntryNode->FindPinChecked( TEXT( "Board" ), EGPD_Output ), Node->GetBoardPin() );
    }

    /** Disconnect the Board pin of the node. */
    void DisconnectBoardVariable()
    {
        BreakPinLinks( *Node->GetBoardPin() );
    }

    /**
     * Break the links of a pin, and notify its node and the linked
     * nodes.
     *
     * UEdGraphSchema_K2::BreakPinLinks() is not used: it opens a
     * transaction, and the undo buffer of the editor would then
     * reference the nodes of the test after their destruction.
     */
    static void BreakPinLinks( UEdGraphPin& Pin )
    {
        Pin.BreakAllPinLinks( /* bNotifyNodes */ true );
    }

    /** Set the value of the Input Value pin of the node. */
    void SetInputValue( FName InputValue )
    {
        GetDefault<UEdGraphSchema_K2>()->TrySetDefaultValue( *Node->GetInputValuePin(), InputValue.ToString() );
    }

    /**
     * Link each exec pin depending on the board which is not linked
     * yet: Fired = the name displayed for the pin, then after Exited,
     * ExitedValue = Output Value pin.
     */
    void LinkBoardPins()
    {
        // Copied: the nodes are not changed, but the links are
        const TArray<UEdGraphPin*> NodePins = Node->Pins;
        for( UEdGraphPin* Pin : NodePins )
        {
            const bool bIsBoardExecPin = Pin->Direction == EGPD_Output
                                      && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec
                                      && Pin->PinName != UEdGraphSchema_K2::PN_Then
                                      && !Pin->bOrphanedPin;
            if( !bIsBoardExecPin || Pin->LinkedTo.Num() > 0 )
                continue;

            const FString FiredName = Pin->PinFriendlyName.IsEmpty() ? Pin->PinName.ToString() : Pin->PinFriendlyName.ToString();
            UK2Node_VariableSet* SetFiredNode = AddVariableSetNode( FiredVariableName, Pin, FiredName );
            if( Pin == Node->GetExitedPin() )
            {
                UK2Node_VariableSet* SetExitedValueNode = AddVariableSetNode( ExitedValueVariableName, SetFiredNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ), FString() );
                GetDefault<UEdGraphSchema_K2>()->TryCreateConnection( Node->GetOutputValuePin(), SetExitedValueNode->FindPinChecked( ExitedValueVariableName ) );
            }
        }
    }

    /** Compile the blueprint. Return true if it compiles without error. */
    bool Compile()
    {
        FKismetEditorUtilities::CompileBlueprint( Blueprint );
        return IsCompiledWithoutError( *Blueprint );
    }

    /** Return true if a pin of the node is orphaned. */
    bool HasOrphanedPin() const
    {
        return Node->Pins.ContainsByPredicate( []( const UEdGraphPin* Pin ) { return Pin->bOrphanedPin; } );
    }

    UBlueprint* Blueprint = nullptr;
    UEdGraph* Graph = nullptr;
    UK2Node_CustomEvent* EntryNode = nullptr;
    UK2Node_InteractiveStoryboardPlayBoard* Node = nullptr;

private:
    /** Add a node setting a variable, executed after an exec pin, with a value if it is not empty. */
    UK2Node_VariableSet* AddVariableSetNode( const TCHAR* VariableName, UEdGraphPin* PreviousExecPin, const FString& Value )
    {
        const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();

        FGraphNodeCreator<UK2Node_VariableSet> SetCreator( *Graph );
        UK2Node_VariableSet* SetNode = SetCreator.CreateNode();
        SetNode->VariableReference.SetSelfMember( VariableName );
        SetCreator.Finalize();

        Schema->TryCreateConnection( PreviousExecPin, SetNode->GetExecPin() );
        if( !Value.IsEmpty() )
        {
            Schema->TrySetDefaultValue( *SetNode->FindPinChecked( VariableName ), Value );
        }

        return SetNode;
    }
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
