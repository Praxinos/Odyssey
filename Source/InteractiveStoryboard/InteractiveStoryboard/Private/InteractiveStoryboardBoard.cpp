// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoard.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardErrors.h"
#include "InteractiveStoryboardModule.h"
#include "InteractiveStoryboardPanel.h"

using Odyssey::InteractiveStoryboard::ReportError;

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoard"

UInteractiveStoryboardBoard::UInteractiveStoryboardBoard( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
}

const TArray<FName>&
UInteractiveStoryboardBoard::GetInputValues() const
{
    return InputValues;
}

void
UInteractiveStoryboardBoard::SetInputValues( const TArray<FName>& Values )
{
    InputValues = Values;
}

const TArray<FName>&
UInteractiveStoryboardBoard::GetOutputValues() const
{
    return OutputValues;
}

void
UInteractiveStoryboardBoard::SetOutputValues( const TArray<FName>& Values )
{
    OutputValues = Values;
}

bool
UInteractiveStoryboardBoard::IsInputValue( FName Value ) const
{
    return !Value.IsNone() && InputValues.Contains( Value );
}

bool
UInteractiveStoryboardBoard::IsOutputValue( FName Value ) const
{
    return !Value.IsNone() && OutputValues.Contains( Value );
}

TArray<UInteractiveStoryboardPanel*>
UInteractiveStoryboardBoard::GetPanels() const
{
    return ObjectPtrDecay( Panels );
}

void
UInteractiveStoryboardBoard::AddPanel( UInteractiveStoryboardPanel* Panel )
{
    if( !Panel )
        return;

    ensureMsgf( Panel->GetOuter() == this, TEXT( "Panel '%s' must be created with board '%s' as outer" ), *Panel->GetName(), *GetName() );

    Panels.Add( Panel );
    EnsureUniquePanelIds();
}

void
UInteractiveStoryboardBoard::RemovePanel( UInteractiveStoryboardPanel* Panel )
{
    Panels.Remove( Panel );
}

UInteractiveStoryboardPanel*
UInteractiveStoryboardBoard::FindPanel( const FGuid& Id ) const
{
    if( !Id.IsValid() )
        return nullptr;

    for( UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( Panel && Panel->GetId() == Id )
            return Panel;
    }

    return nullptr;
}

const TArray<FInteractiveStoryboardLink>&
UInteractiveStoryboardBoard::GetLinks() const
{
    return Links;
}

void
UInteractiveStoryboardBoard::AddLink( const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target )
{
    Links.Emplace( Source, Target );
}

int32
UInteractiveStoryboardBoard::RemoveLinks( const FInteractiveStoryboardEndpoint& Source )
{
    return Links.RemoveAll( [&Source]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source; } );
}

int32
UInteractiveStoryboardBoard::RemoveLinksTo( const FInteractiveStoryboardEndpoint& Target )
{
    return Links.RemoveAll( [&Target]( const FInteractiveStoryboardLink& Link ) { return Link.Target == Target; } );
}

bool
UInteractiveStoryboardBoard::CanLink( const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target, FText* OutReason ) const
{
    if( CheckEndpoint( Source, /* bIsSource */ true ) != EEndpointError::None )
    {
        if( OutReason )
        {
            *OutReason = FText::Format( LOCTEXT( "can-link-source", "The {0} is not an input value of the board, nor an output value of one of its panels" ), DescribeEndpoint( Source ) );
        }
        return false;
    }

    if( CheckEndpoint( Target, /* bIsSource */ false ) != EEndpointError::None )
    {
        if( OutReason )
        {
            *OutReason = FText::Format( LOCTEXT( "can-link-target", "The {0} is not an input value of one of the panels of the board, nor an output value of the board" ), DescribeEndpoint( Target ) );
        }
        return false;
    }

    return true;
}

FInteractiveStoryboardEndpoint
UInteractiveStoryboardBoard::ResolveLink( const FInteractiveStoryboardEndpoint& Source ) const
{
    if( CheckEndpoint( Source, /* bIsSource */ true ) != EEndpointError::None )
    {
        ReportError( FString::Printf( TEXT( "Board '%s': %s is not an input value of the board, nor an output value of one of its panels" ), *GetName(), *DescribeEndpoint( Source ).ToString() ), { this } );
        return FInteractiveStoryboardEndpoint();
    }

    const FInteractiveStoryboardLink* Link = FindLink( Source );
    if( !Link )
    {
        ReportError( FString::Printf( TEXT( "Board '%s': %s has no link" ), *GetName(), *DescribeEndpoint( Source ).ToString() ), { this } );
        return FInteractiveStoryboardEndpoint();
    }

    if( CheckEndpoint( Link->Target, /* bIsSource */ false ) != EEndpointError::None )
    {
        ReportError( FString::Printf( TEXT( "Board '%s': %s leads to %s, which is not an input value of one of its panels, nor an output value of the board" ), *GetName(), *DescribeEndpoint( Source ).ToString(), *DescribeEndpoint( Link->Target ).ToString() ), { this } );
        return FInteractiveStoryboardEndpoint();
    }

    return Link->Target;
}

