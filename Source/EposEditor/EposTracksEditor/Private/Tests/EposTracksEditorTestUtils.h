// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "CineCameraSettings.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "Factories/Factory.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "Layout/Children.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Misc/FeedbackContext.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "Misc/LevelSequenceEditorSpawnRegister.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerSettings.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposSequenceHelpers.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "NoteTrack/MovieSceneNoteSection.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationFactory.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerCell.h"
#include "OdysseyLayerStack.h"
#include "Settings/EposTracksEditorSettings.h"
#include "Settings/EposTracksSettings.h"
#include "Settings/NamingConventionSettings.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "StoryNote.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Flags of the automation tests hosted by the Epos tracks editor. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Tick resolution of the test sequences: 1000 ticks per displayed frame. */
inline const FFrameRate TestTickRate( 24000, 1 );

/** Display rate of the test sequences. */
inline const FFrameRate TestDisplayRate( 24, 1 );

/** Number of ticks of one displayed frame of a test sequence. */
inline constexpr int32 TestTicksPerFrame = 1000;

/** Convert a number of displayed frames of a test sequence to its number of ticks. */
inline constexpr int32
FramesToTicks( int32 Frames )
{
    return Frames * TestTicksPerFrame;
}

/** Return the tick of a displayed frame of a test sequence. */
inline FFrameNumber
FrameToTick( int32 Frame )
{
    return FFrameNumber( Frame * TestTicksPerFrame );
}

/** Return the range of ticks [StartFrame, EndFrame) of a test sequence, given in displayed frames. */
inline TRange<FFrameNumber>
FramesToRange( int32 StartFrame, int32 EndFrame )
{
    return TRange<FFrameNumber>( FrameToTick( StartFrame ), FrameToTick( EndFrame ) );
}

/** How a test sequence is known by the editor. */
enum class ETestSequenceKind
{
    /** Transient object in a transient package: not an asset. A board of this kind is never found as the parent of a sequence. */
    Transient,
    /** Object in a package never saved, declared to the asset registry: found as the parent of the sequences of its sections. */
    InMemoryAsset,
};

/**
 * Creates the boards and the shots of a test, and destroys them on destruction.
 *
 * No asset is written on disk.
 */
struct FTestSequences
{
    FTestSequences() = default;

    ~FTestSequences()
    {
        for( UMovieSceneSequence* Sequence : InMemoryAssets )
        {
            FAssetRegistryModule::AssetDeleted( Sequence );
            Sequence->GetPackage()->SetDirtyFlag( false );
        }

        for( UMovieSceneSequence* Sequence : Sequences )
        {
            Sequence->ClearFlags( RF_Public | RF_Standalone );
            Sequence->MarkAsGarbage();
        }
    }

    FTestSequences( const FTestSequences& ) = delete;
    FTestSequences& operator=( const FTestSequences& ) = delete;

    /** Create a board with an empty board track, like the factory of the boards does, in its own package. */
    UBoardSequence* CreateBoard( ETestSequenceKind Kind = ETestSequenceKind::Transient )
    {
        UBoardSequence* Board = NewObject<UBoardSequence>( CreateTestPackage( TEXT( "Board" ), Kind ), TEXT( "TestBoard" ), GetObjectFlags( Kind ) );
        Board->Initialize( TestTickRate, TestDisplayRate );
        Board->GetMovieScene()->AddTrack<UMovieSceneCinematicBoardTrack>();
        Register( Board, Kind );

        return Board;
    }

    /** Create an empty shot, like the factory of the shots does, in its own package. */
    UShotSequence* CreateShot( ETestSequenceKind Kind = ETestSequenceKind::Transient )
    {
        UShotSequence* Shot = NewObject<UShotSequence>( CreateTestPackage( TEXT( "Shot" ), Kind ), TEXT( "TestShot" ), GetObjectFlags( Kind ) );
        Shot->Initialize( TestTickRate, TestDisplayRate );
        Register( Shot, Kind );

        return Shot;
    }

    /** Return the board track of a test board. */
    static UMovieSceneCinematicBoardTrack* GetBoardTrack( const UBoardSequence* Board )
    {
        return Board->GetMovieScene()->FindTrack<UMovieSceneCinematicBoardTrack>();
    }

    /**
     * Add a section playing a sequence to the board track of a test board.
     *
     * @param Board             The board receiving the section.
     * @param Sequence          The board or shot the new section plays.
     * @param StartFrame        The first displayed frame of the new section.
     * @param DurationInFrames  The duration of the new section, in displayed frames.
     * @return                  The new section, or null if it is not created.
     */
    static UMovieSceneSubSection* AddSection( UBoardSequence* Board, UMovieSceneSequence* Sequence, int32 StartFrame, int32 DurationInFrames )
    {
        return GetBoardTrack( Board )->AddSequence( Sequence, FrameToTick( StartFrame ), FramesToTicks( DurationInFrames ) );
    }

private:
    static UPackage* CreateTestPackage( const TCHAR* BaseName, ETestSequenceKind Kind )
    {
        const FString PackageName = FString::Printf( TEXT( "/Temp/EposTracksEditorTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
        UPackage* Package = CreatePackage( *PackageName );
        if( Kind == ETestSequenceKind::Transient )
        {
            Package->SetFlags( RF_Transient );
        }

        return Package;
    }

    static EObjectFlags GetObjectFlags( ETestSequenceKind Kind )
    {
        return RF_Public | RF_Standalone | RF_Transactional | ( Kind == ETestSequenceKind::Transient ? RF_Transient : RF_NoFlags );
    }

    void Register( UMovieSceneSequence* Sequence, ETestSequenceKind Kind )
    {
        Sequences.Add( Sequence );
        if( Kind == ETestSequenceKind::InMemoryAsset )
        {
            FAssetRegistryModule::AssetCreated( Sequence );
            InMemoryAssets.Add( Sequence );
        }
    }

private:
    /** Every sequence created: flagged RF_Standalone, so alive until the destruction. */
    TArray<UMovieSceneSequence*> Sequences;

    /** The sequences declared to the asset registry. */
    TArray<UMovieSceneSequence*> InMemoryAssets;
};

/**
 * Gives a known way to arrange the sections of the new board tracks, and restores the one of the user on destruction.
 *
 * Nothing is saved to the configuration file. A board track reads this setting when it is created.
 */
struct FTestArrangeSectionsSetting
{
    explicit FTestArrangeSectionsSetting( EArrangeSections ArrangeSections )
        : Settings( GetMutableDefault<UEposTracksSettings>() )
        , PreviousArrangeSections( Settings->BoardTrackSettings.ArrangeSections )
    {
        Settings->BoardTrackSettings.ArrangeSections = ArrangeSections;
    }

    ~FTestArrangeSectionsSetting()
    {
        Settings->BoardTrackSettings.ArrangeSections = PreviousArrangeSections;
    }

    FTestArrangeSectionsSetting( const FTestArrangeSectionsSetting& ) = delete;
    FTestArrangeSectionsSetting& operator=( const FTestArrangeSectionsSetting& ) = delete;

private:
    UEposTracksSettings* Settings;
    EArrangeSections PreviousArrangeSections;
};

/**
 * A Sequencer opened on a test sequence without any asset editor, closed on destruction.
 *
 * It plays in the world of the editor. Its settings are stored under their own name: the settings of the Epos sequence editor of the user are not touched.
 */
struct FTestBareSequencer
{
    explicit FTestBareSequencer( UMovieSceneSequence* RootSequence )
    {
        FSequencerInitParams InitParams;
        InitParams.RootSequence = RootSequence;
        InitParams.PlaybackContext = GEditor->GetEditorWorldContext().World();
        InitParams.ViewParams.UniqueName = TEXT( "EposTracksEditorTests" );

        Sequencer = FModuleManager::LoadModuleChecked<ISequencerModule>( TEXT( "Sequencer" ) ).CreateSequencer( InitParams );
    }

    ~FTestBareSequencer()
    {
        Close();
    }

    FTestBareSequencer( const FTestBareSequencer& ) = delete;
    FTestBareSequencer& operator=( const FTestBareSequencer& ) = delete;

    /** Close the Sequencer and release it. */
    void Close()
    {
        if( Sequencer.IsValid() )
        {
            Sequencer->Close();
            Sequencer.Reset();
        }
    }

    /** The Sequencer, null once closed. */
    TSharedPtr<ISequencer> Sequencer;
};

/**
 * A hierarchy of empty test sequences played by a Sequencer opened on the root board:
 *
 *   RootBoard:   [0, 24) NestedBoard    [24, 48) Shot
 *   NestedBoard: [0, 24) NestedShot
 *
 * Every shot lasts 24 frames and holds nothing. No sequence is an asset: adding a section resizes no parent board.
 *
 * A fixture adding content to the shots derives from it: it calls Refresh() once the content is added,
 * and closes the Sequencer (BareSequencer.Reset()) in its destructor when the Sequencer must be closed before its own members are destroyed.
 */
struct FTestBoardHierarchy
{
    FTestBoardHierarchy()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        NestedShot = Sequences.CreateShot();
        NestedShot->Resize( FramesToTicks( 24 ) );
        Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 24 ) );

