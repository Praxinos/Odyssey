// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "DirectoryWatcherModule.h"
#include "Editor.h"
#include "FileHelpers.h"
#include "Framework/Commands/InputBindingManager.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "HAL/FileManager.h"
#include "IDirectoryWatcher.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ObjectTools.h"
#include "PackageTools.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Subsystems/EditorAssetSubsystem.h"
#include "Tests/TestAssetSandbox.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/Package.h"

#include "InteractiveStoryboardBoard.h"
#include "InteractiveStoryboardBoardEditorOperations.h"
#include "InteractiveStoryboardBoardEditorTestUtils.h"
#include "InteractiveStoryboardBoardEditorToolkit.h"
#include "InteractiveStoryboardBoardPanel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace InteractiveStoryboard
{
namespace BoardEditorTests
{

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

/**
 * Board assets of a test, saved on disk.
 *
 * Unlike the boards of FTestBoards, which are transient objects,
 * these boards are real assets: they are modified by their editions,
 * saved in files, and loaded again from them.
 *
 * The assets are created in a folder of the automation tests of the
 * engine (see FTestAssetSandbox): /Automation/InteractiveStoryboardBoardEditorTests,
 * which is the folder Saved/Automation/Tmp/InteractiveStoryboardBoardEditorTests
 * of the project. This folder is only used by these tests: the files
 * left in it by an interrupted test are deleted when the fixture is
 * created, the folder is deleted, with everything left in it, when
 * the fixture is destroyed (by its sandbox, after the destructor of
 * the fixture), and it can be deleted by hand at any time.
 *
 * The boards are the boards of FTestBoards (see FillTestBoards()):
 *
 *   Board 'Root' (inputs: Start / outputs: End)
 *   - Start     -> A.In
 *   - A.OutA    -> B.In
 *   - A.OutB    -> End
 *   - B.OutA    -> End
 *   (B.OutB has no link)
 *
 *   Board 'Sub' (inputs: In / outputs: OutA, OutB), without panels
 *
 * A and B are board panels playing Sub. The names of the assets start
 * with Root and Sub, followed by a unique suffix (see
 * FTestAssetSandbox::UniqueName(); a test reads the name of an asset
 * with GetName()), or are names chosen by the test (see CreateNamed()).
 */
struct FTestBoardAssets
{
    /** Close the editors of the boards, forget the transactions, and delete the assets and their files. */
    ~FTestBoardAssets()
    {
        if( UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem() )
        {
            for( const TWeakObjectPtr<UPackage>& Package : Packages )
            {
                if( UObject* Asset = Package.IsValid() ? Package->FindAssetInPackage() : nullptr )
                {
                    AssetEditorSubsystem->CloseAllEditorsForAsset( Asset );
                }
            }
        }

        // The transactions hold the boards: they must not keep the deleted assets
        ResetTestTransactions();

        // A board just loaded from its file is still held by its loader, until the next garbage collection:
        // its file would not be deleted with the asset (see LoadRoot())
        CollectGarbage( GARBAGE_COLLECTION_KEEPFLAGS );

        // Once the assets are deleted, the asset registry would warn about files written for deleted assets
        NotifyWrittenFiles();

        // The assets and their files are then deleted with the sandbox
    }

    /**
     * Delete the files left in the folder of the assets by an
     * interrupted test, create the folder, and forget the transactions
     * of the editor: the transactions made before the fixture cannot
     * be undone anymore.
     */
    FTestBoardAssets()
        : Sandbox( DeleteTestAssetFilesLeft( TEXT( "InteractiveStoryboardBoardEditorTests" ) ) )
    {
        ResetTestTransactions();
    }

    FTestBoardAssets( const FTestBoardAssets& ) = delete;
    FTestBoardAssets& operator=( const FTestBoardAssets& ) = delete;

    /**
     * Create an empty board asset, not saved yet.
     *
     * @param NamePrefix    Start of the name of the asset, followed by a unique suffix.
     */
    UInteractiveStoryboardBoard* CreateBoard( const TCHAR* NamePrefix )
    {
        return CreateBoardNamed( *FTestAssetSandbox::UniqueName( NamePrefix ) );
    }

    /**
     * Create an empty board asset with a name, not saved yet.
     *
     * The folder of the assets is deleted after each test, and the
     * files left by an interrupted test are deleted before each test:
     * a name is free again for the next test.
     *
     * @param AssetName     Name of the asset, not used by another asset of the test.
     */
    UInteractiveStoryboardBoard* CreateBoardNamed( const TCHAR* AssetName )
    {
        UPackage* Package = CreatePackage( *( Sandbox.Folder() / AssetName ) );
        UInteractiveStoryboardBoard* Board = NewObject<UInteractiveStoryboardBoard>( Package, AssetName, RF_Public | RF_Standalone | RF_Transactional );
        FAssetRegistryModule::AssetCreated( Board );
        Package->MarkPackageDirty();
        Packages.Add( Package );

        return Board;
    }

    /** Create the boards Root and Sub, and save them: their packages are not modified. */
    void Create()
    {
        CreateNamed( *FTestAssetSandbox::UniqueName( TEXT( "Root" ) ), *FTestAssetSandbox::UniqueName( TEXT( "Sub" ) ) );
    }

    /**
     * Create the boards Root and Sub with the names of their assets,
     * and save them: their packages are not modified.
     *
     * @param RootName  Name of the asset of the board Root.
     * @param SubName   Name of the asset of the board Sub.
     */
    void CreateNamed( const TCHAR* RootName, const TCHAR* SubName )
    {
        Sub = CreateBoardNamed( SubName );
        Root = CreateBoardNamed( RootName );
        FillTestBoards( *Root, *Sub, RF_Transactional, A, B );

        Save();
    }

    /** Save the modified assets of the test, without any editor; return false if an asset is not saved. */
    bool Save() const
    {
        return Sandbox.SaveDirtyPackages();
    }

    /**
     * Load a board again from its file, like after the editor is
     * closed and opened again: the editors of the board are closed,
     * and the board and its panels are new objects.
     *
     * Root, Sub, A and B are updated when the reloaded board is Root or
     * Sub; they are left as they are if the board is not loaded again.
     *
     * @param Board     Board asset of the test to load again, saved in its file.
     * @return          The board loaded from its file, or null if it is not loaded.
     */
    UInteractiveStoryboardBoard* Reload( UInteractiveStoryboardBoard* Board )
    {
        if( !Board )
            return nullptr;

        if( UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem() )
        {
            AssetEditorSubsystem->CloseAllEditorsForAsset( Board );
        }

        return ReloadWithOpenEditors( Board );
    }

    /**
     * Load a board again from its file while its editors are opened,
     * like the Reload command of the Content Browser does: with the
     * same function of the engine, without its dialog. The board and
     * its panels are new objects; the editor of Unreal decides what
     * the opened editors become.
     *
     * Root, Sub, A and B are updated when the reloaded board is Root or
     * Sub; they are left as they are if the board is not loaded again.
     *
     * @param Board     Board asset of the test to load again, saved in its file.
     * @return          The board loaded from its file, or null if it is not loaded.
     */
    UInteractiveStoryboardBoard* ReloadWithOpenEditors( UInteractiveStoryboardBoard* Board )
    {
        if( !Board )
            return nullptr;

        const bool bIsRoot = Board == Root;
        const bool bIsSub = Board == Sub;
        const FString BoardPath = Board->GetPathName();
        UPackage* Package = Board->GetPackage();

        FText ErrorMessage;
        if( !UPackageTools::ReloadPackages( { Package }, ErrorMessage, EReloadPackagesInteractionMode::AssumePositive ) )
            return nullptr;

        UInteractiveStoryboardBoard* ReloadedBoard = LoadObject<UInteractiveStoryboardBoard>( nullptr, *BoardPath );
        if( ReloadedBoard )
        {
            Packages.AddUnique( ReloadedBoard->GetPackage() );
        }

        if( bIsSub )
        {
            Sub = ReloadedBoard;
        }
        if( bIsRoot )
        {
            Root = ReloadedBoard;
            UpdatePanels();
        }

        return ReloadedBoard;
    }

    /**
     * Unload the boards Root and Sub, like when the editor is closed:
     * the editors of the boards are closed, and the boards are not in
     * memory anymore. The boards must be saved: a modified board is
     * not unloaded.
     *
     * Root, Sub, A and B are null after it: see LoadRoot().
     *
     * @return  False if a board is still loaded.
     */
    bool Unload()
    {
        if( !Root || !Sub )
            return false;

        if( UAssetEditorSubsystem* AssetEditorSubsystem = GetAssetEditorSubsystem() )
        {
            AssetEditorSubsystem->CloseAllEditorsForAsset( Root );
            AssetEditorSubsystem->CloseAllEditorsForAsset( Sub );
        }

        RootPath = Root->GetPathName();
        SubPath = Sub->GetPathName();
        const FString RootPackageName = Root->GetPackage()->GetName();
        const FString SubPackageName = Sub->GetPackage()->GetName();
        const TArray<UPackage*> PackagesToUnload = { Root->GetPackage(), Sub->GetPackage() };

        Root = nullptr;
        Sub = nullptr;
        A = nullptr;
        B = nullptr;

        FText ErrorMessage;
        UPackageTools::UnloadPackages( PackagesToUnload, ErrorMessage );

        return !FindPackage( nullptr, *RootPackageName ) && !FindPackage( nullptr, *SubPackageName );
    }

    /** Return true if the board Sub, unloaded by Unload(), is in memory. */
    bool IsSubLoaded() const
    {
        return FindObject<UInteractiveStoryboardBoard>( nullptr, *SubPath ) != nullptr;
    }

    /**
     * Load the board Root alone from its file, by its path, after
     * Unload(): the board Sub is not asked for.
     *
     * Root, A and B are updated; Sub is the board Sub if it is in
     * memory after the load of Root, or null.
     *
     * @return  The board loaded from its file, or null if it is not loaded.
     */
    UInteractiveStoryboardBoard* LoadRoot()
    {
        Root = LoadObject<UInteractiveStoryboardBoard>( nullptr, *RootPath );
        Sub = FindObject<UInteractiveStoryboardBoard>( nullptr, *SubPath );
        UpdatePanels();

        if( Root )
        {
            Packages.AddUnique( Root->GetPackage() );
        }
        if( Sub )
        {
            Packages.AddUnique( Sub->GetPackage() );
        }

        return Root;
    }

    /**
     * Copy the root board in a new asset of the folder of the test,
     * not saved, like the Duplicate command of the Content Browser
     * does: with the same function of the engine, without its dialog.
     *
     * The board Sub is not copied. The copy is deleted with the other
     * assets of the test.
     *
     * @return  The copy of the root board, or null if it is not copied.
     */
    UInteractiveStoryboardBoard* DuplicateRoot()
    {
        UEditorAssetSubsystem* EditorAssetSubsystem = GEditor ? GEditor->GetEditorSubsystem<UEditorAssetSubsystem>() : nullptr;
        if( !EditorAssetSubsystem || !Root )
            return nullptr;

        const FString CopyPath = Sandbox.Folder() / FTestAssetSandbox::UniqueName( TEXT( "Copy" ) );
        UInteractiveStoryboardBoard* Copy = Cast<UInteractiveStoryboardBoard>( EditorAssetSubsystem->DuplicateAsset( Root->GetPathName(), CopyPath ) );
        if( Copy )
        {
            Packages.AddUnique( Copy->GetPackage() );
        }

        return Copy;
    }

    /**
     * Rename the asset of a board, in the folder of the assets of the
     * test, like the Rename command of the Content Browser does: with
     * the same function of the engine, without its dialogs.
     *
     * The engine saves the renamed board, and the loaded boards
     * playing it, during the rename.
     *
     * @param Board     Board asset of the test to rename.
     * @param NewName   New name of the asset, not used by another asset of the test.
     * @return          False if the asset is not renamed.
     */
    bool Rename( UInteractiveStoryboardBoard* Board, const TCHAR* NewName )
    {
        UEditorAssetSubsystem* EditorAssetSubsystem = GEditor ? GEditor->GetEditorSubsystem<UEditorAssetSubsystem>() : nullptr;
        if( !EditorAssetSubsystem || !Board )
            return false;

        // The renamed board leaves its package: the asset registry would warn about a file written for a deleted asset
        NotifyWrittenFiles();

        const bool bIsRenamed = EditorAssetSubsystem->RenameLoadedAsset( Board, Sandbox.Folder() / NewName );

        // The renamed board is in a new package
        Packages.AddUnique( Board->GetPackage() );

        return bIsRenamed;
    }

    /**
     * Delete the asset of a board, like the Force Delete command of
     * the Content Browser does: with the same function of the
     * engine, without its dialog. The panels playing the board then
     * play no board.
     *
     * Root, A and B are null after the root board is deleted, Sub is
     * null after the board Sub is deleted.
     *
     * @param Board     Board asset of the test to delete.
     * @return          False if the asset is not deleted.
     */
    bool Delete( UInteractiveStoryboardBoard* Board )
    {
        if( !Board )
            return false;

        // The asset registry would warn about a file written for a deleted asset
        NotifyWrittenFiles();

        const bool bIsRoot = Board == Root;
        const bool bIsSub = Board == Sub;
        if( ObjectTools::ForceDeleteObjects( { Board }, /* ShowConfirmation */ false ) != 1 )
            return false;

        if( bIsSub )
        {
            Sub = nullptr;
        }
        if( bIsRoot )
        {
            Root = nullptr;
            A = nullptr;
            B = nullptr;
        }

        return true;
    }

    /** Tell the asset registry of the files written by the test until now (see NotifyTestAssetFilesChanged()). */
    void NotifyWrittenFiles() const
    {
        NotifyTestAssetFilesChanged();
    }

    /** Return true if a link of the root board goes from a source to a target; false without root board. */
    bool HasLink( const FInteractiveStoryboardEndpoint& Source, const FInteractiveStoryboardEndpoint& Target ) const
    {
        return HasTestLink( Root, Source, Target );
    }

    /** Set A and B to the first and the second panel of the root board, or to null without such board panels. */
    void UpdatePanels()
    {
        const TArray<UInteractiveStoryboardPanel*> Panels = Root ? Root->GetPanels() : TArray<UInteractiveStoryboardPanel*>();
        A = Panels.IsValidIndex( 0 ) ? Cast<UInteractiveStoryboardBoardPanel>( Panels[0] ) : nullptr;
        B = Panels.IsValidIndex( 1 ) ? Cast<UInteractiveStoryboardBoardPanel>( Panels[1] ) : nullptr;
    }

    /** Folder of the assets, deleted with everything left in it when the fixture is destroyed. */
    FTestAssetSandbox Sandbox;

    /** Packages of the created boards. */
    TArray<TWeakObjectPtr<UPackage>> Packages;

    /** Path of the board Root, known once the boards are unloaded (see Unload()). */
    FString RootPath;

    /** Path of the board Sub, known once the boards are unloaded (see Unload()). */
    FString SubPath;

    /** Board Root; null before the boards are created, after Unload() until LoadRoot(), and once it is deleted. */
    UInteractiveStoryboardBoard* Root = nullptr;

    /**
     * Board Sub, played by the panels A and B; null before the boards
     * are created, once it is deleted, and after Unload() until
     * LoadRoot() finds it in memory.
     */
    UInteractiveStoryboardBoard* Sub = nullptr;

    /** First board panel of the board Root, updated with it; null when Root is null or has no such panel. */
    UInteractiveStoryboardBoardPanel* A = nullptr;

    /** Second board panel of the board Root, updated with it; null when Root is null or has no such panel. */
    UInteractiveStoryboardBoardPanel* B = nullptr;
};

/** Return true if the package of an asset is modified since it is saved. */
inline bool
IsModified( const UObject* Asset )
{
    return Asset && Asset->GetPackage()->IsDirty();
}

/**
 * Create the boards Root and Sub (see FTestBoardAssets::Create()),
 * name the panel A 'Intro', and save them: their packages are not
 * modified.
 *
 * The panel B has no name: it displays the name of the board Sub.
 */
inline void
CreateBoardsWithNamedPanel( FTestBoardAssets& Boards )
{
    Boards.Create();
    FInteractiveStoryboardBoardEditorOperations::RenamePanel( *Boards.Root, Boards.A, FText::FromString( TEXT( "Intro" ) ) );
    Boards.Save();
}

/**
 * Execute the Save command of a board editor, like its button in the
 * toolbar or its shortcut does.
 *
 * The editor of the automation tests runs unattended, and then
 * refuses to save: the command is executed like a script does, which
 * saves without asking anything.
 *
 * @return  False if the command is not found or cannot be executed.
 */
inline bool
ExecuteSaveCommand( FInteractiveStoryboardBoardEditorToolkit& Toolkit )
{
    const TSharedPtr<FUICommandInfo> SaveCommand = FInputBindingManager::Get().FindCommandInContext( TEXT( "AssetEditor" ), TEXT( "SaveAsset" ) );
    if( !SaveCommand.IsValid() )
        return false;

    TGuardValue<bool> UnattendedScriptGuard( GIsRunningUnattendedScript, true );
    return Toolkit.GetToolkitCommands()->TryExecuteAction( SaveCommand.ToSharedRef() );
}

/**
 * Save all the modified assets of a test, like the Save All command
 * of the editor does: with the same function of the engine, and the
 * same options (see FMainFrameActionCallbacks::SaveAll()).
 *
 * Unlike the command, the modified packages outside the folder of the
 * assets of the test are ignored: a test must not save the other
 * packages of the session. The save is done like a script does, like
 * in ExecuteSaveCommand().
 *
 * @return  False if the save is cancelled.
 */
inline bool
ExecuteSaveAll( const FTestBoardAssets& Boards )
{
    const FString FolderPath = Boards.Sandbox.Folder() + TEXT( "/" );

    TGuardValue<bool> UnattendedScriptGuard( GIsRunningUnattendedScript, true );
    return FEditorFileUtils::SaveDirtyPackages(
        /* bPromptUserToSave */ false,
        /* bSaveMapPackages */ true,
        /* bSaveContentPackages */ true,
        /* bFastSave */ false,
        /* bNotifyNoPackagesSaved */ false,
        /* bCanBeDeclined */ false,
        /* bOutPackagesNeededSaving */ nullptr,
        [&FolderPath]( UPackage* Package ) { return !Package || !Package->GetName().StartsWith( FolderPath ); } );
}

/** Remember the packages saved in files while it exists. */
struct FSavedPackagesRecorder
{
    /** Stop listening to the saved packages. */
    ~FSavedPackagesRecorder()
    {
        UPackage::PackageSavedWithContextEvent.Remove( PackageSavedHandle );
    }

    /** Listen to the saved packages. */
    FSavedPackagesRecorder()
    {
        PackageSavedHandle = UPackage::PackageSavedWithContextEvent.AddLambda( [this]( const FString& Filename, UPackage* Package, FObjectPostSaveContext Context )
        {
            if( Package )
            {
                SavedPackages.Add( Package->GetFName() );
            }
        } );
    }

    FSavedPackagesRecorder( const FSavedPackagesRecorder& ) = delete;
    FSavedPackagesRecorder& operator=( const FSavedPackagesRecorder& ) = delete;

    /** Return true if the package of an asset was saved since the recorder exists. */
    bool HasSaved( const UObject* Asset ) const
    {
        return Asset && SavedPackages.Contains( Asset->GetPackage()->GetFName() );
    }

    /** Names of the packages saved since the recorder exists. */
    TArray<FName> SavedPackages;

    /** Handle of the registration to the saved packages. */
    FDelegateHandle PackageSavedHandle;
};

} // namespace BoardEditorTests
} // namespace InteractiveStoryboard
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
