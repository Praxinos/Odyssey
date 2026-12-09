// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "K2Node_InteractiveStoryboardPlayBoard.h"

#include "EdGraphSchema_K2.h"
#include "K2Node_AssignmentStatement.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_SwitchName.h"
#include "K2Node_TemporaryVariable.h"
#include "Kismet2/CompilerResultsLog.h"
#include "KismetCompiler.h"
#include "Styling/AppStyle.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardSceneNodeUtils.h"
#include "InteractiveStoryboardSubsystem.h"

#define LOCTEXT_NAMESPACE "K2Node_InteractiveStoryboardPlayBoard"

using namespace Odyssey::InteractiveStoryboard;

namespace
{

/** Name of the subsystem input pin. */
const FName SubsystemPinName( TEXT( "Subsystem" ) );

/** Name of the board input pin. */
const FName BoardPinName( TEXT( "Board" ) );

/** Name of the input pin of the input value the board is played from. */
const FName InputValuePinName( TEXT( "InputValue" ) );

/** Name of the exec output pin fired when a board which is not literal exits. */
const FName ExitedPinName( TEXT( "Exited" ) );

/** Name of the output pin giving the output value after Exited. */
const FName OutputValuePinName( TEXT( "OutputValue" ) );

/** Name of the exec output pin fired when the board ends without output value. */
const FName InterruptedPinName( TEXT( "Interrupted" ) );

/** Return values without None nor duplicates, in the same order. */
TArray<FName>
GetUniqueValues( const TArray<FName>& Values )
{
    TArray<FName> UniqueValues;
    for( const FName& Value : Values )
    {
        if( !Value.IsNone() )
        {
            UniqueValues.AddUnique( Value );
        }
    }

    return UniqueValues;
}

/**
 * Return the board chosen on a Board pin.
 *
 * Return nullptr if no board is chosen, or if the pin is connected.
 */
UInteractiveStoryboardBoard*
GetLiteralBoardOfPin( const UEdGraphPin* BoardPin )
{
    if( !BoardPin || BoardPin->LinkedTo.Num() > 0 )
        return nullptr;

    return Cast<UInteractiveStoryboardBoard>( BoardPin->DefaultObject );
}

/** Return the names of the pins depending on the board, in their order on the node. */
TArray<FName>
GetBoardPinNames( const UInteractiveStoryboardBoard* LiteralBoard )
{
    TArray<FName> PinNames;
    if( LiteralBoard )
    {
        for( const FName& OutputValue : GetUniqueValues( LiteralBoard->GetOutputValues() ) )
        {
            PinNames.Add( SceneNodeUtils::GetOutputPinName( OutputValue ) );
        }
    }
    else
    {
        PinNames.Add( ExitedPinName );
        PinNames.Add( OutputValuePinName );
    }
    PinNames.Add( InterruptedPinName );

    return PinNames;
}

/** Check if a pin of the node depends on the board: an output pin, except Then and the orphaned pins. */
bool
IsBoardPin( const UEdGraphPin& Pin )
{
    return !Pin.bOrphanedPin && Pin.Direction == EGPD_Output && Pin.PinName != UEdGraphSchema_K2::PN_Then;
}

} // namespace

