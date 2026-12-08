// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/UserWidget.h"
#include "Misc/AutomationTest.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardScenePanel.h"
#include "InteractiveStoryboardSubsystem.h"
#include "InteractiveStoryboardSubsystemTestListener.h"
#include "InteractiveStoryboardTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/**
 * Test game playing the test storyboard (see FTestStoryboard), with a
 * listener of the subsystem.
 */
struct FPlayBoardTestContext
{
    /** Create the game, the storyboard and the listener. Return false on failure. */
    bool Create()
    {
        if( !Storyboard.Create() || !Game.Create() )
            return false;

        Listener = NewObject<UInteractiveStoryboardSubsystemTestListener>();
        Listener->Subsystem = Game.Subsystem;
        return true;
    }

    /** Create an empty board, in its own package. */
    UInteractiveStoryboardBoard* CreateBoard( const TArray<FName>& InputValues, const TArray<FName>& OutputValues )
    {
        UInteractiveStoryboardBoard* Board = NewObject<UInteractiveStoryboardBoard>( CreateTestPackage( TEXT( "Board" ) ), TEXT( "TestBoard" ) );
        Board->SetInputValues( InputValues );
        Board->SetOutputValues( OutputValues );
        Boards.Add( Board );

        return Board;
    }

    /** Create a scene of a scene blueprint, like Create Widget in a game Blueprint. */
    UInteractiveStoryboardScene* CreateScene( UWidgetBlueprint* SceneBlueprint )
    {
        TSubclassOf<UInteractiveStoryboardScene> SceneClass = SceneBlueprint->GeneratedClass.Get();
        UInteractiveStoryboardScene* Scene = CreateWidget<UInteractiveStoryboardScene>( Game.GameInstance, SceneClass );
        if( Scene )
        {
            Scenes.Add( Scene );
        }

        return Scene;
    }

    /** Return true if the current scene is a scene of a scene blueprint, displayed in the viewport. */
    bool IsPlaying( const UWidgetBlueprint* SceneBlueprint ) const
    {
        const UInteractiveStoryboardScene* Scene = Game.Subsystem->GetCurrentScene();
        return Scene && Scene->GetClass() == SceneBlueprint->GeneratedClass && Scene->IsInViewport();
    }

    /** Return true if no scene is current, and the viewport is empty. */
    bool IsPlayingNothing() const
    {
        return !Game.Subsystem->GetCurrentScene() && Game.GetViewportWidgetCount() == 0;
    }

    /** Destroy everything. */
    void Destroy()
    {
        for( UInteractiveStoryboardScene* Scene : Scenes )
        {
            Scene->RemoveFromParent();
            Scene->MarkAsGarbage();
        }
        Game.Destroy();
        if( Listener )
        {
            Listener->MarkAsGarbage();
        }
        for( UInteractiveStoryboardBoard* Board : Boards )
        {
            Board->MarkAsGarbage();
        }
        Storyboard.Destroy();
    }

