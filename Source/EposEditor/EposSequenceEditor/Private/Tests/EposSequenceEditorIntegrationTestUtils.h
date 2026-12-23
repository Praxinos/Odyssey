// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "AssetDefinition.h"
#include "AssetDefinitionRegistry.h"
#include "AssetRegistry/AssetData.h"
#include "DetailsViewObjectFilter.h"
#include "Editor.h"
#include "IDetailsView.h"
#include "ILevelEditor.h"
#include "ISequencer.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "PackageTools.h"
#include "PropertyEditorModule.h"
#include "SLevelViewport.h"
#include "Sections/MovieSceneSubSection.h"
#include "Selection.h"
#include "ShowFlags.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"
#include "Toolkits/ToolkitManager.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposMovieSceneSequence.h"
#include "EposSequenceEditorToolkit.h"
#include "EposSequenceHelpers.h"
#include "Settings/EposTracksSettings.h"
#include "Shot/ShotSequence.h"
#include "StoryboardCreationDialog/StoryboardSettings.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorAssetTestUtils.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tests/EposSequenceEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Name of the storyboard asset (root board) created by FTestIntegrationStoryboard: its package is "/Automation/EposSequenceEditorTests/IntegrationStoryboard". */
inline const TCHAR* const TestIntegrationStoryboardName = TEXT( "IntegrationStoryboard" );

/**
 * Keeps the 'Selection' and 'SelectionOutline' show flags of each level viewport of the level editor, and gives them back on destruction.
 *
 * The tools select the actors they create. A level viewport in game view (the storyboard viewport always is) turns these two flags on at the first
 * actor selected (SLevelViewport::OnActorSelectionChanged), and the show flags of a viewport are saved in the EditorPerProjectUserSettings.ini of the user
 * (entry 'PerInstanceSettings' of the viewport) when its type is switched, which the real editor does when it opens and its fixture when it closes.
 * Seen without this fixture: a run of the tests 'Odyssey.Epos.Integration' changed 'Selection=' and 'SelectionOutline=' of the 'GameShowFlagsString'
 * of the perspective viewport of the user from 0 to 1; no single test of the run did it alone.
 *
 * How to use it: declare it before everything which selects an actor or switches a level viewport (it is the first member of FTestIntegrationStoryboard).
 * The viewports are known by the name of their place in the layout, like in FTestLevelViewportTypes: a viewport created again by a switch is found again.
 *
 * Limits: it works on the level viewports which have a widget; without level viewport (commandlet), it does nothing.
 */
struct FTestLevelViewportSelectionShowFlags
{
    FTestLevelViewportSelectionShowFlags()
    {
        const TArray<FLevelEditorViewportClient*>& Clients = GEditor->GetLevelViewportClients();
        for( const FLevelEditorViewportClient* Client : Clients )
        {
            const TSharedPtr<SLevelViewport> LevelViewport = Client ? StaticCastSharedPtr<SLevelViewport>( Client->GetEditorViewportWidget() ) : nullptr;
            if( LevelViewport.IsValid() )
            {
                PreviousFlags.Add( LevelViewport->GetConfigKey(), FFlags{ Client->EngineShowFlags.Selection != 0, Client->EngineShowFlags.SelectionOutline != 0 } );
            }
        }
    }

    ~FTestLevelViewportSelectionShowFlags()
    {
        const TArray<FLevelEditorViewportClient*>& Clients = GEditor->GetLevelViewportClients();
        for( FLevelEditorViewportClient* Client : Clients )
        {
            const TSharedPtr<SLevelViewport> LevelViewport = Client ? StaticCastSharedPtr<SLevelViewport>( Client->GetEditorViewportWidget() ) : nullptr;
            const FFlags* Flags = LevelViewport.IsValid() ? PreviousFlags.Find( LevelViewport->GetConfigKey() ) : nullptr;
            if( Flags )
            {
                Client->EngineShowFlags.SetSelection( Flags->bSelection );
                Client->EngineShowFlags.SetSelectionOutline( Flags->bSelectionOutline );
            }
        }
    }

    FTestLevelViewportSelectionShowFlags( const FTestLevelViewportSelectionShowFlags& ) = delete;
    FTestLevelViewportSelectionShowFlags& operator=( const FTestLevelViewportSelectionShowFlags& ) = delete;

private:
    /** The two show flags of a level viewport. */
    struct FFlags
    {
        /** Whether the selection is shown. */
        bool bSelection;

        /** Whether the outline of the selection is shown. */
        bool bSelectionOutline;
    };

    /** The flags of each level viewport when the fixture was created, by the name of its place in the layout. */
    TMap<FName, FFlags> PreviousFlags;
};

