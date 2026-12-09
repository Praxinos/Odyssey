// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "InteractiveStoryboardSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardBoardTypes.h"
#include "InteractiveStoryboardErrors.h"
#include "InteractiveStoryboardModule.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardScenePanel.h"

using Odyssey::InteractiveStoryboard::ReportError;

namespace
{

/**
 * An input value of a panel entered while following the links of a
 * board, identified by its position in the stack of the boards.
 *
 * The same board can be played by several board panels: its panels
 * are then entered at different positions, which are not a loop.
 */
struct FEnteredPanelValue
{
    bool operator==( const FEnteredPanelValue& Other ) const
    {
        return PanelPath == Other.PanelPath && Value == Other.Value;
    }

    /** Ids of the board panels leading to the panel, then id of the panel. */
    TArray<FGuid> PanelPath;

    /** Input value of the panel. */
    FName Value;
};

} // namespace

void
UInteractiveStoryboardSubsystem::ReportUnknownBoardOutputValue( const UInteractiveStoryboardBoard* Board, FName OutputValue ) //static
{
    ReportError( FString::Printf( TEXT( "Play Board: board '%s' exits with '%s', an output value the node does not know: refresh the node" ), *GetNameSafe( Board ), *OutputValue.ToString() ), { Board } );
}

void
UInteractiveStoryboardSubsystem::Initialize( FSubsystemCollectionBase& Collection )
{
    Super::Initialize( Collection );

    WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject( this, &UInteractiveStoryboardSubsystem::HandleWorldCleanup );
}

void
UInteractiveStoryboardSubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldCleanup.Remove( WorldCleanupHandle );
    InterruptCurrentScene();

    Super::Deinitialize();
}

void
UInteractiveStoryboardSubsystem::PlayScene( UInteractiveStoryboardScene* Scene, FInteractiveStoryboardSceneExitedEvent OnSceneExited )
{
    if( !Scene )
    {
        ReportError( TEXT( "PlayScene: no scene to play" ) );
        return;
    }

    // Replaced scene, even if it is the same scene: its event is called as interrupted
    UInteractiveStoryboardScene* PreviousScene = CurrentScene.Get();
    FInteractiveStoryboardSceneExitedEvent PreviousEvent = CurrentSceneExitedEvent;
    if( PreviousScene )
    {
        ReleaseCurrentScene();
        PreviousScene->RemoveFromParent();
    }

    // The scene may be displayed elsewhere: a widget cannot be added twice
    Scene->RemoveFromParent();
    Scene->AddToViewport();

    CurrentScene = Scene;
    CurrentSceneExitedEvent = OnSceneExited;
    Scene->OnSceneExited.AddUniqueDynamic( this, &UInteractiveStoryboardSubsystem::HandleSceneExited );

    // Called once the new scene plays, so a scene played from the event wins
    if( PreviousScene )
    {
        PreviousEvent.ExecuteIfBound( PreviousScene, NAME_None, /* bIsOutputValueValid */ false );
    }
}

void
UInteractiveStoryboardSubsystem::PlayBoard( UInteractiveStoryboardBoard* Board, FName InputValue, FInteractiveStoryboardBoardExitedEvent OnBoardExited )
{
    if( !Board )
    {
        ReportError( TEXT( "PlayBoard: no board to play" ) );
        return;
    }

    // Replaced board: released first, so the interruption of its scene is ignored, and its event is called at the end
    const bool bHasPreviousBoard = !BoardFrames.IsEmpty();
    UInteractiveStoryboardBoard* PreviousBoard = bHasPreviousBoard ? BoardFrames[0].Board.Get() : nullptr;
    FInteractiveStoryboardBoardExitedEvent PreviousEvent = CurrentBoardExitedEvent;
    ReleaseBoard();

    UInteractiveStoryboardScene* PreviousScene = CurrentScene.Get();

    FInteractiveStoryboardBoardFrame& Frame = BoardFrames.AddDefaulted_GetRef();
    Frame.Board = Board;
    CurrentBoardExitedEvent = OnBoardExited;

    // Plays the first scene, which interrupts the previous one, or ends the board at once
    AdvanceBoard( Board->GetEntryStep( InputValue ) );

    // The board played no scene: the previous scene is interrupted all the same
    if( PreviousScene && PreviousScene == CurrentScene.Get() )
    {
        PreviousScene->RemoveFromParent();
        InterruptCurrentScene();
    }

    if( bHasPreviousBoard )
    {
        PreviousEvent.ExecuteIfBound( PreviousBoard, NAME_None, /* bIsOutputValueValid */ false );
    }
}