UK2Node_InteractiveStoryboardPlayBoard::UK2Node_InteractiveStoryboardPlayBoard( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
    // Keep the links of the output pins of removed output values (exec pins are not saved by default)
    OrphanedPinSaveMode = ESaveOrphanPinMode::SaveAll;
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetSubsystemPin() const
{
    return FindPin( SubsystemPinName, EGPD_Input );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetBoardPin() const
{
    return FindPin( BoardPinName, EGPD_Input );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetInputValuePin() const
{
    return FindPin( InputValuePinName, EGPD_Input );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetThenPin() const
{
    return FindPin( UEdGraphSchema_K2::PN_Then, EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetOutputPin( FName OutputValue ) const
{
    return FindPin( SceneNodeUtils::GetOutputPinName( OutputValue ), EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetExitedPin() const
{
    return FindPin( ExitedPinName, EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetOutputValuePin() const
{
    return FindPin( OutputValuePinName, EGPD_Output );
}

UEdGraphPin*
UK2Node_InteractiveStoryboardPlayBoard::GetInterruptedPin() const
{
    return FindPin( InterruptedPinName, EGPD_Output );
}

UInteractiveStoryboardBoard*
UK2Node_InteractiveStoryboardPlayBoard::GetLiteralBoard() const
{
    return GetLiteralBoardOfPin( GetBoardPin() );
}

bool
UK2Node_InteractiveStoryboardPlayBoard::AreBoardPinsUpToDate() const
{
    TArray<FName> CurrentPinNames;
    for( const UEdGraphPin* Pin : Pins )
    {
        if( IsBoardPin( *Pin ) )
        {
            CurrentPinNames.Add( Pin->PinName );
        }
    }

    return CurrentPinNames == GetBoardPinNames( GetLiteralBoard() );
}

bool
UK2Node_InteractiveStoryboardPlayBoard::IsInputValueValid() const
{
    const UInteractiveStoryboardBoard* LiteralBoard = GetLiteralBoard();
    const UEdGraphPin* InputValuePin = GetInputValuePin();
    if( !LiteralBoard || !InputValuePin || InputValuePin->LinkedTo.Num() > 0 )
        return true;

    return LiteralBoard->IsInputValue( FName( *InputValuePin->GetDefaultAsString() ) );
}

bool
UK2Node_InteractiveStoryboardPlayBoard::GetPinValueOptions( const UEdGraphPin& Pin, TArray<FName>& OutOptions ) const //override
{
    if( Pin.PinName != InputValuePinName || Pin.Direction != EGPD_Input )
        return false;

    // Without literal board, the input values are unknown: the pin stays a free text
    const UInteractiveStoryboardBoard* LiteralBoard = GetLiteralBoard();
    if( !LiteralBoard )
        return false;

    OutOptions = GetUniqueValues( LiteralBoard->GetInputValues() );
    return true;
}

void
UK2Node_InteractiveStoryboardPlayBoard::AllocateDefaultPins() //override
{
    CreateFixedPins();

    // A new node has no board yet
    CreateBoardPins( nullptr );

    Super::AllocateDefaultPins();
}

FText
UK2Node_InteractiveStoryboardPlayBoard::GetNodeTitle( ENodeTitleType::Type TitleType ) const //override
{
    const FText Title = LOCTEXT( "title", "Play Board" );
    const UInteractiveStoryboardBoard* LiteralBoard = GetLiteralBoard();
    if( TitleType != ENodeTitleType::FullTitle || !LiteralBoard )
        return Title;

    return FText::Format( LOCTEXT( "full-title", "{0}\n{1}" ), Title, FText::FromString( LiteralBoard->GetName() ) );
}

FText
UK2Node_InteractiveStoryboardPlayBoard::GetTooltipText() const //override
{
    return LOCTEXT( "tooltip", "Play a board with the Interactive Storyboard subsystem, in place of its current scene or board.\n\nWhen executed, play the board from its input value and fire Then.\n\nWith a board chosen on the Board pin: when the board exits, fire the pin of its output value.\nWith a board connected to the Board pin: when the board exits, fire Exited, with its output value on the Output Value pin.\n\nFire Interrupted if the board ends without output value: it is replaced by another scene or board, the level changes, or it stops on a link leading nowhere." );
}

FSlateIcon
UK2Node_InteractiveStoryboardPlayBoard::GetIconAndTint( FLinearColor& OutColor ) const //override
{
    // Like the latent function calls (Delay): the clock is the corner icon
    OutColor = FLinearColor::White;
    return FSlateIcon( FAppStyle::GetAppStyleSetName(), "Kismet.AllClasses.FunctionIcon" );
}

void
UK2Node_InteractiveStoryboardPlayBoard::PinDefaultValueChanged( UEdGraphPin* Pin ) //override
{
    Super::PinDefaultValueChanged( Pin );

    if( Pin && Pin->PinName == BoardPinName && Pin->Direction == EGPD_Input )
    {
        HandleBoardPinChanged();
    }
}

void
UK2Node_InteractiveStoryboardPlayBoard::PinConnectionListChanged( UEdGraphPin* Pin ) //override
{
    Super::PinConnectionListChanged( Pin );

    if( Pin && Pin->PinName == BoardPinName && Pin->Direction == EGPD_Input )
    {
        HandleBoardPinChanged();
    }
}

bool
UK2Node_InteractiveStoryboardPlayBoard::IsCompatibleWithGraph( const UEdGraph* TargetGraph ) const //override
{
    return SceneNodeUtils::IsEventGraph( TargetGraph ) && Super::IsCompatibleWithGraph( TargetGraph );
}

void
UK2Node_InteractiveStoryboardPlayBoard::ReallocatePinsDuringReconstruction( TArray<UEdGraphPin*>& OldPins ) //override
{
    CreateFixedPins();

    // The new Board pin has no value yet: the board is still on the old pin
    UEdGraphPin* const* OldBoardPin = OldPins.FindByPredicate( []( const UEdGraphPin* OldPin )
    {
        return OldPin->PinName == BoardPinName && OldPin->Direction == EGPD_Input;
    } );
    UInteractiveStoryboardBoard* LiteralBoard = OldBoardPin ? GetLiteralBoardOfPin( *OldBoardPin ) : nullptr;
    if( LiteralBoard )
    {
        // The board must be loaded to give its output values, when the Blueprint of the node is loaded first
        PreloadObject( LiteralBoard );
    }
    CreateBoardPins( LiteralBoard );

    RestoreSplitPins( OldPins );
}

FName
UK2Node_InteractiveStoryboardPlayBoard::GetCornerIcon() const //override
{
    // Clock of the latent nodes, like Delay: the output pins except Then are fired later, when the board ends
    return TEXT( "Graph.Latent.LatentIcon" );
}

FText
UK2Node_InteractiveStoryboardPlayBoard::GetToolTipHeading() const //override
{
    return SceneNodeUtils::GetLatentToolTipHeading( Super::GetToolTipHeading() );
}

void
UK2Node_InteractiveStoryboardPlayBoard::ExpandNode( FKismetCompilerContext& CompilerContext, UEdGraph* SourceGraph ) //override
{
    Super::ExpandNode( CompilerContext, SourceGraph );

    UEdGraphPin* SubsystemPin = GetSubsystemPin();
    if( !SubsystemPin || SubsystemPin->LinkedTo.Num() == 0 )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.subsystem-not-connected", "@@ needs the Interactive Storyboard subsystem connected to its Subsystem pin." ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    UEdGraphPin* BoardPin = GetBoardPin();
    UInteractiveStoryboardBoard* LiteralBoard = GetLiteralBoard();
    if( !BoardPin || ( BoardPin->LinkedTo.Num() == 0 && !LiteralBoard ) )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.no-board", "@@ needs a board, chosen on its Board pin or connected to it." ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    // Only a literal board is known at compilation
    if( LiteralBoard && !CheckLiteralBoard( CompilerContext.MessageLog, *LiteralBoard ) )
    {
        BreakAllNodeLinks();
        return;
    }

    UClass* SubsystemClass = UInteractiveStoryboardSubsystem::StaticClass();
    UFunction* PlayBoardFunction = SubsystemClass->FindFunctionByName( GET_FUNCTION_NAME_CHECKED( UInteractiveStoryboardSubsystem, PlayBoard ) );
    UFunction* ReportFunction = SubsystemClass->FindFunctionByName( GET_FUNCTION_NAME_CHECKED( UInteractiveStoryboardSubsystem, ReportUnknownBoardOutputValue ) );
    FDelegateProperty* EventParameter = PlayBoardFunction ? FindFProperty<FDelegateProperty>( PlayBoardFunction, TEXT( "OnBoardExited" ) ) : nullptr;
    if( !EventParameter || !ReportFunction )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.no-function", "ICE: PlayBoard of the subsystem not found for @@" ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    const UEdGraphSchema_K2* Schema = CompilerContext.GetSchema();
    bool bIsErrorFree = true;

    // Subsystem.PlayBoard( Board, Input Value, exit event ) -> Then
    UK2Node_CallFunction* PlayBoardNode = CompilerContext.SpawnIntermediateNode<UK2Node_CallFunction>( this, SourceGraph );
    PlayBoardNode->SetFromFunction( PlayBoardFunction );
    PlayBoardNode->AllocateDefaultPins();
    UEdGraphPin* PlayBoardSelfPin = Schema->FindSelfPin( *PlayBoardNode, EGPD_Input );
    UEdGraphPin* PlayBoardBoardPin = PlayBoardNode->FindPin( TEXT( "Board" ), EGPD_Input );
    UEdGraphPin* PlayBoardInputValuePin = PlayBoardNode->FindPin( TEXT( "InputValue" ), EGPD_Input );
    UEdGraphPin* PlayBoardEventPin = PlayBoardNode->FindPin( EventParameter->GetFName(), EGPD_Input );
    UEdGraphPin* InputValuePin = GetInputValuePin();
    UEdGraphPin* InterruptedPin = GetInterruptedPin();
    if( !PlayBoardSelfPin || !PlayBoardBoardPin || !PlayBoardInputValuePin || !PlayBoardEventPin || !InputValuePin || !InterruptedPin )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.expansion", "ICE: @@ could not be expanded" ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetExecPin(), *PlayBoardNode->GetExecPin() ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *SubsystemPin, *PlayBoardSelfPin ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *BoardPin, *PlayBoardBoardPin ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *InputValuePin, *PlayBoardInputValuePin ).CanSafeConnect();
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetThenPin(), *PlayBoardNode->GetThenPin() ).CanSafeConnect();

    // Event receiving the end of the board -> Branch on IsOutputValueValid
    UK2Node_CustomEvent* EventNode = SceneNodeUtils::SpawnExitEvent( CompilerContext, *this, SourceGraph, EventParameter->SignatureFunction, *PlayBoardEventPin, TEXT( "OnBoardExited" ), bIsErrorFree );
    UEdGraphPin* EventBoardPin = EventNode->FindPin( TEXT( "Board" ), EGPD_Output );
    UEdGraphPin* EventOutputValuePin = EventNode->FindPin( TEXT( "OutputValue" ), EGPD_Output );
    UEdGraphPin* EventValidPin = EventNode->FindPin( TEXT( "bIsOutputValueValid" ), EGPD_Output );
    if( !EventBoardPin || !EventOutputValuePin || !EventValidPin )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.expansion", "ICE: @@ could not be expanded" ).ToString(), this );
        BreakAllNodeLinks();
        return;
    }

    UK2Node_IfThenElse* BranchNode = CompilerContext.SpawnIntermediateNode<UK2Node_IfThenElse>( this, SourceGraph );
    BranchNode->AllocateDefaultPins();
    bIsErrorFree &= Schema->TryCreateConnection( EventNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ), BranchNode->GetExecPin() );
    bIsErrorFree &= Schema->TryCreateConnection( EventValidPin, BranchNode->GetConditionPin() );

    if( LiteralBoard )
    {
        // true -> Switch on the output value: one case per output value pin of the node
        TArray<FName> CaseValues;
        for( const FName& OutputValue : GetUniqueValues( LiteralBoard->GetOutputValues() ) )
        {
            if( GetOutputPin( OutputValue ) )
            {
                CaseValues.Add( OutputValue );
            }
        }

        UK2Node_SwitchName* SwitchNode = CompilerContext.SpawnIntermediateNode<UK2Node_SwitchName>( this, SourceGraph );
        SwitchNode->bHasDefaultPin = true;
        SwitchNode->PinNames = CaseValues;
        SwitchNode->AllocateDefaultPins();
        bIsErrorFree &= Schema->TryCreateConnection( BranchNode->GetThenPin(), SwitchNode->GetExecPin() );
        bIsErrorFree &= Schema->TryCreateConnection( EventOutputValuePin, SwitchNode->GetSelectionPin() );

        for( const FName& CaseValue : CaseValues )
        {
            UEdGraphPin* CasePin = SwitchNode->FindPin( CaseValue, EGPD_Output );
            if( CasePin )
            {
                bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *GetOutputPin( CaseValue ), *CasePin ).CanSafeConnect();
            }
            else
            {
                bIsErrorFree = false;
            }
        }

        // default -> report the output value the node has no pin for -> Interrupted: the board changed since the compilation
        UK2Node_CallFunction* ReportNode = CompilerContext.SpawnIntermediateNode<UK2Node_CallFunction>( this, SourceGraph );
        ReportNode->SetFromFunction( ReportFunction );
        ReportNode->AllocateDefaultPins();
        UEdGraphPin* SwitchDefaultPin = SwitchNode->GetDefaultPin();
        UEdGraphPin* ReportBoardPin = ReportNode->FindPin( TEXT( "Board" ), EGPD_Input );
        UEdGraphPin* ReportOutputValuePin = ReportNode->FindPin( TEXT( "OutputValue" ), EGPD_Input );
        if( SwitchDefaultPin && ReportBoardPin && ReportOutputValuePin )
        {
            bIsErrorFree &= Schema->TryCreateConnection( SwitchDefaultPin, ReportNode->GetExecPin() );
            bIsErrorFree &= Schema->TryCreateConnection( EventBoardPin, ReportBoardPin );
            bIsErrorFree &= Schema->TryCreateConnection( EventOutputValuePin, ReportOutputValuePin );

            // Copied before the links of Interrupted are moved to the branch
            bIsErrorFree &= CompilerContext.CopyPinLinksToIntermediate( *InterruptedPin, *ReportNode->GetThenPin() ).CanSafeConnect();
        }
        else
        {
            bIsErrorFree = false;
        }
    }
    else
    {
        UEdGraphPin* ExitedPin = GetExitedPin();
        UEdGraphPin* OutputValuePin = GetOutputValuePin();
        if( ExitedPin && OutputValuePin )
        {
            // Variable behind the Output Value pin: persistent in the event graph, like the outputs of asynchronous nodes
            UK2Node_TemporaryVariable* OutputValueVariable = CompilerContext.SpawnInternalVariable( this, UEdGraphSchema_K2::PC_Name );
            UEdGraphPin* OutputValueVariablePin = OutputValueVariable->GetVariablePin();
            bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *OutputValuePin, *OutputValueVariablePin ).CanSafeConnect();

            // true -> Output Value variable = output value -> Exited
            UK2Node_AssignmentStatement* AssignOutputValue = SceneNodeUtils::SpawnAssignment( CompilerContext, *this, SourceGraph, *OutputValueVariablePin, bIsErrorFree );
            bIsErrorFree &= Schema->TryCreateConnection( BranchNode->GetThenPin(), AssignOutputValue->GetExecPin() );
            bIsErrorFree &= Schema->TryCreateConnection( EventOutputValuePin, AssignOutputValue->GetValuePin() );
            bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *ExitedPin, *AssignOutputValue->FindPinChecked( UEdGraphSchema_K2::PN_Then ) ).CanSafeConnect();
        }
        else
        {
            bIsErrorFree = false;
        }
    }

    // false -> Interrupted
    bIsErrorFree &= CompilerContext.MovePinLinksToIntermediate( *InterruptedPin, *BranchNode->GetElsePin() ).CanSafeConnect();

    if( !bIsErrorFree )
    {
        CompilerContext.MessageLog.Error( *LOCTEXT( "error.expansion", "ICE: @@ could not be expanded" ).ToString(), this );
    }

    BreakAllNodeLinks();
}

void
UK2Node_InteractiveStoryboardPlayBoard::GetMenuActions( FBlueprintActionDatabaseRegistrar& ActionRegistrar ) const //override
{
    SceneNodeUtils::RegisterMenuAction( *this, ActionRegistrar );
}

FText
UK2Node_InteractiveStoryboardPlayBoard::GetMenuCategory() const //override
{
    return SceneNodeUtils::GetMenuCategory();
}

bool
UK2Node_InteractiveStoryboardPlayBoard::IsLatentForMacros() const //override
{
    // A macro using the node is latent: it cannot be placed in a function graph
    return true;
}

void
UK2Node_InteractiveStoryboardPlayBoard::CreateFixedPins()
{
    CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Execute );
    CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, UEdGraphSchema_K2::PN_Then );

    UEdGraphPin* SubsystemPin = CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Object, UInteractiveStoryboardSubsystem::StaticClass(), SubsystemPinName );
    SubsystemPin->PinToolTip = LOCTEXT( "subsystem-pin.tooltip", "Subsystem playing the board, given by Get Interactive Storyboard Subsystem." ).ToString();

    UEdGraphPin* BoardPin = CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Object, UInteractiveStoryboardBoard::StaticClass(), BoardPinName );
    BoardPin->PinToolTip = LOCTEXT( "board-pin.tooltip", "Board to play.\nChosen on the pin, it gives a pin per output value, and the list of its input values.\nConnected to the pin, its output value is given after Exited." ).ToString();

    UEdGraphPin* InputValuePin = CreatePin( EGPD_Input, UEdGraphSchema_K2::PC_Name, InputValuePinName );
    InputValuePin->PinToolTip = LOCTEXT( "input-value-pin.tooltip", "Input value of the board to play it from." ).ToString();
}