/**
 * Makes the details panels of the level editor show no object while it exists, and gives them their objects back on destruction.
 *
 * The tools select the actors they create, and the details panel of the level editor (SActorDetails, the only details view of the editor while the
 * tests run) is filled at once for the selected actor: for an animation actor, with rows holding thumbnails of assets (SAssetThumbnail). The panel
 * destroys its previous rows at the tick following the test, once the assets of the test are deleted.
 * Seen without this fixture, in 3 full runs of 'Odyssey.Epos.Integration' out of 5, each time on another test creating a camera with its animation:
 * the engine ensure 'race detected (1 reader(s) on another thread(s) while acquiring write access ...) or the access detector was trivially relocated'
 * of MTAccessDetector.h (lines 632 and 552), raised by SAssetThumbnail::~SAssetThumbnail() under SDetailsViewBase::HandlePendingCleanup(), which fails
 * the test whose tick it is. It never comes from an assertion: a test failing with it alone passes when it is run again.
 * While the fixture exists, the panels are given an object filter which keeps no object: they build no row at all, whatever is selected.
 * (A filter of the properties only (IDetailsView::SetIsPropertyVisibleDelegate) was tried first: the rows built by the detail customizations
 * are not filtered by it, and the ensure was still raised in 2 full runs out of 12.)
 *
 * How to use it: declare it before everything which selects an actor (it is a member of FTestIntegrationStoryboard, declared before its world scope).
 * It is destroyed after the selection of the user is restored: the panels then get the default object filter of the engine again and are filled
 * again for that selection (FLevelEditorModule::BroadcastElementSelectionChanged()).
 * The panels are found by their name (LevelEditorTabIds::LevelEditorSelectionDetails and the 3 following ones), through the property editor module.
 *
 * Limits:
 * - only the 4 details panels of the level editor; a panel opened during the test is not filtered. Nothing is saved: the filter is not a setting;
 * - a details view has no getter of its object filter: the default one of the engine is given back, which is the one the level editor uses unless
 *   ILevelEditor::SetActorDetailsRootCustomization() was called (no code of the engine or of the plugin calls it);
 * - the cause of the ensure is not known: this fixture only keeps the details panels out of its reach;
 * - a test which does not declare this fixture is not covered.
 */
struct FTestLevelEditorDetailsWithoutObject
{
    FTestLevelEditorDetailsWithoutObject()
    {
        const FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( TEXT( "PropertyEditor" ) );
        const FName ViewNames[] = { LevelEditorTabIds::LevelEditorSelectionDetails, LevelEditorTabIds::LevelEditorSelectionDetails2, LevelEditorTabIds::LevelEditorSelectionDetails3, LevelEditorTabIds::LevelEditorSelectionDetails4 };
        for( const FName& ViewName : ViewNames )
        {
            const TSharedPtr<IDetailsView> View = PropertyEditorModule.FindDetailView( ViewName );
            if( View.IsValid() )
            {
                Views.Add( View );
                View->SetObjectFilter( MakeShared<FNoObjectFilter>() );
            }
        }
    }

    ~FTestLevelEditorDetailsWithoutObject()
    {
        for( const TWeakPtr<IDetailsView>& WeakView : Views )
        {
            const TSharedPtr<IDetailsView> View = WeakView.Pin();
            if( View.IsValid() )
            {
                // Without filter, the view creates the default one of the engine again
                View->SetObjectFilter( nullptr );
            }
        }

        // The panels are filled again for the current selection
        FLevelEditorModule* LevelEditorModule = FModuleManager::GetModulePtr<FLevelEditorModule>( TEXT( "LevelEditor" ) );
        if( LevelEditorModule && Views.Num() > 0 )
        {
            LevelEditorModule->BroadcastElementSelectionChanged( GEditor->GetSelectedActors()->GetElementSelectionSet(), /* bForceRefresh */ true );
        }
    }

    FTestLevelEditorDetailsWithoutObject( const FTestLevelEditorDetailsWithoutObject& ) = delete;
    FTestLevelEditorDetailsWithoutObject& operator=( const FTestLevelEditorDetailsWithoutObject& ) = delete;

private:
    /** An object filter which keeps none of the objects given to a details view: like the default filter of the engine does for an empty selection. */
    class FNoObjectFilter : public FDetailsViewObjectFilter
    {
    public:
        virtual TArray<FDetailsViewObjectRoot> FilterObjects( const TArray<UObject*>& SourceObjects ) override
        {
            TArray<FDetailsViewObjectRoot> Roots;
            Roots.Emplace( TArray<UObject*>() );

            return Roots;
        }
    };

    /** The details panels of the level editor which exist when the fixture is created. */
    TArray<TWeakPtr<IDetailsView>> Views;
};

