// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/BlueprintExceptionInfo.h"
#include "Blueprint/UserWidget.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_VariableSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "NodeFactory.h"
#include "SGraphPin.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardNodeTestUtils.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardScenePanel.h"
#include "InteractiveStoryboardSubsystem.h"
#include "InteractiveStoryboardTestUtils.h"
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
     */
    bool Create( UInteractiveStoryboardBoard* LiteralBoard, bool bConnectSubsystem )
    {
        Blueprint = FKismetEditorUtilities::CreateBlueprint( AActor::StaticClass(), CreateTestPackage( TEXT( "Player" ) ), TEXT( "BP_TestPlayer" ), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass() );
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

/** Actor of a compiled player blueprint, in a test game. */
struct FPlayerActor
{
    /** Spawn the actor. Return false on failure. */
    bool Spawn( UWorld* World, const UBlueprint& Blueprint )
    {
        FActorSpawnParameters SpawnParameters;
        SpawnParameters.ObjectFlags = RF_Transient;
        Actor = World->SpawnActor<AActor>( Blueprint.GeneratedClass, SpawnParameters );
        PlayFunction = Actor ? Actor->FindFunction( PlayFunctionName ) : nullptr;

        return PlayFunction != nullptr;
    }

    /** Call the Play( Subsystem, Board ) event of the actor. */
    void Play( UInteractiveStoryboardSubsystem* Subsystem, UInteractiveStoryboardBoard* Board )
    {
        struct FPlayParameters
        {
            UInteractiveStoryboardSubsystem* Subsystem;
            UInteractiveStoryboardBoard* Board;
        };
        FPlayParameters PlayParameters { Subsystem, Board };
        Actor->ProcessEvent( PlayFunction, &PlayParameters );
    }

    /** Return the value of a Name variable of the actor. */
    FName GetVariable( const TCHAR* VariableName ) const
    {
        const FNameProperty* Property = FindFProperty<FNameProperty>( Actor->GetClass(), VariableName );
        return Property ? Property->GetPropertyValue_InContainer( Actor ) : NAME_None;
    }

    /** Set the variables of the actor back to None. */
    void ResetVariables()
    {
        const TArray<const TCHAR*> VariableNames { ThenFiredVariableName, FiredVariableName, ExitedValueVariableName };
        for( const TCHAR* VariableName : VariableNames )
        {
            if( const FNameProperty* Property = FindFProperty<FNameProperty>( Actor->GetClass(), VariableName ) )
            {
                Property->SetPropertyValue_InContainer( Actor, NAME_None );
            }
        }
    }

    /** Destroy the actor. */
    void Destroy()
    {
        if( Actor )
        {
            Actor->Destroy();
        }
    }

    AActor* Actor = nullptr;
    UFunction* PlayFunction = nullptr;
};

/** Boards and player blueprints of a test of the Play Board node. */
struct FPlayBoardNodeTestContext
{
    /**
     * Create a board without panel, in its own package.
     *
     * The board is rooted: the compilation of a blueprint collects the
     * garbage, and a board is only referenced by the nodes it is chosen
     * on.
     */
    UInteractiveStoryboardBoard* CreateBoard( const TArray<FName>& InputValues, const TArray<FName>& OutputValues )
    {
        UInteractiveStoryboardBoard* Board = NewObject<UInteractiveStoryboardBoard>( CreateTestPackage( TEXT( "Board" ) ), TEXT( "TestBoard" ) );
        Board->AddToRoot();
        Board->SetInputValues( InputValues );
        Board->SetOutputValues( OutputValues );
        Boards.Add( Board );

        return Board;
    }

    /**
     * Create a board playing the Intro scene from its 'Start' input
     * value:
     * - Start      -> Intro.Enter
     * - Intro.Next -> NextOutputValue, or no link if it is null
     *
     * Return null on failure.
     */
    UInteractiveStoryboardBoard* CreateIntroBoard( const TArray<FName>& OutputValues, const TCHAR* NextOutputValue )
    {
        if( !IntroScene )
        {
            IntroScene = CreateSceneBlueprintWithOutputs( { TEXT( "Next" ) } );
        }
        if( !IntroScene )
            return nullptr;

        UInteractiveStoryboardBoard* Board = CreateBoard( { TEXT( "Start" ) }, OutputValues );
        UInteractiveStoryboardScenePanel* Intro = AddTestPanel<UInteractiveStoryboardScenePanel>( *Board );
        Intro->SetSceneClass( IntroScene->GeneratedClass.Get() );
        Board->AddLink( BoardValue( TEXT( "Start" ) ), PanelValue( Intro, TEXT( "Enter" ) ) );
        if( NextOutputValue )
        {
            Board->AddLink( PanelValue( Intro, TEXT( "Next" ) ), BoardValue( NextOutputValue ) );
        }

        return Board;
    }

    /**
     * Create a player blueprint, with a board chosen on the Board pin
     * of its node if it is not null.
     *
     * Its Node is null on failure.
     */
    FPlayerBlueprint CreatePlayer( UInteractiveStoryboardBoard* LiteralBoard, bool bConnectSubsystem = true )
    {
        FPlayerBlueprint Player;
        if( !Player.Create( LiteralBoard, bConnectSubsystem ) )
        {
            Player.Node = nullptr;
        }
        if( Player.Blueprint )
        {
            Blueprints.Add( Player.Blueprint );
        }

        return Player;
    }

    /** Return true if a scene of the Intro scene blueprint is the current scene of a subsystem. */
    bool IsPlayingIntro( const UInteractiveStoryboardSubsystem& Subsystem ) const
    {
        const UInteractiveStoryboardScene* Scene = Subsystem.GetCurrentScene();
        return Scene && IntroScene && Scene->GetClass() == IntroScene->GeneratedClass;
    }

    /** Destroy the blueprints and the boards. */
    void Destroy()
    {
        for( UBlueprint* Blueprint : Blueprints )
        {
            DestroyTestBlueprint( Blueprint );
        }
        for( UInteractiveStoryboardBoard* Board : Boards )
        {
            Board->RemoveFromRoot();
            Board->MarkAsGarbage();
        }
        DestroyTestBlueprint( IntroScene );
    }

    UWidgetBlueprint* IntroScene = nullptr;
    TArray<UInteractiveStoryboardBoard*> Boards;
    TArray<UBlueprint*> Blueprints;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodePinsLiteralBoardTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Pins.LiteralBoard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodePinsLiteralBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Win( TEXT( "Win" ) );
    const FName Lose( TEXT( "Lose" ) );
    const FName Done( TEXT( "Done" ) );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ), TEXT( "Retry" ) }, { Win, Lose } );
    UInteractiveStoryboardBoard* OtherBoard = Context.CreateBoard( { TEXT( "Go" ) }, { Done } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( nullptr );
    UK2Node_InteractiveStoryboardPlayBoard* Node = Player.Node;
    if( TestNotNull( TEXT( "The player blueprint is created" ), Node ) )
    {
        TestNotNull( TEXT( "A node without board has an Exited pin" ), Node->GetExitedPin() );
        TestNotNull( TEXT( "A node without board has an Output Value pin" ), Node->GetOutputValuePin() );

        // Board chosen on the pin
        Player.SetLiteralBoard( Board );
        UEdGraphPin* WinPin = Node->GetOutputPin( Win );
        UEdGraphPin* LosePin = Node->GetOutputPin( Lose );
        UEdGraphPin* InterruptedPin = Node->GetInterruptedPin();
        TestTrue( TEXT( "The node has an exec pin for the first output value of its board" ), WinPin && WinPin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec );
        TestTrue( TEXT( "The node has an exec pin for the second output value of its board" ), LosePin && LosePin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec );
        TestTrue( TEXT( "The Interrupted pin is after the output value pins" ), InterruptedPin && LosePin && Node->Pins.IndexOfByKey( InterruptedPin ) > Node->Pins.IndexOfByKey( LosePin ) );
        TestNull( TEXT( "A node with a board chosen has no Exited pin" ), Node->GetExitedPin() );
        TestNull( TEXT( "A node with a board chosen has no Output Value pin" ), Node->GetOutputValuePin() );
        TestEqual( TEXT( "Choosing a board sets the Input Value pin to its first input value" ), Node->GetInputValuePin()->GetDefaultAsString(), FString( TEXT( "Start" ) ) );

        // Another board chosen on the pin
        Player.SetLiteralBoard( OtherBoard );
        TestNotNull( TEXT( "Choosing another board adds the pins of its output values" ), Node->GetOutputPin( Done ) );
        TestNull( TEXT( "Choosing another board removes the pins of the previous board" ), Node->GetOutputPin( Win ) );
        TestEqual( TEXT( "Choosing another board replaces an input value it does not have" ), Node->GetInputValuePin()->GetDefaultAsString(), FString( TEXT( "Go" ) ) );

        TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodePinsVariableBoardTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Pins.VariableBoard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodePinsVariableBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Win( TEXT( "Win" ) );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ) }, { Win } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    UK2Node_InteractiveStoryboardPlayBoard* Node = Player.Node;
    if( TestNotNull( TEXT( "The player blueprint is created" ), Node ) )
    {
        // A board connected to the pin replaces the board chosen on it
        Player.ConnectBoardVariable();
        Player.LinkBoardPins();
        UEdGraphPin* ExitedPin = Node->GetExitedPin();
        UEdGraphPin* OutputValuePin = Node->GetOutputValuePin();
        UEdGraphPin* InterruptedPin = Node->GetInterruptedPin();
        TestNull( TEXT( "A connected board is not the literal board" ), Node->GetLiteralBoard() );
        TestTrue( TEXT( "A connected board gives an Exited exec pin" ), ExitedPin && ExitedPin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec );
        TestTrue( TEXT( "A connected board gives an Output Value name pin" ), OutputValuePin && OutputValuePin->PinType.PinCategory == UEdGraphSchema_K2::PC_Name );
        TestTrue( TEXT( "The Interrupted pin is after the Output Value pin" ), InterruptedPin && OutputValuePin && Node->Pins.IndexOfByKey( InterruptedPin ) > Node->Pins.IndexOfByKey( OutputValuePin ) );
        TestNull( TEXT( "A connected board removes the output value pins" ), Node->GetOutputPin( Win ) );

        TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() );

        // The engine forgets the board chosen on a pin once it is connected: no board is left
        Player.DisconnectBoardVariable();
        ExitedPin = Node->GetExitedPin();
        TestTrue( TEXT( "Disconnecting the board keeps the Exited pin and its link" ), ExitedPin && !ExitedPin->bOrphanedPin && ExitedPin->LinkedTo.Num() == 1 );
        TestFalse( TEXT( "Disconnecting the board orphans no pin" ), Player.HasOrphanedPin() );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeCompileInputValueTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Compile.InputValue", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeCompileInputValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    AddExpectedError( TEXT( "'Nowhere' is not an input value of board" ), EAutomationExpectedErrorFlags::Contains, 0 );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ) }, { TEXT( "Win" ) } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    if( TestNotNull( TEXT( "The player blueprint is created" ), Player.Node ) )
    {
        TestTrue( TEXT( "An input value of the chosen board compiles without error" ), Player.Compile() );

        Player.SetInputValue( TEXT( "Nowhere" ) );
        TestFalse( TEXT( "A value which is not an input value of the chosen board is a compilation error" ), Player.Compile() );

        // By design: the board is only known when the node runs
        Player.ConnectBoardVariable();
        TestTrue( TEXT( "The input value is not checked with a connected board" ), Player.Compile() );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeCompileMissingPinsTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Compile.MissingPins", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeCompileMissingPinsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    AddExpectedError( TEXT( "needs a board, chosen on its Board pin or connected to it" ), EAutomationExpectedErrorFlags::Contains, 0 );
    AddExpectedError( TEXT( "needs the Interactive Storyboard subsystem connected to its Subsystem pin" ), EAutomationExpectedErrorFlags::Contains, 0 );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ) }, { TEXT( "Win" ) } );

    Tests::FPlayerBlueprint NoBoardPlayer = Context.CreatePlayer( nullptr );
    if( TestNotNull( TEXT( "The player blueprint without board is created" ), NoBoardPlayer.Node ) )
    {
        TestFalse( TEXT( "A node without board is a compilation error" ), NoBoardPlayer.Compile() );
    }

    Tests::FPlayerBlueprint NoSubsystemPlayer = Context.CreatePlayer( Board, /* bConnectSubsystem */ false );
    if( TestNotNull( TEXT( "The player blueprint without subsystem is created" ), NoSubsystemPlayer.Node ) )
    {
        TestFalse( TEXT( "A subsystem pin not connected is a compilation error" ), NoSubsystemPlayer.Compile() );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeCompileStaleBoardTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Compile.StaleBoard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeCompileStaleBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Win( TEXT( "Win" ) );
    const FName Lose( TEXT( "Lose" ) );

    AddExpectedError( TEXT( "no longer exists on node" ), EAutomationExpectedErrorFlags::Contains, 0 );
    AddExpectedMessagePlain( TEXT( "has no pin for some output values of board" ), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0 );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ) }, { Win, Lose } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    if( TestNotNull( TEXT( "The player blueprint is created" ), Player.Node ) )
    {
        Player.LinkBoardPins();
        TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() );

        // The board changes without the editor refreshing the node, like a reloaded asset
        Board->SetOutputValues( { Win } );
        TestFalse( TEXT( "The node is not refreshed by a change outside of an edition" ), Player.HasOrphanedPin() );
        TestFalse( TEXT( "A linked pin of an output value removed from the board is a compilation error" ), Player.Compile() );

        Board->SetOutputValues( { Win, Lose, TEXT( "Bonus" ) } );
        Player.Compile();
        TestTrue( TEXT( "An output value of the board without pin is a compilation warning" ), Player.Blueprint->Status == BS_UpToDateWithWarnings );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeRunFlowTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Run.Flow", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeRunFlowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FTestGame Game;
    Tests::FPlayBoardNodeTestContext Context;
    Tests::FPlayerActor Actor;
    const bool bIsGameCreated = Game.Create();
    UInteractiveStoryboardBoard* Board = Context.CreateIntroBoard( { TEXT( "Lose" ), TEXT( "Win" ) }, TEXT( "Win" ) );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    if( TestTrue( TEXT( "The game, the board and the player blueprint are created" ), bIsGameCreated && Board && Player.Node ) )
    {
        Player.LinkBoardPins();
        if( TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() )
            && TestTrue( TEXT( "The player actor is spawned" ), Actor.Spawn( Game.GameInstance->GetWorld(), *Player.Blueprint ) ) )
        {
            // Blueprint scripts of actors only run in a world initialized for play, or under this guard
            FEditorScriptExecutionGuard ScriptExecutionGuard;

            Actor.Play( Game.Subsystem, nullptr );
            TestTrue( TEXT( "The node plays the board from its input value" ), Context.IsPlayingIntro( *Game.Subsystem ) );
            TestEqual( TEXT( "Then is fired once the board is played" ), Actor.GetVariable( Tests::ThenFiredVariableName ), FName( TEXT( "Then" ) ) );
            TestEqual( TEXT( "Nothing is fired before the board ends" ), Actor.GetVariable( Tests::FiredVariableName ), FName() );

            // Intro.Next -> Win
            TestTrue( TEXT( "The scene of the board exits" ), Game.Subsystem->ExitScene( TEXT( "Next" ) ) );
            TestEqual( TEXT( "The pin of the output value the board exits with is fired" ), Actor.GetVariable( Tests::FiredVariableName ), FName( TEXT( "Win" ) ) );
        }
    }

    Actor.Destroy();
    Game.Destroy();
    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeRunInterruptedTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Run.Interrupted", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeRunInterruptedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Interrupted( TEXT( "Interrupted" ) );

    // The dead end of the board: Intro.Next has no link
    AddExpectedMessagePlain( TEXT( "has no link" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 0 );

    Tests::FTestGame Game;
    Tests::FPlayBoardNodeTestContext Context;
    Tests::FPlayerActor Actor;
    const bool bIsGameCreated = Game.Create();
    UInteractiveStoryboardBoard* Board = Context.CreateIntroBoard( { TEXT( "Win" ) }, nullptr );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    UInteractiveStoryboardScene* OtherScene = nullptr;
    if( TestTrue( TEXT( "The game, the board and the player blueprint are created" ), bIsGameCreated && Board && Player.Node ) )
    {
        Player.LinkBoardPins();
        const bool bIsCompiled = Player.Compile();

        // Created once the blueprint is compiled: the compilation collects the garbage, and the scene is referenced by nothing
        TSubclassOf<UInteractiveStoryboardScene> SceneClass = Context.IntroScene->GeneratedClass.Get();
        OtherScene = CreateWidget<UInteractiveStoryboardScene>( Game.GameInstance, SceneClass );
        if( TestTrue( TEXT( "The player blueprint compiles without error" ), bIsCompiled )
            && TestTrue( TEXT( "The player actor is spawned" ), Actor.Spawn( Game.GameInstance->GetWorld(), *Player.Blueprint ) )
            && TestNotNull( TEXT( "The other scene is created" ), OtherScene ) )
        {
            // Blueprint scripts of actors only run in a world initialized for play, or under this guard
            FEditorScriptExecutionGuard ScriptExecutionGuard;

            // Replaced by a scene
            Actor.Play( Game.Subsystem, nullptr );
            Game.Subsystem->PlayScene( OtherScene, FInteractiveStoryboardSceneExitedEvent() );
            TestEqual( TEXT( "Interrupted is fired when the board is replaced" ), Actor.GetVariable( Tests::FiredVariableName ), Interrupted );

            // Stopped on a link leading nowhere
            Actor.ResetVariables();
            Actor.Play( Game.Subsystem, nullptr );
            TestEqual( TEXT( "Nothing is fired before the board ends" ), Actor.GetVariable( Tests::FiredVariableName ), FName() );
            TestTrue( TEXT( "The scene of the board exits to a missing link" ), Game.Subsystem->ExitScene( TEXT( "Next" ) ) );
            TestEqual( TEXT( "Interrupted is fired when the board stops on a link leading nowhere" ), Actor.GetVariable( Tests::FiredVariableName ), Interrupted );
        }
    }

    if( OtherScene )
    {
        OtherScene->RemoveFromParent();
        OtherScene->MarkAsGarbage();
    }
    Actor.Destroy();
    Game.Destroy();
    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeRunVariableBoardTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Run.VariableBoard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeRunVariableBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Exited( TEXT( "Exited" ) );

    Tests::FTestGame Game;
    Tests::FPlayBoardNodeTestContext Context;
    Tests::FPlayerActor Actor;
    const bool bIsGameCreated = Game.Create();
    UInteractiveStoryboardBoard* WinBoard = Context.CreateIntroBoard( { TEXT( "Win" ) }, TEXT( "Win" ) );
    UInteractiveStoryboardBoard* LoseBoard = Context.CreateIntroBoard( { TEXT( "Lose" ) }, TEXT( "Lose" ) );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( nullptr );
    if( TestTrue( TEXT( "The game, the boards and the player blueprint are created" ), bIsGameCreated && WinBoard && LoseBoard && Player.Node ) )
    {
        Player.ConnectBoardVariable();
        Player.SetInputValue( TEXT( "Start" ) );
        Player.LinkBoardPins();
        if( TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() )
            && TestTrue( TEXT( "The player actor is spawned" ), Actor.Spawn( Game.GameInstance->GetWorld(), *Player.Blueprint ) ) )
        {
            // Blueprint scripts of actors only run in a world initialized for play, or under this guard
            FEditorScriptExecutionGuard ScriptExecutionGuard;

            Actor.Play( Game.Subsystem, WinBoard );
            TestTrue( TEXT( "The node plays the connected board" ), Context.IsPlayingIntro( *Game.Subsystem ) );
            TestTrue( TEXT( "The scene of the first board exits" ), Game.Subsystem->ExitScene( TEXT( "Next" ) ) );
            TestEqual( TEXT( "Exited is fired when the first board exits" ), Actor.GetVariable( Tests::FiredVariableName ), Exited );
            TestEqual( TEXT( "The Output Value pin is the output value of the first board" ), Actor.GetVariable( Tests::ExitedValueVariableName ), FName( TEXT( "Win" ) ) );

            // The same node with another board
            Actor.ResetVariables();
            Actor.Play( Game.Subsystem, LoseBoard );
            TestTrue( TEXT( "The scene of the second board exits" ), Game.Subsystem->ExitScene( TEXT( "Next" ) ) );
            TestEqual( TEXT( "Exited is fired when the second board exits" ), Actor.GetVariable( Tests::FiredVariableName ), Exited );
            TestEqual( TEXT( "The Output Value pin is the output value of the second board" ), Actor.GetVariable( Tests::ExitedValueVariableName ), FName( TEXT( "Lose" ) ) );
        }
    }

    Actor.Destroy();
    Game.Destroy();
    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeStaleRefreshTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Stale.Refresh", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeStaleRefreshTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Win( TEXT( "Win" ) );
    const FName Lose( TEXT( "Lose" ) );
    const FName Draw( TEXT( "Draw" ) );
    const FName Bonus( TEXT( "Bonus" ) );

    // The orphaned pin of the removed output value still linked
    AddExpectedError( TEXT( "no longer exists on node" ), EAutomationExpectedErrorFlags::Contains, 0 );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ) }, { Win, Lose, Draw } );
    UInteractiveStoryboardBoard* OtherBoard = Context.CreateBoard( { TEXT( "Start" ) }, { Win, Lose, Draw } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    Tests::FPlayerBlueprint OtherPlayer = Context.CreatePlayer( OtherBoard );
    UK2Node_InteractiveStoryboardPlayBoard* Node = Player.Node;
    if( TestTrue( TEXT( "The player blueprints are created" ), Node && OtherPlayer.Node ) )
    {
        // Win and Lose are linked, Draw is not
        Player.LinkBoardPins();
        Tests::FPlayerBlueprint::BreakPinLinks( *Node->GetOutputPin( Draw ) );
        OtherPlayer.LinkBoardPins();
        TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() );
        TestTrue( TEXT( "The player blueprint of the other board compiles without error" ), OtherPlayer.Compile() );

        // A new output value of the board
        const bool bIsValueAdded = Tests::EditBoardProperty( *Board, TEXT( "OutputValues" ), EPropertyChangeType::ValueSet, [ Board, Win, Lose, Draw, Bonus ]()
        {
            Board->SetOutputValues( { Win, Lose, Draw, Bonus } );
        } );
        UEdGraphPin* BonusPin = Node->GetOutputPin( Bonus );
        UEdGraphPin* InterruptedPin = Node->GetInterruptedPin();
        TestTrue( TEXT( "The output values of the board are edited" ), bIsValueAdded );
        TestTrue( TEXT( "A new output value of the board adds a pin, before Interrupted" ), BonusPin && InterruptedPin && Node->Pins.IndexOfByKey( BonusPin ) < Node->Pins.IndexOfByKey( InterruptedPin ) );
        TestTrue( TEXT( "The blueprint of the refreshed node is to compile again" ), Player.Blueprint->Status == BS_Dirty );
        TestNull( TEXT( "The nodes of another board are not refreshed" ), OtherPlayer.Node->GetOutputPin( Bonus ) );
        TestTrue( TEXT( "The blueprint of another board stays compiled" ), OtherPlayer.Blueprint->Status == BS_UpToDate );
        TestTrue( TEXT( "The player blueprint compiles without error with the new pin" ), Player.Compile() );

        // Output values removed from the board: Lose is linked, Draw is not
        const bool bAreValuesRemoved = Tests::EditBoardProperty( *Board, TEXT( "OutputValues" ), EPropertyChangeType::ValueSet, [ Board, Win, Bonus ]()
        {
            Board->SetOutputValues( { Win, Bonus } );
        } );
        UEdGraphPin* WinPin = Node->GetOutputPin( Win );
        UEdGraphPin* LosePin = Node->GetOutputPin( Lose );
        TestTrue( TEXT( "The output values of the board are edited again" ), bAreValuesRemoved );
        TestNull( TEXT( "The pin of a removed output value which is not linked is removed" ), Node->GetOutputPin( Draw ) );
        TestTrue( TEXT( "The pin of a removed output value still linked is kept, orphaned" ), LosePin && LosePin->bOrphanedPin );
        TestTrue( TEXT( "The orphaned pin keeps its link" ), LosePin && LosePin->LinkedTo.Num() == 1 );
        TestTrue( TEXT( "The pin of a kept output value is not orphaned" ), WinPin && !WinPin->bOrphanedPin );
        TestTrue( TEXT( "The pin of a kept output value keeps its link" ), WinPin && WinPin->LinkedTo.Num() == 1 );
        TestTrue( TEXT( "The blueprint of the node is to compile again" ), Player.Blueprint->Status == BS_Dirty );
        TestFalse( TEXT( "The orphaned pin is a compilation error" ), Player.Compile() );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeStaleInputValueTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Stale.InputValue", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeStaleInputValueTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Start( TEXT( "Start" ) );
    const FName Retry( TEXT( "Retry" ) );

    // The input value removed from the board
    AddExpectedError( TEXT( "'Retry' is not an input value of board" ), EAutomationExpectedErrorFlags::Contains, 0 );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { Start, Retry }, { TEXT( "Win" ) } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    if( TestNotNull( TEXT( "The player blueprint is created" ), Player.Node ) )
    {
        Player.SetInputValue( Retry );
        TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() );

        // A new input value: the input value of the node stays valid
        const bool bIsValueAdded = Tests::EditBoardProperty( *Board, TEXT( "InputValues" ), EPropertyChangeType::ValueSet, [ Board, Start, Retry ]()
        {
            Board->SetInputValues( { Start, Retry, TEXT( "Bonus" ) } );
        } );
        TestTrue( TEXT( "The input values of the board are edited" ), bIsValueAdded );
        TestTrue( TEXT( "The blueprint stays compiled while its input value is still an input value of the board" ), Player.Blueprint->Status == BS_UpToDate );

        // The input value of the node removed from the board
        const bool bIsValueRemoved = Tests::EditBoardProperty( *Board, TEXT( "InputValues" ), EPropertyChangeType::ValueSet, [ Board, Start ]()
        {
            Board->SetInputValues( { Start } );
        } );
        TestTrue( TEXT( "The input values of the board are edited again" ), bIsValueRemoved );
        TestTrue( TEXT( "The blueprint is to compile again once its input value is removed from the board" ), Player.Blueprint->Status == BS_Dirty );
        TestFalse( TEXT( "The removed input value is a compilation error" ), Player.Compile() );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeStaleUndoTest,"Odyssey.InteractiveStoryboard.PlayBoardNode.Stale.Undo", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeStaleUndoTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName Win( TEXT( "Win" ) );
    const FName Lose( TEXT( "Lose" ) );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ) }, { Win, Lose } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    UK2Node_InteractiveStoryboardPlayBoard* Node = Player.Node;
    if( TestNotNull( TEXT( "The player blueprint is created" ), Node ) )
    {
        Player.LinkBoardPins();
        TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() );

        // An undo restores the properties of the board, then notifies it
        Board->SetOutputValues( { Win } );
        TestFalse( TEXT( "The node is not refreshed before the undo is notified" ), Player.HasOrphanedPin() );
        Board->PostEditUndo();
        UEdGraphPin* LosePin = Node->GetOutputPin( Lose );
        TestTrue( TEXT( "An undo removing an output value orphans its linked pin" ), LosePin && LosePin->bOrphanedPin );
        TestTrue( TEXT( "The blueprint of the node is to compile again after the undo" ), Player.Blueprint->Status == BS_Dirty );

        // A redo does the same
        Board->SetOutputValues( { Win, Lose } );
        Board->PostEditUndo();
        LosePin = Node->GetOutputPin( Lose );
        TestFalse( TEXT( "A redo giving back the output value leaves no orphaned pin" ), Player.HasOrphanedPin() );
        TestTrue( TEXT( "The pin of the output value given back gets the link of the orphaned pin" ), LosePin && LosePin->LinkedTo.Num() == 1 );
        TestTrue( TEXT( "The player blueprint compiles without error after the redo" ), Player.Compile() );
    }

    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodeStaleRuntimeGuardTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.Stale.RuntimeGuard", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodeStaleRuntimeGuardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    // Logged by the storyboard, then by the Blueprint runtime error: any count, the errors are checked below
    AddExpectedMessagePlain( TEXT( "an output value the node does not know" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 0 );

    Tests::FTestGame Game;
    Tests::FPlayBoardNodeTestContext Context;
    Tests::FPlayerActor Actor;
    const bool bIsGameCreated = Game.Create();
    UInteractiveStoryboardBoard* Board = Context.CreateIntroBoard( { TEXT( "Win" ) }, TEXT( "Win" ) );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    if( TestTrue( TEXT( "The game, the board and the player blueprint are created" ), bIsGameCreated && Board && Player.Node ) )
    {
        Player.LinkBoardPins();
        if( TestTrue( TEXT( "The player blueprint compiles without error" ), Player.Compile() )
            && TestTrue( TEXT( "The player actor is spawned" ), Actor.Spawn( Game.GameInstance->GetWorld(), *Player.Blueprint ) ) )
        {
            // The board changes while the blueprint stays compiled, like a board reloaded after a source control sync: Intro.Next -> Victory
            const UInteractiveStoryboardPanel* Intro = Board->GetPanels()[0];
            Board->SetOutputValues( { TEXT( "Victory" ) } );
            Board->RemoveLinks( Tests::PanelValue( Intro, TEXT( "Next" ) ) );
            Board->AddLink( Tests::PanelValue( Intro, TEXT( "Next" ) ), Tests::BoardValue( TEXT( "Victory" ) ) );
            TestTrue( TEXT( "The blueprint is not compiled again" ), Player.Blueprint->Status == BS_UpToDate );

            // Blueprint scripts of actors only run in a world initialized for play, or under this guard
            FEditorScriptExecutionGuard ScriptExecutionGuard;
            Tests::FScriptErrorListener Listener;

            Actor.Play( Game.Subsystem, nullptr );
            TestTrue( TEXT( "The scene of the board exits" ), Game.Subsystem->ExitScene( TEXT( "Next" ) ) );
            TestEqual( TEXT( "Interrupted is fired for an output value the node does not know" ), Actor.GetVariable( Tests::FiredVariableName ), FName( TEXT( "Interrupted" ) ) );
            if( TestEqual( TEXT( "The unknown output value raises one Blueprint runtime error" ), Listener.Errors.Num(), 1 ) )
            {
                const Tests::FScriptErrorListener::FError& Error = Listener.Errors[0];
                TestEqual( TEXT( "The error is raised by the user, like the errors of the engine nodes" ), Error.Type, EBlueprintExceptionType::UserRaisedError );
                TestTrue( TEXT( "The error names the unknown output value" ), Error.Message.Contains( TEXT( "'Victory'" ) ) );
                TestTrue( TEXT( "The error is attributed to the Play Board node" ), Error.Node == Player.Node );
            }
        }
    }

    Actor.Destroy();
    Game.Destroy();
    Context.Destroy();

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardPlayBoardNodePinFactoryOptionsTest, "Odyssey.InteractiveStoryboard.PlayBoardNode.PinFactory.Options", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardPlayBoardNodePinFactoryOptionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    const FName NameListType( TEXT( "SGraphPinNameList" ) );

    Tests::FPlayBoardNodeTestContext Context;
    UInteractiveStoryboardBoard* Board = Context.CreateBoard( { TEXT( "Start" ), TEXT( "Retry" ) }, { TEXT( "Win" ) } );
    Tests::FPlayerBlueprint Player = Context.CreatePlayer( Board );
    UK2Node_InteractiveStoryboardPlayBoard* Node = Player.Node;
    if( TestNotNull( TEXT( "The player blueprint is created" ), Node ) )
    {
        // Board chosen on the pin: the widget created by the editor for the Input Value pin is a list
        UEdGraphPin* InputValuePin = Node->GetInputValuePin();
        TArray<FName> Options;
        const TArray<FName> ExpectedOptions { TEXT( "Start" ), TEXT( "Retry" ) };
        TestTrue( TEXT( "The Input Value pin has a list of values with a board chosen" ), Node->GetPinValueOptions( *InputValuePin, Options ) );
        TestTrue( TEXT( "The values of the Input Value pin are the input values of the board" ), Options == ExpectedOptions );
        TSharedPtr<SGraphPin> ListWidget = FNodeFactory::CreatePinWidget( InputValuePin );
        TestTrue( TEXT( "The Input Value pin is edited with a list with a board chosen" ), ListWidget.IsValid() && ListWidget->GetType() == NameListType );

        // Board connected to the pin: the input values are unknown
        Player.ConnectBoardVariable();
        InputValuePin = Node->GetInputValuePin();
        Options.Reset();
        TestFalse( TEXT( "The Input Value pin has no list of values with a board connected" ), Node->GetPinValueOptions( *InputValuePin, Options ) );
        TSharedPtr<SGraphPin> TextWidget = FNodeFactory::CreatePinWidget( InputValuePin );
        TestTrue( TEXT( "The Input Value pin is not edited with a list with a board connected" ), TextWidget.IsValid() && TextWidget->GetType() != NameListType );
    }

    Context.Destroy();

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