    FTestGame Game;
    FTestStoryboard Storyboard;
    UInteractiveStoryboardSubsystemTestListener* Listener = nullptr;
    TArray<UInteractiveStoryboardBoard*> Boards;
    TArray<UInteractiveStoryboardScene*> Scenes;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardFlowTest, "Odyssey.InteractiveStoryboard.Subsystem.PlayBoard.Flow", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardFlowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FPlayBoardTestContext Context;
    if( !TestTrue( TEXT( "The game, the storyboard and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    const Tests::FTestStoryboard& Storyboard = Context.Storyboard;
    const TArray<UInteractiveStoryboardSubsystemTestListener::FBoardExit>& BoardExits = Context.Listener->BoardExits;

    // Start -> Intro
    Subsystem->PlayBoard( Storyboard.ChapterBoard, TEXT( "Start" ), Context.Listener->MakeBoardEvent() );
    TestTrue( TEXT( "The board plays the scene linked to its input value" ), Context.IsPlaying( Storyboard.IntroScene ) );
    TestEqual( TEXT( "The viewport displays one scene" ), Context.Game.GetViewportWidgetCount(), 1 );
    const UInteractiveStoryboardScene* FirstIntroScene = Subsystem->GetCurrentScene();

    // Intro.Next -> Combat.Start -> Fight (in the Combat board)
    TestTrue( TEXT( "Intro exits with Next" ), Subsystem->ExitScene( TEXT( "Next" ) ) );
    TestTrue( TEXT( "The board plays the scene of its board panel" ), Context.IsPlaying( Storyboard.FightScene ) );

    // Fight.Won -> Combat.Won -> End
    TestTrue( TEXT( "Fight exits with Won" ), Subsystem->ExitScene( TEXT( "Won" ) ) );
    TestTrue( TEXT( "The board goes on from the output value of its board panel" ), Context.IsPlaying( Storyboard.EndScene ) );

    // End.Again -> Intro, played by a new scene
    TestTrue( TEXT( "End exits with Again" ), Subsystem->ExitScene( TEXT( "Again" ) ) );
    TestTrue( TEXT( "The board plays a panel again" ), Context.IsPlaying( Storyboard.IntroScene ) );
    TestTrue( TEXT( "A panel played again creates a new scene" ), Subsystem->GetCurrentScene() != FirstIntroScene );
    TestEqual( TEXT( "The viewport still displays one scene" ), Context.Game.GetViewportWidgetCount(), 1 );
    TestEqual( TEXT( "The board does not end while its scenes play" ), BoardExits.Num(), 0 );

    // Intro -> Fight -> End.Done -> Win
    TestTrue( TEXT( "Intro exits with Next again" ), Subsystem->ExitScene( TEXT( "Next" ) ) );
    TestTrue( TEXT( "Fight exits with Won again" ), Subsystem->ExitScene( TEXT( "Won" ) ) );
    TestTrue( TEXT( "End exits with Done" ), Subsystem->ExitScene( TEXT( "Done" ) ) );
    if( TestEqual( TEXT( "The board ends once" ), BoardExits.Num(), 1 ) )
    {
        TestTrue( TEXT( "The event receives the board" ), BoardExits[0].Board.Get() == Storyboard.ChapterBoard );
        TestEqual( TEXT( "The event receives the output value of the board" ), BoardExits[0].OutputValue, FName( TEXT( "Win" ) ) );
        TestTrue( TEXT( "The event receives a valid output value" ), BoardExits[0].bIsOutputValueValid );
        TestFalse( TEXT( "No scene is current during the event" ), BoardExits[0].CurrentScene.IsValid() );
    }
    TestTrue( TEXT( "Nothing is displayed after the board" ), Context.IsPlayingNothing() );

    Context.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardSubBoardTest, "Odyssey.InteractiveStoryboard.Subsystem.PlayBoard.SubBoard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardSubBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FPlayBoardTestContext Context;
    if( !TestTrue( TEXT( "The game, the storyboard and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    const Tests::FTestStoryboard& Storyboard = Context.Storyboard;
    const TArray<UInteractiveStoryboardSubsystemTestListener::FBoardExit>& BoardExits = Context.Listener->BoardExits;

    // Root (Begin / Finished, GameOver) -> Chapter -> Combat -> Fight: three levels of boards
    UInteractiveStoryboardBoard* RootBoard = Context.CreateBoard( { TEXT( "Begin" ) }, { TEXT( "Finished" ), TEXT( "GameOver" ) } );
    UInteractiveStoryboardBoardPanel* Chapter = Tests::AddTestPanel<UInteractiveStoryboardBoardPanel>( *RootBoard );
    Chapter->SetBoard( Storyboard.ChapterBoard );
    RootBoard->AddLink( Tests::BoardValue( TEXT( "Begin" ) ), Tests::PanelValue( Chapter, TEXT( "Retry" ) ) );
    RootBoard->AddLink( Tests::PanelValue( Chapter, TEXT( "Win" ) ), Tests::BoardValue( TEXT( "Finished" ) ) );
    RootBoard->AddLink( Tests::PanelValue( Chapter, TEXT( "Lose" ) ), Tests::BoardValue( TEXT( "GameOver" ) ) );

    // Down: Begin -> Chapter.Retry -> Combat.Start -> Fight
    Subsystem->PlayBoard( RootBoard, TEXT( "Begin" ), Context.Listener->MakeBoardEvent() );
    TestTrue( TEXT( "The input value enters the boards down to the first scene" ), Context.IsPlaying( Storyboard.FightScene ) );

    // Up: Fight.Lost -> Combat.Lost -> Chapter.Lose -> GameOver
    TestTrue( TEXT( "Fight exits with Lost" ), Subsystem->ExitScene( TEXT( "Lost" ) ) );
    if( TestEqual( TEXT( "The output values go up to the root board, which ends once" ), BoardExits.Num(), 1 ) )
    {
        TestTrue( TEXT( "The event receives the root board" ), BoardExits[0].Board.Get() == RootBoard );
        TestEqual( TEXT( "The event receives the output value of the root board" ), BoardExits[0].OutputValue, FName( TEXT( "GameOver" ) ) );
        TestTrue( TEXT( "The event receives a valid output value" ), BoardExits[0].bIsOutputValueValid );
    }
    TestTrue( TEXT( "Nothing is displayed after the root board" ), Context.IsPlayingNothing() );

    // Up then down: Fight.Won -> Combat.Won -> End (in Chapter) -> Done -> Chapter.Win -> Finished
    Subsystem->PlayBoard( RootBoard, TEXT( "Begin" ), Context.Listener->MakeBoardEvent() );
    TestTrue( TEXT( "Fight exits with Won" ), Subsystem->ExitScene( TEXT( "Won" ) ) );
    TestTrue( TEXT( "The board goes on in the middle board, from the output value of its board panel" ), Context.IsPlaying( Storyboard.EndScene ) );
    TestTrue( TEXT( "End exits with Done" ), Subsystem->ExitScene( TEXT( "Done" ) ) );
    if( TestEqual( TEXT( "The root board ends again once" ), BoardExits.Num(), 2 ) )
    {
        TestEqual( TEXT( "The event receives the other output value of the root board" ), BoardExits[1].OutputValue, FName( TEXT( "Finished" ) ) );
        TestTrue( TEXT( "The event receives a valid output value" ), BoardExits[1].bIsOutputValueValid );
    }

    Context.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardInterruptionTest, "Odyssey.InteractiveStoryboard.Subsystem.PlayBoard.Interruption", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardInterruptionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FPlayBoardTestContext Context;
    if( !TestTrue( TEXT( "The game, the storyboard and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    UInteractiveStoryboardSubsystemTestListener* Listener = Context.Listener;
    const Tests::FTestStoryboard& Storyboard = Context.Storyboard;
    const TArray<UInteractiveStoryboardSubsystemTestListener::FBoardExit>& BoardExits = Listener->BoardExits;
    const TArray<UInteractiveStoryboardSubsystemTestListener::FExit>& SceneExits = Listener->SubsystemExits;

    UInteractiveStoryboardScene* OwnScene = Context.CreateScene( Storyboard.IntroScene );
    if( TestNotNull( TEXT( "The scene played without board is created" ), OwnScene ) )
    {
        // PlayScene() interrupts the board, once the scene plays
        Subsystem->PlayBoard( Storyboard.ChapterBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
        Subsystem->PlayScene( OwnScene, Listener->MakeSubsystemEvent() );
        if( TestEqual( TEXT( "PlayScene ends the board once" ), BoardExits.Num(), 1 ) )
        {
            TestTrue( TEXT( "The board is notified as interrupted" ), BoardExits[0].Board.Get() == Storyboard.ChapterBoard && BoardExits[0].OutputValue.IsNone() && !BoardExits[0].bIsOutputValueValid );
            TestTrue( TEXT( "The board is notified once the scene plays" ), BoardExits[0].CurrentScene.Get() == OwnScene );
        }
        TestTrue( TEXT( "The scene replaces the scene of the board" ), Subsystem->GetCurrentScene() == OwnScene && Context.Game.GetViewportWidgetCount() == 1 );

        // The interrupted board does not go on
        TestTrue( TEXT( "The scene exits" ), Subsystem->ExitScene( TEXT( "Next" ) ) );
        TestEqual( TEXT( "The exit of the scene is notified to its own event" ), SceneExits.Num(), 1 );
        TestEqual( TEXT( "The interrupted board is not notified again" ), BoardExits.Num(), 1 );
        TestTrue( TEXT( "The interrupted board plays nothing" ), Context.IsPlayingNothing() );

        // PlayBoard() interrupts the scene, once the board plays
        Subsystem->PlayScene( OwnScene, Listener->MakeSubsystemEvent() );
        Subsystem->PlayBoard( Storyboard.ChapterBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
        if( TestEqual( TEXT( "PlayBoard ends the scene once" ), SceneExits.Num(), 2 ) )
        {
            TestTrue( TEXT( "The scene is notified as interrupted" ), SceneExits[1].Scene.Get() == OwnScene && !SceneExits[1].bIsOutputValueValid );
            TestTrue( TEXT( "The scene is notified once the board plays" ), SceneExits[1].CurrentScene.IsValid() && SceneExits[1].CurrentScene.Get() != OwnScene );
        }
        TestTrue( TEXT( "The board replaces the scene" ), Context.IsPlaying( Storyboard.IntroScene ) && Subsystem->GetCurrentScene() != OwnScene );

        // PlayBoard() interrupts the board, once the new board plays
        Subsystem->PlayBoard( Storyboard.CombatBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
        if( TestEqual( TEXT( "PlayBoard ends the previous board once" ), BoardExits.Num(), 2 ) )
        {
            TestTrue( TEXT( "The previous board is notified as interrupted" ), BoardExits[1].Board.Get() == Storyboard.ChapterBoard && !BoardExits[1].bIsOutputValueValid );
            TestTrue( TEXT( "The previous board is notified once the new board plays" ), BoardExits[1].CurrentScene.IsValid() && BoardExits[1].CurrentScene->GetClass() == Storyboard.FightScene->GeneratedClass );
        }
        TestTrue( TEXT( "The new board replaces the previous board" ), Context.IsPlaying( Storyboard.FightScene ) && Context.Game.GetViewportWidgetCount() == 1 );

        // A level change interrupts the board
        Context.Game.DestroyWorld();
        if( TestEqual( TEXT( "The level change ends the board once" ), BoardExits.Num(), 3 ) )
        {
            TestTrue( TEXT( "The board is notified as interrupted" ), BoardExits[2].Board.Get() == Storyboard.CombatBoard && BoardExits[2].OutputValue.IsNone() && !BoardExits[2].bIsOutputValueValid );
        }
        TestNull( TEXT( "The scene of the board is forgotten with its world" ), Subsystem->GetCurrentScene() );
    }

    Context.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardDeadEndsTest, "Odyssey.InteractiveStoryboard.Subsystem.PlayBoard.DeadEnds", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardDeadEndsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FPlayBoardTestContext Context;
    if( !TestTrue( TEXT( "The game, the storyboard and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    UInteractiveStoryboardSubsystemTestListener* Listener = Context.Listener;
    const Tests::FTestStoryboard& Storyboard = Context.Storyboard;
    const TArray<UInteractiveStoryboardSubsystemTestListener::FBoardExit>& BoardExits = Listener->BoardExits;

    AddExpectedMessage( TEXT( "is not an input value of the board" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1 );
    AddExpectedMessage( TEXT( "has no link" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1 );
    AddExpectedMessage( TEXT( "it has no next step" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2 );
    AddExpectedMessage( TEXT( "cannot create its scene" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1 );
    AddExpectedMessage( TEXT( "without playing a scene" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1 );
    AddExpectedMessage( TEXT( "which contains it" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1 );

    // Unknown input value: the board ends at once, and still interrupts the current scene
    UInteractiveStoryboardScene* OwnScene = Context.CreateScene( Storyboard.IntroScene );
    Subsystem->PlayScene( OwnScene, Listener->MakeSubsystemEvent() );
    Subsystem->PlayBoard( Storyboard.ChapterBoard, TEXT( "Nowhere" ), Listener->MakeBoardEvent() );
    if( TestEqual( TEXT( "An unknown input value ends the board once" ), BoardExits.Num(), 1 ) )
    {
        TestTrue( TEXT( "The board ends without output value" ), BoardExits[0].Board.Get() == Storyboard.ChapterBoard && BoardExits[0].OutputValue.IsNone() && !BoardExits[0].bIsOutputValueValid );
    }
    if( TestEqual( TEXT( "A board playing no scene still interrupts the current scene" ), Listener->SubsystemExits.Num(), 1 ) )
    {
        TestFalse( TEXT( "The scene is notified as interrupted" ), Listener->SubsystemExits[0].bIsOutputValueValid );
    }
    TestTrue( TEXT( "Nothing is displayed after an unknown input value" ), Context.IsPlayingNothing() );

    // Output value without link
    UInteractiveStoryboardBoard* NoLinkBoard = Context.CreateBoard( { TEXT( "Start" ) }, {} );
    UInteractiveStoryboardScenePanel* Intro = Tests::AddTestPanel<UInteractiveStoryboardScenePanel>( *NoLinkBoard );
    Intro->SetSceneClass( Storyboard.IntroScene->GeneratedClass.Get() );
    NoLinkBoard->AddLink( Tests::BoardValue( TEXT( "Start" ) ), Tests::PanelValue( Intro, TEXT( "Enter" ) ) );
    Subsystem->PlayBoard( NoLinkBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
    TestTrue( TEXT( "The scene exits with an output value without link" ), Subsystem->ExitScene( TEXT( "Next" ) ) );
    if( TestEqual( TEXT( "An output value without link ends the board once" ), BoardExits.Num(), 2 ) )
    {
        TestTrue( TEXT( "The board ends without output value" ), BoardExits[1].Board.Get() == NoLinkBoard && !BoardExits[1].bIsOutputValueValid );
    }
    TestTrue( TEXT( "Nothing is displayed after an output value without link" ), Context.IsPlayingNothing() );

    // Scene panel without scene class
    UInteractiveStoryboardBoard* NoSceneBoard = Context.CreateBoard( { TEXT( "Start" ) }, {} );
    UInteractiveStoryboardScenePanel* Empty = Tests::AddTestPanel<UInteractiveStoryboardScenePanel>( *NoSceneBoard );
    NoSceneBoard->AddLink( Tests::BoardValue( TEXT( "Start" ) ), Tests::PanelValue( Empty, TEXT( "Enter" ) ) );
    Subsystem->PlayBoard( NoSceneBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
    if( TestEqual( TEXT( "A scene panel without scene class ends the board once" ), BoardExits.Num(), 3 ) )
    {
        TestTrue( TEXT( "The board ends without output value" ), BoardExits[2].Board.Get() == NoSceneBoard && !BoardExits[2].bIsOutputValueValid );
    }

    // Several board panels playing the same board are not a loop
    UInteractiveStoryboardBoard* PassBoard = Context.CreateBoard( { TEXT( "In" ) }, { TEXT( "Out" ) } );
    PassBoard->AddLink( Tests::BoardValue( TEXT( "In" ) ), Tests::BoardValue( TEXT( "Out" ) ) );
    UInteractiveStoryboardBoard* SeriesBoard = Context.CreateBoard( { TEXT( "Start" ) }, { TEXT( "Exit" ) } );
    TArray<UInteractiveStoryboardBoardPanel*> Passes;
    for( int32 PassIndex = 0; PassIndex < 3; ++PassIndex )
    {
        UInteractiveStoryboardBoardPanel* Pass = Tests::AddTestPanel<UInteractiveStoryboardBoardPanel>( *SeriesBoard );
        Pass->SetBoard( PassBoard );
        Passes.Add( Pass );
    }
    SeriesBoard->AddLink( Tests::BoardValue( TEXT( "Start" ) ), Tests::PanelValue( Passes[0], TEXT( "In" ) ) );
    SeriesBoard->AddLink( Tests::PanelValue( Passes[0], TEXT( "Out" ) ), Tests::PanelValue( Passes[1], TEXT( "In" ) ) );
    SeriesBoard->AddLink( Tests::PanelValue( Passes[1], TEXT( "Out" ) ), Tests::PanelValue( Passes[2], TEXT( "In" ) ) );
    SeriesBoard->AddLink( Tests::PanelValue( Passes[2], TEXT( "Out" ) ), Tests::BoardValue( TEXT( "Exit" ) ) );
    Subsystem->PlayBoard( SeriesBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
    if( TestEqual( TEXT( "A series of panels playing the same board ends the board once" ), BoardExits.Num(), 4 ) )
    {
        TestTrue( TEXT( "The board exits with its output value" ), BoardExits[3].Board.Get() == SeriesBoard && BoardExits[3].OutputValue == FName( TEXT( "Exit" ) ) && BoardExits[3].bIsOutputValueValid );
    }
    TestTrue( TEXT( "Nothing is displayed by a board without scene" ), Context.IsPlayingNothing() );

    // Loop of links playing no scene
    UInteractiveStoryboardBoard* LoopBoard = Context.CreateBoard( { TEXT( "Start" ) }, { TEXT( "Exit" ) } );
    UInteractiveStoryboardBoardPanel* Loop = Tests::AddTestPanel<UInteractiveStoryboardBoardPanel>( *LoopBoard );
    Loop->SetBoard( PassBoard );
    LoopBoard->AddLink( Tests::BoardValue( TEXT( "Start" ) ), Tests::PanelValue( Loop, TEXT( "In" ) ) );
    LoopBoard->AddLink( Tests::PanelValue( Loop, TEXT( "Out" ) ), Tests::PanelValue( Loop, TEXT( "In" ) ) );
    Subsystem->PlayBoard( LoopBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
    if( TestEqual( TEXT( "A loop playing no scene ends the board once" ), BoardExits.Num(), 5 ) )
    {
        TestTrue( TEXT( "The board ends without output value" ), BoardExits[4].Board.Get() == LoopBoard && !BoardExits[4].bIsOutputValueValid );
    }

    // Board containing itself
    UInteractiveStoryboardBoard* SelfBoard = Context.CreateBoard( { TEXT( "Start" ) }, {} );
    UInteractiveStoryboardBoardPanel* Self = Tests::AddTestPanel<UInteractiveStoryboardBoardPanel>( *SelfBoard );
    Self->SetBoard( SelfBoard );
    SelfBoard->AddLink( Tests::BoardValue( TEXT( "Start" ) ), Tests::PanelValue( Self, TEXT( "Start" ) ) );
    Subsystem->PlayBoard( SelfBoard, TEXT( "Start" ), Listener->MakeBoardEvent() );
    if( TestEqual( TEXT( "A board containing itself ends once" ), BoardExits.Num(), 6 ) )
    {
        TestTrue( TEXT( "The board ends without output value" ), BoardExits[5].Board.Get() == SelfBoard && !BoardExits[5].bIsOutputValueValid );
    }

    Context.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardReentryTest, "Odyssey.InteractiveStoryboard.Subsystem.PlayBoard.Reentry", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardReentryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FPlayBoardTestContext Context;
    if( !TestTrue( TEXT( "The game, the storyboard and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    UInteractiveStoryboardSubsystemTestListener* Listener = Context.Listener;
    const Tests::FTestStoryboard& Storyboard = Context.Storyboard;
    const TArray<UInteractiveStoryboardSubsystemTestListener::FBoardExit>& BoardExits = Listener->BoardExits;

    // The exit event plays the same board again: Retry -> Fight
    Listener->PlayBoardAgainFrom = TEXT( "Retry" );
    Subsystem->PlayBoard( Storyboard.ChapterBoard, TEXT( "Retry" ), Listener->MakeBoardEvent() );
    TestTrue( TEXT( "Fight exits with Lost" ), Subsystem->ExitScene( TEXT( "Lost" ) ) );
    if( TestEqual( TEXT( "The board ends once" ), BoardExits.Num(), 1 ) )
    {
        TestTrue( TEXT( "The board exits with its output value" ), BoardExits[0].OutputValue == FName( TEXT( "Lose" ) ) && BoardExits[0].bIsOutputValueValid );
    }
    TestTrue( TEXT( "The board played again from its event plays its first scene" ), Context.IsPlaying( Storyboard.FightScene ) );
    TestEqual( TEXT( "The board played again displays one scene" ), Context.Game.GetViewportWidgetCount(), 1 );

    // The board played again is followed once, by its new event
    Listener->PlayBoardAgainFrom = NAME_None;
    TestTrue( TEXT( "Fight exits with Won" ), Subsystem->ExitScene( TEXT( "Won" ) ) );
    TestTrue( TEXT( "The board played again goes on" ), Context.IsPlaying( Storyboard.EndScene ) );
    TestTrue( TEXT( "End exits with Done" ), Subsystem->ExitScene( TEXT( "Done" ) ) );
    if( TestEqual( TEXT( "The board played again ends once" ), BoardExits.Num(), 2 ) )
    {
        TestTrue( TEXT( "The board played again exits with its output value" ), BoardExits[1].OutputValue == FName( TEXT( "Win" ) ) && BoardExits[1].bIsOutputValueValid );
    }
    TestTrue( TEXT( "Nothing is displayed after the last end" ), Context.IsPlayingNothing() );

    Context.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardExitBoardTest, "Odyssey.InteractiveStoryboard.Subsystem.PlayBoard.ExitBoard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardExitBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FPlayBoardTestContext Context;
    if( !TestTrue( TEXT( "The game, the storyboard and the subsystem are created" ), Context.Create() ) )
    {
        Context.Destroy();
        return false;
    }

    UInteractiveStoryboardSubsystem* Subsystem = Context.Game.Subsystem;
    UInteractiveStoryboardSubsystemTestListener* Listener = Context.Listener;
    const Tests::FTestStoryboard& Storyboard = Context.Storyboard;
    const TArray<UInteractiveStoryboardSubsystemTestListener::FBoardExit>& BoardExits = Listener->BoardExits;

    AddExpectedMessage( TEXT( "ExitBoard: no board is played" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2 );
    AddExpectedMessage( TEXT( "ExitBoard: board 'Chapter' cannot exit with 'Won'" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1 );

    // No board to exit
    TestFalse( TEXT( "Nothing exits without current board" ), Subsystem->ExitBoard( TEXT( "Win" ) ) );

    // Retry -> Combat.Start -> Fight: the current scene is played by a board panel
    Subsystem->PlayBoard( Storyboard.ChapterBoard, TEXT( "Retry" ), Listener->MakeBoardEvent() );
    UInteractiveStoryboardScene* FightScene = Subsystem->GetCurrentScene();
    if( TestNotNull( TEXT( "The board plays a scene" ), FightScene ) )
    {
        FightScene->OnSceneExited.AddDynamic( Listener, &UInteractiveStoryboardSubsystemTestListener::HandleSceneExit );
    }

    // An output value of the board panel playing the scene is not an output value of the current board
    TestFalse( TEXT( "The board does not exit with an output value of a board it contains" ), Subsystem->ExitBoard( TEXT( "Won" ) ) );
    TestTrue( TEXT( "After an invalid value, the board keeps playing its scene" ), Context.IsPlaying( Storyboard.FightScene ) && Subsystem->GetCurrentScene() == FightScene );
    TestEqual( TEXT( "After an invalid value, nothing is notified" ), BoardExits.Num(), 0 );

    // Exit with an output value of the current board, from a scene of a board it contains
    TestTrue( TEXT( "The board exits with one of its output values" ), Subsystem->ExitBoard( TEXT( "Lose" ) ) );
    if( TestEqual( TEXT( "The event of PlayBoard is called once" ), BoardExits.Num(), 1 ) )
    {
        TestTrue( TEXT( "The event receives the board" ), BoardExits[0].Board.Get() == Storyboard.ChapterBoard );
        TestEqual( TEXT( "The event receives the output value" ), BoardExits[0].OutputValue, FName( TEXT( "Lose" ) ) );
        TestTrue( TEXT( "The event receives a valid output value" ), BoardExits[0].bIsOutputValueValid );
        TestFalse( TEXT( "No scene is current during the event" ), BoardExits[0].CurrentScene.IsValid() );
    }
    TestEqual( TEXT( "The scene of the board is interrupted, not exited" ), Listener->SceneExits.Num(), 0 );
    TestTrue( TEXT( "Nothing is displayed after the exit" ), Context.IsPlayingNothing() );
    TestFalse( TEXT( "The exited board is no longer current" ), Subsystem->ExitBoard( TEXT( "Lose" ) ) );

    // The exit event plays the same board again
    Listener->PlayBoardAgainFrom = TEXT( "Retry" );
    Subsystem->PlayBoard( Storyboard.ChapterBoard, TEXT( "Retry" ), Listener->MakeBoardEvent() );
    TestTrue( TEXT( "The board exits, then is played again" ), Subsystem->ExitBoard( TEXT( "Win" ) ) );
    TestEqual( TEXT( "The event is called once for this exit" ), BoardExits.Num(), 2 );
    TestTrue( TEXT( "The board played again from the event plays its first scene" ), Context.IsPlaying( Storyboard.FightScene ) );
    TestEqual( TEXT( "The board played again displays one scene" ), Context.Game.GetViewportWidgetCount(), 1 );

    // The board played again goes on with its links
    Listener->PlayBoardAgainFrom = NAME_None;
    TestTrue( TEXT( "Fight exits with Lost" ), Subsystem->ExitScene( TEXT( "Lost" ) ) );
    if( TestEqual( TEXT( "The board played again ends once" ), BoardExits.Num(), 3 ) )
    {
        TestTrue( TEXT( "The board played again exits through its links" ), BoardExits[2].OutputValue == FName( TEXT( "Lose" ) ) && BoardExits[2].bIsOutputValueValid );
    }

    Context.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