/**
 * Keeps the editor from showing its notification 'Undo: ...' / 'Redo: ...' while it exists (UEditorEngine::bSquelchTransactionNotification).
 *
 * The notification is a window of the editor which lives a few seconds: it is destroyed during a following test. Seen without this fixture, in
 * 2 runs of the integration tests: the same engine ensure as the one FTestLevelEditorDetailsWithoutObject describes, raised by
 * SNotificationItemImpl::~SNotificationItemImpl() under FSlateNotificationManager::Tick(), after an undo test using FTestIntegrationStoryboard.
 *
 * How to use it: it is a member of FTestIntegrationStoryboard. Nothing is saved.
 *
 * Limits: the cause of the ensure is not known; a test which does not declare this fixture still shows the notification.
 */
struct FTestUndoNotificationsOff
{
    FTestUndoNotificationsOff()
        : bWasSquelched( GEditor->bSquelchTransactionNotification )
    {
        GEditor->bSquelchTransactionNotification = true;
    }

    ~FTestUndoNotificationsOff()
    {
        GEditor->bSquelchTransactionNotification = bWasSquelched;
    }

    FTestUndoNotificationsOff( const FTestUndoNotificationsOff& ) = delete;
    FTestUndoNotificationsOff& operator=( const FTestUndoNotificationsOff& ) = delete;

private:
    /** Whether the notifications were already off when the fixture was created. */
    bool bWasSquelched;
};