bool
UInteractiveStoryboardSubsystem::ExitBoard( FName OutputValue )
{
    if( BoardFrames.IsEmpty() )
    {
        ReportError( FString::Printf( TEXT( "ExitBoard: no board is played, '%s' is ignored" ), *OutputValue.ToString() ) );
        return false;
    }

    // Checked first, so an invalid value leaves the board playing
    UInteractiveStoryboardBoard* Board = BoardFrames[0].Board;
    if( !Board->IsOutputValue( OutputValue ) )
    {
        ReportError( FString::Printf( TEXT( "ExitBoard: board '%s' cannot exit with '%s': this value is not one of its output values" ), *Board->GetName(), *OutputValue.ToString() ), { Board } );
        return false;
    }

    // Released first, so the interruption of its scene does not end the board as interrupted
    UInteractiveStoryboardScene* Scene = BoardScene.Get();
    FInteractiveStoryboardBoardExitedEvent Event = CurrentBoardExitedEvent;
    ReleaseBoard();

    if( Scene && Scene == CurrentScene.Get() )
    {
        Scene->RemoveFromParent();
        InterruptCurrentScene();
    }

    Event.ExecuteIfBound( Board, OutputValue, /* bIsOutputValueValid */ true );
    return true;
}

bool
UInteractiveStoryboardSubsystem::ExitScene( FName OutputValue )
{
    UInteractiveStoryboardScene* Scene = CurrentScene.Get();
    if( !Scene )
    {
        ReportError( FString::Printf( TEXT( "ExitScene: no scene is played, '%s' is ignored" ), *OutputValue.ToString() ) );
        return false;
    }

    // Checked first, so an invalid value leaves the scene displayed
    if( !Scene->IsOutputValue( OutputValue ) )
    {
        ReportError( FString::Printf( TEXT( "ExitScene: scene '%s' cannot exit with '%s': this value is not one of its output values" ), *Scene->GetName(), *OutputValue.ToString() ), { Scene->GetClass() } );
        return false;
    }

    // Removed before the notification, so the listeners see the scene gone and can play it again
    Scene->RemoveFromParent();

    // Notify the listeners of the scene, then HandleSceneExited() calls the event of PlayScene()
    return Scene->ExitScene( OutputValue );
}

UInteractiveStoryboardScene*
UInteractiveStoryboardSubsystem::GetCurrentScene() const
{
    return CurrentScene.Get();
}

void
UInteractiveStoryboardSubsystem::HandleSceneExited( UInteractiveStoryboardScene* Scene, FName OutputValue )
{
    if( !Scene || Scene != CurrentScene.Get() )
        return;

    // Released before the event, so the event can play another scene, or the same one again
    FInteractiveStoryboardSceneExitedEvent Event = CurrentSceneExitedEvent;
    ReleaseCurrentScene();

    // Already done by ExitScene() of the subsystem, but not by ExitScene() of the scene
    Scene->RemoveFromParent();

    Event.ExecuteIfBound( Scene, OutputValue, /* bIsOutputValueValid */ true );
}

