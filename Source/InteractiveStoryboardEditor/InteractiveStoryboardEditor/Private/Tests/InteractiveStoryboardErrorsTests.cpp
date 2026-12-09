// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Blueprint/BlueprintExceptionInfo.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetDebugUtilities.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "UObject/Script.h"
#include "UObject/Stack.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardNodeTestUtils.h"
#include "InteractiveStoryboardScenePanel.h"
#include "InteractiveStoryboardSubsystem.h"
#include "InteractiveStoryboardTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Name of the event of the caller blueprint. */
inline const TCHAR* EnterFunctionName = TEXT( "Enter" );

/**
 * Actor blueprint whose custom event Enter( Board ) calls
 * Board.Get Entry Step( 'Nowhere' ), an input value the board does not
 * have.
 */
struct FCallerBlueprint
{
    /** Create and compile the blueprint. Return false on failure. */
    bool Create()
    {
        Blueprint = FKismetEditorUtilities::CreateBlueprint( AActor::StaticClass(), CreateTestPackage( TEXT( "Caller" ) ), TEXT( "BP_TestCaller" ), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass() );
        UEdGraph* Graph = Blueprint ? FBlueprintEditorUtils::FindEventGraph( Blueprint ) : nullptr;
        UFunction* GetEntryStepFunction = UInteractiveStoryboardBoard::StaticClass()->FindFunctionByName( GET_FUNCTION_NAME_CHECKED( UInteractiveStoryboardBoard, GetEntryStep ) );
        if( !Graph || !GetEntryStepFunction )
            return false;

        const UEdGraphSchema_K2* Schema = GetDefault<UEdGraphSchema_K2>();

        FGraphNodeCreator<UK2Node_CustomEvent> EventCreator( *Graph );
        UK2Node_CustomEvent* EventNode = EventCreator.CreateNode();
        EventNode->CustomFunctionName = EnterFunctionName;
        EventCreator.Finalize();

        FEdGraphPinType BoardPinType;
        BoardPinType.PinCategory = UEdGraphSchema_K2::PC_Object;
        BoardPinType.PinSubCategoryObject = UInteractiveStoryboardBoard::StaticClass();
        UEdGraphPin* EventBoardPin = EventNode->CreateUserDefinedPin( TEXT( "Board" ), BoardPinType, EGPD_Output );

        FGraphNodeCreator<UK2Node_CallFunction> CallCreator( *Graph );
        CallNode = CallCreator.CreateNode();
        CallNode->SetFromFunction( GetEntryStepFunction );
        CallCreator.Finalize();

        UEdGraphPin* SelfPin = Schema->FindSelfPin( *CallNode, EGPD_Input );
        UEdGraphPin* InputValuePin = CallNode->FindPin( TEXT( "InputValue" ), EGPD_Input );
        if( !SelfPin || !InputValuePin )
            return false;

        Schema->TryCreateConnection( EventNode->FindPinChecked( UEdGraphSchema_K2::PN_Then ), CallNode->GetExecPin() );
        Schema->TryCreateConnection( EventBoardPin, SelfPin );
        Schema->TrySetDefaultValue( *InputValuePin, TEXT( "Nowhere" ) );

        FKismetEditorUtilities::CompileBlueprint( Blueprint );
        return IsCompiledWithoutError( *Blueprint );
    }

    /** Destroy the blueprint. */
    void Destroy()
    {
        DestroyTestBlueprint( Blueprint );
    }

    UBlueprint* Blueprint = nullptr;
    UK2Node_CallFunction* CallNode = nullptr;
};

/** Blueprint runtime errors raised while it listens. */
struct FScriptErrorListener
{
    /** A Blueprint runtime error. */
    struct FError
    {
        /** The node the error is attributed to. */
        UEdGraphNode* Node = nullptr;

        /** The kind of the error. */
        EBlueprintExceptionType::Type Type = EBlueprintExceptionType::Breakpoint;

        /** The message of the error. */
        FString Message;
    };

    FScriptErrorListener()
    {
        Handle = FBlueprintCoreDelegates::OnScriptException.AddLambda( [ this ]( const UObject* ActiveObject, const FFrame& Frame, const FBlueprintExceptionInfo& Info )
        {
            // The debugger also raises its tracepoints and breakpoints through this delegate
            const EBlueprintExceptionType::Type Type = Info.GetType();
            if( Type == EBlueprintExceptionType::Breakpoint || Type == EBlueprintExceptionType::Tracepoint || Type == EBlueprintExceptionType::WireTracepoint )
                return;

            FError& Error = Errors.AddDefaulted_GetRef();
            Error.Type = Type;
            Error.Message = Info.GetDescription().ToString();

            // Offset of the current opcode, like the Blueprint debugger
            const int32 CodeOffset = Frame.Code - Frame.Node->Script.GetData() - 1;
            Error.Node = FKismetDebugUtilities::FindSourceNodeForCodeLocation( ActiveObject, Frame.Node, CodeOffset, /* bAllowImpreciseHit */ true );
        } );
    }