void
UK2Node_InteractiveStoryboardPlayBoard::CreateBoardPins( const UInteractiveStoryboardBoard* LiteralBoard )
{
    if( LiteralBoard )
    {
        for( const FName& OutputValue : GetUniqueValues( LiteralBoard->GetOutputValues() ) )
        {
            UEdGraphPin* OutputPin = CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, SceneNodeUtils::GetOutputPinName( OutputValue ) );
            OutputPin->PinFriendlyName = FText::FromName( OutputValue );
            OutputPin->PinToolTip = FText::Format( LOCTEXT( "output-pin.tooltip", "Fired when the board exits with {0}." ), FText::FromName( OutputValue ) ).ToString();
        }
    }
    else
    {
        UEdGraphPin* ExitedPin = CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, ExitedPinName );
        ExitedPin->PinToolTip = LOCTEXT( "exited-pin.tooltip", "Fired when the board exits with one of its output values, given by Output Value." ).ToString();

        UEdGraphPin* OutputValuePin = CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Name, OutputValuePinName );
        OutputValuePin->PinToolTip = LOCTEXT( "output-value-pin.tooltip", "After Exited: the output value the board exits with." ).ToString();
    }

    // After the pins of the exits
    UEdGraphPin* InterruptedPin = CreatePin( EGPD_Output, UEdGraphSchema_K2::PC_Exec, InterruptedPinName );
    InterruptedPin->PinToolTip = LOCTEXT( "interrupted-pin.tooltip", "Fired when the board ends without output value: it is replaced by another scene or board, the level changes, or it stops on a link leading nowhere." ).ToString();
}