        NestedBoard = Sequences.CreateBoard();
        NestedShotSection = FTestSequences::AddSection( NestedBoard, NestedShot, 0, 24 );

        RootBoard = Sequences.CreateBoard();
        NestedBoardSection = FTestSequences::AddSection( RootBoard, NestedBoard, 0, 24 );
        ShotSection = FTestSequences::AddSection( RootBoard, Shot, 24, 24 );

        BareSequencer = MakeUnique<FTestBareSequencer>( RootBoard );
        Refresh();
    }

    FTestBoardHierarchy( const FTestBoardHierarchy& ) = delete;
    FTestBoardHierarchy& operator=( const FTestBoardHierarchy& ) = delete;

    /** Return whether the sections are created, the Sequencer is opened and its hierarchy is compiled with the 3 played sequences. */
    bool IsBuilt() const
    {
        if( !NestedShotSection || !NestedBoardSection || !ShotSection )
        {
            return false;
        }

        if( !BareSequencer.IsValid() || !BareSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        // Without compiled hierarchy, the helpers return nothing and the tools refuse everything: a test expecting nothing or a refusal would pass without testing anything
        const FMovieSceneSequenceHierarchy* CompiledHierarchy = BareSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();

        return CompiledHierarchy && CompiledHierarchy->FindSubData( GetNestedBoardID() ) && CompiledHierarchy->FindSubData( GetShotID() ) && CompiledHierarchy->FindSubData( GetNestedShotID() );
    }

    /** Make the Sequencer compile the hierarchy again: to call after a change of the sequences. */
    void Refresh()
    {
        if( BareSequencer.IsValid() && BareSequencer->Sequencer.IsValid() )
        {
            BareSequencer->Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
            BareSequencer->Sequencer->ForceEvaluate();
        }
    }

    /** Return the Sequencer playing the root board, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return BareSequencer->Sequencer.Get();
    }

    /** Return the player of the hierarchy. */
    IMovieScenePlayer& GetPlayer() const
    {
        return *BareSequencer->Sequencer;
    }

    /** Return the id of NestedBoard in the hierarchy: the engine gives a sequence played by the root the id of its section. */
    FMovieSceneSequenceID GetNestedBoardID() const
    {
        return NestedBoardSection->GetSequenceID();
    }

    /** Return the id of Shot in the hierarchy: the engine gives a sequence played by the root the id of its section. */
    FMovieSceneSequenceID GetShotID() const
    {
        return ShotSection->GetSequenceID();
    }

    /** Return the id of NestedShot in the hierarchy: the engine combines the id of its section with the id of the section of its parent. */
    FMovieSceneSequenceID GetNestedShotID() const
    {
        return NestedShotSection->GetSequenceID().AccumulateParentID( NestedBoardSection->GetSequenceID() );
    }

    FTestArrangeSectionsSetting ArrangeSections;
    FTestSequences Sequences;

    UBoardSequence* RootBoard = nullptr;
    UBoardSequence* NestedBoard = nullptr;
    UShotSequence* Shot = nullptr;
    UShotSequence* NestedShot = nullptr;

    UMovieSceneSubSection* NestedBoardSection = nullptr;
    UMovieSceneSubSection* ShotSection = nullptr;
    UMovieSceneSubSection* NestedShotSection = nullptr;

    /** Declared last: the Sequencer is closed before the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;
};

/**
 * A transient test board whose board track holds two shots in a row:
 * the first shot over the frames 0 to 48, the following shot over the frames 48 to 72.
 *
 * The section of the first shot has a second take: a shot of 24 frames, which the section does not play.
 * Like the shots inserted in a board by the editor, the playback range of each shot has the duration of its section;
 * the shots hold no track. Nothing of it is created inside a transaction.
 */
struct FTestTakeBoard
{
    explicit FTestTakeBoard( FTestSequences& Sequences )
    {
        Board = Sequences.CreateBoard();
        FirstShot = CreateShot( Sequences, 48 );
        TakeShot = CreateShot( Sequences, 24 );
        Section = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, FirstShot, 0, 48 ) );
        FollowingSection = FTestSequences::AddSection( Board, CreateShot( Sequences, 24 ), 48, 24 );
        if( Section )
        {
            Section->AddTake( FBoardSectionTake( TakeShot ) );
        }
    }

    /** Return the message of the error raised when the board of a test is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "One of the two sections of the test board is not created: the test cannot run" );
    }

    /** Create a transient shot without any track, whose playback range has a duration given in displayed frames. */
    static UShotSequence* CreateShot( FTestSequences& Sequences, int32 DurationInFrames )
    {
        UShotSequence* Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( DurationInFrames ) );

        return Shot;
    }

    /** Return true if the two sections of the board are created. */
    bool IsValid() const
    {
        return Section && FollowingSection;
    }

    /** The board. */
    UBoardSequence* Board = nullptr;

    /** The shot of 48 frames the first section plays: its first take. */
    UShotSequence* FirstShot = nullptr;

    /** The shot of 24 frames which is the second take of the first section. */
    UShotSequence* TakeShot = nullptr;

    /** The first section, over the frames 0 to 48, or null if it is not created. */
    UMovieSceneCinematicBoardSection* Section = nullptr;

    /** The section following the first one, over the frames 48 to 72, or null if it is not created. */
    UMovieSceneSubSection* FollowingSection = nullptr;
};

/**
 * Create a test shot of 48 frames holding an empty note track.
 *
 * @param Sequences     The fixture destroying the shot at the end of the test.
 * @param Kind          How the shot is known by the editor.
 * @param OutNoteTrack  The note track of the shot, or null if it is not created.
 * @return              The shot.
 */
inline UShotSequence*
CreateTestShotWithNoteTrack( FTestSequences& Sequences, ETestSequenceKind Kind, UMovieSceneNoteTrack*& OutNoteTrack )
{
    UShotSequence* Shot = Sequences.CreateShot( Kind );
    Shot->Resize( FramesToTicks( 48 ) );
    OutNoteTrack = Shot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();

    return Shot;
}

/**
 * Add to a note track a section holding a new transient note.
 *
 * @param NoteTrack         The note track receiving the section.
 * @param StartFrame        The first displayed frame of the new section.
 * @param DurationInFrames  The duration of the new section, in displayed frames.
 * @return                  The new section, or null if it is not created.
 */
