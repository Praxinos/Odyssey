// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardEditorOperations.h"

#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardPanel.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardEditorOperations"

namespace Odyssey
{
namespace InteractiveStoryboard
{

FInteractiveStoryboardBoardEditorOperations::FOnBoardEdited&
FInteractiveStoryboardBoardEditorOperations::OnBoardEdited()
{
    static FOnBoardEdited Event;
    return Event;
}

TArray<UClass*>
FInteractiveStoryboardBoardEditorOperations::GetPanelClasses()
{
    TArray<UClass*> DerivedClasses;
    GetDerivedClasses( UInteractiveStoryboardPanel::StaticClass(), DerivedClasses, /* bRecursive */ true );

    TArray<UClass*> PanelClasses;
    for( UClass* DerivedClass : DerivedClasses )
    {
        if( !DerivedClass->HasAnyClassFlags( CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists ) )
        {
            PanelClasses.Add( DerivedClass );
        }
    }
    PanelClasses.Sort( []( const UClass& A, const UClass& B ) { return A.GetDisplayNameText().CompareTo( B.GetDisplayNameText() ) < 0; } );

    return PanelClasses;
}

UInteractiveStoryboardPanel*
FInteractiveStoryboardBoardEditorOperations::AddPanel(UInteractiveStoryboardBoard& Board, TSubclassOf<UInteractiveStoryboardPanel> PanelClass, const FIntPoint& Position )
{
    const UClass* Class = PanelClass.Get();
    if( !Class || Class->HasAnyClassFlags( CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists ) )
        return nullptr;

    Board.Modify();

    UInteractiveStoryboardPanel* Panel = NewObject<UInteractiveStoryboardPanel>( &Board, Class, NAME_None, RF_Transactional );
    Panel->SetEditorNodePosition( Position );
    Board.AddPanel( Panel );

    OnBoardEdited().Broadcast( Board );
    return Panel;
}

bool
FInteractiveStoryboardBoardEditorOperations::RemovePanel( UInteractiveStoryboardBoard& Board, UInteractiveStoryboardPanel* Panel )
{
    if( !Panel || !Board.GetPanels().Contains( Panel ) )
        return false;

    Board.Modify();
    Panel->Modify();

    // The board keeps the links of a removed panel: remove them here, so no link is left invalid
    const FGuid PanelId = Panel->GetId();
    const TArray<FInteractiveStoryboardLink> Links = Board.GetLinks();
    for( const FInteractiveStoryboardLink& Link : Links )
    {
        if( Link.Source.Panel == PanelId )
        {
            Board.RemoveLinks( Link.Source );
        }
        else if( Link.Target.Panel == PanelId )
        {
            Board.RemoveLinksTo( Link.Target );
        }
    }

    Board.RemovePanel( Panel );

    OnBoardEdited().Broadcast( Board );
    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::RenamePanel( UInteractiveStoryboardBoard& Board, UInteractiveStoryboardPanel* Panel, const FText& Label )
{
    if( !Panel || !Board.GetPanels().Contains( Panel ) )
        return false;

    // The name displayed for the panel is already this one (its label, or else the name of its content): nothing to edit
    if( Label.EqualTo( Panel->GetDisplayName() ) )
        return false;

    Panel->Modify();
    Panel->SetLabel( Label );

    OnBoardEdited().Broadcast( Board );
    return true;
}

TArray<UInteractiveStoryboardPanel*>
FInteractiveStoryboardBoardEditorOperations::DuplicatePanels( UInteractiveStoryboardBoard& Board, const TArray<UInteractiveStoryboardPanel*>& Panels, const FIntPoint& Offset )
{
    const TArray<UInteractiveStoryboardPanel*> BoardPanels = Board.GetPanels();

    // Duplicate of each original, by the id of the original
    TMap<FGuid, UInteractiveStoryboardPanel*> DuplicateByOriginalId;
    TArray<UInteractiveStoryboardPanel*> Duplicates;
    for( UInteractiveStoryboardPanel* Panel : Panels )
    {
        if( !Panel || !BoardPanels.Contains( Panel ) || DuplicateByOriginalId.Contains( Panel->GetId() ) )
            continue;

        if( Duplicates.IsEmpty() )
        {
            Board.Modify();
        }

        // The duplicate comes with the id of its original: the board gives it a new id when it is added
        UInteractiveStoryboardPanel* Duplicate = DuplicateObject<UInteractiveStoryboardPanel>( Panel, &Board );
        Duplicate->SetFlags( RF_Transactional );
        // The duplicate of a panel never placed is not placed either: the graph lays it out with the other panels
        const TOptional<FIntPoint> OriginalPosition = Panel->GetEditorNodePosition();
        if( OriginalPosition.IsSet() )
        {
            Duplicate->SetEditorNodePosition( OriginalPosition.GetValue() + Offset );
        }
        DuplicateByOriginalId.Add( Panel->GetId(), Duplicate );
        Board.AddPanel( Duplicate );
        Duplicates.Add( Duplicate );
    }

    if( Duplicates.IsEmpty() )
        return Duplicates;

    // AddLink() changes the links: iterate on a copy
    const TArray<FInteractiveStoryboardLink> Links = Board.GetLinks();
    for( const FInteractiveStoryboardLink& Link : Links )
    {
        UInteractiveStoryboardPanel* const* SourceDuplicate = DuplicateByOriginalId.Find( Link.Source.Panel );
        UInteractiveStoryboardPanel* const* TargetDuplicate = DuplicateByOriginalId.Find( Link.Target.Panel );
        if( SourceDuplicate && TargetDuplicate )
        {
            Board.AddLink( FInteractiveStoryboardEndpoint( ( *SourceDuplicate )->GetId(), Link.Source.Value ), FInteractiveStoryboardEndpoint( ( *TargetDuplicate )->GetId(), Link.Target.Value ) );
        }
    }

    OnBoardEdited().Broadcast( Board );
    return Duplicates;
}

FName
FInteractiveStoryboardBoardEditorOperations::MakeUniqueInputValue( const UInteractiveStoryboardBoard& Board, FName BaseValue )
{
    return MakeUniqueBoardValue( Board, BaseValue, /* bIsInput */ true );
}

FName
FInteractiveStoryboardBoardEditorOperations::MakeUniqueOutputValue( const UInteractiveStoryboardBoard& Board, FName BaseValue )
{
    return MakeUniqueBoardValue( Board, BaseValue, /* bIsInput */ false );
}

bool
FInteractiveStoryboardBoardEditorOperations::AddInputValue( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position, FText* OutReason )
{
    return AddBoardValue( Board, Value, /* bIsInput */ true, Position, OutReason );
}

bool
FInteractiveStoryboardBoardEditorOperations::AddOutputValue( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position, FText* OutReason )
{
    return AddBoardValue( Board, Value, /* bIsInput */ false, Position, OutReason );
}

FName
FInteractiveStoryboardBoardEditorOperations::AddNewInputValue( UInteractiveStoryboardBoard& Board, const FIntPoint& Position )
{
    // A unique name which is not None is never refused
    const FName Value = MakeUniqueInputValue( Board, TEXT( "Input" ) );
    AddInputValue( Board, Value, Position );

    return Value;
}

FName
FInteractiveStoryboardBoardEditorOperations::AddNewOutputValue( UInteractiveStoryboardBoard& Board, const FIntPoint& Position )
{
    // A unique name which is not None is never refused
    const FName Value = MakeUniqueOutputValue( Board, TEXT( "Output" ) );
    AddOutputValue( Board, Value, Position );

    return Value;
}

bool
FInteractiveStoryboardBoardEditorOperations::CanRenameInputValue(const UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason )
{
    return CanRenameBoardValue( Board, OldValue, NewValue, /* bIsInput */ true, OutReason );
}

bool
FInteractiveStoryboardBoardEditorOperations::CanRenameOutputValue( const UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason )
{
    return CanRenameBoardValue( Board, OldValue, NewValue, /* bIsInput */ false, OutReason );
}

bool
FInteractiveStoryboardBoardEditorOperations::RenameInputValue( UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason )
{
    return RenameBoardValue( Board, OldValue, NewValue, /* bIsInput */ true, OutReason );
}

bool
FInteractiveStoryboardBoardEditorOperations::RenameOutputValue( UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, FText* OutReason )
{
    return RenameBoardValue( Board, OldValue, NewValue, /* bIsInput */ false, OutReason );
}

bool
FInteractiveStoryboardBoardEditorOperations::RemoveInputValue( UInteractiveStoryboardBoard& Board, FName Value )
{
    return RemoveBoardValue( Board, Value, /* bIsInput */ true );
}

bool
FInteractiveStoryboardBoardEditorOperations::RemoveOutputValue( UInteractiveStoryboardBoard& Board, FName Value )
{
    return RemoveBoardValue( Board, Value, /* bIsInput */ false );
}
bool
FInteractiveStoryboardBoardEditorOperations::Link( UInteractiveStoryboardBoard& Board, const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target, FText* OutReason )
{
    if( !Board.CanLink( Source, Target, OutReason ) )
        return false;

    // The source already has this link, and only this one: nothing to edit
    const TArray<FInteractiveStoryboardLink>& Links = Board.GetLinks();
    const int32 SourceLinkCount = Links.FilterByPredicate( [&Source]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source; } ).Num();
    const bool bHasLink = Links.ContainsByPredicate( [&Source, &Target]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source && Link.Target == Target; } );
    if( bHasLink && SourceLinkCount == 1 )
        return true;