    ~FScriptErrorListener()
    {
        FBlueprintCoreDelegates::OnScriptException.Remove( Handle );
    }

    TArray<FError> Errors;
    FDelegateHandle Handle;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardErrorsBlueprintNodeTest, "Odyssey.InteractiveStoryboard.Errors.BlueprintNode", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardErrorsBlueprintNodeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;

    Tests::FTestGame Game;
    Tests::FTestStoryboard Storyboard;
    Tests::FCallerBlueprint Caller;
    // The caller blueprint first: its compilation collects the garbage, and the boards of the storyboard are referenced by nothing
    if( !TestTrue( TEXT( "The game, the storyboard and the caller blueprint are created" ), Game.Create() && Caller.Create() && Storyboard.Create() ) )
    {
        Caller.Destroy();
        Storyboard.Destroy();
        Game.Destroy();
        return false;
    }

    // Logged by the storyboard, then by the Blueprint runtime error: any count, the errors are checked below
    AddExpectedMessagePlain( TEXT( "'Nowhere' is not an input value of the board" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 0 );

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.ObjectFlags = RF_Transient;
    AActor* CallerActor = Game.GameInstance->GetWorld()->SpawnActor<AActor>( Caller.Blueprint->GeneratedClass, SpawnParameters );
    UFunction* EnterFunction = CallerActor ? CallerActor->FindFunction( Tests::EnterFunctionName ) : nullptr;
    if( TestNotNull( TEXT( "The caller event exists" ), EnterFunction ) )
    {
        Tests::FScriptErrorListener Listener;

        // An error found outside of a Blueprint is not a Blueprint runtime error
        Storyboard.ChapterBoard->GetEntryStep( TEXT( "Nowhere" ) );
        TestEqual( TEXT( "An error from C++ raises no Blueprint runtime error" ), Listener.Errors.Num(), 0 );

        // Nor an error found in a native function called through a dynamic delegate: the exit of a scene, to a missing link
        AddExpectedMessagePlain( TEXT( "has no link" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1 );
        UInteractiveStoryboardBoard* NoLinkBoard = NewObject<UInteractiveStoryboardBoard>( Tests::CreateTestPackage( TEXT( "Board" ) ), TEXT( "NoLink" ) );
        NoLinkBoard->SetInputValues( { TEXT( "Start" ) } );
        UInteractiveStoryboardScenePanel* Intro = Tests::AddTestPanel<UInteractiveStoryboardScenePanel>( *NoLinkBoard );
        Intro->SetSceneClass( Storyboard.IntroScene->GeneratedClass.Get() );
        NoLinkBoard->AddLink( Tests::BoardValue( TEXT( "Start" ) ), Tests::PanelValue( Intro, TEXT( "Enter" ) ) );
        Game.Subsystem->PlayBoard( NoLinkBoard, TEXT( "Start" ), FInteractiveStoryboardBoardExitedEvent() );
        TestTrue( TEXT( "The scene of the board exits to a missing link" ), Game.Subsystem->ExitScene( TEXT( "Next" ) ) );
        TestEqual( TEXT( "An error from a native function called through a delegate raises no Blueprint runtime error" ), Listener.Errors.Num(), 0 );
        NoLinkBoard->MarkAsGarbage();

        // Blueprint scripts of actors only run in a world initialized for play, or under this guard
        FEditorScriptExecutionGuard ScriptExecutionGuard;

        struct FEnterParameters
        {
            UInteractiveStoryboardBoard* Board;
        };
        FEnterParameters EnterParameters { Storyboard.ChapterBoard };
        CallerActor->ProcessEvent( EnterFunction, &EnterParameters );

        if( TestEqual( TEXT( "An error from a Blueprint raises one Blueprint runtime error" ), Listener.Errors.Num(), 1 ) )
        {
            const Tests::FScriptErrorListener::FError& Error = Listener.Errors[0];
            TestEqual( TEXT( "The error is raised by the user, like the errors of the engine nodes" ), Error.Type, EBlueprintExceptionType::UserRaisedError );
            TestTrue( TEXT( "The error has the message of the storyboard" ), Error.Message.Contains( TEXT( "'Nowhere' is not an input value of the board" ) ) );
            TestTrue( TEXT( "The error is attributed to the calling node" ), Error.Node == Caller.CallNode );
        }
    }

    if( CallerActor )
    {
        CallerActor->Destroy();
    }
    Caller.Destroy();
    Storyboard.Destroy();
    Game.Destroy();

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