FInteractiveStoryboardStep
UInteractiveStoryboardBoard::GetEntryStep( FName InputValue ) const
{
    return MakeStep( ResolveLink( FInteractiveStoryboardEndpoint( FGuid(), InputValue ) ) );
}

FInteractiveStoryboardStep
UInteractiveStoryboardBoard::GetNextStep( UInteractiveStoryboardPanel* Panel, FName OutputValue ) const
{
    if( !Panel || !Panels.Contains( Panel ) )
    {
        ReportError( FString::Printf( TEXT( "Board '%s': panel '%s' is not a panel of the board" ), *GetName(), Panel ? *Panel->GetDisplayName().ToString() : TEXT( "None" ) ), { this } );
        return FInteractiveStoryboardStep();
    }

    return MakeStep( ResolveLink( FInteractiveStoryboardEndpoint( Panel->GetId(), OutputValue ) ) );
}

FText
UInteractiveStoryboardBoard::GetPanelDisplayName( UInteractiveStoryboardPanel* Panel ) const
{
    if( !Panel )
        return LOCTEXT( "panel-none", "None" );

    const FText DisplayName = Panel->GetDisplayName();
    const FString DisplayNameString = DisplayName.ToString();

    // Index of the panel among the panels with the same name, from 1
    int32 Index = 0;
    int32 Count = 0;
    for( UInteractiveStoryboardPanel* Other : Panels )
    {
        if( !Other || Other->GetDisplayName().ToString() != DisplayNameString )
            continue;

        ++Count;
        if( Other == Panel )
        {
            Index = Count;
            break;
        }
    }

    if( Index <= 1 )
        return DisplayName;

    return FText::Format( LOCTEXT( "panel-indexed-name", "{0} ({1})" ), DisplayName, FText::AsNumber( Index ) );
}

#if WITH_EDITOR

TOptional<FIntPoint>
UInteractiveStoryboardBoard::GetInputValueNodePosition( FName Value ) const
{
    const FIntPoint* Position = InputNodePositions.Find( Value );
    if( !Position )
        return TOptional<FIntPoint>();

    return *Position;
}

void
UInteractiveStoryboardBoard::SetInputValueNodePosition( FName Value, const FIntPoint& Position )
{
    if( Value.IsNone() )
        return;

    InputNodePositions.Add( Value, Position );
}

void
UInteractiveStoryboardBoard::ClearInputValueNodePosition( FName Value )
{
    InputNodePositions.Remove( Value );
}

TOptional<FIntPoint>
UInteractiveStoryboardBoard::GetOutputValueNodePosition( FName Value ) const
{
    const FIntPoint* Position = OutputNodePositions.Find( Value );
    if( !Position )
        return TOptional<FIntPoint>();

    return *Position;
}

void
UInteractiveStoryboardBoard::SetOutputValueNodePosition( FName Value, const FIntPoint& Position )
{
    if( Value.IsNone() )
        return;

    OutputNodePositions.Add( Value, Position );
}

void
UInteractiveStoryboardBoard::ClearOutputValueNodePosition( FName Value )
{
    OutputNodePositions.Remove( Value );
}

