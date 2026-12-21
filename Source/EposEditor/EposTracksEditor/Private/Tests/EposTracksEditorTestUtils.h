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
#include "Factories/Factory.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Misc/FeedbackContext.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "Misc/LevelSequenceEditorSpawnRegister.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneSequenceID.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerSettings.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationFactory.h"
#include "OdysseyLayerStack.h"
#include "Settings/EposTracksEditorSettings.h"
#include "Settings/EposTracksSettings.h"
#include "Settings/NamingConventionSettings.h"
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
 * Creates the animations of a test, and destroys them on destruction.
 *
 * An animation is created like the factory of the animation assets does (one raster layer holding one cell), without rendering,
 * as a transient object in a transient package: no asset is written on disk nor declared to the asset registry.
 *
 * How to use it: give the animation to the tools creating an animation actor through FAnimationArgs::mAnimation.
 * Without it, the tools create an animation ASSET through the naming convention, next to the root sequence:
 * a Core test must always give its animation.
 *
 * Under a ROOT SHOT, use Create(). Under a BOARD, use CreateWithoutCell(): see the known crashes of FTestSpawningSequencer.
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
     * Not under a board: see CreateWithoutCell().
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
     * To use under a board: the timeline section of its animation actor then has no key, so the section of the board builds no thumbnail for it
     * (building one needs rendering, and crashes the editor run with -nullrhi).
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
 * - KNOWN CRASH (EPOS-BUG-193): opened on a BOARD, never let a shot hold a timeline section whose animation is null;
 * - KNOWN CRASH without rendering (-nullrhi): opened on a BOARD, never let a shot hold a timeline section whose animation has a cell.
 *   On the next data-changed notification received while the board is focused (Refresh(), or any tool notifying the Sequencer),
 *   the section of the board builds the thumbnail of each key of the timeline: no texture can be built without rendering, and the null texture
 *   is dereferenced (CinematicBoardSection.cpp, RebuildAnimationThumbnailDataInternal). So, under a board, give FTestAnimations::CreateWithoutCell()
 *   to the tools creating an animation actor, and do not let them create the asset of the animation themselves (it has a cell).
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
    }

public:

    /** The spawn register of the Sequencer. */
    TSharedRef<FLevelSequenceEditorSpawnRegister> SpawnRegister;

    /** The Sequencer, null once closed. */
    TSharedPtr<ISequencer> Sequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
