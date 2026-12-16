// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "DirectoryWatcherModule.h"
#include "Editor.h"
#include "Factories/Factory.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "IDirectoryWatcher.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PackageTools.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Tests/TestAssetSandbox.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardFactory.h"
#include "InteractiveStoryboardBoardTypes.h"
#include "InteractiveStoryboardScene.h"
#include "InteractiveStoryboardSceneFactory.h"
#include "InteractiveStoryboardTestUtils.h"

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

} // namespace Tests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