EDataValidationResult
UInteractiveStoryboardBoard::IsDataValid( FDataValidationContext& Context ) const //override
{
    EDataValidationResult Result = Super::IsDataValid( Context );
    const uint32 ErrorCountBefore = Context.GetNumErrors();

    // Values of the board
    const auto ValidateBoardValues = [&Context]( const TArray<FName>& Values, const FText& Kind )
    {
        TSet<FName> UniqueValues;
        for( const FName& Value : Values )
        {
            if( Value.IsNone() )
            {
                Context.AddError( FText::Format( LOCTEXT( "error-empty-board-value", "An {0} value of the board is empty" ), Kind ) );
                continue;
            }

            bool bIsAlreadyInSet = false;
            UniqueValues.Add( Value, &bIsAlreadyInSet );
            if( bIsAlreadyInSet )
            {
                Context.AddError( FText::Format( LOCTEXT( "error-duplicate-board-value", "The {0} value '{1}' of the board is duplicated" ), Kind, FText::FromName( Value ) ) );
            }
        }
    };
    ValidateBoardValues( InputValues, LOCTEXT( "kind-input", "input" ) );
    ValidateBoardValues( OutputValues, LOCTEXT( "kind-output", "output" ) );

    // Panels
    TSet<FGuid> PanelIds;
    for( int32 PanelIndex = 0; PanelIndex < Panels.Num(); PanelIndex++ )
    {
        UInteractiveStoryboardPanel* Panel = Panels[PanelIndex];
        if( !Panel )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-empty-panel", "Panel {0} is empty: select its kind (Scene, Board, ...)" ), FText::AsNumber( PanelIndex ) ) );
            continue;
        }

        const FText PanelName = GetPanelDisplayName( Panel );
        const FGuid& PanelId = Panel->GetId();
        bool bIsIdAlreadyInSet = false;
        if( PanelId.IsValid() )
        {
            PanelIds.Add( PanelId, &bIsIdAlreadyInSet );
        }
        if( !PanelId.IsValid() || bIsIdAlreadyInSet )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-panel-id", "Panel '{0}' has no id, or the id of another panel" ), PanelName ) );
        }

        if( !Panel->GetContent() )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-panel-content", "Panel '{0}' has no content" ), PanelName ) );
        }

        const UInteractiveStoryboardBoardPanel* BoardPanel = Cast<UInteractiveStoryboardBoardPanel>( Panel );
        const UInteractiveStoryboardBoard* SubBoard = BoardPanel ? BoardPanel->GetBoard() : nullptr;
        TSet<const UInteractiveStoryboardBoard*> VisitedBoards;
        if( SubBoard && ( SubBoard == this || IsReachableFrom( SubBoard, VisitedBoards ) ) )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-panel-cycle", "Panel '{0}' plays a board which contains this board: the boards contain each other endlessly" ), PanelName ) );
        }
    }

    // Links
    TArray<FInteractiveStoryboardEndpoint> LinkedSources;
    TSet<FName> ReachedBoardOutputs;
    for( int32 LinkIndex = 0; LinkIndex < Links.Num(); LinkIndex++ )
    {
        const FInteractiveStoryboardLink& Link = Links[LinkIndex];
        const FText LinkIndexText = FText::AsNumber( LinkIndex );

        const EEndpointError SourceError = CheckEndpoint( Link.Source, /* bIsSource */ true );
        if( SourceError == EEndpointError::UnknownPanel )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-source-panel", "Link {0}: its source designates no panel of the board" ), LinkIndexText ) );
        }
        else if( SourceError == EEndpointError::UnknownValue )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-source-value", "Link {0}: its source, {1}, is not an input value of the board, nor an output value of the panel" ), LinkIndexText, DescribeEndpoint( Link.Source ) ) );
        }
        else if( LinkedSources.Contains( Link.Source ) )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-source-duplicate", "Link {0}: its source, {1}, already has a link" ), LinkIndexText, DescribeEndpoint( Link.Source ) ) );
        }
        else
        {
            LinkedSources.Add( Link.Source );
        }

        const EEndpointError TargetError = CheckEndpoint( Link.Target, /* bIsSource */ false );
        if( TargetError == EEndpointError::UnknownPanel )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-target-panel", "Link {0}: its target designates no panel of the board" ), LinkIndexText ) );
        }
        else if( TargetError == EEndpointError::UnknownValue )
        {
            Context.AddError( FText::Format( LOCTEXT( "error-target-value", "Link {0}: its target, {1}, is not an input value of the panel, nor an output value of the board" ), LinkIndexText, DescribeEndpoint( Link.Target ) ) );
        }
        else if( Link.Target.IsBoard() )
        {
            ReachedBoardOutputs.Add( Link.Target.Value );
        }
    }

    // Dead ends: values from which the storyboard cannot go further
    const TSet<FName> UniqueInputValues( InputValues );
    for( const FName& InputValue : UniqueInputValues )
    {
        if( !InputValue.IsNone() && !LinkedSources.Contains( FInteractiveStoryboardEndpoint( FGuid(), InputValue ) ) )
        {
            Context.AddWarning( FText::Format( LOCTEXT( "warning-board-input", "The input value '{0}' of the board has no link" ), FText::FromName( InputValue ) ) );
        }
    }

    for( UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( !Panel )
            continue;

        const TArray<FName> PanelOutputValues = Panel->GetOutputValues();
        for( const FName& OutputValue : PanelOutputValues )
        {
            if( !OutputValue.IsNone() && !LinkedSources.Contains( FInteractiveStoryboardEndpoint( Panel->GetId(), OutputValue ) ) )
            {
                Context.AddWarning( FText::Format( LOCTEXT( "warning-panel-output", "The output value '{0}' of panel '{1}' has no link" ), FText::FromName( OutputValue ), GetPanelDisplayName( Panel ) ) );
            }
        }
    }

    const TSet<FName> UniqueOutputValues( OutputValues );
    for( const FName& OutputValue : UniqueOutputValues )
    {
        if( !OutputValue.IsNone() && !ReachedBoardOutputs.Contains( OutputValue ) )
        {
            Context.AddWarning( FText::Format( LOCTEXT( "warning-board-output", "The output value '{0}' of the board is never reached" ), FText::FromName( OutputValue ) ) );
        }
    }

    const EDataValidationResult BoardResult = Context.GetNumErrors() > ErrorCountBefore ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
    return CombineDataValidationResults( Result, BoardResult );
}