inline UMovieSceneSection*
AddTestNote( UMovieSceneNoteTrack* NoteTrack, int32 StartFrame, int32 DurationInFrames )
{
    return NoteTrack->AddNewNote( NewObject<UStoryNote>(), FrameToTick( StartFrame ), FramesToTicks( DurationInFrames ) );
}

/** Return the note tracks of the movie scene of a sequence. */
inline TArray<UMovieSceneNoteTrack*>
FindTestNoteTracks( const UMovieSceneSequence* Sequence )
{
    TArray<UMovieSceneNoteTrack*> NoteTracks;
    const TArray<UMovieSceneTrack*>& Tracks = Sequence->GetMovieScene()->GetTracks();
    for( UMovieSceneTrack* Track : Tracks )
    {
        if( UMovieSceneNoteTrack* NoteTrack = Cast<UMovieSceneNoteTrack>( Track ) )
        {
            NoteTracks.Add( NoteTrack );
        }
    }

    return NoteTracks;
}

/** Return the section of a note track holding exactly one section, or null (also for a null track). */
inline UMovieSceneNoteSection*
GetOnlyNoteSection( const UMovieSceneNoteTrack* NoteTrack )
{
    if( !NoteTrack )
    {
        return nullptr;
    }

    const TArray<UMovieSceneSection*>& NoteSections = NoteTrack->GetAllSections();

    return NoteSections.Num() == 1 ? Cast<UMovieSceneNoteSection>( NoteSections[0] ) : nullptr;
}

/** Return the note section of a sequence having one note track which holds one section, or null in any other case. */
inline UMovieSceneNoteSection*
GetOnlyNoteSection( const UMovieSceneSequence* Sequence )
{
    const TArray<UMovieSceneNoteTrack*> NoteTracks = FindTestNoteTracks( Sequence );

    return NoteTracks.Num() == 1 ? GetOnlyNoteSection( NoteTracks[0] ) : nullptr;
}

/** Spawns transient actors in the world of the editor, and destroys them on destruction. */
struct FTestEditorActors
{
    FTestEditorActors() = default;

    ~FTestEditorActors()
    {
        for( AActor* Actor : Actors )
        {
            if( IsValid( Actor ) )
            {
                Actor->GetWorld()->DestroyActor( Actor );
            }
        }
    }

    FTestEditorActors( const FTestEditorActors& ) = delete;
    FTestEditorActors& operator=( const FTestEditorActors& ) = delete;

    /** Return the world of the editor. */
    static UWorld* GetWorld()
    {
        return GEditor->GetEditorWorldContext().World();
    }

    /** Spawn a transient actor of a class in the world of the editor, or return null if it is not spawned. */
    template<typename ActorType>
    ActorType* Spawn()
    {
        FActorSpawnParameters SpawnParameters;
        SpawnParameters.ObjectFlags = RF_Transient;

        ActorType* Actor = GetWorld()->SpawnActor<ActorType>( SpawnParameters );
        if( Actor )
        {
            Actors.Add( Actor );
        }

        return Actor;
    }

private:
    TArray<AActor*> Actors;
};

/**
 * Keeps the world of the editor as it is before a test of the tools, and restores it on destruction.
 *
 * The tools of the Epos tracks editor spawn actors in the world of the editor, select them and open transactions.
 * On destruction, this fixture:
 * - destroys every actor of the world of the editor which did not exist when the fixture was created;
 * - forgets the transactions of the editor, which refer to the objects of the test;
 * - selects again the actors which were selected when the fixture was created;
 * - gives back to the package of the world its modified state.
 *
 * How to use it: declare it after FTestSequences and before the Sequencer of the test (FTestSpawningSequencer),
 * so that the Sequencer is closed first (its spawned actors are destroyed by its spawn register) and the sequences are destroyed last.
 *
 * Limits: the folders of the actors created by the tools in the outliner of the world are not removed (they hold no actor and are not saved).
 */
struct FTestEditorWorldScope
{
    FTestEditorWorldScope()
        : World( GEditor->GetEditorWorldContext().World() )
        , bWasWorldPackageDirty( World->GetPackage()->IsDirty() )
    {
        for( TActorIterator<AActor> ActorIterator( World ); ActorIterator; ++ActorIterator )
        {
            PreviousActors.Add( *ActorIterator );
        }

        for( FSelectionIterator SelectionIterator( GEditor->GetSelectedActorIterator() ); SelectionIterator; ++SelectionIterator )
        {
            PreviousSelection.Add( Cast<AActor>( *SelectionIterator ) );
        }
    }

    ~FTestEditorWorldScope()
    {
        GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );

        for( AActor* Actor : GetNewActors() )
        {
            World->DestroyActor( Actor );
        }

        // The transactions opened by the tools hold the objects of the test
        GEditor->ResetTransaction( FText::FromString( TEXT( "Test of the Epos tracks editor" ) ) );

        for( const TWeakObjectPtr<AActor>& Actor : PreviousSelection )
        {
            if( Actor.IsValid() )
            {
                GEditor->SelectActor( Actor.Get(), /* bInSelected */ true, /* bNotify */ false );
            }
        }
        GEditor->NoteSelectionChange();

        World->GetPackage()->SetDirtyFlag( bWasWorldPackageDirty );
    }

    FTestEditorWorldScope( const FTestEditorWorldScope& ) = delete;
    FTestEditorWorldScope& operator=( const FTestEditorWorldScope& ) = delete;

    /** Return the actors of the world of the editor which did not exist when the fixture was created. */
    TArray<AActor*> GetNewActors() const
    {
        TArray<AActor*> NewActors;
        for( TActorIterator<AActor> ActorIterator( World ); ActorIterator; ++ActorIterator )
        {
            AActor* Actor = *ActorIterator;
            if( IsValid( Actor ) && !PreviousActors.Contains( Actor ) )
            {
                NewActors.Add( Actor );
            }
        }

        return NewActors;
    }

    /** Return the actors of a class of the world of the editor which did not exist when the fixture was created. */
    template<typename ActorType>
    TArray<ActorType*> GetNewActorsOfClass() const
    {
        TArray<ActorType*> NewActorsOfClass;
        for( AActor* Actor : GetNewActors() )
        {
            if( ActorType* TypedActor = Cast<ActorType>( Actor ) )
            {
                NewActorsOfClass.Add( TypedActor );
            }
        }

        return NewActorsOfClass;
    }

    /** The world of the editor. */
    UWorld* World;

private:
    /** The actors of the world when the fixture was created. */
    TSet<TWeakObjectPtr<AActor>> PreviousActors;

    /** The actors selected when the fixture was created. */
    TArray<TWeakObjectPtr<AActor>> PreviousSelection;

    /** Whether the package of the world was modified when the fixture was created. */
    bool bWasWorldPackageDirty;
};

/**
 * A level viewport client without any viewport, made the current one of the editor, with a known view; the previous current one is restored on destruction.
 *
 * It works without rendering. The tools of the cameras read it through GCurrentLevelEditingViewportClient:
 * they spawn the cameras and the animations in its world (the world of the editor) at its view location and rotation,
 * snap a camera to its view, and lock a camera to it (pilot) or unlock it (eject).
 * Like the level viewports of the editor, it is a perspective view which allows the cinematic control.
 *
 * How to use it: declare it before the Sequencer of the test. Change the view with Client->SetViewLocation() and Client->SetViewRotation().
 * Ask Client->IsActorLocked( Camera ) to know whether a camera is piloted.
 *
 * Limits: no SLevelViewport and no FViewport exist, so nothing is drawn, and the tools reading the size of the viewport,
 * its widget or the active level viewport of the level editor module are not covered.
 */