void
UInteractiveStoryboardSubsystem::HandleBoardSceneExited( UInteractiveStoryboardScene* Scene, FName OutputValue, bool bIsOutputValueValid )
{
    // A scene of a replaced board, interrupted once the new board plays
    if( !Scene || Scene != BoardScene.Get() )
        return;

    UInteractiveStoryboardScenePanel* Panel = BoardScenePanel;
    BoardScene.Reset();
    BoardScenePanel = nullptr;

    if( !bIsOutputValueValid )
    {
        EndBoard( NAME_None, /* bIsOutputValueValid */ false );
        return;
    }

    UInteractiveStoryboardBoard* Board = BoardFrames.Last().Board;
    AdvanceBoard( Board->GetNextStep( Panel, OutputValue ) );
}

void
UInteractiveStoryboardSubsystem::AdvanceBoard( FInteractiveStoryboardStep Step )
{
    // Panel values entered by this advance: entering one again would loop forever, as no scene is played in between
    TArray<FEnteredPanelValue> EnteredPanelValues;

    for( ;; )
    {
        UInteractiveStoryboardBoard* Board = BoardFrames.Last().Board;

        if( Step.Kind == EInteractiveStoryboardStepKind::None )
        {
            // The board already reported why
            UE_LOG( LogInteractiveStoryboard, Log, TEXT( "PlayBoard: board '%s' stops, it has no next step" ), *Board->GetName() );
            EndBoard( NAME_None, /* bIsOutputValueValid */ false );
            return;
        }

        if( Step.Kind == EInteractiveStoryboardStepKind::BoardOutput )
        {
            if( BoardFrames.Num() == 1 )
            {
                EndBoard( Step.Value, /* bIsOutputValueValid */ true );
                return;
            }

            // Back to the parent board, from the output value of the board panel
            UInteractiveStoryboardBoardPanel* BoardPanel = BoardFrames.Pop().Panel;
            UInteractiveStoryboardBoard* ParentBoard = BoardFrames.Last().Board;
            Step = ParentBoard->GetNextStep( BoardPanel, Step.Value );
            continue;
        }

        UInteractiveStoryboardPanel* Panel = Step.Panel;
        const FText PanelName = Board->GetPanelDisplayName( Panel );
        // Not expected: the links of a board only lead to the input values of its panels, so to an existing panel with content
        if( !Panel )
        {
            ReportError( FString::Printf( TEXT( "PlayBoard: board '%s' stops, panel '%s' cannot be played" ), *Board->GetName(), *PanelName.ToString() ), { Board } );
            EndBoard( NAME_None, /* bIsOutputValueValid */ false );
            return;
        }

        FEnteredPanelValue Entered;
        for( int32 FrameIndex = 1; FrameIndex < BoardFrames.Num(); ++FrameIndex )
        {
            Entered.PanelPath.Add( BoardFrames[FrameIndex].Panel->GetId() );
        }
        Entered.PanelPath.Add( Panel->GetId() );
        Entered.Value = Step.Value;
        if( EnteredPanelValues.Contains( Entered ) )
        {
            ReportError( FString::Printf( TEXT( "PlayBoard: board '%s' stops, its links loop through '%s' of panel '%s' without playing a scene" ), *Board->GetName(), *Step.Value.ToString(), *PanelName.ToString() ), { Board } );
            EndBoard( NAME_None, /* bIsOutputValueValid */ false );
            return;
        }
        EnteredPanelValues.Add( MoveTemp( Entered ) );

        if( UInteractiveStoryboardScenePanel* ScenePanel = Cast<UInteractiveStoryboardScenePanel>( Panel ) )
        {
            UInteractiveStoryboardScene* Scene = ScenePanel->CreateScene( GetGameInstance(), /* OwningPlayer */ nullptr );
            if( !Scene )
            {
                // The panel already logged why
                EndBoard( NAME_None, /* bIsOutputValueValid */ false );
                return;
            }

            // Set before PlayScene(), so the scene it interrupts is not taken for the scene of the board
            BoardScene = Scene;
            BoardScenePanel = ScenePanel;

            FInteractiveStoryboardSceneExitedEvent SceneExitedEvent;
            SceneExitedEvent.BindDynamic( this, &UInteractiveStoryboardSubsystem::HandleBoardSceneExited );
            PlayScene( Scene, SceneExitedEvent );
            return;
        }

        UInteractiveStoryboardBoardPanel* BoardPanel = Cast<UInteractiveStoryboardBoardPanel>( Panel );
        if( BoardPanel && BoardPanel->GetBoard() )
        {
            UInteractiveStoryboardBoard* SubBoard = BoardPanel->GetBoard();
            const bool bIsAlreadyPlayed = BoardFrames.ContainsByPredicate( [SubBoard]( const FInteractiveStoryboardBoardFrame& Frame ) { return Frame.Board == SubBoard; } );
            if( bIsAlreadyPlayed )
            {
                ReportError( FString::Printf( TEXT( "PlayBoard: board '%s' stops, its board panel '%s' plays board '%s', which contains it" ), *Board->GetName(), *PanelName.ToString(), *SubBoard->GetName() ), { Board, SubBoard } );
                EndBoard( NAME_None, /* bIsOutputValueValid */ false );
                return;
            }

            // Into the board of the panel, from the same input value
            FInteractiveStoryboardBoardFrame& Frame = BoardFrames.AddDefaulted_GetRef();
            Frame.Board = SubBoard;
            Frame.Panel = BoardPanel;
            Step = SubBoard->GetEntryStep( Step.Value );
            continue;
        }

        ReportError( FString::Printf( TEXT( "PlayBoard: board '%s' stops, panel '%s' cannot be played" ), *Board->GetName(), *PanelName.ToString() ), { Board } );
        EndBoard( NAME_None, /* bIsOutputValueValid */ false );
        return;
    }
}

