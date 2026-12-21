// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "DirectoryWatcherModule.h"
#include "Editor.h"
#include "HAL/FileManager.h"
#include "IDirectoryWatcher.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "Sections/MovieSceneSubSection.h"
#include "Tests/TestAssetSandbox.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Name of the folder of the assets of the tests, in the folder of the automation tests of the project (Saved/Automation/Tmp). */
inline const TCHAR* const TestAssetFolderName = TEXT( "EposTracksEditorTests" );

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

/** Return the folder on disk of the assets of the tests: it exists only while a test of the kind Assets runs. */
inline FString
GetTestAssetDir()
{
    return FPaths::Combine( FPaths::AutomationTransientDir(), TestAssetFolderName );
}

/**
 * Delete the files left in the folder of the assets of the tests by a
 * test which was interrupted before it deleted its assets (crash,
 * editor killed, debugger stopped), so a test never depends on the
 * tests run before it.
 *
 * Nothing is done without such files: the folder does not exist
 * after a test which ended.
 *
 * To call before the sandbox of the folder is created (see
 * FTestAssetSandbox), so the files are deleted before the engine
 * looks for assets in the folder the first time.
 *
 * @return  The name of the folder, to create the sandbox with.
 */
inline const TCHAR*
DeleteTestAssetFilesLeft()
{
    const FString FolderDir = GetTestAssetDir();
    if( IFileManager::Get().DirectoryExists( *FolderDir ) )
    {
        IFileManager::Get().DeleteDirectory( *FolderDir, /* RequireExists */ false, /* Tree */ true );

        // The folder may already be known by the asset registry, if another test created its sandbox before
        NotifyTestAssetFilesChanged();
    }

    return TestAssetFolderName;
}

/**
 * Storyboard assets of a test: a root board, and the boards and shots the test asks for, created as real assets.
 *
 * Unlike the sequences of FTestSequences, these sequences are real assets: known by the asset registry,
 * saved in files when asked, and found as parents by BoardHelpers::FindParent.
 *
 * The assets are created in a folder of the automation tests of the engine (see FTestAssetSandbox):
 * /Automation/EposTracksEditorTests, which is the folder Saved/Automation/Tmp/EposTracksEditorTests of the project.
 * This folder is only used by these tests: the files left in it by an interrupted test are deleted when the fixture
 * is created, the folder is deleted, with everything left in it, when the fixture is destroyed (by its sandbox,
 * after the destructor of the fixture), and it can be deleted by hand at any time.
 *
 * The tools creating assets through the naming convention (CinematicBoardTrackTools::InsertBoard / InsertShot / CloneSection,
 * BoardSequenceTools::CreateTake, the creation of a note, the creation of the asset of an animation) put a new asset next to
 * the sequences already played by the root board or, when it plays none, in the private folder of the root board
 * (see GetPrivateFolder()): in both cases INSIDE the folder of the test, as long as the Sequencer is opened on a board of this fixture
 * and every sequence it plays is one of this fixture.
 *
 * How to use it (in a test of the kind Assets only):
 *
 *   FTestStoryboardSandbox Storyboard;
 *   Storyboard.CreateRoot();
 *   FTestSpawningSequencer TestSequencer( Storyboard.Root );
 *   ... call the tool ...
 *   ... check the new asset with IsInFolder(), IsInRegistry(), Save() then IsOnDisk() ...
 *
 * Declare the fixture BEFORE the Sequencer of the test: the Sequencer must be closed before the assets are deleted.
 * The transactions of the editor are forgotten when the fixture is created and when it is destroyed.
 *
 * Limits:
 * - the search of the parent of a sequence loads the boards of the host project (EPOS-BUG-012);
 * - nothing is rendered (the tests run with -nullrhi): the thumbnails of the assets and of the board sections are not covered.
 */
struct FTestStoryboardSandbox
{
    /** Forget the transactions, and let the garbage collection release the loaders: the assets and their files are then deleted with the sandbox. */
    ~FTestStoryboardSandbox()
    {
        // The transactions hold the sequences: they must not keep the deleted assets
        ResetTestTransactions();

        CollectGarbage( GARBAGE_COLLECTION_KEEPFLAGS );

        // Once the assets are deleted, the asset registry would warn about files written for deleted assets
        NotifyTestAssetFilesChanged();
    }

    /** Delete the files left in the folder of the assets by an interrupted test, create the folder, and forget the transactions of the editor. */
    FTestStoryboardSandbox()
        : Sandbox( DeleteTestAssetFilesLeft() )
    {
        ResetTestTransactions();
    }

    FTestStoryboardSandbox( const FTestStoryboardSandbox& ) = delete;
    FTestStoryboardSandbox& operator=( const FTestStoryboardSandbox& ) = delete;

    /**
     * Create a board asset with an empty board track, like the factory of the boards does, not saved yet.
     *
     * @param NamePrefix    Start of the name of the asset, followed by a unique suffix.
     */
    UBoardSequence* CreateBoard( const TCHAR* NamePrefix )
    {
        const FString AssetName = FTestAssetSandbox::UniqueName( NamePrefix );
        UBoardSequence* Board = NewObject<UBoardSequence>( CreatePackage( *( Sandbox.Folder() / AssetName ) ), *AssetName, RF_Public | RF_Standalone | RF_Transactional );
        Board->Initialize( TestTickRate, TestDisplayRate );
        Board->GetMovieScene()->AddTrack<UMovieSceneCinematicBoardTrack>();
        Register( Board );

        return Board;
    }