    Board.Modify();
    Board.RemoveLinks( Source );
    Board.AddLink( Source, Target );

    OnBoardEdited().Broadcast( Board );
    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::Unlink( UInteractiveStoryboardBoard& Board, const FInteractiveStoryboardEndpoint& Source )
{
    if( !Board.GetLinks().ContainsByPredicate( [&Source]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source; } ) )
        return false;

    Board.Modify();
    Board.RemoveLinks( Source );

    OnBoardEdited().Broadcast( Board );
    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::UnlinkTarget( UInteractiveStoryboardBoard& Board, const FInteractiveStoryboardEndpoint& Target )
{
    if( !Board.GetLinks().ContainsByPredicate( [&Target]( const FInteractiveStoryboardLink& Link ) { return Link.Target == Target; } ) )
        return false;

    Board.Modify();
    Board.RemoveLinksTo( Target );

    OnBoardEdited().Broadcast( Board );
    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::SetPanelNodePosition( UInteractiveStoryboardBoard& Board, UInteractiveStoryboardPanel* Panel, const FIntPoint& Position )
{
    if( !Panel || !Board.GetPanels().Contains( Panel ) )
        return false;

    Panel->Modify();
    Panel->SetEditorNodePosition( Position );

    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::SetInputValueNodePosition( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position )
{
    return SetBoardValueNodePosition( Board, Value, /* bIsInput */ true, Position );
}

bool
FInteractiveStoryboardBoardEditorOperations::SetOutputValueNodePosition( UInteractiveStoryboardBoard& Board, FName Value, const FIntPoint& Position )
{
    return SetBoardValueNodePosition( Board, Value, /* bIsInput */ false, Position );
}
FName
FInteractiveStoryboardBoardEditorOperations::MakeUniqueBoardValue( const UInteractiveStoryboardBoard& Board, FName BaseValue, bool bIsInput )
{
    const TArray<FName>& Values = bIsInput ? Board.GetInputValues() : Board.GetOutputValues();
    if( !Values.Contains( BaseValue ) )
        return BaseValue;

    const FString BaseString = BaseValue.ToString();
    for( int32 Index = 2;; Index++ )
    {
        const FName Value( *FString::Printf( TEXT( "%s%d" ), *BaseString, Index ) );
        if( !Values.Contains( Value ) )
            return Value;
    }
}

bool
FInteractiveStoryboardBoardEditorOperations::AddBoardValue( UInteractiveStoryboardBoard& Board, FName Value, bool bIsInput, const FIntPoint& Position, FText* OutReason )
{
    const TArray<FName>& Values = bIsInput ? Board.GetInputValues() : Board.GetOutputValues();
    if( Value.IsNone() )
    {
        if( OutReason )
        {
            *OutReason = LOCTEXT( "value-none", "The name of a value cannot be empty" );
        }
        return false;
    }
    if( Values.Contains( Value ) )
    {
        if( OutReason )
        {
            *OutReason = FText::Format( LOCTEXT( "value-duplicate", "The board already has a value named '{0}'" ), FText::FromName( Value ) );
        }
        return false;
    }

    TArray<FName> NewValues = Values;
    NewValues.Add( Value );

    // The node of the value is placed first: the views of the board are told about the new value by the edition
    Board.Modify();
    if( bIsInput )
    {
        Board.SetInputValueNodePosition( Value, Position );
    }
    else
    {
        Board.SetOutputValueNodePosition( Value, Position );
    }
    EditBoardValues( Board, bIsInput, NewValues, EPropertyChangeType::ArrayAdd );

    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::CanRenameBoardValue( const UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, bool bIsInput, FText* OutReason )
{
    const TArray<FName>& Values = bIsInput ? Board.GetInputValues() : Board.GetOutputValues();
    if( OldValue.IsNone() || !Values.Contains( OldValue ) )
    {
        if( OutReason )
        {
            *OutReason = FText::Format( LOCTEXT( "value-unknown", "The board has no value named '{0}'" ), FText::FromName( OldValue ) );
        }
        return false;
    }
    if( NewValue.IsNone() )
    {
        if( OutReason )
        {
            *OutReason = LOCTEXT( "value-none", "The name of a value cannot be empty" );
        }
        return false;
    }

    // The names are compared without their case: a new name equal to the old one only changes its case
    if( NewValue == OldValue )
        return !NewValue.ToString().Equals( OldValue.ToString(), ESearchCase::CaseSensitive );

    if( Values.Contains( NewValue ) )
    {
        if( OutReason )
        {
            *OutReason = FText::Format( LOCTEXT( "value-duplicate", "The board already has a value named '{0}'" ), FText::FromName( NewValue ) );
        }
        return false;
    }

    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::RenameBoardValue( UInteractiveStoryboardBoard& Board, FName OldValue, FName NewValue, bool bIsInput, FText* OutReason )
{
    if( !CanRenameBoardValue( Board, OldValue, NewValue, bIsInput, OutReason ) )
        return false;

    // An edition in place of the values renames the links and the node of the value (see UInteractiveStoryboardBoard::PostEditChangeProperty())
    TArray<FName> NewValues = bIsInput ? Board.GetInputValues() : Board.GetOutputValues();
    NewValues[NewValues.IndexOfByKey( OldValue )] = NewValue;
    EditBoardValues( Board, bIsInput, NewValues, EPropertyChangeType::ValueSet );

    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::RemoveBoardValue( UInteractiveStoryboardBoard& Board, FName Value, bool bIsInput )
{
    const TArray<FName>& Values = bIsInput ? Board.GetInputValues() : Board.GetOutputValues();
    if( Value.IsNone() || !Values.Contains( Value ) )
        return false;

    Board.Modify();

    // The input values of the board are sources of links, its output values are targets
    // The position of the node is forgotten too: a later value with the same name is not this one
    const FInteractiveStoryboardEndpoint Endpoint( FGuid(), Value );
    if( bIsInput )
    {
        Board.RemoveLinks( Endpoint );
        Board.ClearInputValueNodePosition( Value );
    }
    else
    {
        Board.RemoveLinksTo( Endpoint );
        Board.ClearOutputValueNodePosition( Value );
    }

    TArray<FName> NewValues = Values;
    NewValues.Remove( Value );
    EditBoardValues( Board, bIsInput, NewValues, EPropertyChangeType::ArrayRemove );

    return true;
}

bool
FInteractiveStoryboardBoardEditorOperations::SetBoardValueNodePosition( UInteractiveStoryboardBoard& Board, FName Value, bool bIsInput, const FIntPoint& Position )
{
    const bool bIsBoardValue = bIsInput ? Board.IsInputValue( Value ) : Board.IsOutputValue( Value );
    if( !bIsBoardValue )
        return false;

    Board.Modify();
    if( bIsInput )
    {
        Board.SetInputValueNodePosition( Value, Position );
    }
    else
    {
        Board.SetOutputValueNodePosition( Value, Position );
    }

    return true;
}

void
FInteractiveStoryboardBoardEditorOperations::EditBoardValues( UInteractiveStoryboardBoard& Board, bool bIsInput, const TArray<FName>& NewValues, EPropertyChangeType::Type ChangeType )
{
    // The properties of the values are private: they are found by name, like the Details panel does
    FProperty* ValuesProperty = FindFProperty<FProperty>( UInteractiveStoryboardBoard::StaticClass(), bIsInput ? TEXT( "InputValues" ) : TEXT( "OutputValues" ) );
    check( ValuesProperty );

    Board.Modify();
    Board.PreEditChange( ValuesProperty );
    if( bIsInput )
    {
        Board.SetInputValues( NewValues );
    }
    else
    {
        Board.SetOutputValues( NewValues );
    }
    FPropertyChangedEvent PropertyChangedEvent( ValuesProperty, ChangeType );
    Board.PostEditChangeProperty( PropertyChangedEvent );

    OnBoardEdited().Broadcast( Board );
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
