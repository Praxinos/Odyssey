// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AssetToolsModule.h"
#include "DirectoryWatcherModule.h"
#include "EdGraph/EdGraphPin.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Factories/Factory.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "IDirectoryWatcher.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Logging/TokenizedMessage.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PackageTools.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Tests/TestAssetSandbox.h"
#include "UObject/Class.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardFactory.h"
#include "InteractiveStoryboardBoardTypes.h"
#include "InteractiveStoryboardEditorPlayBoardNodeTestUtils.h"
#include "InteractiveStoryboardEditorTestUtils.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneFactory.h"
#include "InteractiveStoryboardScenePanel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace Tests
{

/** Return the asset editor subsystem, or null if there is no editor. */
inline UAssetEditorSubsystem*
GetTestAssetEditorSubsystem()
{
    return GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
}

/**
 * Tell the asset registry of the files written and deleted in the
 * folders of the assets until now: it is told later, by the next
 * tick of the editor, without this.
 */
inline void
NotifyTestAssetFilesChanged()
{
    FModuleManager::LoadModuleChecked<FDirectoryWatcherModule>( TEXT( "DirectoryWatcher" ) ).Get()->Tick( 0.f );
}

/**
 * Delete the files left in a folder of the assets of the tests by a
 * test which was interrupted before it deleted its assets (crash,
 * editor killed, debugger stopped), so a test never depends on the
 * tests run before it: a name is free, and the folder has no other
 * asset than the ones of the test.
 *
 * Nothing is done without such files: the folder does not exist
 * after a test which ended.
 *
 * To call before the sandbox of the folder is created (see
 * FTestAssetSandbox), so the files are deleted before the engine
 * looks for assets in the folder the first time.
 *
 * @param FolderName    Name of the folder, in the folder of the automation tests of the project (Saved/Automation/Tmp).
 * @return              FolderName, to create the sandbox with.
 */
inline const TCHAR*
DeleteTestAssetFilesLeft( const TCHAR* FolderName )
{
    const FString FolderDir = FPaths::Combine( FPaths::AutomationTransientDir(), FolderName );
    if( IFileManager::Get().DirectoryExists( *FolderDir ) )
    {
        IFileManager::Get().DeleteDirectory( *FolderDir, /* RequireExists */ false, /* Tree */ true );

        // The folder may already be known by the asset registry, if another test created its sandbox before
        NotifyTestAssetFilesChanged();
    }

    return FolderName;
}

/** Return true if a link of a board goes from a source to a target; false without board. */
inline bool
HasTestLink( const UInteractiveStoryboardBoard* Board, const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target )
{
    return Board && Board->GetLinks().ContainsByPredicate( [ &Source, &Target ]( const FInteractiveStoryboardLink& Link ) { return Link.Source == Source && Link.Target == Target; } );
}

/**
 * Assets of a test, saved on disk.
 *
 * Unlike the boards, the scenes and the blueprints of the other
 * tests, which are transient objects, these ones are real assets:
 * they are modified by their editions, saved in files, and loaded
 * again from them.
 *
 * The assets are created in a folder of the automation tests of the
 * engine (see FTestAssetSandbox): /Automation/InteractiveStoryboardTests,
 * which is the folder Saved/Automation/Tmp/InteractiveStoryboardTests
 * of the project. This folder is only used by these tests: the files
 * left in it by an interrupted test are deleted when the fixture is
 * created, the folder is deleted, with everything left in it, when
 * the fixture is destroyed (by its sandbox, after the destructor of
 * the fixture), and it can be deleted by hand at any time.
 *
 * The name of an asset starts with a prefix chosen by the test,
 * followed by a unique suffix (see FTestAssetSandbox::UniqueName();
 * a test reads the name of an asset with GetName()).
 */
struct FTestAssets
{
    /** Close the editors of the assets, forget the transactions, and delete the assets and their files. */
    ~FTestAssets()
    {
        if( UAssetEditorSubsystem* AssetEditorSubsystem = GetTestAssetEditorSubsystem() )
        {
            for( const TWeakObjectPtr<UPackage>& Package : Packages )
            {
                if( UObject* Asset = Package.IsValid() ? Package->FindAssetInPackage() : nullptr )
                {
                    AssetEditorSubsystem->CloseAllEditorsForAsset( Asset );
                }
            }
        }

        // The transactions hold the edited objects: they must not keep the deleted assets
        ResetTransactions();

        // An asset just loaded from its file is still held by its loader, until the next garbage collection:
        // its file would not be deleted with the asset
        CollectGarbage( GARBAGE_COLLECTION_KEEPFLAGS );

        // The asset registry is told later of the files written by the test: once the assets are deleted,
        // it would warn about files written for deleted assets
        NotifyTestAssetFilesChanged();

        // The assets and their files are then deleted with the sandbox
    }

    /**
     * Delete the files left in the folder of the assets by an
     * interrupted test, create the folder, and forget the transactions
     * of the editor: the transactions made before the fixture cannot
     * be undone anymore.
     */
    FTestAssets()
        : Sandbox( DeleteTestAssetFilesLeft( TEXT( "InteractiveStoryboardTests" ) ) )
    {
        ResetTransactions();
    }

    FTestAssets( const FTestAssets& ) = delete;
    FTestAssets& operator=( const FTestAssets& ) = delete;

    /** Forget the transactions of the editor: the transactions of a test must not be undone by another test. */
    static void ResetTransactions()
    {
        if( GEditor )
        {
            GEditor->ResetTransaction( FText::FromString( TEXT( "Test of the interactive storyboard" ) ) );
        }
    }

    /**
     * Create an asset like the Content Browser does, with a factory,
     * not saved yet: with the same function of the engine, without
     * the edition of the name of the new asset.
     *
     * @param NamePrefix    Start of the name of the asset, followed by a unique suffix.
     * @param AssetClass    Class of the asset to create.
     * @param Factory       Factory of the Content Browser creating the asset.
     *
     * @return  The new asset, or null if it is not created.
     */
    UObject* CreateAssetWithFactory( const TCHAR* NamePrefix, UClass* AssetClass, UFactory* Factory )
    {
        IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>( TEXT( "AssetTools" ) ).Get();
        UObject* Asset = AssetTools.CreateAsset( FTestAssetSandbox::UniqueName( NamePrefix ), Sandbox.Folder(), AssetClass, Factory );
        if( Asset )
        {
            Packages.Add( Asset->GetPackage() );
        }

        return Asset;
    }

    /**
     * Create a board asset without panel with the factory of the
     * boards, not saved yet.
     *
     * @return  The new board, or null if it is not created.
     */
    UInteractiveStoryboardBoard* CreateBoard( const TCHAR* NamePrefix, const TArray<FName>& InputValues, const TArray<FName>& OutputValues )
    {
        UInteractiveStoryboardBoard* Board = Cast<UInteractiveStoryboardBoard>( CreateAssetWithFactory( NamePrefix, UInteractiveStoryboardBoard::StaticClass(), NewObject<UInteractiveStoryboardBoardFactory>() ) );
        if( Board )
        {
            Board->SetInputValues( InputValues );
            Board->SetOutputValues( OutputValues );
        }

        return Board;
    }

    /**
     * Create a scene blueprint asset with the factory of the scenes,
     * not compiled and not saved yet.
     *
     * @return  The new scene blueprint, or null if it is not created.
     */
    UWidgetBlueprint* CreateScene( const TCHAR* NamePrefix )
    {
        return Cast<UWidgetBlueprint>( CreateAssetWithFactory( NamePrefix, UWidgetBlueprint::StaticClass(), NewObject<UInteractiveStoryboardSceneFactory>() ) );
    }

    /**
     * Create a compiled scene blueprint asset with output values, not
     * saved yet.
     *
     * @return  The new scene blueprint, or null if it is not created.
     */
    UWidgetBlueprint* CreateSceneWithOutputs( const TCHAR* NamePrefix, const TArray<FName>& OutputValues )
    {
        UWidgetBlueprint* SceneBlueprint = CreateScene( NamePrefix );
        if( !SceneBlueprint )
            return nullptr;

        FKismetEditorUtilities::CompileBlueprint( SceneBlueprint );
        UInteractiveStoryboardScene* SceneDefaults = SceneBlueprint->GeneratedClass ? SceneBlueprint->GeneratedClass->GetDefaultObject<UInteractiveStoryboardScene>() : nullptr;
        if( !SceneDefaults || !SetSceneOutputValues( *SceneDefaults, OutputValues ) )
            return nullptr;

        // Compile again, so the instances get the new defaults (only the properties differing at compilation are copied)
        FKismetEditorUtilities::CompileBlueprint( SceneBlueprint );
        SceneBlueprint->MarkPackageDirty();

        return SceneBlueprint;
    }

    /**
     * Create the empty package of a new asset of the test, for the
     * assets created without factory. The asset must have the name of
     * its package, and be told to the asset registry.
     *
     * @param NamePrefix    Start of the name of the asset, followed by a unique suffix.
     */
    UPackage* CreateAssetPackage( const TCHAR* NamePrefix )
    {
        UPackage* Package = CreatePackage( *( Sandbox.Folder() / FTestAssetSandbox::UniqueName( NamePrefix ) ) );
        Packages.Add( Package );

        return Package;
    }

    /** Save the modified assets of the test, without any editor; return false if an asset is not saved. */
    bool Save() const
    {
        return Sandbox.SaveDirtyPackages();
    }

    /**
     * Unload assets, like when the editor is closed: their editors
     * are closed, and they are not in memory anymore. The assets must
     * be saved: a modified asset is not unloaded.
     *
     * An asset used by another asset must be unloaded with it.
     * The pointers to the assets, and to their objects, must not be
     * used after it: see Load().
     *
     * @return  False if an asset is still loaded.
     */
    bool Unload( const TArray<UObject*>& Assets )
    {
        UAssetEditorSubsystem* AssetEditorSubsystem = GetTestAssetEditorSubsystem();

        TArray<UPackage*> PackagesToUnload;
        TArray<FString> PackageNames;
        for( UObject* Asset : Assets )
        {
            if( !Asset )
                return false;

            if( AssetEditorSubsystem )
            {
                AssetEditorSubsystem->CloseAllEditorsForAsset( Asset );
            }
            PackagesToUnload.Add( Asset->GetPackage() );
            PackageNames.Add( Asset->GetPackage()->GetName() );
        }

        FText ErrorMessage;
        UPackageTools::UnloadPackages( PackagesToUnload, ErrorMessage );

        for( const FString& PackageName : PackageNames )
        {
            if( FindPackage( nullptr, *PackageName ) )
                return false;
        }

        return true;
    }

    /**
     * Load an asset from its file, by its path, after Unload().
     *
     * @param AssetPath     Path of the asset, asked to the asset before it is unloaded (see UObject::GetPathName()).
     *
     * @return  The asset loaded from its file, or null if it is not loaded.
     */
    template<typename AssetT>
    AssetT* Load( const FString& AssetPath )
    {
        AssetT* Asset = LoadObject<AssetT>( nullptr, *AssetPath );
        if( Asset )
        {
            Packages.AddUnique( Asset->GetPackage() );
        }

        return Asset;
    }

    /** Folder of the assets, deleted with everything left in it when the fixture is destroyed. */
    FTestAssetSandbox Sandbox;

    /** Packages of the created and loaded assets. */
    TArray<TWeakObjectPtr<UPackage>> Packages;
};

/** Return true if the package of an asset is modified since it is saved. */
inline bool
IsModified( const UObject* Asset )
{
    return Asset && Asset->GetPackage()->IsDirty();
}

/** Return what the asset registry knows of an asset saved in its file, without looking at the asset in memory. */
inline FAssetData
GetSavedAssetData( const UObject* Asset )
{
    return IAssetRegistry::GetChecked().GetAssetByObjectPath( FSoftObjectPath( Asset ), /* bIncludeOnlyOnDiskAssets */ true );
}

/**
 * Board asset playing a scene asset, saved on disk:
 *
 *   Board 'Board' (inputs: Start / outputs: End)
 *   - Start       -> Intro.Enter
 *   - Intro.Next  -> End
 *   - Intro.Skip  -> End
 *
 * Intro is a scene panel, playing the scene blueprint 'Scene' (output
 * values: Next, Skip). The board is valid, without validation errors
 * nor warnings.
 */
struct FTestSceneBoardAssets
{
    /** Create the scene and the board, and save them: their packages are not modified. Return false on failure. */
    bool Create()
    {
        Scene = Assets.CreateSceneWithOutputs( TEXT( "Scene" ), { TEXT( "Next" ), TEXT( "Skip" ) } );
        Board = Assets.CreateBoard( TEXT( "Board" ), { TEXT( "Start" ) }, { TEXT( "End" ) } );
        if( !Scene || !Board )
            return false;

        Intro = NewObject<UInteractiveStoryboardScenePanel>( Board, NAME_None, RF_Transactional );
        Intro->SetSceneClass( Scene->GeneratedClass.Get() );
        Board->AddPanel( Intro );
        Board->AddLink( BoardValue( TEXT( "Start" ) ), PanelValue( Intro, TEXT( "Enter" ) ) );
        Board->AddLink( PanelValue( Intro, TEXT( "Next" ) ), BoardValue( TEXT( "End" ) ) );
        Board->AddLink( PanelValue( Intro, TEXT( "Skip" ) ), BoardValue( TEXT( "End" ) ) );

        ScenePath = Scene->GetPathName();
        SceneClassPath = Scene->GeneratedClass->GetPathName();
        BoardPath = Board->GetPathName();

        return Assets.Save();
    }

    /**
     * Unload the board and the scene, then load the board alone from
     * its file, like after the editor is closed and opened again.
     *
     * Board and Intro are updated; Scene is null.
     *
     * @return  False if the assets are not unloaded, or if the board is not loaded.
     */
    bool LoadBoardAgain()
    {
        const TArray<UObject*> AssetsToUnload = { Board, Scene };
        Board = nullptr;
        Scene = nullptr;
        Intro = nullptr;
        if( !Assets.Unload( AssetsToUnload ) )
            return false;

        Board = Assets.Load<UInteractiveStoryboardBoard>( BoardPath );
        const TArray<UInteractiveStoryboardPanel*> Panels = Board ? Board->GetPanels() : TArray<UInteractiveStoryboardPanel*>();
        Intro = Panels.IsValidIndex( 0 ) ? Cast<UInteractiveStoryboardScenePanel>( Panels[0] ) : nullptr;

        // The scene is loaded with the board playing it: it is deleted with the other assets of the test
        Assets.Load<UWidgetBlueprint>( ScenePath );

        return Board != nullptr;
    }

    /** Assets of the test. */
    FTestAssets Assets;

    /** Path of the scene blueprint. */
    FString ScenePath;

    /** Path of the class generated by the scene blueprint, which is the class played by the panel. */
    FString SceneClassPath;

    /** Path of the board. */
    FString BoardPath;

    /** Scene blueprint played by the panel Intro; null before Create(), and after LoadBoardAgain(). */
    UWidgetBlueprint* Scene = nullptr;

    /** Board playing the scene; null before Create(), and if LoadBoardAgain() fails. */
    UInteractiveStoryboardBoard* Board = nullptr;

    /** Scene panel of the board, updated with it; null when Board is null or has no such panel. */
    UInteractiveStoryboardScenePanel* Intro = nullptr;
};

/**
 * Create a scene blueprint asset with the factory of the scenes,
 * compile it, save it, unload it, and load it again from its file,
 * like after the editor is closed and opened again.
 *
 * @return  The scene blueprint loaded from its file, or null if a step fails.
 */
inline UWidgetBlueprint*
CreateSceneLoadedAgain( FTestAssets& Assets )
{
    UWidgetBlueprint* Scene = Assets.CreateScene( TEXT( "Scene" ) );
    if( !Scene )
        return nullptr;

    FKismetEditorUtilities::CompileBlueprint( Scene );
    const FString ScenePath = Scene->GetPathName();
    if( !Assets.Save() || !Assets.Unload( { Scene } ) )
        return nullptr;

    return Assets.Load<UWidgetBlueprint>( ScenePath );
}

/**
 * Blueprint asset playing a board asset, saved on disk:
 *
 *   Board 'Board' (inputs: Start / outputs: Win, Lose), without panels
 *
 *   Blueprint 'Player' (see FPlayerBlueprint), whose Play Board node
 *   has the board chosen on its Board pin, and all its exec pins
 *   linked: Win, Lose and Interrupted
 *
 * The blueprint is compiled, without error.
 */
struct FTestPlayerAssets
{
    /** Create the board and the blueprint, and save them: their packages are not modified. Return false on failure. */
    bool Create()
    {
        Board = Assets.CreateBoard( TEXT( "Board" ), { TEXT( "Start" ) }, { TEXT( "Win" ), TEXT( "Lose" ) } );
        if( !Board )
            return false;

        UPackage* PlayerPackage = Assets.CreateAssetPackage( TEXT( "Player" ) );
        if( !Player.Create( Board, /* bConnectSubsystem */ true, PlayerPackage ) )
            return false;

        FAssetRegistryModule::AssetCreated( Player.Blueprint );
        PlayerPackage->MarkPackageDirty();
        Player.LinkBoardPins();
        if( !Player.Compile() )
            return false;

        BoardPath = Board->GetPathName();
        PlayerPath = Player.Blueprint->GetPathName();

        return Assets.Save();
    }

    /**
     * Unload the blueprint alone, like when its editor is closed and
     * nothing else uses it: the board stays in memory.
     *
     * The blueprint and its nodes are null after it: see LoadPlayer().
     *
     * @return  False if the blueprint is still loaded.
     */
    bool UnloadPlayer()
    {
        UBlueprint* Blueprint = Player.Blueprint;
        Player = FPlayerBlueprint();

        return Assets.Unload( { Blueprint } );
    }

    /**
     * Unload the blueprint and the board, like when the editor is
     * closed.
     *
     * The board, the blueprint and its nodes are null after it: see
     * LoadPlayer().
     *
     * @return  False if an asset is still loaded.
     */
    bool UnloadAll()
    {
        const TArray<UObject*> AssetsToUnload = { Player.Blueprint, Board };
        Player = FPlayerBlueprint();
        Board = nullptr;

        return Assets.Unload( AssetsToUnload );
    }

    /**
     * Load the blueprint from its file, by its path, after
     * UnloadPlayer() or UnloadAll(): the board is loaded with it if
     * needed.
     *
     * @return  False if the blueprint is not loaded, or if its Play Board node is not found.
     */
    bool LoadPlayer()
    {
        const bool bIsNodeFound = Player.Find( Assets.Load<UBlueprint>( PlayerPath ) );
        Board = FindObject<UInteractiveStoryboardBoard>( nullptr, *BoardPath );
        if( Board )
        {
            Assets.Packages.AddUnique( Board->GetPackage() );
        }

        return bIsNodeFound;
    }

    /**
     * Change the output values of the board in its file, while the
     * blueprint is not loaded: the blueprint is unloaded, the board
     * is changed and saved, and the blueprint is loaded again.
     *
     * @return  False if a step fails.
     */
    bool ChangeBoardOutputValuesWithoutPlayer( const TArray<FName>& OutputValues )
    {
        if( !UnloadPlayer() )
            return false;

        Board->SetOutputValues( OutputValues );
        Board->MarkPackageDirty();
        if( !Assets.Save() )
            return false;

        return LoadPlayer();
    }

    /** Return true if an exec output pin of the Play Board node exists, is not orphaned, and has one link. */
    bool IsLinkedBoardPin( const UEdGraphPin* Pin ) const
    {
        return Pin && !Pin->bOrphanedPin && Pin->LinkedTo.Num() == 1;
    }

    /** Assets of the test. */
    FTestAssets Assets;

    /** Path of the board. */
    FString BoardPath;

    /** Path of the blueprint. */
    FString PlayerPath;

    /** Board played by the blueprint; null before Create(), and after UnloadAll() until LoadPlayer() finds it in memory. */
    UInteractiveStoryboardBoard* Board = nullptr;

    /** Blueprint playing the board, with its nodes; empty before Create(), and after UnloadPlayer() or UnloadAll() until LoadPlayer(). */
    FPlayerBlueprint Player;
};

/** Compilation of a blueprint, with its messages. */
struct FBlueprintCompilation
{
    /** Compile a blueprint like its editor does. */
    explicit FBlueprintCompilation( UBlueprint& Blueprint )
    {
        FCompilerResultsLog Results;
        FKismetEditorUtilities::CompileBlueprint( &Blueprint, EBlueprintCompileOptions::None, &Results );

        ErrorCount = Results.NumErrors;
        WarningCount = Results.NumWarnings;
        for( const TSharedRef<FTokenizedMessage>& Message : Results.Messages )
        {
            Messages += Message->ToText().ToString() + TEXT( "\n" );
        }
    }

    /** Number of errors of the compilation. */
    int32 ErrorCount { 0 };

    /** Number of warnings of the compilation. */
    int32 WarningCount { 0 };

    /** Messages of the compilation (errors, warnings and notes), one per line, for the messages of the test. */
    FString Messages;
};

/** Validation of an asset by the validator subsystem of the editor, with its issues. */
struct FAssetValidation
{
    /**
     * Validate an asset like the Validate Asset command of the
     * Content Browser does: the asset validates itself (see
     * UObject::IsDataValid()), then the validators of the editor
     * validate it.
     *
     * The subsystem is in a plugin of the engine (Data Validation),
     * which this plugin does not depend on: its function is called
     * by its name. bIsValidated stays false if it is not found.
     */
    explicit FAssetValidation( const FAssetData& AssetData )
    {
        // The subsystem of the editor is the only object of its class, besides the default object of the class
        UClass* SubsystemClass = FindObject<UClass>( nullptr, TEXT( "/Script/DataValidation.EditorValidatorSubsystem" ) );
        TArray<UObject*> Subsystems;
        if( SubsystemClass )
        {
            GetObjectsOfClass( SubsystemClass, Subsystems, /* bIncludeDerivedClasses */ true, RF_ClassDefaultObject );
        }
        UObject* Subsystem = Subsystems.Num() == 1 ? Subsystems[0] : nullptr;
        UFunction* Function = Subsystem ? Subsystem->FindFunction( TEXT( "IsAssetValid" ) ) : nullptr;
        const FStructProperty* AssetDataProperty = Function ? FindFProperty<FStructProperty>( Function, TEXT( "AssetData" ) ) : nullptr;
        const FArrayProperty* ErrorsProperty = Function ? FindFProperty<FArrayProperty>( Function, TEXT( "ValidationErrors" ) ) : nullptr;
        const FArrayProperty* WarningsProperty = Function ? FindFProperty<FArrayProperty>( Function, TEXT( "ValidationWarnings" ) ) : nullptr;
        const FEnumProperty* ResultProperty = Function ? CastField<FEnumProperty>( Function->GetReturnProperty() ) : nullptr;
        if( !AssetDataProperty || !ErrorsProperty || !WarningsProperty || !ResultProperty )
            return;

        // IsAssetValid( AssetData, ValidationErrors, ValidationWarnings, InValidationUsecase ), whose use case stays None
        TArray<uint8> Parameters;
        Parameters.SetNumZeroed( Function->ParmsSize );
        Function->InitializeStruct( Parameters.GetData() );
        *AssetDataProperty->ContainerPtrToValuePtr<FAssetData>( Parameters.GetData() ) = AssetData;

        Subsystem->ProcessEvent( Function, Parameters.GetData() );

        Result = *ResultProperty->ContainerPtrToValuePtr<EDataValidationResult>( Parameters.GetData() );
        for( const FText& Error : *ErrorsProperty->ContainerPtrToValuePtr<TArray<FText>>( Parameters.GetData() ) )
        {
            Errors.Add( Error.ToString() );
        }
        for( const FText& Warning : *WarningsProperty->ContainerPtrToValuePtr<TArray<FText>>( Parameters.GetData() ) )
        {
            Warnings.Add( Warning.ToString() );
        }
        bIsValidated = true;

        Function->DestroyStruct( Parameters.GetData() );
    }

    /** Return the errors and the warnings, for the messages of the test. */
    FString GetMessages() const
    {
        return FString::Join( Errors, TEXT( "\n" ) ) + TEXT( "\n" ) + FString::Join( Warnings, TEXT( "\n" ) );
    }

    /** True if the validator subsystem is found and validated the asset; the other members mean nothing otherwise. */
    bool bIsValidated { false };

    /** Result of the validation; only meaningful if bIsValidated is true. */
    EDataValidationResult Result { EDataValidationResult::NotValidated };

    /** Errors of the validation. */
    TArray<FString> Errors;

    /** Warnings of the validation. */
    TArray<FString> Warnings;
};

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