    /**
     * Create an empty shot asset, like the factory of the shots does, not saved yet.
     *
     * @param NamePrefix    Start of the name of the asset, followed by a unique suffix.
     */
    UShotSequence* CreateShot( const TCHAR* NamePrefix )
    {
        const FString AssetName = FTestAssetSandbox::UniqueName( NamePrefix );
        UShotSequence* Shot = NewObject<UShotSequence>( CreatePackage( *( Sandbox.Folder() / AssetName ) ), *AssetName, RF_Public | RF_Standalone | RF_Transactional );
        Shot->Initialize( TestTickRate, TestDisplayRate );
        Register( Shot );

        return Shot;
    }

    /** Create the root board, without any section, and save it: its package is not modified. */
    void CreateRoot()
    {
        Root = CreateBoard( TEXT( "Root" ) );
        Save();
    }

    /**
     * Add a section playing a sequence to the board track of a board.
     *
     * @param Board             The board receiving the section.
     * @param Sequence          The board or shot the new section plays.
     * @param StartFrame        The first displayed frame of the new section.
     * @param DurationInFrames  The duration of the new section, in displayed frames.
     * @return                  The new section, or null if it is not created.
     */
    static UMovieSceneSubSection* AddSection( UBoardSequence* Board, UMovieSceneSequence* Sequence, int32 StartFrame, int32 DurationInFrames )
    {
        return FTestSequences::AddSection( Board, Sequence, StartFrame, DurationInFrames );
    }

    /**
     * Save the modified assets of the folder of the test, and no other; return false if an asset is not saved.
     *
     * The asset registry is not told of the written files before the end of the test: it would read them
     * in the background, and the next save of the same file would have to wait for it.
     */
    bool Save() const
    {
        return Sandbox.SaveDirtyPackages();
    }

    /** Return the folder of the assets of the test: /Automation/EposTracksEditorTests. */
    FString GetFolder() const
    {
        return Sandbox.Folder();
    }

    /**
     * Return the private folder of the root board: the folder where the naming convention puts the first asset
     * created for a root board which plays no sequence yet ("<package of the root board>_Private").
     */
    FString GetPrivateFolder() const
    {
        return Root ? Root->GetPackage()->GetName() + TEXT( "_Private" ) : FString();
    }

    /** Return the folder of the package of an asset, like "/Automation/EposTracksEditorTests". */
    static FString GetFolderOf( const UObject* Asset )
    {
        return Asset ? FPackageName::GetLongPackagePath( Asset->GetPackage()->GetName() ) : FString();
    }

    /** Return whether the package of an asset is in the folder of the assets of the test, or in a folder below it. */
    bool IsInFolder( const UObject* Asset ) const
    {
        return Asset && Asset->GetPackage()->GetName().StartsWith( Sandbox.Folder() + TEXT( "/" ) );
    }

    /** Return whether an asset is known by the asset registry. */
    static bool IsInRegistry( const UObject* Asset )
    {
        return Asset && IAssetRegistry::GetChecked().GetAssetByObjectPath( FSoftObjectPath( Asset ), /* bIncludeOnlyOnDiskAssets */ false ).IsValid();
    }

    /** Return whether the package of an asset has a file on disk. */
    static bool IsOnDisk( const UObject* Asset )
    {
        return Asset && FPackageName::DoesPackageExist( Asset->GetPackage()->GetName() );
    }

    /**
     * Return the assets of a class known by the asset registry in the folder of the assets of the test and in the folders below it,
     * saved or not.
     */
    TArray<FAssetData> FindAssets( const UClass* Class ) const
    {
        return FindAssetsOfClassInFolder( Class );
    }

    /**
     * Return the assets of a class known by the asset registry in the folder of the assets of the tests and in the folders below it.
     *
     * Usable after the fixture is destroyed, to check that it left no asset.
     */
    static TArray<FAssetData> FindAssetsOfClassInFolder( const UClass* Class )
    {
        TArray<FAssetData> Assets;
        IAssetRegistry::GetChecked().GetAssetsByPath( FName( *( FString( TEXT( "/Automation/" ) ) + TestAssetFolderName ) ), Assets, /* bRecursive */ true, /* bIncludeOnlyOnDiskAssets */ false );
        Assets.RemoveAll( [Class]( const FAssetData& Asset ) { return !Asset.IsInstanceOf( Class ); } );

        return Assets;
    }

    /** Return whether the folder of the assets of the tests exists on disk: it must not after the fixture is destroyed. */
    static bool IsFolderOnDisk()
    {
        return IFileManager::Get().DirectoryExists( *GetTestAssetDir() );
    }

    /** Folder of the assets, deleted with everything left in it when the fixture is destroyed. */
    FTestAssetSandbox Sandbox;

    /** Root board; null before CreateRoot(). */
    UBoardSequence* Root = nullptr;

private:
    static void Register( UObject* Asset )
    {
        FAssetRegistryModule::AssetCreated( Asset );
        Asset->GetPackage()->MarkPackageDirty();
    }
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
