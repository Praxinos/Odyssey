// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "Sections/MovieSceneSubSection.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Settings/EposTracksSettings.h"
#include "Shot/ShotSequence.h"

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

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
