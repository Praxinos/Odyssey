// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "AssetToolsModule.h"
#include "Editor.h"
#include "IAssetTools.h"
#include "IAssetTypeActions.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardFactory.h"
#include "InteractiveStoryboardBoardPanel.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardScenePanel.h"
#include "InteractiveStoryboardTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Validate a board, and return its result with its issues. */
struct FBoardValidation
{
    explicit FBoardValidation( const UInteractiveStoryboardBoard& Board )
    {
        FDataValidationContext Context;
        Result = Board.IsDataValid( Context );
        ErrorCount = Context.GetNumErrors();
        WarningCount = Context.GetNumWarnings();
        for( const FDataValidationContext::FIssue& Issue : Context.GetIssues() )
        {
            Messages += Issue.Message.ToString() + TEXT( "\n" );
        }
    }

    EDataValidationResult Result { EDataValidationResult::NotValidated };
    uint32 ErrorCount { 0 };
    uint32 WarningCount { 0 };
    FString Messages;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardFactoryTest, "Odyssey.InteractiveStoryboard.Board.Factory", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardFactoryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    UInteractiveStoryboardBoardFactory* Factory = NewObject<UInteractiveStoryboardBoardFactory>();
    UObject* Asset = Factory->FactoryCreateNew( UInteractiveStoryboardBoard::StaticClass(), CreateTestPackage( TEXT( "Board" ) ), TEXT( "TestBoard" ), RF_Public | RF_Standalone | RF_Transient, nullptr, GWarn );
    UInteractiveStoryboardBoard* Board = Cast<UInteractiveStoryboardBoard>( Asset );
    TestNotNull( TEXT( "The factory creates a board" ), Board );