struct FTestLevelViewportClient
{
    /**
     * @param ViewLocation  The location of the view.
     * @param ViewRotation  The rotation of the view.
     * @param ViewFOV       The horizontal field of view of the view, in degrees.
     */
    explicit FTestLevelViewportClient( const FVector& ViewLocation = FVector( 100., 200., 300. ), const FRotator& ViewRotation = FRotator( 0., 90., 0. ), float ViewFOV = 60.f )
        : Client( MakeShared<FLevelEditorViewportClient>( TSharedPtr<SLevelViewport>() ) )
        , CurrentClientGuard( GCurrentLevelEditingViewportClient, &Client.Get() )
    {
        Client->SetViewLocation( ViewLocation );
        Client->SetViewRotation( ViewRotation );
        Client->ViewFOV = ViewFOV;
        Client->FOVAngle = ViewFOV;
        Client->SetAllowCinematicControl( true );
    }

    FTestLevelViewportClient( const FTestLevelViewportClient& ) = delete;
    FTestLevelViewportClient& operator=( const FTestLevelViewportClient& ) = delete;

    /** The viewport client: the current one of the editor while the fixture exists. */
    TSharedRef<FLevelEditorViewportClient> Client;

private:
    /** Restores the previous current viewport client: destroyed before the client. */
    TGuardValue<FLevelEditorViewportClient*> CurrentClientGuard;
};

/**
 * Gives known values to the settings of the Epos tracks editor, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file: change a value through Settings-><member>, never through
 * UEposTracksEditorSettings::SetDefaultSectionDuration() nor a property edition, which save the file.
 *
 * The values:
 * - the cameras and the animations are created as spawnables;
 * - camera: sensor 36 x 24 mm (aspect ratio 1.5), focal length 18 mm inside a lens from 4 to 1000 mm (horizontal field of view 90 degrees),
 *   aperture 2.8 inside a lens from 1.2 to 22, default focus settings;
 * - animation actor: no safe margin, relative scaling (100, 100);
 * - animation asset: 48 x 32 pixels, BGRA8, 24 frames per second, one raster layer, no background layer;
 * - default duration of a new section: 2 seconds (48 frames of a test sequence);
 * - board track: default section colors, the time goes to the start of the section after a creation.
 */
struct FTestTracksEditorSettings
{
    FTestTracksEditorSettings()
        : Settings( GetMutableDefault<UEposTracksEditorSettings>() )
        , bPreviousSpawnable( Settings->bSpawnable )
        , PreviousCameraSettings( Settings->CameraSettings )
        , PreviousAnimationActorSettings( Settings->AnimationActorSettings )
        , PreviousAnimationSettings( Settings->AnimationSettings )
        , PreviousDefaultSectionDuration( Settings->DefaultSectionDuration )
        , PreviousBoardTrackSettings( Settings->BoardTrackSettings )
    {
        Settings->bSpawnable = true;

        FCameraSettings CameraSettings;
        CameraSettings.Filmback.SensorWidth = 36.f;
        CameraSettings.Filmback.SensorHeight = 24.f;
        CameraSettings.Filmback.SensorAspectRatio = 1.5f;
        CameraSettings.LensSettings.MinFocalLength = 4.f;
        CameraSettings.LensSettings.MaxFocalLength = 1000.f;
        CameraSettings.LensSettings.MinFStop = 1.2f;
        CameraSettings.LensSettings.MaxFStop = 22.f;
        CameraSettings.LensSettings.SqueezeFactor = 1.f;
        CameraSettings.CurrentFocalLength = 18.f;
        CameraSettings.CurrentAperture = 2.8f;
#if WITH_EDITORONLY_DATA
        CameraSettings.CurrentHorizontalFOV = 90.f;
#endif
        Settings->CameraSettings = CameraSettings;

        Settings->AnimationActorSettings.SafeMargin = 0.f;
        Settings->AnimationActorSettings.RelativeScaling = FVector2D( 100., 100. );

        Settings->AnimationSettings.Width = 48;
        Settings->AnimationSettings.Height = 32;
        Settings->AnimationSettings.Format = EOdysseyAnimationFormat::BGRA8;
        Settings->AnimationSettings.FrameRate = FFrameRate( 24, 1 );
        Settings->AnimationSettings.AddLayerBackground = false;
        Settings->AnimationSettings.LayerBackgroundColor = FLinearColor::White;
        Settings->AnimationSettings.DefaultLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();

        Settings->DefaultSectionDuration = 2.f;

        Settings->BoardTrackSettings = FBoardSectionSettings();
    }

    ~FTestTracksEditorSettings()
    {
        Settings->bSpawnable = bPreviousSpawnable;
        Settings->CameraSettings = PreviousCameraSettings;
        Settings->AnimationActorSettings = PreviousAnimationActorSettings;
        Settings->AnimationSettings = PreviousAnimationSettings;
        Settings->DefaultSectionDuration = PreviousDefaultSectionDuration;
        Settings->BoardTrackSettings = PreviousBoardTrackSettings;
    }

    FTestTracksEditorSettings( const FTestTracksEditorSettings& ) = delete;
    FTestTracksEditorSettings& operator=( const FTestTracksEditorSettings& ) = delete;

    /** The settings object of the editor. */
    UEposTracksEditorSettings* Settings;

private:
    bool bPreviousSpawnable;
    FCameraSettings PreviousCameraSettings;
    FOdysseyAnimationActorSettings PreviousAnimationActorSettings;
    FOdysseyAnimationSettings PreviousAnimationSettings;
    float PreviousDefaultSectionDuration;
    FBoardSectionSettings PreviousBoardTrackSettings;
};

/**
 * Gives known values to the naming convention settings, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file. Change a value through Settings-><member>.
 * It is the copy, for this module, of the fixture of the tests of the module EposNamingConvention.
 *
 * Each value differs from its default value, and each number from the other ones of the same kind:
 * - global elements: "GlobalStudio" (GS), "GlobalLicense" (GL), "GlobalProduction" (GP), part "GlobalPart", serie, season 4 on 3 digits, episode 6 on 5 digits;
 * - user: initials "TU";
 * - boards: pattern "tb_{board-index}", index from 7 by steps of 5, on 3 digits;
 * - shots: pattern "ts_{shot-index}_{take-index}", index from 8 by steps of 6, on 5 digits, take from 3 by steps of 2, on 3 digits;
 * - cameras: pattern "tc_{camera-index}", index from 9 by steps of 4, on 3 digits;
 * - animations: pattern "ta_{animation-index}", index from 2 by steps of 3, on 2 digits.
 */
struct FTestNamingConventionSettings
{
    FTestNamingConventionSettings()
        : Settings( GetMutableDefault<UNamingConventionSettings>() )
        , PreviousGlobalNaming( Settings->GlobalNaming )
        , PreviousUserNaming( Settings->UserNaming )
        , PreviousBoardNaming( Settings->BoardNaming )
        , PreviousShotNaming( Settings->ShotNaming )
        , PreviousAnimationNaming( Settings->AnimationNaming )
        , PreviousCameraNaming( Settings->CameraNaming )
    {
        Settings->GlobalNaming.StudioName = TEXT( "GlobalStudio" );
        Settings->GlobalNaming.StudioAcronym = TEXT( "GS" );
        Settings->GlobalNaming.LicenseName = TEXT( "GlobalLicense" );
        Settings->GlobalNaming.LicenseAcronym = TEXT( "GL" );
        Settings->GlobalNaming.ProductionName = TEXT( "GlobalProduction" );
        Settings->GlobalNaming.ProductionAcronym = TEXT( "GP" );
        Settings->GlobalNaming.IsSerie = true;
        Settings->GlobalNaming.Season = 4;
        Settings->GlobalNaming.SeasonNumDigits = 3;
        Settings->GlobalNaming.Episode = 6;
        Settings->GlobalNaming.EpisodeNumDigits = 5;
        Settings->GlobalNaming.Part = TEXT( "GlobalPart" );

        Settings->UserNaming.Initials = TEXT( "TU" );

        Settings->BoardNaming.Pattern = TEXT( "tb_{board-index}" );
        Settings->BoardNaming.IndexFormat.StartNumber = 7;
        Settings->BoardNaming.IndexFormat.Increment = 5;
        Settings->BoardNaming.IndexFormat.NumDigits = 3;

        Settings->ShotNaming.Pattern = TEXT( "ts_{shot-index}_{take-index}" );
        Settings->ShotNaming.IndexFormat.StartNumber = 8;
        Settings->ShotNaming.IndexFormat.Increment = 6;
        Settings->ShotNaming.IndexFormat.NumDigits = 5;
        Settings->ShotNaming.TakeFormat.StartNumber = 3;
        Settings->ShotNaming.TakeFormat.Increment = 2;
        Settings->ShotNaming.TakeFormat.NumDigits = 3;

        Settings->CameraNaming.Pattern = TEXT( "tc_{camera-index}" );
        Settings->CameraNaming.IndexFormat.StartNumber = 9;
        Settings->CameraNaming.IndexFormat.Increment = 4;
        Settings->CameraNaming.IndexFormat.NumDigits = 3;

        Settings->AnimationNaming.Pattern = TEXT( "ta_{animation-index}" );
        Settings->AnimationNaming.IndexFormat.StartNumber = 2;
        Settings->AnimationNaming.IndexFormat.Increment = 3;
        Settings->AnimationNaming.IndexFormat.NumDigits = 2;
    }