void
UK2Node_InteractiveStoryboardPlayBoard::RefreshBoardPins()
{
    TArray<UEdGraphPin*> OldPins = SceneNodeUtils::RemoveSceneClassPins( *this );
    CreateBoardPins( GetLiteralBoard() );

    // Move the links of the old pins to the new pins of the same name (links of removed pins are kept as orphaned pins)
    RewireOldPinsToNewPins( OldPins, Pins, nullptr );

    SceneNodeUtils::NotifySceneClassPinsChanged( *this );
}

void
UK2Node_InteractiveStoryboardPlayBoard::HandleBoardPinChanged()
{
    // Like Get Data Table Row with its row name: a value which is not an input value of the new board is replaced by its first one
    const UInteractiveStoryboardBoard* LiteralBoard = GetLiteralBoard();
    UEdGraphPin* InputValuePin = GetInputValuePin();
    if( LiteralBoard && InputValuePin && InputValuePin->LinkedTo.Num() == 0 )
    {
        const TArray<FName> InputValues = GetUniqueValues( LiteralBoard->GetInputValues() );
        if( InputValues.Num() > 0 && !InputValues.Contains( FName( *InputValuePin->GetDefaultAsString() ) ) )
        {
            InputValuePin->Modify();
            InputValuePin->DefaultValue = InputValues[0].ToString();
        }
    }

    // Rebuild the pins in place: ReconstructNode() would destroy the Board pin, still used by the caller
    if( !AreBoardPinsUpToDate() )
    {
        RefreshBoardPins();
    }
    else if( UEdGraph* Graph = GetGraph() )
    {
        // The list of the Input Value pin depends on the board
        Graph->NotifyGraphChanged();
    }
}