void
UInteractiveStoryboardBoard::PreEditChange( FProperty* PropertyAboutToChange ) //override
{
    Super::PreEditChange( PropertyAboutToChange );

    // The changed property may be the array or one of its elements: keep both arrays, to compare them after the change
    InputValuesBeforeEdit = InputValues;
    OutputValuesBeforeEdit = OutputValues;
}

void
UInteractiveStoryboardBoard::PostEditChangeProperty( FPropertyChangedEvent& PropertyChangedEvent ) //override
{
    const FName MemberPropertyName = PropertyChangedEvent.GetMemberPropertyName();
    if( MemberPropertyName == GET_MEMBER_NAME_CHECKED( UInteractiveStoryboardBoard, InputValues ) && InputValuesBeforeEdit.IsSet() )
    {
        RenameBoardValuesInLinks( InputValuesBeforeEdit.GetValue(), InputValues, /* bIsInput */ true );
    }
    else if( MemberPropertyName == GET_MEMBER_NAME_CHECKED( UInteractiveStoryboardBoard, OutputValues ) && OutputValuesBeforeEdit.IsSet() )
    {
        RenameBoardValuesInLinks( OutputValuesBeforeEdit.GetValue(), OutputValues, /* bIsInput */ false );
    }
    else if( MemberPropertyName == GET_MEMBER_NAME_CHECKED( UInteractiveStoryboardBoard, Panels ) )
    {
        // A duplicated or pasted panel comes with the id of its original
        EnsureUniquePanelIds();
    }

    InputValuesBeforeEdit.Reset();
    OutputValuesBeforeEdit.Reset();

    Super::PostEditChangeProperty( PropertyChangedEvent );
}

#endif // WITH_EDITOR

UInteractiveStoryboardBoard::EEndpointError
UInteractiveStoryboardBoard::CheckEndpoint( const FInteractiveStoryboardEndpoint& Endpoint, bool bIsSource ) const
{
    if( Endpoint.IsBoard() )
    {
        const bool bIsBoardValue = bIsSource ? IsInputValue( Endpoint.Value ) : IsOutputValue( Endpoint.Value );
        return bIsBoardValue ? EEndpointError::None : EEndpointError::UnknownValue;
    }

    const UInteractiveStoryboardPanel* Panel = FindPanel( Endpoint.Panel );
    if( !Panel )
        return EEndpointError::UnknownPanel;

    const bool bIsPanelValue = bIsSource ? Panel->IsOutputValue( Endpoint.Value ) : Panel->IsInputValue( Endpoint.Value );
    return bIsPanelValue ? EEndpointError::None : EEndpointError::UnknownValue;
}

const FInteractiveStoryboardLink*
UInteractiveStoryboardBoard::FindLink( const FInteractiveStoryboardEndpoint& Source ) const
{
    return Links.FindByPredicate( [&Source]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source; } );
}

FInteractiveStoryboardStep
UInteractiveStoryboardBoard::MakeStep( const FInteractiveStoryboardEndpoint& Target ) const
{
    FInteractiveStoryboardStep Step;
    if( !Target.IsValid() )
        return Step;

    Step.Value = Target.Value;
    if( Target.IsBoard() )
    {
        Step.Kind = EInteractiveStoryboardStepKind::BoardOutput;
    }
    else
    {
        Step.Kind = EInteractiveStoryboardStepKind::Panel;
        Step.Panel = FindPanel( Target.Panel );
    }

    return Step;
}