    ~FTestNamingConventionSettings()
    {
        Settings->GlobalNaming = PreviousGlobalNaming;
        Settings->UserNaming = PreviousUserNaming;
        Settings->BoardNaming = PreviousBoardNaming;
        Settings->ShotNaming = PreviousShotNaming;
        Settings->AnimationNaming = PreviousAnimationNaming;
        Settings->CameraNaming = PreviousCameraNaming;
    }

    FTestNamingConventionSettings( const FTestNamingConventionSettings& ) = delete;
    FTestNamingConventionSettings& operator=( const FTestNamingConventionSettings& ) = delete;

    /** The settings object of the editor. */
    UNamingConventionSettings* Settings;

private:
    FNamingConventionGlobal PreviousGlobalNaming;
    FNamingConventionUser PreviousUserNaming;
    FNamingConventionBoard PreviousBoardNaming;
    FNamingConventionShot PreviousShotNaming;
    FNamingConventionAnimation PreviousAnimationNaming;
    FNamingConventionCamera PreviousCameraNaming;
};

/**
 * Give to a cine camera a lens which depends on no preset of the project.
 *
 * Sensor 36 x 24 mm, focal length 18 mm, no squeeze, no crop, no overscan:
 * the horizontal field of view is 2 * atan( 36 / ( 2 * 18 ) ) = 90 degrees, and the aspect ratio 36 / 24 = 1.5.
 * At a distance D, the view of the camera is then 2 * D wide and 2 * D / 1.5 high.
 */
inline void
SetTestCameraLens( UCineCameraComponent* CameraComponent )
{
    FCameraFilmbackSettings Filmback;
    Filmback.SensorWidth = 36.f;
    Filmback.SensorHeight = 24.f;
    Filmback.SensorAspectRatio = 1.5f;

    FCameraLensSettings LensSettings;
    LensSettings.MinFocalLength = 4.f;
    LensSettings.MaxFocalLength = 1000.f;
    LensSettings.MinFStop = 1.2f;
    LensSettings.MaxFStop = 22.f;
    LensSettings.SqueezeFactor = 1.f;

    FPlateCropSettings CropSettings;
    CropSettings.AspectRatio = 0.f;

    CameraComponent->SetOverscan( 0.f );
    CameraComponent->SetAsymmetricOverscan( FVector4f::Zero() );
    CameraComponent->SetCropSettings( CropSettings );
    CameraComponent->SetFilmback( Filmback );
    CameraComponent->SetLensSettings( LensSettings );
    CameraComponent->SetCurrentFocalLength( 18.f );
}

/**
 * Spawn a transient cine camera with the test lens (see SetTestCameraLens()) in the world of the editor.
 *
 * @param Actors    The fixture destroying the camera at the end of the test.
 * @param Location  The location of the camera.
 * @param Rotation  The rotation of the camera.
 * @return          The camera, or null if it is not spawned.
 */
inline ACineCameraActor*
SpawnTestCineCamera( FTestEditorActors& Actors, const FVector& Location = FVector::ZeroVector, const FRotator& Rotation = FRotator::ZeroRotator )
{
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>();
    if( !Camera )
    {
        return nullptr;
    }

    Camera->SetActorLocationAndRotation( Location, Rotation );
    SetTestCameraLens( Camera->GetCineCameraComponent() );

    return Camera;
}

/**
 * Spawn a cine camera with a label in the world of the editor.
 *
 * @param Actors    The fixture destroying the camera at the end of the test.
 * @param Label     The label of the camera.
 * @return          The camera, or null if it is not spawned.
 */
inline ACineCameraActor*
SpawnTestLabelledCineCamera( FTestEditorActors& Actors, const TCHAR* Label )
{
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( Camera )
    {
        Camera->SetActorLabel( Label, /* bMarkDirty */ false );
    }

    return Camera;
}

/**
 * Add a binding to a test sequence, and bind an actor of the world of the editor to it.
 *
 * @return  The binding of the actor in the sequence.
 */
inline FGuid
PossessTestActor( UMovieSceneSequence& Sequence, AActor& Actor )
{
    const FGuid Guid = Sequence.GetMovieScene()->AddPossessable( Actor.GetName(), Actor.GetClass() );
    Sequence.BindPossessableObject( Guid, Actor, Actor.GetWorld() );

    return Guid;
}

/** Add the camera cut of a single camera cut track, showing a binding: it starts at the frame 0, and spans the playback range of its shot. */
inline UMovieSceneSingleCameraCutSection*
AddTestSingleCameraCut( UMovieSceneSingleCameraCutTrack& Track, const FGuid& CameraGuid )
{
    return Track.AddNewSingleCameraCut( UE::MovieScene::FRelativeObjectBindingID( CameraGuid ), FrameToTick( 0 ) );
}

/** Return the camera cut of a single camera cut track holding exactly one, or null. */
inline UMovieSceneSingleCameraCutSection*
GetOnlySingleCameraCut( const UMovieSceneSingleCameraCutTrack& Track )
{
    const TArray<UMovieSceneSection*>& Cuts = Track.GetAllSections();

    return Cuts.Num() == 1 ? Cast<UMovieSceneSingleCameraCutSection>( Cuts[0] ) : nullptr;
}

/**
 * Add to a list the text of each visible text block of a widget tree, in the order of the tree, without the empty texts.
 *
 * The texts are read as written in the code, whatever the language of the editor. The widget needs no window: nothing is drawn.
 * The widget of a menu (FMenuBuilder::MakeWidget()) gives the titles of its parts, in upper case like a menu shows them, and the labels of its entries.
 */
inline void
AddTestWidgetTexts( const TSharedRef<SWidget>& Widget, TArray<FString>& OutTexts )
{
    // An entry of a menu holds texts it does not show
    if( !Widget->GetVisibility().IsVisible() )
    {
        return;
    }

    if( Widget->GetType() == FName( TEXT( "STextBlock" ) ) )
    {
        const FString Text = StaticCastSharedRef<STextBlock>( Widget )->GetText().BuildSourceString();
        if( !Text.IsEmpty() )
        {
            OutTexts.Add( Text );
        }
    }

    FChildren* Children = Widget->GetAllChildren();
    for( int32 ChildIndex = 0; Children && ChildIndex < Children->Num(); ++ChildIndex )
    {
        AddTestWidgetTexts( Children->GetChildAt( ChildIndex ), OutTexts );
    }
}