    if( Asset )
    {
        Asset->MarkAsGarbage();
    }
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardAssetTypeActionsTest, "Odyssey.InteractiveStoryboard.Board.AssetTypeActions", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardAssetTypeActionsTest::RunTest( const FString& Parameters )
{
    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>( "AssetTools" ).Get();
    TSharedPtr<IAssetTypeActions> AssetTypeActions = AssetTools.GetAssetTypeActionsForClass( UInteractiveStoryboardBoard::StaticClass() ).Pin();
    if( !TestTrue( TEXT( "The editor module registers asset type actions for the boards" ), AssetTypeActions.IsValid() ) )
        return false;

    TestEqual( TEXT( "The registered actions are the actions of the boards" ), AssetTypeActions->GetSupportedClass(), UInteractiveStoryboardBoard::StaticClass() );

    const EAssetTypeCategories::Type OdysseyCategory = AssetTools.FindAdvancedAssetCategory( FName( TEXT( "Odyssey" ) ) );
    TestTrue( TEXT( "The boards are in the Odyssey category" ), ( AssetTypeActions->GetCategories() & OdysseyCategory ) != 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardResolveLinkTargetsTest, "Odyssey.InteractiveStoryboard.Board.ResolveLink.Targets", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardResolveLinkTargetsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    const UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;

    TestTrue( TEXT( "Board input -> scene panel input" ), Board->ResolveLink( BoardValue( TEXT( "Start" ) ) ) == PanelValue( Storyboard.Intro, TEXT( "Enter" ) ) );
    TestTrue( TEXT( "Board input -> board panel input" ), Board->ResolveLink( BoardValue( TEXT( "Retry" ) ) ) == PanelValue( Storyboard.Combat, TEXT( "Start" ) ) );
    TestTrue( TEXT( "Scene panel output -> board panel input" ), Board->ResolveLink( PanelValue( Storyboard.Intro, TEXT( "Next" ) ) ) == PanelValue( Storyboard.Combat, TEXT( "Start" ) ) );
    TestTrue( TEXT( "Board panel output -> scene panel input" ), Board->ResolveLink( PanelValue( Storyboard.Combat, TEXT( "Won" ) ) ) == PanelValue( Storyboard.End, TEXT( "Enter" ) ) );
    TestTrue( TEXT( "Board panel output -> board output" ), Board->ResolveLink( PanelValue( Storyboard.Combat, TEXT( "Lost" ) ) ) == BoardValue( TEXT( "Lose" ) ) );
    TestTrue( TEXT( "Scene panel output -> board output" ), Board->ResolveLink( PanelValue( Storyboard.End, TEXT( "Done" ) ) ) == BoardValue( TEXT( "Win" ) ) );
    TestTrue( TEXT( "Scene panel output -> previous scene panel input" ), Board->ResolveLink( PanelValue( Storyboard.End, TEXT( "Again" ) ) ) == PanelValue( Storyboard.Intro, TEXT( "Enter" ) ) );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardResolveLinkDeadEndsTest, "Odyssey.InteractiveStoryboard.Board.ResolveLink.DeadEnds", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardResolveLinkDeadEndsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;

    AddExpectedMessagePlain( TEXT( "is not an input value of the board, nor an output value of one of its panels" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 3 );
    TestFalse( TEXT( "An unknown board input leads nowhere" ), Board->ResolveLink( BoardValue( TEXT( "Unknown" ) ) ).IsValid() );
    TestFalse( TEXT( "An output value of another panel leads nowhere" ), Board->ResolveLink( PanelValue( Storyboard.Intro, TEXT( "Done" ) ) ).IsValid() );
    TestFalse( TEXT( "An input value of a panel is not a source" ), Board->ResolveLink( PanelValue( Storyboard.Intro, TEXT( "Enter" ) ) ).IsValid() );

    AddExpectedMessagePlain( TEXT( "has no link" ), ELogVerbosity::Error );
    Board->RemoveLinks( PanelValue( Storyboard.End, TEXT( "Again" ) ) );
    TestFalse( TEXT( "An output value without link leads nowhere" ), Board->ResolveLink( PanelValue( Storyboard.End, TEXT( "Again" ) ) ).IsValid() );

    AddExpectedMessagePlain( TEXT( "which is not an input value of one of its panels" ), ELogVerbosity::Error );
    Board->RemovePanel( Storyboard.End );
    TestFalse( TEXT( "A link to a removed panel leads nowhere" ), Board->ResolveLink( PanelValue( Storyboard.Combat, TEXT( "Won" ) ) ).IsValid() );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardStepsTest, "Odyssey.InteractiveStoryboard.Board.Steps", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardStepsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    const UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;

    const FInteractiveStoryboardStep EntryStep = Board->GetEntryStep( TEXT( "Start" ) );
    TestEqual( TEXT( "Entry step: enter a panel" ), EntryStep.Kind, EInteractiveStoryboardStepKind::Panel );
    TestTrue( TEXT( "Entry step: the linked panel" ), EntryStep.Panel == Storyboard.Intro );
    TestEqual( TEXT( "Entry step: the implicit input of the scene panel" ), EntryStep.Value, FName( TEXT( "Enter" ) ) );

    const FInteractiveStoryboardStep PanelStep = Board->GetNextStep( Storyboard.Intro, TEXT( "Next" ) );
    TestEqual( TEXT( "Next step to a panel: enter a panel" ), PanelStep.Kind, EInteractiveStoryboardStepKind::Panel );
    TestTrue( TEXT( "Next step to a panel: the linked panel" ), PanelStep.Panel == Storyboard.Combat );
    TestEqual( TEXT( "Next step to a panel: the input of the sub-board" ), PanelStep.Value, FName( TEXT( "Start" ) ) );

    const FInteractiveStoryboardStep ExitStep = Board->GetNextStep( Storyboard.Combat, TEXT( "Lost" ) );
    TestEqual( TEXT( "Next step to the board output: exit the board" ), ExitStep.Kind, EInteractiveStoryboardStepKind::BoardOutput );
    TestNull( TEXT( "Next step to the board output: no panel" ), ExitStep.Panel.Get() );
    TestEqual( TEXT( "Next step to the board output: the output of the board" ), ExitStep.Value, FName( TEXT( "Lose" ) ) );

    AddExpectedMessagePlain( TEXT( "is not an input value of the board" ), ELogVerbosity::Error );
    TestEqual( TEXT( "An unknown entry has no step" ), Board->GetEntryStep( TEXT( "Unknown" ) ).Kind, EInteractiveStoryboardStepKind::None );

    AddExpectedMessagePlain( TEXT( "is not a panel of the board" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 2 );
    TestEqual( TEXT( "A panel of another board has no next step" ), Board->GetNextStep( Storyboard.Fight, TEXT( "Won" ) ).Kind, EInteractiveStoryboardStepKind::None );
    TestEqual( TEXT( "A null panel has no next step" ), Board->GetNextStep( nullptr, TEXT( "Won" ) ).Kind, EInteractiveStoryboardStepKind::None );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardPanelDisplayNameTest, "Odyssey.InteractiveStoryboard.Board.PanelDisplayName", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardPanelDisplayNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;

    // Intro and End play scenes of blueprints with the same name
    TestEqual( TEXT( "A scene panel displays the name of its blueprint" ), Board->GetPanelDisplayName( Storyboard.Intro ).ToString(), FString( TEXT( "WBP_TestScene" ) ) );
    TestEqual( TEXT( "A panel with the name of a previous panel gets an index" ), Board->GetPanelDisplayName( Storyboard.End ).ToString(), FString( TEXT( "WBP_TestScene (2)" ) ) );
    TestEqual( TEXT( "A board panel displays the name of its board" ), Board->GetPanelDisplayName( Storyboard.Combat ).ToString(), FString( TEXT( "Combat" ) ) );

    Storyboard.End->SetLabel( FText::FromString( TEXT( "Ending" ) ) );
    TestEqual( TEXT( "A panel with a label displays its label" ), Board->GetPanelDisplayName( Storyboard.End ).ToString(), FString( TEXT( "Ending" ) ) );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardValidationValidTest, "Odyssey.InteractiveStoryboard.Board.Validation.Valid", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardValidationValidTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    const TArray<const UInteractiveStoryboardBoard*> Boards { Storyboard.ChapterBoard, Storyboard.CombatBoard };
    for( const UInteractiveStoryboardBoard* Board : Boards )
    {
        const FBoardValidation Validation( *Board );
        TestEqual( FString::Printf( TEXT( "Board '%s' is valid" ), *Board->GetName() ), Validation.Result, EDataValidationResult::Valid );
        TestEqual( FString::Printf( TEXT( "Board '%s' has no error" ), *Board->GetName() ), Validation.ErrorCount, 0u );
        TestEqual( FString::Printf( TEXT( "Board '%s' has no warning: %s" ), *Board->GetName(), *Validation.Messages ), Validation.WarningCount, 0u );
    }

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardValidationErrorsTest, "Odyssey.InteractiveStoryboard.Board.Validation.Errors", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardValidationErrorsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    /** A defect applied to a valid storyboard, and the error it must raise. */
    struct FDefect
    {
        const TCHAR* Description;
        const TCHAR* ExpectedMessage;
        TFunction<void( FTestStoryboard& )> Apply;
    };

    const TArray<FDefect> Defects {
        { TEXT( "Empty board value" ), TEXT( "An input value of the board is empty" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->SetInputValues( { TEXT( "Start" ), TEXT( "Retry" ), NAME_None } ); } },
        { TEXT( "Duplicated board value" ), TEXT( "The output value 'Win' of the board is duplicated" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->SetOutputValues( { TEXT( "Win" ), TEXT( "Lose" ), TEXT( "Win" ) } ); } },
        { TEXT( "Panel without content" ), TEXT( "has no content" ), []( FTestStoryboard& Storyboard ) { AddTestPanel<UInteractiveStoryboardScenePanel>( *Storyboard.ChapterBoard ); } },
        { TEXT( "Board containing itself" ), TEXT( "plays a board which contains this board" ), []( FTestStoryboard& Storyboard ) { AddTestPanel<UInteractiveStoryboardBoardPanel>( *Storyboard.CombatBoard )->SetBoard( Storyboard.ChapterBoard ); } },
        { TEXT( "Link from an unknown panel" ), TEXT( "its source designates no panel" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->AddLink( FInteractiveStoryboardEndpoint( FGuid::NewGuid(), TEXT( "Next" ) ), PanelValue( Storyboard.End, TEXT( "Enter" ) ) ); } },
        { TEXT( "Link from a value the panel does not have" ), TEXT( "is not an input value of the board, nor an output value of the panel" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->AddLink( PanelValue( Storyboard.Intro, TEXT( "Done" ) ), PanelValue( Storyboard.End, TEXT( "Enter" ) ) ); } },
        { TEXT( "Link to a board input" ), TEXT( "is not an input value of the panel, nor an output value of the board" ), []( FTestStoryboard& Storyboard )
            {
                Storyboard.ChapterBoard->RemoveLinks( PanelValue( Storyboard.End, TEXT( "Again" ) ) );
                Storyboard.ChapterBoard->AddLink( PanelValue( Storyboard.End, TEXT( "Again" ) ), BoardValue( TEXT( "Start" ) ) );
            } },
        { TEXT( "Source with two links" ), TEXT( "already has a link" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->AddLink( PanelValue( Storyboard.Intro, TEXT( "Next" ) ), PanelValue( Storyboard.End, TEXT( "Enter" ) ) ); } },
    };

    for( const FDefect& Defect : Defects )
    {
        FTestStoryboard Storyboard;
        if( !TestTrue( FString::Printf( TEXT( "%s: the test storyboard is created" ), Defect.Description ), Storyboard.Create() ) )
        {
            Storyboard.Destroy();
            return false;
        }

        Defect.Apply( Storyboard );
        const FBoardValidation Validation( *Storyboard.ChapterBoard );
        TestEqual( FString::Printf( TEXT( "%s: the board is invalid" ), Defect.Description ), Validation.Result, EDataValidationResult::Invalid );
        TestEqual( FString::Printf( TEXT( "%s: one error: %s" ), Defect.Description, *Validation.Messages ), Validation.ErrorCount, 1u );
        TestTrue( FString::Printf( TEXT( "%s: the error explains the defect: %s" ), Defect.Description, *Validation.Messages ), Validation.Messages.Contains( Defect.ExpectedMessage ) );

        Storyboard.Destroy();
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardValidationWarningsTest, "Odyssey.InteractiveStoryboard.Board.Validation.Warnings", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardValidationWarningsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    /** A dead end applied to a valid storyboard, and the warning it must raise. */
    struct FDeadEnd
    {
        const TCHAR* Description;
        const TCHAR* ExpectedMessage;
        TFunction<void( FTestStoryboard& )> Apply;
    };

    const TArray<FDeadEnd> DeadEnds {
        { TEXT( "Board input without link" ), TEXT( "The input value 'Extra' of the board has no link" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->SetInputValues( { TEXT( "Start" ), TEXT( "Retry" ), TEXT( "Extra" ) } ); } },
        { TEXT( "Panel output without link" ), TEXT( "The output value 'Again' of panel 'WBP_TestScene (2)' has no link" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->RemoveLinks( PanelValue( Storyboard.End, TEXT( "Again" ) ) ); } },
        { TEXT( "Board output never reached" ), TEXT( "The output value 'Draw' of the board is never reached" ), []( FTestStoryboard& Storyboard ) { Storyboard.ChapterBoard->SetOutputValues( { TEXT( "Win" ), TEXT( "Lose" ), TEXT( "Draw" ) } ); } },
    };

    for( const FDeadEnd& DeadEnd : DeadEnds )
    {
        FTestStoryboard Storyboard;
        if( !TestTrue( FString::Printf( TEXT( "%s: the test storyboard is created" ), DeadEnd.Description ), Storyboard.Create() ) )
        {
            Storyboard.Destroy();
            return false;
        }

        DeadEnd.Apply( Storyboard );
        const FBoardValidation Validation( *Storyboard.ChapterBoard );
        TestEqual( FString::Printf( TEXT( "%s: a dead end keeps the board valid" ), DeadEnd.Description ), Validation.Result, EDataValidationResult::Valid );
        TestEqual( FString::Printf( TEXT( "%s: one warning: %s" ), DeadEnd.Description, *Validation.Messages ), Validation.WarningCount, 1u );
        TestTrue( FString::Printf( TEXT( "%s: the warning explains the dead end: %s" ), DeadEnd.Description, *Validation.Messages ), Validation.Messages.Contains( DeadEnd.ExpectedMessage ) );

        Storyboard.Destroy();
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditFixupRenameTest, "Odyssey.InteractiveStoryboard.Board.EditFixup.RenameBoardValues", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardEditFixupRenameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;

    TestTrue( TEXT( "InputValues is edited" ), EditBoardProperty( *Board, TEXT( "InputValues" ), EPropertyChangeType::ValueSet, [Board]() { Board->SetInputValues( { TEXT( "Begin" ), TEXT( "Retry" ) } ); } ) );
    TestTrue( TEXT( "The link of a renamed input follows the new name" ), Board->ResolveLink( BoardValue( TEXT( "Begin" ) ) ) == PanelValue( Storyboard.Intro, TEXT( "Enter" ) ) );
    TestTrue( TEXT( "The link of an unchanged input is kept" ), Board->ResolveLink( BoardValue( TEXT( "Retry" ) ) ) == PanelValue( Storyboard.Combat, TEXT( "Start" ) ) );

    TestTrue( TEXT( "OutputValues is edited" ), EditBoardProperty( *Board, TEXT( "OutputValues" ), EPropertyChangeType::ValueSet, [Board]() { Board->SetOutputValues( { TEXT( "Victory" ), TEXT( "Lose" ) } ); } ) );
    TestTrue( TEXT( "The link to a renamed output follows the new name" ), Board->ResolveLink( PanelValue( Storyboard.End, TEXT( "Done" ) ) ) == BoardValue( TEXT( "Victory" ) ) );
    TestTrue( TEXT( "The link to an unchanged output is kept" ), Board->ResolveLink( PanelValue( Storyboard.Combat, TEXT( "Lost" ) ) ) == BoardValue( TEXT( "Lose" ) ) );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditFixupReorderTest, "Odyssey.InteractiveStoryboard.Board.EditFixup.ReorderBoardValues", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardEditFixupReorderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;

    // Swapped values look like two renames, index by index: the links must not be swapped
    TestTrue( TEXT( "InputValues is edited" ), EditBoardProperty( *Board, TEXT( "InputValues" ), EPropertyChangeType::ValueSet, [Board]() { Board->SetInputValues( { TEXT( "Retry" ), TEXT( "Start" ) } ); } ) );
    TestTrue( TEXT( "Start keeps its link" ), Board->ResolveLink( BoardValue( TEXT( "Start" ) ) ) == PanelValue( Storyboard.Intro, TEXT( "Enter" ) ) );
    TestTrue( TEXT( "Retry keeps its link" ), Board->ResolveLink( BoardValue( TEXT( "Retry" ) ) ) == PanelValue( Storyboard.Combat, TEXT( "Start" ) ) );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditFixupDuplicatedPanelTest, "Odyssey.InteractiveStoryboard.Board.EditFixup.DuplicatedPanelId", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardEditFixupDuplicatedPanelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;
    const FGuid IntroId = Storyboard.Intro->GetId();

    // The Details panel duplicates an element of Panels by copying the subobject, its id included
    UInteractiveStoryboardScenePanel* Duplicate = DuplicateObject<UInteractiveStoryboardScenePanel>( Storyboard.Intro, Board );
    if( !TestEqual( TEXT( "The duplicate comes with the id of its original" ), Duplicate->GetId(), IntroId ) )
    {
        Storyboard.Destroy();
        return false;
    }

    FArrayProperty* PanelsProperty = FindFProperty<FArrayProperty>( UInteractiveStoryboardBoard::StaticClass(), TEXT( "Panels" ) );
    if( !TestNotNull( TEXT( "The Panels property exists" ), PanelsProperty ) )
    {
        Storyboard.Destroy();
        return false;
    }

    const bool bIsEdited = EditBoardProperty( *Board, TEXT( "Panels" ), EPropertyChangeType::Duplicate, [Board, PanelsProperty, Duplicate]()
        {
            PanelsProperty->ContainerPtrToValuePtr<TArray<TObjectPtr<UInteractiveStoryboardPanel>>>( Board )->Insert( Duplicate, 1 );
        } );
    TestTrue( TEXT( "Panels is edited" ), bIsEdited );

    TestEqual( TEXT( "The original keeps its id" ), Storyboard.Intro->GetId(), IntroId );
    TestNotEqual( TEXT( "The duplicate gets a new id" ), Duplicate->GetId(), IntroId );
    TestTrue( TEXT( "The duplicate gets a valid id" ), Duplicate->GetId().IsValid() );
    TestTrue( TEXT( "The links still lead to the original" ), Board->ResolveLink( BoardValue( TEXT( "Start" ) ) ) == PanelValue( Storyboard.Intro, TEXT( "Enter" ) ) );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardEditFixupRenameNodePositionsTest, "Odyssey.InteractiveStoryboard.Board.EditFixup.RenameBoardValueNodePositions", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardEditFixupRenameNodePositionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;
    Board->SetBoardValueNodePosition( TEXT( "Start" ), /* bIsInput */ true, FIntPoint( 10, 20 ) );
    Board->SetBoardValueNodePosition( TEXT( "Retry" ), /* bIsInput */ true, FIntPoint( 30, 40 ) );
    Board->SetBoardValueNodePosition( TEXT( "Win" ), /* bIsInput */ false, FIntPoint( 50, 60 ) );

    TestTrue( TEXT( "InputValues is edited" ), EditBoardProperty( *Board, TEXT( "InputValues" ), EPropertyChangeType::ValueSet, [Board]() { Board->SetInputValues( { TEXT( "Begin" ), TEXT( "Retry" ) } ); } ) );
    TestTrue( TEXT( "The node of a renamed input stays at its position" ), Board->GetBoardValueNodePosition( TEXT( "Begin" ), /* bIsInput */ true ) == TOptional<FIntPoint>( FIntPoint( 10, 20 ) ) );
    TestFalse( TEXT( "The old name of a renamed input has no position anymore" ), Board->GetBoardValueNodePosition( TEXT( "Start" ), /* bIsInput */ true ).IsSet() );
    TestTrue( TEXT( "The node of an unchanged input stays at its position" ), Board->GetBoardValueNodePosition( TEXT( "Retry" ), /* bIsInput */ true ) == TOptional<FIntPoint>( FIntPoint( 30, 40 ) ) );
    TestTrue( TEXT( "The rename of an input does not move the nodes of the outputs" ), Board->GetBoardValueNodePosition( TEXT( "Win" ), /* bIsInput */ false ) == TOptional<FIntPoint>( FIntPoint( 50, 60 ) ) );

    TestTrue( TEXT( "OutputValues is edited" ), EditBoardProperty( *Board, TEXT( "OutputValues" ), EPropertyChangeType::ValueSet, [Board]() { Board->SetOutputValues( { TEXT( "Victory" ), TEXT( "Lose" ) } ); } ) );
    TestTrue( TEXT( "The node of a renamed output stays at its position" ), Board->GetBoardValueNodePosition( TEXT( "Victory" ), /* bIsInput */ false ) == TOptional<FIntPoint>( FIntPoint( 50, 60 ) ) );
    TestFalse( TEXT( "The old name of a renamed output has no position anymore" ), Board->GetBoardValueNodePosition( TEXT( "Win" ), /* bIsInput */ false ).IsSet() );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardRemoveLinksToTest, "Odyssey.InteractiveStoryboard.Board.Links.RemoveLinksTo", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardRemoveLinksToTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;

    // Combat.Start is reached from the board input Retry, and from Intro.Next
    const FInteractiveStoryboardEndpoint CombatStart = PanelValue( Storyboard.Combat, TEXT( "Start" ) );
    TestEqual( TEXT( "The links of all the sources leading to the target are removed" ), Board->RemoveLinksTo( CombatStart ), 2 );
    TestEqual( TEXT( "The links leading to other targets are kept" ), Board->GetLinks().Num(), 5 );
    TestFalse( TEXT( "No link leads to the target anymore" ), Board->GetLinks().ContainsByPredicate( [&CombatStart]( const FInteractiveStoryboardLink& Link ) { return Link.Target == CombatStart; } ) );

    // Combat.Won is a source: it is the target of no link
    TestEqual( TEXT( "A source is not a target: nothing is removed" ), Board->RemoveLinksTo( PanelValue( Storyboard.Combat, TEXT( "Won" ) ) ), 0 );
    TestEqual( TEXT( "The links are kept when nothing is removed" ), Board->GetLinks().Num(), 5 );

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardCanLinkTest, "Odyssey.InteractiveStoryboard.Board.Links.CanLink", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardCanLinkTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) )
    {
        Storyboard.Destroy();
        return false;
    }

    const UInteractiveStoryboardBoard* Board = Storyboard.ChapterBoard;
    const FInteractiveStoryboardEndpoint EndEnter = PanelValue( Storyboard.End, TEXT( "Enter" ) );

    TestTrue( TEXT( "Board input -> panel input" ), Board->CanLink( BoardValue( TEXT( "Start" ) ), EndEnter ) );
    TestTrue( TEXT( "Panel output -> panel input" ), Board->CanLink( PanelValue( Storyboard.Intro, TEXT( "Next" ) ), EndEnter ) );
    TestTrue( TEXT( "Panel output -> board output" ), Board->CanLink( PanelValue( Storyboard.Intro, TEXT( "Next" ) ), BoardValue( TEXT( "Win" ) ) ) );

    /** An invalid link, and the reason it must be refused with. */
    struct FInvalidLink
    {
        const TCHAR* Description;
        FInteractiveStoryboardEndpoint Source;
        FInteractiveStoryboardEndpoint Target;
        const TCHAR* ExpectedReason;
    };

    const TArray<FInvalidLink> InvalidLinks {
        { TEXT( "Output value the panel does not have" ), PanelValue( Storyboard.Intro, TEXT( "Done" ) ), EndEnter, TEXT( "The value 'Done' of panel 'WBP_TestScene' is not an input value of the board, nor an output value of one of its panels" ) },
        { TEXT( "Panel input used as source" ), EndEnter, BoardValue( TEXT( "Win" ) ), TEXT( "The value 'Enter' of panel 'WBP_TestScene (2)' is not an input value of the board, nor an output value of one of its panels" ) },
        { TEXT( "Board output used as source" ), BoardValue( TEXT( "Win" ) ), EndEnter, TEXT( "The board value 'Win' is not an input value of the board, nor an output value of one of its panels" ) },
        { TEXT( "Board input used as target" ), PanelValue( Storyboard.Intro, TEXT( "Next" ) ), BoardValue( TEXT( "Start" ) ), TEXT( "The board value 'Start' is not an input value of one of the panels of the board, nor an output value of the board" ) },
        { TEXT( "Panel of another board used as target" ), PanelValue( Storyboard.Intro, TEXT( "Next" ) ), PanelValue( Storyboard.Fight, TEXT( "Enter" ) ), TEXT( "is not an input value of one of the panels of the board, nor an output value of the board" ) },
    };

    for( const FInvalidLink& InvalidLink : InvalidLinks )
    {
        FText Reason;
        TestFalse( FString::Printf( TEXT( "%s: the link is refused" ), InvalidLink.Description ), Board->CanLink( InvalidLink.Source, InvalidLink.Target, &Reason ) );
        TestTrue( FString::Printf( TEXT( "%s: the reason tells the invalid end: %s" ), InvalidLink.Description, *Reason.ToString() ), Reason.ToString().Contains( InvalidLink.ExpectedReason ) );
    }

    Storyboard.Destroy();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardOpensInBoardEditorTest, "Odyssey.InteractiveStoryboard.Board.AssetTypeActions.OpensInBoardEditor", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardOpensInBoardEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    UAssetEditorSubsystem* AssetEditorSubsystem = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
    if( !TestNotNull( TEXT( "The asset editor subsystem exists" ), AssetEditorSubsystem ) )
        return false;

    UInteractiveStoryboardBoard* Board = NewObject<UInteractiveStoryboardBoard>( CreateTestPackage( TEXT( "Board" ) ), TEXT( "TestBoard" ), RF_Public | RF_Standalone | RF_Transient );

    // Like a double click in the Content Browser
    TestTrue( TEXT( "The board opens in an editor" ), AssetEditorSubsystem->OpenEditorForAsset( Board ) );
    IAssetEditorInstance* AssetEditor = AssetEditorSubsystem->FindEditorForAsset( Board, /* bFocusIfOpen */ false );
    if( TestNotNull( TEXT( "The editor of the board is found" ), AssetEditor ) )
    {
        TestEqual( TEXT( "The board opens in the board editor, not in the generic property editor" ), AssetEditor->GetEditorName(), FName( TEXT( "InteractiveStoryboardBoardEditor" ) ) );
    }

    AssetEditorSubsystem->CloseAllEditorsForAsset( Board );
    Board->MarkAsGarbage();
    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardBoardScenePanelCreateSceneTest, "Odyssey.InteractiveStoryboard.Board.ScenePanel.CreateScene", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardBoardScenePanelCreateSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestStoryboard Storyboard;
    FTestGame Game;
    if( !TestTrue( TEXT( "The test storyboard is created" ), Storyboard.Create() ) || !TestTrue( TEXT( "The test game is created" ), Game.Create() ) )
    {
        Game.Destroy();
        Storyboard.Destroy();
        return false;
    }

    UWorld* World = Game.GameInstance->GetWorld();

    UInteractiveStoryboardScene* Scene = Storyboard.Intro->CreateScene( World, nullptr );
    if( TestNotNull( TEXT( "The panel creates its scene" ), Scene ) )
    {
        TestTrue( TEXT( "The scene is of the class of the panel" ), Scene->GetClass() == Storyboard.IntroScene->GeneratedClass );
        TestTrue( TEXT( "The scene belongs to the world of the context" ), Scene->GetWorld() == World );
        Scene->MarkAsGarbage();
    }

    AddExpectedMessagePlain( TEXT( "cannot create its scene" ), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 2 );

    UInteractiveStoryboardScenePanel* EmptyPanel = AddTestPanel<UInteractiveStoryboardScenePanel>( *Storyboard.ChapterBoard );
    TestNull( TEXT( "A panel without scene class creates nothing" ), EmptyPanel->CreateScene( World, nullptr ) );

    UInteractiveStoryboardScenePanel* AbstractPanel = AddTestPanel<UInteractiveStoryboardScenePanel>( *Storyboard.ChapterBoard );
    AbstractPanel->SetSceneClass( UInteractiveStoryboardScene::StaticClass() );
    TestNull( TEXT( "A panel with the abstract scene class creates nothing" ), AbstractPanel->CreateScene( World, nullptr ) );

    Game.Destroy();
    Storyboard.Destroy();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
