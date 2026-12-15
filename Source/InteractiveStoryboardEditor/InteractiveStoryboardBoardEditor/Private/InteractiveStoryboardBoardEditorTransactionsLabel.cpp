// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardEditorTransactionsLabel.h"

#include "UObject/Class.h"

#include "InteractiveStoryboardBoard.h"

#define LOCTEXT_NAMESPACE "InteractiveStoryboardBoardEditorTransactionsLabel"

namespace Odyssey
{
namespace InteractiveStoryboard
{

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::AddInputValue( const UInteractiveStoryboardBoard& Board ) //static
{
    return FText::Format( LOCTEXT( "add-input", "Add Input Value in {0}" ), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::AddOutputValue( const UInteractiveStoryboardBoard& Board ) //static
{
    return FText::Format( LOCTEXT( "add-output", "Add Output Value in {0}" ), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::AddPanel( const UInteractiveStoryboardBoard& Board, const UClass* PanelClass ) //static
{
    if( !PanelClass )
        return FText::Format( LOCTEXT( "add-panel", "Add Panel in {0}" ), GetBoardName( Board ) );

    return FText::Format( LOCTEXT( "add-panel-of-class", "Add {0} Panel in {1}" ), PanelClass->GetDisplayNameText(), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::RenameNode( const UInteractiveStoryboardBoard& Board, const FText& NodeName ) //static
{
    return FText::Format( LOCTEXT( "rename-node", "Rename \"{0}\" in {1}" ), GetNodeName( NodeName ), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::DeleteNodes( const UInteractiveStoryboardBoard& Board, const TArray<FText>& NodeNames ) //static
{
    if( NodeNames.Num() == 1 )
        return FText::Format( LOCTEXT( "delete-node", "Delete \"{0}\" in {1}" ), GetNodeName( NodeNames[0] ), GetBoardName( Board ) );

    return FText::Format( LOCTEXT( "delete-nodes", "Delete {0} Nodes in {1}" ), FText::AsNumber( NodeNames.Num() ), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::DuplicatePanels( const UInteractiveStoryboardBoard& Board, const TArray<FText>& PanelNames ) //static
{
    if( PanelNames.Num() == 1 )
        return FText::Format( LOCTEXT( "duplicate-panel", "Duplicate \"{0}\" in {1}" ), GetNodeName( PanelNames[0] ), GetBoardName( Board ) );

    return FText::Format( LOCTEXT( "duplicate-panels", "Duplicate {0} Panels in {1}" ), FText::AsNumber( PanelNames.Num() ), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::BreakNodeLinks( const UInteractiveStoryboardBoard& Board, const FText& NodeName ) //static
{
    return FText::Format( LOCTEXT( "break-node-links", "Break Links of \"{0}\" in {1}" ), GetNodeName( NodeName ), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::BreakPinLinks( const UInteractiveStoryboardBoard& Board, const FText& NodeName, FName PanelValue ) //static
{
    // The pin of a value of the board has the name of its node
    if( PanelValue.IsNone() )
        return BreakNodeLinks( Board, NodeName );

    return FText::Format( LOCTEXT( "break-pin-links", "Break Links of \"{0}.{1}\" in {2}" ), GetNodeName( NodeName ), FText::FromName( PanelValue ), GetBoardName( Board ) );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::GetBoardName( const UInteractiveStoryboardBoard& Board ) //static
{
    return FText::FromString( Board.GetName() );
}

FText
FInteractiveStoryboardBoardEditorTransactionsLabel::GetNodeName( const FText& NodeName ) //static
{
    return NodeName.IsEmpty() ? LOCTEXT( "unnamed-node", "Unnamed" ) : NodeName;
}

} // namespace InteractiveStoryboard
} // namespace Odyssey

#undef LOCTEXT_NAMESPACE