/**
 * Creates the animations of a test, and destroys them on destruction.
 *
 * An animation is created like the factory of the animation assets does (one raster layer holding one cell), without rendering,
 * as a transient object in a transient package: no asset is written on disk nor declared to the asset registry.
 *
 * How to use it: give the animation to the tools creating an animation actor through FAnimationArgs::mAnimation.
 * Without it, the tools create an animation ASSET through the naming convention, next to the root sequence:
 * a Core test must always give its animation.
 *
 * Create() gives an animation holding a cell, CreateWithoutCell() an animation without any frame. Both can be given under a root shot and,
 * since the commit 2c604d41d, under a board: before it, an animation holding a cell under a board crashed the editor run without rendering
 * (see FTestSpawningSequencer; FTestAnimationCutBoard is a fixture with such an animation).
 *
 * Limits: nothing is rendered (the tests run with -nullrhi), so the content of the animation and the thumbnails of the board sections are not covered.
 */
struct FTestAnimations
{
    FTestAnimations() = default;

    ~FTestAnimations()
    {
        for( UOdysseyAnimation* Animation : Animations )
        {
            Animation->ClearFlags( RF_Public | RF_Standalone );
            Animation->MarkAsGarbage();
        }
    }

    FTestAnimations( const FTestAnimations& ) = delete;
    FTestAnimations& operator=( const FTestAnimations& ) = delete;

    /**
     * Create an animation like the factory of the animation assets does: one raster layer holding one cell.
     *
     * Allowed under a board since the commit 2c604d41d (see FTestSpawningSequencer).
     *
     * @param Width     The width of the animation, in pixels.
     * @param Height    The height of the animation, in pixels.
     * @return          The animation, or null if it is not created.
     */
    UOdysseyAnimation* Create( int32 Width = 48, int32 Height = 32 )
    {
        UOdysseyAnimationFactory* AnimationFactory = NewObject<UOdysseyAnimationFactory>();
        AnimationFactory->Width = Width;
        AnimationFactory->Height = Height;
        AnimationFactory->Format = EOdysseyAnimationFormat::BGRA8;
        AnimationFactory->FrameRate = FFrameRate( 24, 1 );
        AnimationFactory->DefaultLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        AnimationFactory->LayerBackgroundColor.Reset();

        const FString PackageName = FString::Printf( TEXT( "/Temp/EposTracksEditorTests/Animation_%s" ), *FGuid::NewGuid().ToString() );
        UPackage* Package = CreatePackage( *PackageName );
        Package->SetFlags( RF_Transient );

        // The creation function of the factory is only reachable through the base class
        UFactory* Factory = AnimationFactory;
        UOdysseyAnimation* Animation = Cast<UOdysseyAnimation>( Factory->FactoryCreateNew( UOdysseyAnimation::StaticClass(), Package, TEXT( "TestAnimation" ), RF_Public | RF_Standalone | RF_Transient, nullptr, GWarn ) );
        if( Animation )
        {
            Animations.Add( Animation );
        }

        return Animation;
    }

    /**
     * Create an animation holding one raster layer without any cell: it has no frame.
     *
     * The timeline section of its animation actor then has no key (no animation cut). It was the only animation allowed under a board
     * before the commit 2c604d41d: use it now only when the test wants an animation without frame.
     *
     * @param Width     The width of the animation, in pixels.
     * @param Height    The height of the animation, in pixels.
     * @return          The animation, or null if it is not created.
     */
    UOdysseyAnimation* CreateWithoutCell( int32 Width = 48, int32 Height = 32 )
    {
        const FString PackageName = FString::Printf( TEXT( "/Temp/EposTracksEditorTests/Animation_%s" ), *FGuid::NewGuid().ToString() );
        UPackage* Package = CreatePackage( *PackageName );
        Package->SetFlags( RF_Transient );

        UOdysseyAnimation* Animation = NewObject<UOdysseyAnimation>( Package, TEXT( "TestAnimation" ), RF_Public | RF_Standalone | RF_Transient | RF_Transactional );
        Animation->Init( Width, Height, EOdysseyAnimationFormat::BGRA8, 24.f );
        UOdysseyLayerStack* LayerStack = Animation->GetLayerStack();
        LayerStack->SetCurrentLayer( LayerStack->AddLayer( UOdysseyAnimationLayerImageRaster::StaticClass() ) );
        Animations.Add( Animation );

        return Animation;
    }

private:
    /** Every animation created: flagged RF_Standalone, so alive until the destruction. */
    TArray<UOdysseyAnimation*> Animations;
};

/**
 * A Sequencer opened on a test sequence without any asset editor, WITH A SPAWN REGISTER, closed on destruction.
 *
 * Unlike FTestBareSequencer, the spawnable cameras and animation actors of the played sequences are really spawned in the world of the editor:
 * the lookups of the spawned actors (ShotSequenceHelpers / BoardSequenceHelpers::GetCameraSpawned, GetAnimationSpawned, ...) return them,
 * and the tools creating spawnables work. The spawned actors are destroyed when the Sequencer is closed.
 *
 * The spawn register is the one of the level sequence editor of the engine (FLevelSequenceEditorSpawnRegister), the base class of
 * the one of the Epos sequence editor (FEposSequenceEditorSpawnRegister, in a private header of the module EposSequenceEditor):
 * what the Epos register adds (piloting again the camera spawned in a viewport whose piloted camera was destroyed) is not covered.
 *
 * Like FTestBareSequencer, it plays in the world of the editor, and the Epos customizations of the boards and of the shots are active on it
 * (it is the current Sequencer of the Epos Blueprint libraries).
 *
 * Its settings are an object of their own name: the settings of the Epos sequence editor of the user are not touched.
 * Each time the fixture is created, they get the default values of the engine, then the values the plugin gives to the Epos sequence editor
 * (section [EposSequencerEditor SequencerSettings] of Config/BaseOdyssey.ini): key all, auto key,
 * auto set track defaults, infinite key areas, play range kept in the section bounds, frames displayed on 4 digits.
 * The outliner of its widget is 600 pixels wide instead of 250: the driven tests (EposTracksEditorDrivenTestUtils.h) click the buttons of its rows.
 * "Auto set track defaults" matters: without it the transform track of a created camera gets no default, and the camera goes to the origin of the world.
 * Nothing is saved by the fixture; a test must not call the setters of the Sequencer or of its settings, which save the configuration file:
 * change a value with SetSetting().
 *
 * How to use it:
 * - on a root shot: FTestSpawningSequencer TestSequencer( Shot ); the tools of ShotSequenceTools then work on Sequencer.Get();
 * - on a board > shot hierarchy: create the board as ETestSequenceKind::InMemoryAsset, add its sections, then open the Sequencer on the board;
 *   the tools of BoardSequenceTools take the section of the shot, or a time inside it;
 * - after any change made without the tools (track, section, binding added by the test), call Refresh() before reading the hierarchy or the spawned actors;
 * - GoToFrame() moves the time: a spawnable is spawned only while the time is inside the section playing its shot;
 * - Focus() enters the sequence of a section of the focused board, FocusRoot() comes back to the root sequence.
 *
 * Declare it after FTestSequences, FTestEditorWorldScope and FTestLevelViewportClient: it must be closed before they are destroyed.
 *
 * Limits:
 * - it is not hosted by a toolkit and not registered to the level editor: no selection synchronization with the outliner,
 *   no "save as", no widget of the viewport;
 * - opened on a BOARD, a shot may hold a timeline section whose animation is null: the section of the board builds no thumbnail for it
 *   (it asserted before the commit cb63ab42c, EPOS-BUG-193; see the tests of the timeline in EposTracksEditorCore_BoardSequenceHelpers_Tests.cpp);
 * - opened on a BOARD, a shot may hold a timeline section whose animation has a cell since the commit 2c604d41d (2026-12-21). Without rendering (-nullrhi),
 *   on each data-changed notification received while the board is focused (Refresh(), or any tool notifying the Sequencer), the section of the board
 *   now builds no thumbnail for the keys of the timeline (CinematicBoardSection.cpp, RebuildAnimationThumbnailDataInternal), and the animation renders nothing
 *   (OdysseyTextureRenderingAbility.cpp, the *_GameThread functions). Before this commit, the render thread dereferenced the null resource of the render target,
 *   which crashed the editor (EPOS-BUG-343, EPOS-BUG-328). Proven by the tests Odyssey.Epos.TracksEditor.ToolsAnimationCut.BoardCreateAnimationCutInsideCellSplitsTheCellAtTheFrameOfTheShot,
 *   BoardHasNextAnimationCutIsTrueBeforeCutOfTheShotUnderTheFrame and BoardGotoNextAnimationCutMovesTheTimeToTheFrameOfTheBoardPlayingTheCut (fixture FTestAnimationCutBoard),
 *   with an animation of FTestAnimations::Create() given to the tool. The animation ASSET the tools create themselves under a board is not proven yet;
 * - nothing is rendered (the tests run with -nullrhi): the thumbnails of the board sections and the content of the animations are not covered.
 */