/**
 * THE STORYBOARD OF THE INTEGRATION TESTS: a storyboard of real assets, created and filled with the tools of the plugin like a user does,
 * opened either in a bare Sequencer or in the real editor of the Epos sequences, with every setting it depends on isolated.
 *
 * It composes the fixtures of the module, in the order they need:
 * - the settings guards, with the known values of each one (see their comments): FTestSequenceEditorSettings (new boards and shots at 24000 ticks per second,
 *   displayed at 24 frames per second), FTestTracksEditorSettings (spawnable actors, default section duration of 48 frames), FTestNamingConventionSettings
 *   (studio "GlobalStudio", production "GlobalProduction", boards "tb_{board-index}" from 7 by 5 on 3 digits, shots "ts_{shot-index}_{take-index}" from 8 by 6
 *   on 5 digits, take 3 on 3 digits), FTestStoryboardSettings (storyboard "IntegrationStoryboard" in the sandbox folder, in the current level) and the
 *   setting of the board tracks (sections on one row);
 * - FTestLevelViewportSelectionShowFlags (the show flags the selection of an actor changes in the level viewports, and which the editor saves for the user);
 * - FTestLevelEditorDetailsWithoutObject (the details panels of the level editor, which would show the selected actors of the test) and
 *   FTestUndoNotificationsOff (the notification of an undo or of a redo): two windows of the editor an engine ensure was seen on, see their comments;
 * - FTestSelectionHistory, FTestStoryboardSandbox (folder /Automation/EposSequenceEditorTests, emptied when the fixture is created and deleted when it is
 *   destroyed), FTestEditorWorldScope;
 * - one of FTestSpawningSequencer (OpenInSequencer()) or FTestSequenceEditorToolkit (OpenInEditor(), OpenAssetInEditor()), never both.
 *
 * What it builds:
 * - CreateRoot() creates the root board with BoardSequenceTools::CreateBoard( path, name ) given the path and the name of the creation settings
 *   (UStoryboardSettings): the call the creation dialog does when its button is clicked (NewStoryboardDialog.cpp, SNewStoryboardSettings::OnCreateStoryboard),
 *   WITHOUT the dialog, the level step and OpenEditorForAsset. The root board is the asset "/Automation/EposSequenceEditorTests/IntegrationStoryboard",
 *   with a playback range of 48 frames and an empty board track, and holds the global elements and the initials of the naming convention settings;
 * - BuildHierarchy( BoardCount, ShotsPerBoard, ShotFrames ) fills the opened root board with CinematicBoardTrackTools::InsertBoard / InsertShot,
 *   so through the naming convention: every created asset is "/Automation/EposSequenceEditorTests/IntegrationStoryboard_Private/BS_<guid>" (board)
 *   or ".../SS_<guid>" (shot). With the default arguments ( 2, 2, 24 ):
 *
 *     Root:        [0, 48) Boards[0] "tb_007"                     [48, 96) Boards[1] "tb_012"
 *     Boards[0]:   [0, 24) Shots[0] "ts_00008_003"    [24, 48) Shots[1] "ts_00014_003"
 *     Boards[1]:   [0, 24) Shots[2] "ts_00020_003"    [24, 48) Shots[3] "ts_00026_003"
 *
 *   (the names are the displayed names: UMovieSceneCinematicBoardSection::GetBoardDisplayName(); the frames are displayed frames, 1000 ticks each).
 *   BoardSections[N] plays Boards[N] in the root board; ShotSections[N] plays Shots[N] in Boards[N / ShotsPerBoard]. The shots are empty;
 * - AddCameraWithAnimation( ShotIndex ) and AddNote( ShotIndex ) add to a shot, with the tools of the boards, a spawnable camera with its animation
 *   (an animation ASSET of 48 x 32 pixels created through the naming convention) or a note (a note ASSET);
 * - Save() saves the modified assets of the sandbox folder; Reload() closes the Sequencer or the editor, saves, unloads every package of the sandbox
 *   folder and loads the root board again from its file, then reads Boards, BoardSections, Shots and ShotSections again from the loaded assets.
 *
 * How to use it (in a test of the kind Assets only):
 *
 *   FTestIntegrationStoryboard Storyboard;                       (declared first, and alone: it owns every other fixture it needs)
 *   if( !Storyboard.CreateRoot() || !Storyboard.OpenInEditor() || !Storyboard.BuildHierarchy() )
 *   {
 *       AddError( Storyboard.GetNotBuiltMessage() );
 *       return true;
 *   }
 *   ... the Epos libraries work on Storyboard.GetSequencer(); FocusBoard( N ) / FocusShot( N ) / FocusRoot() move in the hierarchy ...
 *
 * Change a setting through the guards (Storyboard.NamingSettings.Settings->..., Storyboard.SequenceEditorSettings.Settings->...) BEFORE CreateRoot()
 * when the root board must be created with it, after when only the next created assets must get it.
 * An Undo test declares FTestTransactions after the fixture, and calls ResetTestTransactions() once the storyboard is built.
 *
 * Limits:
 * - those of the composed fixtures: only ONE Sequencer on Epos sequences at a time (EPOS-BUG-055), nothing is rendered (-nullrhi), the search of a parent
 *   loads the boards of the host project (EPOS-BUG-012), the real editor writes what FTestSequenceEditorToolkit says it writes;
 * - BuildHierarchy() counts the frames at 1000 ticks each: call it with the tick rate of the boards left at 24000 and their display rate at 24;
 * - the camera and the animation of AddCameraWithAnimation() are created at the view of a test level viewport client (FTestLevelViewportClient:
 *   location (100, 200, 300), rotation yaw 90), created at the first call and made the current one of the editor until the fixture is destroyed;
 * - call AddCameraWithAnimation() while the storyboard is opened in the bare Sequencer (OpenInSequencer()), NOT in the real editor; then Close() and
 *   OpenInEditor() or OpenAssetInEditor() when the test needs the real editor on a storyboard with cameras. The tools select the actors they create, and
 *   in the real editor the engine ensure 'race detected ... acquiring write access' of MTAccessDetector.h was seen once in 15 runs, raised by
 *   SAssetThumbnail::~SAssetThumbnail() under SDetailsViewBase::HandlePendingCleanup() at the tick following the test, after the animation asset shown
 *   by the details panel of the level editor was deleted with the sandbox: it fails the test;
 * - the pointers to the assets (Root, Boards, Shots, the sections) read before Reload() are dangling after it: read them again from the fixture;
 * - Reload() does not go through the asset registry scan: the registry knows the reloaded assets as loaded objects only;
 * - the level step of the creation dialog (new level, new sublevel), the dialog itself and UAssetEditorSubsystem::OpenEditorForAsset are not on the path:
 *   they replace the map of the editor or write the recent assets of the user.
 */
struct FTestIntegrationStoryboard
{
    FTestIntegrationStoryboard()
    {
        TracksSettings.Settings->BoardTrackSettings.ArrangeSections = EArrangeSections::OnOneRow;

        StoryboardSettings.Settings->StoryboardName = TestIntegrationStoryboardName;
        StoryboardSettings.Settings->StoryboardPath.Path = Sandbox.GetFolder();
        StoryboardSettings.Settings->LevelDestination = ELevelDestination::CurrentLevel;
    }

    ~FTestIntegrationStoryboard()
    {
        Close();
    }

    FTestIntegrationStoryboard( const FTestIntegrationStoryboard& ) = delete;
    FTestIntegrationStoryboard& operator=( const FTestIntegrationStoryboard& ) = delete;

    //--- Creation

    /**
     * Create the root board at the path and with the name of the creation settings, like the creation dialog does, without the dialog.
     *
     * @return  Whether the root board is created.
     */
    bool CreateRoot()
    {
        const UStoryboardSettings* CreationSettings = StoryboardSettings.Settings;
        Root = BoardSequenceTools::CreateBoard( CreationSettings->StoryboardPath.Path, CreationSettings->StoryboardName );
        Sandbox.Root = Root;

        return Root != nullptr;
    }

