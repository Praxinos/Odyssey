// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the boards saved on disk: the boards created by their
// factory, the scenes played by their panels, and their validation
// by the editor.
//
// Unlike the Core tests of this module, these tests create real
// assets, in a folder of their own (see FTestAssets), save them and
// load them again: they are in the Assets folder, and their names
// start with Assets.

#include "AssetRegistry/AssetData.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "UObject/Class.h"
#include "UObject/TopLevelAssetPath.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardFactory.h"
#include "InteractiveStoryboardScene.h"
#include "Tests/InteractiveStoryboardEditorAssetTestUtils.h"
#include "Tests/InteractiveStoryboardEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardFactoryCreatesModifiedBoardAssetTest, "Odyssey.InteractiveStoryboard.Assets.BoardFactoryCreatesModifiedBoardAsset", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardFactoryCreatesModifiedBoardAssetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;

    UObject* Asset = Assets.CreateAssetWithFactory( TEXT( "Board" ), UInteractiveStoryboardBoard::StaticClass(), NewObject<UInteractiveStoryboardBoardFactory>() );

    if( TestNotNull( TEXT( "The Content Browser creates a board with the factory of the boards" ), Cast<UInteractiveStoryboardBoard>( Asset ) ) )
    {
        TestTrue( TEXT( "The new board is an asset" ), Asset->IsAsset() );
        TestTrue( TEXT( "The new board is in the folder it is created in" ), Asset->GetPackage()->GetName().StartsWith( TEXT( "/Automation/InteractiveStoryboardTests/Board_" ) ) );
        TestTrue( TEXT( "The new board is to save: its package is modified" ), IsModified( Asset ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsSavedBoardIsKnownByAssetRegistryTest, "Odyssey.InteractiveStoryboard.Assets.SavedBoardIsKnownByAssetRegistry", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsSavedBoardIsKnownByAssetRegistryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;
    const UInteractiveStoryboardBoard* Board = Assets.CreateBoard( TEXT( "Board" ), { TEXT( "Start" ) }, { TEXT( "End" ) } );
    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        TestTrue( TEXT( "The board is saved" ), Assets.Save() );

        const FAssetData AssetData = GetSavedAssetData( Board );

        TestTrue( TEXT( "The asset registry knows the saved board" ), AssetData.IsValid() );
        TestTrue( TEXT( "The asset registry knows the saved board as a board" ), AssetData.AssetClassPath == FTopLevelAssetPath( TEXT( "/Script/InteractiveStoryboard" ), TEXT( "InteractiveStoryboardBoard" ) ) );
        TestEqual( TEXT( "The asset registry knows the folder of the saved board" ), AssetData.PackagePath, FName( TEXT( "/Automation/InteractiveStoryboardTests" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardCreatedByFactoryIsLoadedAgainTest, "Odyssey.InteractiveStoryboard.Assets.BoardCreatedByFactoryIsLoadedAgain", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardCreatedByFactoryIsLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;
    UInteractiveStoryboardBoard* Board = Assets.CreateBoard( TEXT( "Board" ), { TEXT( "Start" ), TEXT( "Retry" ) }, { TEXT( "End" ) } );
    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        const FString BoardPath = Board->GetPathName();
        TestTrue( TEXT( "The board is saved" ), Assets.Save() );
        TestFalse( TEXT( "The saved board is not modified anymore" ), IsModified( Board ) );
        TestTrue( TEXT( "The board is unloaded" ), Assets.Unload( { Board } ) );

        const UInteractiveStoryboardBoard* LoadedBoard = Assets.Load<UInteractiveStoryboardBoard>( BoardPath );

        if( TestNotNull( TEXT( "The board is loaded again from its file" ), LoadedBoard ) )
        {
            TestTrue( TEXT( "The board loaded from its file has its input values" ), LoadedBoard->GetInputValues() == TArray<FName> { TEXT( "Start" ), TEXT( "Retry" ) } );
            TestTrue( TEXT( "The board loaded from its file has its output values" ), LoadedBoard->GetOutputValues() == TArray<FName> { TEXT( "End" ) } );
            TestFalse( TEXT( "The board loaded from its file is not modified" ), IsModified( LoadedBoard ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsScenePanelOfLoadedBoardKeepsSceneClassTest, "Odyssey.InteractiveStoryboard.Assets.ScenePanelOfLoadedBoardKeepsSceneClass", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsScenePanelOfLoadedBoardKeepsSceneClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestSceneBoardAssets Storyboard;
    if( TestTrue( TEXT( "The board and its scene are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The board is unloaded with its scene, and loaded again from its file" ), Storyboard.LoadBoardAgain() );

        if( TestNotNull( TEXT( "The board loaded from its file has its scene panel" ), Storyboard.Intro ) )
        {
            // The name of an asset of the tests ends with a unique suffix: its path cannot be written here, and was asked to the scene before it was unloaded
            const UClass* SceneClass = Storyboard.Intro->GetSceneClass();
            TestTrue( TEXT( "The scene panel loaded from its file plays a scene class" ), SceneClass && SceneClass->IsChildOf( UInteractiveStoryboardScene::StaticClass() ) );
            TestEqual( TEXT( "The scene panel loaded from its file plays the class of its scene blueprint" ), SceneClass ? SceneClass->GetPathName() : FString(), Storyboard.SceneClassPath );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsScenePanelOfLoadedBoardHasOutputValuesOfItsSceneTest, "Odyssey.InteractiveStoryboard.Assets.ScenePanelOfLoadedBoardHasOutputValuesOfItsScene", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsScenePanelOfLoadedBoardHasOutputValuesOfItsSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestSceneBoardAssets Storyboard;
    if( TestTrue( TEXT( "The board and its scene are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The board is unloaded with its scene, and loaded again from its file" ), Storyboard.LoadBoardAgain() );

        if( TestNotNull( TEXT( "The board loaded from its file has its scene panel" ), Storyboard.Intro ) )
        {
            TestTrue( TEXT( "The output values of the scene panel loaded from its file are the output values of its scene" ), Storyboard.Intro->GetOutputValues() == TArray<FName> { TEXT( "Next" ), TEXT( "Skip" ) } );
            TestTrue( TEXT( "The scene panel loaded from its file has the input value of the scene panels" ), Storyboard.Intro->GetInputValues() == TArray<FName> { TEXT( "Enter" ) } );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsLinksOfScenePanelAreLoadedAgainTest, "Odyssey.InteractiveStoryboard.Assets.LinksOfScenePanelAreLoadedAgain", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsLinksOfScenePanelAreLoadedAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard;
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestSceneBoardAssets Storyboard;
    if( TestTrue( TEXT( "The board and its scene are created and saved" ), Storyboard.Create() ) )
    {
        TestTrue( TEXT( "The board is unloaded with its scene, and loaded again from its file" ), Storyboard.LoadBoardAgain() );

        if( TestNotNull( TEXT( "The board loaded from its file has its scene panel" ), Storyboard.Intro ) )
        {
            const UInteractiveStoryboardBoard* Board = Storyboard.Board;

            TestEqual( TEXT( "The board loaded from its file has its three links" ), Board->GetLinks().Num(), 3 );
            TestTrue( TEXT( "The link entering the scene panel is loaded" ), HasTestLink( Board, BoardValue( TEXT( "Start" ) ), PanelValue( Storyboard.Intro, TEXT( "Enter" ) ) ) );
            TestTrue( TEXT( "The link from the first output value of the scene is loaded" ), HasTestLink( Board, PanelValue( Storyboard.Intro, TEXT( "Next" ) ), BoardValue( TEXT( "End" ) ) ) );
            TestTrue( TEXT( "The link from the second output value of the scene is loaded" ), HasTestLink( Board, PanelValue( Storyboard.Intro, TEXT( "Skip" ) ), BoardValue( TEXT( "End" ) ) ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsValidBoardIsValidForValidatorSubsystemTest, "Odyssey.InteractiveStoryboard.Assets.ValidBoardIsValidForValidatorSubsystem", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsValidBoardIsValidForValidatorSubsystemTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestSceneBoardAssets Storyboard;
    if( TestTrue( TEXT( "The board and its scene are created and saved" ), Storyboard.Create() ) )
    {
        const FAssetData AssetData = GetSavedAssetData( Storyboard.Board );
        TestTrue( TEXT( "The asset registry knows the saved board" ), AssetData.IsValid() );

        const FAssetValidation Validation( AssetData );

        if( TestTrue( TEXT( "The validator subsystem of the editor validates the board" ), Validation.bIsValidated ) )
        {
            TestEqual( FString::Printf( TEXT( "The valid board asset is valid for the editor: %s" ), *Validation.GetMessages() ), Validation.Result, EDataValidationResult::Valid );
            TestEqual( FString::Printf( TEXT( "The valid board asset has no error: %s" ), *Validation.GetMessages() ), Validation.Errors.Num(), 0 );
            TestEqual( FString::Printf( TEXT( "The valid board asset has no warning: %s" ), *Validation.GetMessages() ), Validation.Warnings.Num(), 0 );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FInteractiveStoryboardAssetsBoardWithDuplicatedValueIsInvalidForValidatorSubsystemTest, "Odyssey.InteractiveStoryboard.Assets.BoardWithDuplicatedValueIsInvalidForValidatorSubsystem", Odyssey::InteractiveStoryboard::Tests::TestFlags )

bool
FInteractiveStoryboardAssetsBoardWithDuplicatedValueIsInvalidForValidatorSubsystemTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::InteractiveStoryboard::Tests;

    FTestAssets Assets;
    const UInteractiveStoryboardBoard* Board = Assets.CreateBoard( TEXT( "Board" ), { TEXT( "Start" ) }, { TEXT( "End" ), TEXT( "End" ) } );
    if( TestNotNull( TEXT( "The board is created" ), Board ) )
    {
        TestTrue( TEXT( "The board is saved" ), Assets.Save() );
        const FAssetData AssetData = GetSavedAssetData( Board );
        TestTrue( TEXT( "The asset registry knows the saved board" ), AssetData.IsValid() );

        const FAssetValidation Validation( AssetData );

        if( TestTrue( TEXT( "The validator subsystem of the editor validates the board" ), Validation.bIsValidated ) )
        {
            TestEqual( FString::Printf( TEXT( "The board asset with a duplicated value is invalid for the editor: %s" ), *Validation.GetMessages() ), Validation.Result, EDataValidationResult::Invalid );
            TestEqual( FString::Printf( TEXT( "The board asset with a duplicated value has one error: %s" ), *Validation.GetMessages() ), Validation.Errors.Num(), 1 );
            TestTrue( FString::Printf( TEXT( "The error of the editor is the error of the board: %s" ), *Validation.GetMessages() ), Validation.Errors.Num() == 1 && Validation.Errors[0].Contains( TEXT( "The output value 'End' of the board is duplicated" ) ) );
        }
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