struct FTestSpawningSequencer
{
    explicit FTestSpawningSequencer( UMovieSceneSequence* RootSequence )
        : SpawnRegister( MakeShared<FLevelSequenceEditorSpawnRegister>() )
    {
        ResetSettings();

        FSequencerInitParams InitParams;
        InitParams.RootSequence = RootSequence;
        // Bound, not set: the Sequencer forgets a playback context which is only a value, and then finds no world to spawn into
        InitParams.PlaybackContext = TAttribute<UObject*>::CreateLambda( []() -> UObject* { return GEditor->GetEditorWorldContext().World(); } );
        InitParams.SpawnRegister = SpawnRegister;
        InitParams.ViewParams.UniqueName = GetSettingsName();

        Sequencer = FModuleManager::LoadModuleChecked<ISequencerModule>( TEXT( "Sequencer" ) ).CreateSequencer( InitParams );
        SpawnRegister->SetSequencer( Sequencer );

        Refresh();
    }

    ~FTestSpawningSequencer()
    {
        Close();
    }

    FTestSpawningSequencer( const FTestSpawningSequencer& ) = delete;
    FTestSpawningSequencer& operator=( const FTestSpawningSequencer& ) = delete;

    /** Close the Sequencer, which destroys its spawned actors, and release it. */
    void Close()
    {
        if( Sequencer.IsValid() )
        {
            Sequencer->Close();
            Sequencer.Reset();
        }
    }

    /** Compile again the hierarchy of the played sequences and evaluate it: to call after a change made without the tools. */
    void Refresh()
    {
        Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        Sequencer->ForceEvaluate();
    }

    /** Move the time to a displayed frame of the focused sequence, and evaluate. */
    void GoToFrame( int32 Frame )
    {
        Sequencer->SetLocalTime( FFrameTime( FrameToTick( Frame ) ) );
        Sequencer->ForceEvaluate();
    }

    /**
     * Focus the sequence played by a section of the focused board, like a double click on the section does.
     *
     * @return  Whether the sequence of the section is now the focused one.
     */
    bool Focus( UMovieSceneSubSection& Section )
    {
        Sequencer->FocusSequenceInstance( Section );
        Sequencer->ForceEvaluate();

        return Sequencer->GetFocusedMovieSceneSequence() == Section.GetSequence();
    }

    /** Focus the root sequence again. */
    void FocusRoot()
    {
        Sequencer->PopToSequenceInstance( MovieSceneSequenceID::Root );
        Sequencer->ForceEvaluate();
    }

    /** Return the Sequencer as the player the helpers of the sequences take. */
    IMovieScenePlayer& GetPlayer() const
    {
        return *Sequencer;
    }

    /** Return the name of the settings object of the Sequencers of this fixture. */
    static const TCHAR* GetSettingsName()
    {
        return TEXT( "EposTracksEditorSpawningTests" );
    }

    /**
     * Give a value to a setting of the Sequencers of this fixture, without saving the configuration file.
     *
     * The value lasts until the next fixture is created.
     *
     * @param PropertyName  The name of the property of USequencerSettings, like "bAutoSetTrackDefaults".
     * @param Value         The value, written like in a configuration file: "true", "KeyAll", "4".
     * @return              Whether the property exists and accepts the value.
     */
    static bool SetSetting( const TCHAR* PropertyName, const TCHAR* Value )
    {
        USequencerSettings* Settings = USequencerSettingsContainer::GetOrCreate<USequencerSettings>( GetSettingsName() );
        const FProperty* Property = USequencerSettings::StaticClass()->FindPropertyByName( PropertyName );

        return Property && Property->ImportText_InContainer( Value, Settings, Settings, PPF_None ) != nullptr;
    }

private:
    /** Give to the settings of the Sequencers of this fixture the default values of the engine, then the values the plugin gives to the Epos sequence editor. */
    static void ResetSettings()
    {
        USequencerSettings* Settings = USequencerSettingsContainer::GetOrCreate<USequencerSettings>( GetSettingsName() );
        const USequencerSettings* DefaultSettings = GetDefault<USequencerSettings>();
        for( TFieldIterator<FProperty> PropertyIterator( USequencerSettings::StaticClass() ); PropertyIterator; ++PropertyIterator )
        {
            PropertyIterator->CopyCompleteValue_InContainer( Settings, DefaultSettings );
        }

        // Section [EposSequencerEditor SequencerSettings] of Config/BaseOdyssey.ini (bKeyInterpPropertiesOnly is not a setting of the engine anymore)
        SetSetting( TEXT( "bShowRangeSlider" ), TEXT( "true" ) );
        SetSetting( TEXT( "bKeepPlayRangeInSectionBounds" ), TEXT( "true" ) );
        SetSetting( TEXT( "ZeroPadFrames" ), TEXT( "4" ) );
        SetSetting( TEXT( "bInfiniteKeyAreas" ), TEXT( "true" ) );
        SetSetting( TEXT( "bAutoSetTrackDefaults" ), TEXT( "true" ) );
        SetSetting( TEXT( "FrameNumberDisplayFormat" ), TEXT( "Frames" ) );
        SetSetting( TEXT( "KeyGroupMode" ), TEXT( "KeyAll" ) );
        SetSetting( TEXT( "AutoChangeMode" ), TEXT( "AutoKey" ) );

        // Wider than the default of the engine (250): in a narrow outliner, the label of the row under the mouse covers the buttons of the row, which the driven tests click
        SetSetting( TEXT( "TreeViewWidth" ), TEXT( "600" ) );
    }

public:

    /** The spawn register of the Sequencer. */
    TSharedRef<FLevelSequenceEditorSpawnRegister> SpawnRegister;

    /** The Sequencer, null once closed. */
    TSharedPtr<ISequencer> Sequencer;
};

/**
 * A root shot of 48 frames played by a Sequencer, holding a camera and one animation actor created by ShotSequenceTools::CreateCameraWithAnimation.
 *
 * The animation runs at 24 frames per second, like the shot: the frame N of the animation is the frame N of the shot.
 * Its timeline section covers the whole shot: [0, 48).
 *
 *   Layer:       one cell of 10 frames: [0, 9]
 *   SecondLayer: only when asked, one cell of the given exposure, starting at the frame 0
 *
 * So the animation has a cut on the frame 0 (start of the cell of Layer) and on the frame 10 (end of the cell of Layer).
 * The cells are set before the animation is given to the tool: the timeline section then starts at the first frame of the animation without offset.
 *
 * The tool creating the camera and the animation actor opens transactions, forgotten when the fixture is destroyed.
 * A test of the kind Undo declares its FTestTransactions BEFORE this fixture: the transactions are then also forgotten before the shot is built.
 */