    //--- Opening

    /**
     * Open the root board in a bare Sequencer built like the one of the editor (FTestSpawningSequencer): the lightest way, enough for the libraries and the tools.
     *
     * @return  Whether the Sequencer is opened on the root board.
     */
    bool OpenInSequencer()
    {
        if( !Root || IsOpened() )
        {
            return false;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Root );

        return IsOpened();
    }

    /**
     * Open the root board in the real editor of the Epos sequences (FTestSequenceEditorToolkit), initialized directly on the root board.
     *
     * @return  Whether the editor is opened with its Sequencer.
     */
    bool OpenInEditor()
    {
        if( !Root || IsOpened() )
        {
            return false;
        }

        Editor = MakeUnique<FTestSequenceEditorToolkit>( Root );

        return IsOpened();
    }

    /**
     * Open an asset of the storyboard (the root board, a board or a shot) like a double click on it in the content browser does once the asset editor
     * subsystem chose its editor: through UAssetDefinition::OpenAssets of the asset definition registered for its class. The definition opens the real
     * editor on the ROOT board of the asset, found by the search of its parents, and focuses the asset.
     * UAssetEditorSubsystem::OpenEditorForAsset is not called: the recent assets of the user are not written.
     *
     * The editor is then held by Editor, like after OpenInEditor(): what FTestSequenceEditorToolkit restores is restored.
     * For an asset which is not the root board, the search of its parents reads the asset registry: Save() the storyboard first, like the proof of this
     * function does (Odyssey.Epos.Integration.FixtureProofs.Assets.ShotOpenedThroughItsAssetDefinitionOpensTheEditorOfTheStoryboard); it was not tried without.
     * The storyboard must not be opened: Close() first.
     *
     * @return  Whether the editor is opened on the root board with its Sequencer.
     */
    bool OpenAssetInEditor( UEposMovieSceneSequence* Asset )
    {
        if( !Root || !Asset || IsOpened() )
        {
            return false;
        }

        const TSharedPtr<ILevelEditor> LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetFirstLevelEditor();
        const UAssetDefinition* AssetDefinition = UAssetDefinitionRegistry::Get()->GetAssetDefinitionForClass( Asset->GetClass() );
        if( !LevelEditor.IsValid() || !AssetDefinition )
        {
            return false;
        }

        // Without sequence, the fixture opens nothing: it only keeps what the editor changes, and restores it on destruction
        Editor = MakeUnique<FTestSequenceEditorToolkit>( nullptr );

        const FAssetData AssetData( Asset );
        FAssetOpenArgs OpenArgs;
        OpenArgs.OpenMethod = EAssetOpenMethod::Edit;
        OpenArgs.ToolkitHost = LevelEditor;
        OpenArgs.Assets = MakeArrayView( &AssetData, 1 );
        AssetDefinition->OpenAssets( OpenArgs );

        // Given to the fixture, which closes the editor of its root sequence
        Editor->RootSequence = Root;
        const TSharedPtr<IToolkit> RootToolkit = FToolkitManager::Get().FindEditorForAsset( Root );
        if( RootToolkit.IsValid() && GetOpenToolkits().Contains( static_cast<FEposSequenceEditorToolkit*>( RootToolkit.Get() ) ) )
        {
            Editor->Toolkit = StaticCastSharedPtr<FEposSequenceEditorToolkit>( RootToolkit );
        }

        if( !IsOpened() )
        {
            // An editor opened on another sequence than the root board is closed with its own sequence
            UAssetEditorSubsystem* AssetEditorSubsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
            AssetEditorSubsystem->CloseAllEditorsForAsset( Asset );
            AssetEditorSubsystem->CloseAllEditorsForAsset( Root );
            Editor.Reset();
            return false;
        }

        return true;
    }

    /** Close the Sequencer or the editor, which destroys the spawned actors. The storyboard can be opened again. */
    void Close()
    {
        TestSequencer.Reset();
        Editor.Reset();
    }

    /** Return whether the storyboard is opened in a Sequencer or in the editor. */
    bool IsOpened() const
    {
        return GetSequencer() != nullptr;
    }

    /** Return the Sequencer playing the root board, the one of the editor or the bare one, or null when the storyboard is not opened. */
    ISequencer* GetSequencer() const
    {
        if( Editor.IsValid() )
        {
            return Editor->GetSequencer().Get();
        }

        return TestSequencer.IsValid() ? TestSequencer->Sequencer.Get() : nullptr;
    }