bool
UK2Node_InteractiveStoryboardPlayBoard::CheckLiteralBoard( FCompilerResultsLog& MessageLog, const UInteractiveStoryboardBoard& LiteralBoard ) const
{
    const FText BoardName = FText::FromString( LiteralBoard.GetName() );
    bool bIsValid = true;

    const UEdGraphPin* InputValuePin = GetInputValuePin();
    if( InputValuePin && InputValuePin->LinkedTo.Num() == 0 )
    {
        const FName InputValue( *InputValuePin->GetDefaultAsString() );
        if( !LiteralBoard.IsInputValue( InputValue ) )
        {
            MessageLog.Error( *FText::Format( LOCTEXT( "error.unknown-input-value", "@@: '{0}' is not an input value of board '{1}'." ), FText::FromName( InputValue ), BoardName ).ToString(), this );
            bIsValid = false;
        }
    }

    // The node is reconstructed when its board changes in the editor, but not when the board changes otherwise (reloaded asset, ...)
    const TArray<FName> BoardPinNames = GetBoardPinNames( &LiteralBoard );
    for( const UEdGraphPin* Pin : Pins )
    {
        if( IsBoardPin( *Pin ) && Pin->LinkedTo.Num() > 0 && !BoardPinNames.Contains( Pin->PinName ) )
        {
            MessageLog.Error( *FText::Format( LOCTEXT( "error.stale-pin", "In use pin @@ no longer exists on node @@ for board '{0}'. Please refresh node or break links to remove pin." ), BoardName ).ToString(), Pin, this );
            bIsValid = false;
        }
    }

    bool bIsPinMissing = false;
    for( const FName& ExpectedPinName : BoardPinNames )
    {
        const UEdGraphPin* ExpectedPin = FindPin( ExpectedPinName, EGPD_Output );
        bIsPinMissing |= !ExpectedPin || ExpectedPin->bOrphanedPin;
    }
    if( bIsPinMissing )
    {
        MessageLog.Warning( *FText::Format( LOCTEXT( "warning.missing-pin", "@@ has no pin for some output values of board '{0}', which fire Interrupted. Please refresh node." ), BoardName ).ToString(), this );
    }

    return bIsValid;
}

#undef LOCTEXT_NAMESPACE