struct FTestAnimationCutShot
{
    /**
     * @param SecondLayerExposure   The exposure of the cell of a second layer, or 0 to create only one layer.
     */
    explicit FTestAnimationCutShot( int32 SecondLayerExposure = 0 )
    {
        Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        UOdysseyLayerStack* LayerStack = Animation->GetLayerStack();
        Layer = LayerStack->GetCurrentLayer();
        if( !Layer || Layer->GetCells().Num() != 1 )
        {
            return;
        }
        Layer->GetCells()[0]->SetExposure( 10 );

        if( SecondLayerExposure > 0 )
        {
            SecondLayer = LayerStack->AddLayer( UOdysseyAnimationLayerImageRaster::StaticClass() );
            UOdysseyLayerCell* SecondLayerCell = SecondLayer ? SecondLayer->AddCell( SecondLayer->GetDefaultCellClass() ) : nullptr;
            if( !SecondLayerCell )
            {
                return;
            }
            SecondLayerCell->SetExposure( SecondLayerExposure );
        }

        Shot = Sequences.CreateShot();
        Shot->Resize( FramesToTicks( 48 ) );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Shot );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        ShotSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), CameraArgs, AnimationArgs );

        const TArray<FGuid> AnimationBindings = ShotSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), Shot, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            AnimationBinding = AnimationBindings[0];
        }
    }

    FTestAnimationCutShot( const FTestAnimationCutShot& ) = delete;
    FTestAnimationCutShot& operator=( const FTestAnimationCutShot& ) = delete;

    /** Return whether the shot has its animation binding, Layer its cell of 10 frames, and the timeline of the animation its cut on the frame 10. */
    bool IsBuilt() const
    {
        if( !TestSequencer.IsValid() || !AnimationBinding.IsValid() )
        {
            return false;
        }

        const TArray<UOdysseyLayerCell*>& Cells = Layer->GetCells();
        if( Cells.Num() != 1 || Cells[0]->GetExposure() != 10 )
        {
            return false;
        }

        // Without the cuts of the timeline section, the tools find and cut nothing: a test expecting no change would pass without testing anything
        const TArray<FFrameNumber> CutTimes = ShotSequenceHelpers::GetAllAnimationCutTimes( TestSequencer->GetPlayer(), Shot, MovieSceneSequenceID::Root );

        return CutTimes.Contains( FrameToTick( 10 ) );
    }

    /** Return the Sequencer playing the shot, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;
    UOdysseyLayer* Layer = nullptr;
    UOdysseyLayer* SecondLayer = nullptr;
    UShotSequence* Shot = nullptr;

    /** The binding of the animation actor of the shot, invalid if it is not created. */
    FGuid AnimationBinding;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A board played by a Sequencer, whose second shot holds a camera and one animation actor created by BoardSequenceTools::CreateCameraWithAnimation:
 *
 *   Board: [0, 24) EmptyShot    [24, 72) Shot
 *
 * The board stays the focused sequence, and the time is on its frame 24, the start of Shot.
 * The animation runs at 24 frames per second, like the sequences, and its timeline section covers the whole shot: [0, 48) of the shot.
 * The frame N of the animation is the frame N of the shot, which is the frame 24 + N of the board.
 *
 *   Layer: one cell of 10 frames: [0, 9]
 *
 * So the animation has a cut on the frame 0 of the shot (frame 24 of the board) and on the frame 10 of the shot (frame 34 of the board).
 * The cell is set before the animation is given to the tool: the timeline section then starts at the first frame of the animation without offset.
 *
 * The animation holds a cell under a board: it needs the commit 2c604d41d (see FTestSpawningSequencer). The Sequencer was notified
 * with the board focused once the animation actor is created (Refresh()): a test may notify it again, and should after a tool changing the cells.
 *
 * The board and its shots are in-memory assets, like the tools of BoardSequenceTools need. The tool creating the camera and the animation actor
 * opens transactions, forgotten when the fixture is destroyed.
 * A test of the kind Undo declares its FTestTransactions BEFORE this fixture: the transactions are then also forgotten before the board is built.
 */
struct FTestAnimationCutBoard
{
    FTestAnimationCutBoard()
        : ArrangeSections( EArrangeSections::OnOneRow )
    {
        Animation = Animations.Create();
        if( !Animation )
        {
            // Without animation, the tool would create an animation asset
            return;
        }

        Layer = Animation->GetLayerStack()->GetCurrentLayer();
        if( !Layer || Layer->GetCells().Num() != 1 )
        {
            return;
        }
        Layer->GetCells()[0]->SetExposure( 10 );

        Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        UShotSequence* EmptyShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
        EmptyShot->Resize( FramesToTicks( 24 ) );
        Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
        Shot->Resize( FramesToTicks( 48 ) );
        FTestSequences::AddSection( Board, EmptyShot, 0, 24 );
        ShotSection = FTestSequences::AddSection( Board, Shot, 24, 48 );
        if( !ShotSection )
        {
            return;
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Board );
        TestSequencer->GoToFrame( 24 );

        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;
        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animation;
        AnimationArgs.mSpawnable = true;
        BoardSequenceTools::CreateCameraWithAnimation( TestSequencer->Sequencer.Get(), *ShotSection, FrameToTick( 24 ), CameraArgs, AnimationArgs );
        TestSequencer->Refresh();

        const TArray<FGuid> AnimationBindings = BoardSequenceHelpers::GetAnimationBindings( TestSequencer->GetPlayer(), *ShotSection, MovieSceneSequenceID::Root );
        if( AnimationBindings.Num() == 1 )
        {
            AnimationBinding = AnimationBindings[0];
        }
    }

    FTestAnimationCutBoard( const FTestAnimationCutBoard& ) = delete;
    FTestAnimationCutBoard& operator=( const FTestAnimationCutBoard& ) = delete;

    /**
     * Return whether the board is still the focused sequence, the shot has its animation binding, Layer its cell of 10 frames,
     * and the timeline of the animation its 2 cuts, on the frames 0 and 10 of the shot.
     */
    bool IsBuilt() const
    {
        if( !TestSequencer.IsValid() || !AnimationBinding.IsValid() )
        {
            return false;
        }

        if( TestSequencer->Sequencer->GetFocusedMovieSceneSequence() != Board )
        {
            return false;
        }

        const TArray<UOdysseyLayerCell*>& Cells = Layer->GetCells();
        if( Cells.Num() != 1 || Cells[0]->GetExposure() != 10 )
        {
            return false;
        }

        // Without the cuts of the timeline section, the tools find and cut nothing: a test expecting no change would pass without testing anything
        const TArray<FFrameNumber> CutTimes = GetCutTimes();

        return CutTimes.Num() == 2 && CutTimes[0] == FrameToTick( 0 ) && CutTimes[1] == FrameToTick( 10 );
    }

    /** Return the times of the animation cuts of Shot, in ticks of the shot, as found from the frame 30 of the board (frame 6 of the shot). */
    TArray<FFrameNumber> GetCutTimes() const
    {
        return BoardSequenceHelpers::GetAllAnimationCutTimes( TestSequencer->GetPlayer(), Board, MovieSceneSequenceID::Root, FrameToTick( 30 ) );
    }

    /** Return the Sequencer playing the board, as the tools take it. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestArrangeSectionsSetting ArrangeSections;
    FTestSequences Sequences;
    FTestAnimations Animations;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;

    UOdysseyAnimation* Animation = nullptr;
    UOdysseyLayer* Layer = nullptr;
    UBoardSequence* Board = nullptr;
    UShotSequence* Shot = nullptr;

    /** The section of the board playing Shot: [24, 72), or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** The binding of the animation actor of the shot, invalid if it is not created. */
    FGuid AnimationBinding;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