    /** Compile again the hierarchy of the played sequences and evaluate it: to call after a change made without the tools. */
    void Refresh()
    {
        ISequencer* Sequencer = GetSequencer();
        Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        Sequencer->ForceEvaluate();
    }

    /** Move the time to a displayed frame of the focused sequence, and evaluate. */
    void GoToFrame( int32 Frame )
    {
        ISequencer* Sequencer = GetSequencer();
        Sequencer->SetLocalTime( FFrameTime( FrameToTick( Frame ) ) );
        Sequencer->ForceEvaluate();
    }

    //--- Focus

    /** Focus the root board again. */
    void FocusRoot()
    {
        ISequencer* Sequencer = GetSequencer();
        Sequencer->PopToSequenceInstance( MovieSceneSequenceID::Root );
        Sequencer->ForceEvaluate();
    }

    /**
     * Focus Boards[BoardIndex], from the root board.
     *
     * @return  Whether this board is now the focused sequence.
     */
    bool FocusBoard( int32 BoardIndex )
    {
        if( !IsOpened() || !BoardSections.IsValidIndex( BoardIndex ) )
        {
            return false;
        }

        FocusRoot();

        return Focus( *BoardSections[BoardIndex] );
    }

    /**
     * Focus Shots[ShotIndex], from the root board and through its board.
     *
     * @return  Whether this shot is now the focused sequence.
     */
    bool FocusShot( int32 ShotIndex )
    {
        if( !ShotSections.IsValidIndex( ShotIndex ) || !FocusBoard( GetBoardIndexOfShot( ShotIndex ) ) )
        {
            return false;
        }

        return Focus( *ShotSections[ShotIndex] );
    }

    /** Return the index, in Boards, of the board playing Shots[ShotIndex]. */
    int32 GetBoardIndexOfShot( int32 ShotIndex ) const
    {
        return ShotBoardIndices.IsValidIndex( ShotIndex ) ? ShotBoardIndices[ShotIndex] : INDEX_NONE;
    }

    //--- Content

    /**
     * Fill the opened root board with the tools: BoardCount boards one after the other from the frame 0, each one filled with ShotsPerBoard empty shots
     * of ShotFrames displayed frames one after the other from its frame 0. See the comment of the fixture for the result.
     * The root board is focused, at the start of the last section of the root board, when it returns.
     *
     * @return  Whether every board and shot is created, with its section.
     */
    bool BuildHierarchy( int32 BoardCount = 2, int32 ShotsPerBoard = 2, int32 ShotFrames = 24 )
    {
        if( !IsOpened() )
        {
            return false;
        }

        ISequencer* Sequencer = GetSequencer();
        const int32 BoardFrames = ShotsPerBoard * ShotFrames;

        for( int32 BoardIndex = 0; BoardIndex < BoardCount; ++BoardIndex )
        {
            FocusRoot();

            UMovieSceneSubSection* BoardSection = CinematicBoardTrackTools::InsertBoard( Sequencer, FrameToTick( BoardIndex * BoardFrames ), FramesToTicks( BoardFrames ) );
            UBoardSequence* Board = BoardSection ? Cast<UBoardSequence>( BoardSection->GetSequence() ) : nullptr;
            if( !Board )
            {
                return false;
            }
            Boards.Add( Board );
            BoardSections.Add( BoardSection );
            Refresh();

            if( !Focus( *BoardSection ) )
            {
                return false;
            }

            for( int32 ShotIndex = 0; ShotIndex < ShotsPerBoard; ++ShotIndex )
            {
                UMovieSceneSubSection* ShotSection = CinematicBoardTrackTools::InsertShot( Sequencer, FrameToTick( ShotIndex * ShotFrames ), FramesToTicks( ShotFrames ) );
                UShotSequence* Shot = ShotSection ? Cast<UShotSequence>( ShotSection->GetSequence() ) : nullptr;
                if( !Shot )
                {
                    return false;
                }
                Shots.Add( Shot );
                ShotSections.Add( ShotSection );
                ShotBoardIndices.Add( BoardIndex );
                Refresh();
            }
        }

        FocusRoot();
        Refresh();

        return true;
    }

