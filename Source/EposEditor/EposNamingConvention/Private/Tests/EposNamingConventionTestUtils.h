// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Compilation/MovieSceneCompiledDataManager.h"
#include "Engine/World.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "UObject/Package.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Settings/NamingConventionSettings.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace NamingConventionTests
{

/** Flags of the automation tests of the Epos naming convention. */
inline constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/**
 * Give known values to the naming convention settings, and restore the values of the user on destruction.
 *
 * Nothing is saved to the configuration file.
 *
 * Each value differs from its default value, and each number from the other ones of the same kind:
 * - global elements: "GlobalStudio" (GS), "GlobalLicense" (GL), "GlobalProduction" (GP), part "GlobalPart", serie, season 4 on 3 digits, episode 6 on 5 digits;
 * - user: initials "TU";
 * - boards: pattern "tb_{board-index}", index from 7 by steps of 5, on 3 digits;
 * - shots: pattern "ts_{shot-index}_{take-index}", index from 8 by steps of 6, on 5 digits, take from 3 by steps of 2, on 3 digits;
 * - cameras: pattern "tc_{camera-index}", index from 9 by steps of 4, on 3 digits;
 * - animations: pattern "ta_{animation-index}", index from 2 by steps of 3, on 2 digits.
 */
struct FTestNamingSettings
{
    FTestNamingSettings()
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

    ~FTestNamingSettings()
    {
        Settings->GlobalNaming = PreviousGlobalNaming;
        Settings->UserNaming = PreviousUserNaming;
        Settings->BoardNaming = PreviousBoardNaming;
        Settings->ShotNaming = PreviousShotNaming;
        Settings->AnimationNaming = PreviousAnimationNaming;
        Settings->CameraNaming = PreviousCameraNaming;
    }

    FTestNamingSettings( const FTestNamingSettings& ) = delete;
    FTestNamingSettings& operator=( const FTestNamingSettings& ) = delete;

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

/** Create an empty transient package for a test object. */
inline UPackage*
CreateTestPackage( const TCHAR* BaseName )
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/EposNamingConventionTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    Package->SetFlags( RF_Transient );

    return Package;
}

/** Create a transient board named "TestBoard", with the index of its name elements. */
inline UBoardSequence*
CreateTestBoard( int32 Index )
{
    UBoardSequence* Board = NewObject<UBoardSequence>( CreateTestPackage( TEXT( "Board" ) ), TEXT( "TestBoard" ), RF_Transient );
    Board->Initialize( FFrameRate( 24000, 1 ), FFrameRate( 24, 1 ) );
    Board->NameElements.Index = Index;

    return Board;
}

/** Create a transient shot named "TestShot", with the index and the take index of its name elements. */
inline UShotSequence*
CreateTestShot( int32 Index, int32 TakeIndex )
{
    UShotSequence* Shot = NewObject<UShotSequence>( CreateTestPackage( TEXT( "Shot" ) ), TEXT( "TestShot" ), RF_Transient );
    Shot->Initialize( FFrameRate( 24000, 1 ), FFrameRate( 24, 1 ) );
    Shot->NameElements.Index = Index;
    Shot->NameElements.TakeIndex = TakeIndex;

    return Shot;
}

/** Tick resolution of the sequences of a test hierarchy: 1000 ticks per displayed frame. */
inline const FFrameRate TestTickRate( 24000, 1 );

/** Display rate of the sequences of a test hierarchy. */
inline const FFrameRate TestDisplayRate( 24, 1 );

/** Return the tick of a displayed frame of a sequence of a test hierarchy. */
inline FFrameNumber
FrameToTick( int32 Frame )
{
    return FFrameNumber( Frame * 1000 );
}

/**
 * Creates the boards, the shots and the notes of a test hierarchy, and destroys them on destruction.
 *
 * Each object lives in the package whose name the test gives, so that the folders the naming convention reads are known.
 * The packages are transient and never saved: no asset is written on disk, and no object is an asset
 * (adding a section resizes no parent board).
 */
struct FTestSequences
{
    FTestSequences() = default;

    ~FTestSequences()
    {
        for( UObject* Object : Objects )
        {
            Object->ClearFlags( RF_Public | RF_Standalone );
            Object->MarkAsGarbage();
        }
    }

    FTestSequences( const FTestSequences& ) = delete;
    FTestSequences& operator=( const FTestSequences& ) = delete;

    /**
     * Create a board with an empty board track, like the factory of the boards does.
     *
     * @param PackageName   The name of the package of the board, such as "/Temp/EposNamingConventionTests/Case/Board".
     * @param Index         The index of the name elements of the board.
     */
    UBoardSequence* CreateBoard( const TCHAR* PackageName, int32 Index = INDEX_NONE )
    {
        UBoardSequence* Board = NewObject<UBoardSequence>( CreateNamedPackage( PackageName ), NAME_None, RF_Public | RF_Standalone | RF_Transient );
        Board->Initialize( TestTickRate, TestDisplayRate );
        Board->GetMovieScene()->AddTrack<UMovieSceneCinematicBoardTrack>();
        Board->NameElements.Index = Index;
        Objects.Add( Board );

        return Board;
    }

    /**
     * Create an empty shot, like the factory of the shots does.
     *
     * @param PackageName   The name of the package of the shot, such as "/Temp/EposNamingConventionTests/Case/Shot".
     * @param Index         The index of the name elements of the shot.
     * @param TakeIndex     The take index of the name elements of the shot.
     */
    UShotSequence* CreateShot( const TCHAR* PackageName, int32 Index = INDEX_NONE, int32 TakeIndex = INDEX_NONE )
    {
        UShotSequence* Shot = NewObject<UShotSequence>( CreateNamedPackage( PackageName ), NAME_None, RF_Public | RF_Standalone | RF_Transient );
        Shot->Initialize( TestTickRate, TestDisplayRate );
        Shot->NameElements.Index = Index;
        Shot->NameElements.TakeIndex = TakeIndex;
        Objects.Add( Shot );

        return Shot;
    }

    /** Create a note in the package of the given name. */
    UStoryNote* CreateNote( const TCHAR* PackageName )
    {
        UStoryNote* Note = NewObject<UStoryNote>( CreateNamedPackage( PackageName ), NAME_None, RF_Public | RF_Standalone | RF_Transient );
        Objects.Add( Note );

        return Note;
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
    static UMovieSceneCinematicBoardSection* AddSection( UBoardSequence* Board, UMovieSceneSequence* Sequence, int32 StartFrame, int32 DurationInFrames )
    {
        UMovieSceneCinematicBoardTrack* BoardTrack = Board->GetMovieScene()->FindTrack<UMovieSceneCinematicBoardTrack>();

        return Cast<UMovieSceneCinematicBoardSection>( BoardTrack->AddSequence( Sequence, FrameToTick( StartFrame ), DurationInFrames * 1000 ) );
    }

    /** Add a section of 24 frames showing a note to the note track of a test sequence, created if needed. Return the new section. */
    static UMovieSceneSection* AddNoteSection( UMovieSceneSequence* Sequence, UStoryNote* Note )
    {
        UMovieScene* MovieScene = Sequence->GetMovieScene();
        UMovieSceneNoteTrack* NoteTrack = MovieScene->FindTrack<UMovieSceneNoteTrack>();
        if( !NoteTrack )
        {
            NoteTrack = MovieScene->AddTrack<UMovieSceneNoteTrack>();
        }

        return NoteTrack->AddNewNote( Note, FrameToTick( 0 ), 24 * 1000 );
    }

private:
    static UPackage* CreateNamedPackage( const TCHAR* PackageName )
    {
        UPackage* Package = CreatePackage( PackageName );
        Package->SetFlags( RF_Transient );

        return Package;
    }

private:
    /** Every object created: flagged RF_Standalone, so alive until the destruction. */
    TArray<UObject*> Objects;
};

/**
 * A minimal player of a test hierarchy: it compiles the hierarchy of its root sequence, and resolves the bindings in the world of the editor.
 *
 * Build the whole hierarchy before creating the player: a later change of the sequences is not seen.
 * Nothing is evaluated.
 */
struct FTestNamingPlayer : public IMovieScenePlayer
{
    explicit FTestNamingPlayer( UMovieSceneSequence* RootSequence )
    {
        Template.Initialize( *RootSequence, *this, UMovieSceneCompiledDataManager::GetPrecompiledData() );

        // What the engine does when it evaluates a sequence for the first time: without it, no binding is resolved
        const TSharedRef<UE::MovieScene::FSharedPlaybackState> SharedPlaybackState = GetSharedPlaybackState();
        FMovieSceneEvaluationState* EvaluationState = GetEvaluationState();
        EvaluationState->AssignSequence( MovieSceneSequenceID::Root, *RootSequence, SharedPlaybackState );

        const FMovieSceneSequenceHierarchy* Hierarchy = Template.GetHierarchy();
        if( Hierarchy )
        {
            for( const TPair<FMovieSceneSequenceID, FMovieSceneSubSequenceData>& SubSequence : Hierarchy->AllSubSequenceData() )
            {
                UMovieSceneSequence* Sequence = SubSequence.Value.GetSequence();
                if( Sequence )
                {
                    EvaluationState->AssignSequence( SubSequence.Key, *Sequence, SharedPlaybackState );
                }
            }
        }
    }

    FTestNamingPlayer( const FTestNamingPlayer& ) = delete;
    FTestNamingPlayer& operator=( const FTestNamingPlayer& ) = delete;

    /** Return the id a sequence has in the compiled hierarchy, or the invalid id if the hierarchy does not play it. The root is not searched. */
    FMovieSceneSequenceID FindSequenceID( const UMovieSceneSequence* Sequence ) const
    {
        const FMovieSceneSequenceHierarchy* Hierarchy = Template.GetHierarchy();
        if( !Hierarchy )
        {
            return MovieSceneSequenceID::Invalid;
        }

        for( const TPair<FMovieSceneSequenceID, FMovieSceneSubSequenceData>& SubSequence : Hierarchy->AllSubSequenceData() )
        {
            if( SubSequence.Value.GetSequence() == Sequence )
            {
                return SubSequence.Key;
            }
        }

        return MovieSceneSequenceID::Invalid;
    }

    //~ Begin IMovieScenePlayer Interface
    virtual FMovieSceneRootEvaluationTemplateInstance& GetEvaluationTemplate() override
    {
        return Template;
    }

    virtual EMovieScenePlayerStatus::Type GetPlaybackStatus() const override
    {
        return EMovieScenePlayerStatus::Stopped;
    }

    virtual void SetPlaybackStatus( EMovieScenePlayerStatus::Type InPlaybackStatus ) override
    {
    }

    virtual UObject* GetPlaybackContext() const override
    {
        return GWorld;
    }
    //~ End IMovieScenePlayer Interface

private:
    /** The compiled root sequence: it gives the hierarchy and the shared playback state. */
    FMovieSceneRootEvaluationTemplateInstance Template;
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

    /** Spawn a transient actor of a class in the world of the editor, with the given label, or return null if it is not spawned. */
    template<typename ActorType>
    ActorType* Spawn( const TCHAR* Label )
    {
        FActorSpawnParameters SpawnParameters;
        SpawnParameters.ObjectFlags = RF_Transient;

        ActorType* Actor = GWorld->SpawnActor<ActorType>( SpawnParameters );
        if( Actor )
        {
            Actor->SetActorLabel( Label, false );
            Actors.Add( Actor );
        }

        return Actor;
    }

    /** Make a sequence possess an object, and return the new binding, invalid if the object is not possessed. */
    static FGuid Possess( UMovieSceneSequence& Sequence, UObject* Object )
    {
        return Object ? Sequence.CreatePossessable( Object ) : FGuid();
    }

private:
    /** Every actor spawned. */
    TArray<AActor*> Actors;
};

/** Fill the name elements shared by boards and shots with one distinct value per element. */
inline void
SetTestCommonNameElements( FSequenceNameElements& NameElements )
{
    NameElements.StudioName = TEXT( "Studio" );
    NameElements.StudioAcronym = TEXT( "ST" );
    NameElements.LicenseName = TEXT( "License" );
    NameElements.LicenseAcronym = TEXT( "LI" );
    NameElements.ProductionName = TEXT( "Production" );
    NameElements.ProductionAcronym = TEXT( "PR" );
    NameElements.Part = TEXT( "B" );
    NameElements.Initials = TEXT( "XY" );
}

/** The pattern using every text keyword shared by boards and shots. */
inline const TCHAR* TestCommonPattern = TEXT( "{studio-name}|{studio-acronym}|{license-name}|{license-acronym}|{production-name}|{production-acronym}|{part}|{initials}" );

/** The name TestCommonPattern gives with the values of SetTestCommonNameElements(). */
inline const TCHAR* TestCommonName = TEXT( "Studio|ST|License|LI|Production|PR|B|XY" );

} // namespace NamingConventionTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