void
UInteractiveStoryboardSubsystem::EndBoard( FName OutputValue, bool bIsOutputValueValid )
{
    // Released before the event, so the event can play another board, or the same one again
    UInteractiveStoryboardBoard* Board = BoardFrames.IsEmpty() ? nullptr : BoardFrames[0].Board.Get();
    FInteractiveStoryboardBoardExitedEvent Event = CurrentBoardExitedEvent;
    ReleaseBoard();

    Event.ExecuteIfBound( Board, OutputValue, bIsOutputValueValid );
}

void
UInteractiveStoryboardSubsystem::ReleaseBoard()
{
    BoardFrames.Reset();
    BoardScenePanel = nullptr;
    BoardScene.Reset();
    CurrentBoardExitedEvent.Unbind();
}

void
UInteractiveStoryboardSubsystem::HandleWorldCleanup( UWorld* World, bool bSessionEnded, bool bCleanupResources )
{
    UInteractiveStoryboardScene* Scene = CurrentScene.Get();
    if( Scene && Scene->GetWorld() == World )
    {
        InterruptCurrentScene();
    }
}

void
UInteractiveStoryboardSubsystem::InterruptCurrentScene()
{
    UInteractiveStoryboardScene* Scene = CurrentScene.Get();
    if( !Scene )
    {
        ReleaseCurrentScene();
        return;
    }

    // Released before the event, like an exit
    FInteractiveStoryboardSceneExitedEvent Event = CurrentSceneExitedEvent;
    ReleaseCurrentScene();

    Event.ExecuteIfBound( Scene, NAME_None, /* bIsOutputValueValid */ false );
}

void
UInteractiveStoryboardSubsystem::ReleaseCurrentScene()
{
    if( UInteractiveStoryboardScene* Scene = CurrentScene.Get() )
    {
        Scene->OnSceneExited.RemoveDynamic( this, &UInteractiveStoryboardSubsystem::HandleSceneExited );
    }

    CurrentScene.Reset();
    CurrentSceneExitedEvent.Unbind();
}