    /**
     * Give a spawnable camera with its animation to Shots[ShotIndex], with the tool of the boards, at the first frame of the shot.
     * The animation asset is created through the naming convention, in the sandbox folder. The root board is focused when it returns.
     *
     * @return  Whether the shot now has a camera.
     */
    bool AddCameraWithAnimation( int32 ShotIndex )
    {
        if( !FocusBoard( GetBoardIndexOfShot( ShotIndex ) ) )
        {
            return false;
        }

        if( !Viewport.IsValid() )
        {
            Viewport = MakeUnique<FTestLevelViewportClient>();
        }

        ISequencer* Sequencer = GetSequencer();
        const UMovieSceneSubSection& ShotSection = *ShotSections[ShotIndex];
        const FFrameNumber StartFrame = ShotSection.GetInclusiveStartFrame();
        Sequencer->SetLocalTime( FFrameTime( StartFrame ) );
        Sequencer->ForceEvaluate();

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mSpawnable = true;
        BoardSequenceTools::CreateCameraWithAnimation( Sequencer, ShotSection, StartFrame, CameraArgs, AnimationArgs );
        Refresh();

        const bool bHasCamera = BoardSequenceHelpers::GetCameraBinding( *Sequencer, ShotSection, Sequencer->GetFocusedTemplateID() ).IsValid();
        FocusRoot();

        return bHasCamera;
    }

    /**
     * Give a note to Shots[ShotIndex], with the tool of the boards, at the first frame of the shot.
     * The note asset is created through the naming convention, in the sandbox folder. The root board is focused when it returns.
     *
     * @return  Whether the shot now has one note more.
     */
    bool AddNote( int32 ShotIndex )
    {
        if( !FocusBoard( GetBoardIndexOfShot( ShotIndex ) ) )
        {
            return false;
        }

        ISequencer* Sequencer = GetSequencer();
        const UMovieSceneSubSection& ShotSection = *ShotSections[ShotIndex];
        const int32 PreviousNoteCount = BoardSequenceTools::GetAllNotes( Sequencer, ShotSection ).Num();

        BoardSequenceTools::CreateNote( Sequencer, ShotSection, ShotSection.GetInclusiveStartFrame() );
        Refresh();

        const bool bHasNewNote = BoardSequenceTools::GetAllNotes( Sequencer, ShotSection ).Num() == PreviousNoteCount + 1;
        FocusRoot();

        return bHasNewNote;
    }

    //--- Save and reload

    /** Save the modified assets of the sandbox folder, and no other; return false if an asset is not saved. */
    bool Save() const
    {
        return Sandbox.Save();
    }

    /**
     * Close the Sequencer or the editor, save the storyboard, unload every package of the sandbox folder, and load the root board again from its file.
     * Boards, BoardSections, Shots and ShotSections are read again from the loaded assets, in the order of the sections.
     * The storyboard is not opened when it returns.
     *
     * @return  Whether the storyboard is saved, unloaded and loaded again.
     */
    bool Reload()
    {
        if( !Root )
        {
            return false;
        }

        Close();
        if( !Save() )
        {
            return false;
        }

        const FString RootPath = Root->GetPathName();
        const FString RootPackageName = Root->GetPackage()->GetName();
        const FString FolderPrefix = Sandbox.GetFolder() + TEXT( "/" );

        ForgetAssets();

        // The transactions hold the sequences: they would keep the packages loaded
        ResetTestTransactions();

        TArray<UPackage*> Packages;
        for( TObjectIterator<UPackage> PackageIterator; PackageIterator; ++PackageIterator )
        {
            if( PackageIterator->GetName().StartsWith( FolderPrefix ) )
            {
                Packages.Add( *PackageIterator );
            }
        }

        FText UnloadError;
        if( !UPackageTools::UnloadPackages( Packages, UnloadError ) || FindPackage( nullptr, *RootPackageName ) )
        {
            return false;
        }

        Root = LoadObject<UBoardSequence>( nullptr, *RootPath );
        Sandbox.Root = Root;
        if( !Root )
        {
            return false;
        }

        ReadHierarchy();

        return true;
    }

    //--- State

    /** Return the message of the error raised when the storyboard of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The storyboard of the integration tests is not created, opened or filled as asked: the test cannot run" );
    }

    /** Return the package path of the private folder of the storyboard, where the naming convention puts the assets created for it. */
    FString GetPrivateFolder() const
    {
        return Sandbox.GetPrivateFolder();
    }

private:
    /** Focus the sequence played by a section of the focused board, and return whether it is now the focused one. */
    bool Focus( UMovieSceneSubSection& Section )
    {
        ISequencer* Sequencer = GetSequencer();
        Sequencer->FocusSequenceInstance( Section );
        Sequencer->ForceEvaluate();

        return Sequencer->GetFocusedMovieSceneSequence() == Section.GetSequence();
    }

    /** Forget every pointer to an asset of the storyboard. */
    void ForgetAssets()
    {
        Root = nullptr;
        Sandbox.Root = nullptr;
        Boards.Reset();
        BoardSections.Reset();
        Shots.Reset();
        ShotSections.Reset();
        ShotBoardIndices.Reset();
    }

