// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardBoardPanel.h"

#include "InteractiveStoryboardBoard.h"

UInteractiveStoryboardBoardPanel::UInteractiveStoryboardBoardPanel( const FObjectInitializer& ObjectInitializer )
    : Super( ObjectInitializer )
{
}

UInteractiveStoryboardBoard*
UInteractiveStoryboardBoardPanel::GetBoard() const
{
    return Board;
}

void
UInteractiveStoryboardBoardPanel::SetBoard( UInteractiveStoryboardBoard* InBoard )
{
    Board = InBoard;
}

UObject*
UInteractiveStoryboardBoardPanel::GetContent() const //override
{
    return Board;
}

TArray<FName>
UInteractiveStoryboardBoardPanel::GetInputValues() const //override
{
    return Board ? Board->GetInputValues() : TArray<FName>();
}

TArray<FName>
UInteractiveStoryboardBoardPanel::GetOutputValues() const //override
{
    return Board ? Board->GetOutputValues() : TArray<FName>();
}