FText
UInteractiveStoryboardBoard::DescribeEndpoint( const FInteractiveStoryboardEndpoint& Endpoint ) const
{
    const FText ValueText = FText::FromName( Endpoint.Value );
    if( Endpoint.IsBoard() )
        return FText::Format( LOCTEXT( "endpoint-board", "board value '{0}'" ), ValueText );

    UInteractiveStoryboardPanel* Panel = FindPanel( Endpoint.Panel );
    if( !Panel )
        return FText::Format( LOCTEXT( "endpoint-unknown-panel", "value '{0}' of unknown panel {1}" ), ValueText, FText::FromString( Endpoint.Panel.ToString() ) );

    return FText::Format( LOCTEXT( "endpoint-panel", "value '{0}' of panel '{1}'" ), ValueText, GetPanelDisplayName( Panel ) );
}

void
UInteractiveStoryboardBoard::EnsureUniquePanelIds()
{
    TSet<FGuid> PanelIds;
    for( UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( !Panel )
            continue;

        const FGuid& PanelId = Panel->GetId();
        if( !PanelId.IsValid() || PanelIds.Contains( PanelId ) )
        {
            Panel->RegenerateId();
        }
        PanelIds.Add( PanelId );
    }
}

bool
UInteractiveStoryboardBoard::IsReachableFrom( const UInteractiveStoryboardBoard* Board, TSet<const UInteractiveStoryboardBoard*>& VisitedBoards ) const
{
    if( !Board )
        return false;

    bool bIsAlreadyVisited = false;
    VisitedBoards.Add( Board, &bIsAlreadyVisited );
    if( bIsAlreadyVisited )
        return false;

    for( const UInteractiveStoryboardPanel* Panel : Board->Panels )
    {
        const UInteractiveStoryboardBoardPanel* BoardPanel = Cast<UInteractiveStoryboardBoardPanel>( Panel );
        const UInteractiveStoryboardBoard* SubBoard = BoardPanel ? BoardPanel->GetBoard() : nullptr;
        if( SubBoard == this || IsReachableFrom( SubBoard, VisitedBoards ) )
            return true;
    }

    return false;
}

#if WITH_EDITOR

void
UInteractiveStoryboardBoard::RenameBoardValuesInLinks( const TArray<FName>& OldValues, const TArray<FName>& NewValues, bool bIsInput )
{
    // Only an edition of the values in place renames: adding, removing or moving values renames nothing
    if( OldValues.Num() != NewValues.Num() )
        return;

    TMap<FName, FName> Renames;
    for( int32 ValueIndex = 0; ValueIndex < OldValues.Num(); ValueIndex++ )
    {
        const FName OldValue = OldValues[ValueIndex];
        const FName NewValue = NewValues[ValueIndex];
        if( OldValue == NewValue || OldValue.IsNone() || NewValue.IsNone() || NewValues.Contains( OldValue ) || OldValues.Contains( NewValue ) )
            continue;

        Renames.Add( OldValue, NewValue );
    }

    if( Renames.IsEmpty() )
        return;

    for( FInteractiveStoryboardLink& Link : Links )
    {
        // The input values of the board are sources of links, its output values are targets
        FInteractiveStoryboardEndpoint& Endpoint = bIsInput ? Link.Source : Link.Target;
        if( !Endpoint.IsBoard() )
            continue;

        if( const FName* NewValue = Renames.Find( Endpoint.Value ) )
        {
            Endpoint.Value = *NewValue;
        }
    }

    // The nodes of the renamed values stay where they are in the board editor.
    // The positions are all taken first, then all given back: a new name may be the old name of another renamed value.
    TMap<FName, FIntPoint>& NodePositions = bIsInput ? InputNodePositions : OutputNodePositions;
    TMap<FName, FIntPoint> RenamedPositions;
    for( const TPair<FName, FName>& Rename : Renames )
    {
        FIntPoint Position;
        if( NodePositions.RemoveAndCopyValue( Rename.Key, Position ) )
        {
            RenamedPositions.Add( Rename.Value, Position );
        }
    }
    for( const TPair<FName, FName>& Rename : Renames )
    {
        // A position left by a removed value with the new name is not the position of the renamed value
        NodePositions.Remove( Rename.Value );
    }
    NodePositions.Append( RenamedPositions );
}

#endif // WITH_EDITOR

#undef LOCTEXT_NAMESPACE