    /** Return the sections of the board track of a board, from the first one to the last one in time. */
    static TArray<UMovieSceneSubSection*> GetSortedSections( const UBoardSequence& Board )
    {
        TArray<UMovieSceneSubSection*> SortedSections;
        const UMovieSceneCinematicBoardTrack* BoardTrack = Board.GetMovieScene()->FindTrack<UMovieSceneCinematicBoardTrack>();
        if( BoardTrack )
        {
            const TArray<UMovieSceneSection*>& Sections = BoardTrack->GetAllSections();
            for( UMovieSceneSection* Section : Sections )
            {
                if( UMovieSceneSubSection* SubSection = Cast<UMovieSceneSubSection>( Section ) )
                {
                    SortedSections.Add( SubSection );
                }
            }
        }
        SortedSections.Sort( []( const UMovieSceneSubSection& Left, const UMovieSceneSubSection& Right ) { return Left.GetInclusiveStartFrame() < Right.GetInclusiveStartFrame(); } );

        return SortedSections;
    }

    /** Read the boards of the root board and their shots, with their sections, from the assets. */
    void ReadHierarchy()
    {
        const TArray<UMovieSceneSubSection*> RootSections = GetSortedSections( *Root );
        for( UMovieSceneSubSection* BoardSection : RootSections )
        {
            UBoardSequence* Board = Cast<UBoardSequence>( BoardSection->GetSequence() );
            if( !Board )
            {
                continue;
            }

            const int32 BoardIndex = Boards.Add( Board );
            BoardSections.Add( BoardSection );

            const TArray<UMovieSceneSubSection*> InnerSections = GetSortedSections( *Board );
            for( UMovieSceneSubSection* ShotSection : InnerSections )
            {
                if( UShotSequence* Shot = Cast<UShotSequence>( ShotSection->GetSequence() ) )
                {
                    Shots.Add( Shot );
                    ShotSections.Add( ShotSection );
                    ShotBoardIndices.Add( BoardIndex );
                }
            }
        }
    }

public:
    /** The selection show flags of the level viewports, given back last: once the editor is closed and the type of the viewports is restored. */
    FTestLevelViewportSelectionShowFlags SelectionShowFlags;

    /** The details panels of the level editor, without object: given back once the selection of the user is restored by the world scope. */
    FTestLevelEditorDetailsWithoutObject DetailsWithoutObject;

    /** No notification of the editor for the undos and the redos of the test. */
    FTestUndoNotificationsOff UndoNotificationsOff;

    /** The settings of the Epos sequence editor: the rates of the new boards and shots. */
    FTestSequenceEditorSettings SequenceEditorSettings;

    /** The settings of the Epos tracks editor: spawnable actors, camera, animation, default section duration. */
    FTestTracksEditorSettings TracksEditorSettings;

    /** The setting of the board tracks: sections on one row. */
    TTestSettingsGuard<UEposTracksSettings> TracksSettings;

    /** The naming convention settings. */
    FTestNamingConventionSettings NamingSettings;

    /** The settings of the creation of a storyboard: "IntegrationStoryboard" in the sandbox folder, in the current level. */
    FTestStoryboardSettings StoryboardSettings;

    /** The history of the actors selected by the user, emptied for the test. */
    FTestSelectionHistory SelectionHistory;

    /** The folder of the assets: /Automation/EposSequenceEditorTests. Its Root is the root board. */
    FTestStoryboardSandbox Sandbox;

    /** The world of the editor, restored on destruction. */
    FTestEditorWorldScope WorldScope;

    /** The test level viewport client of AddCameraWithAnimation(), or null before its first call. */
    TUniquePtr<FTestLevelViewportClient> Viewport;

    /** The root board: the storyboard asset; null before CreateRoot(). */
    UBoardSequence* Root = nullptr;

    /** The boards played by the root board, in the order of their sections. */
    TArray<UBoardSequence*> Boards;

    /** The section of the root board playing each board of Boards. */
    TArray<UMovieSceneSubSection*> BoardSections;

    /** The shots played by the boards: the ones of Boards[0] in the order of their sections, then the ones of Boards[1]... */
    TArray<UShotSequence*> Shots;

    /** The section, in its board, playing each shot of Shots. */
    TArray<UMovieSceneSubSection*> ShotSections;

    /** The bare Sequencer of OpenInSequencer(), or null. Declared after the assets and the world: closed before they are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;

    /** The real editor of OpenInEditor() and OpenAssetInEditor(), or null. Declared after the assets and the world: closed before they are destroyed. */
    TUniquePtr<FTestSequenceEditorToolkit> Editor;

private:
    /** The index, in Boards, of the board playing each shot of Shots. */
    TArray<int32> ShotBoardIndices;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
