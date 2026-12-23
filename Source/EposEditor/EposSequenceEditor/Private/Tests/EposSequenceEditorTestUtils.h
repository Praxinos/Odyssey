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
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MetaData/DriverIdMetaData.h"
#include "GameFramework/Actor.h"
#include "ILevelEditor.h"
#include "IFilmOverlay.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "Layout/Children.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Misc/FeedbackContext.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "SLevelViewport.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerSettings.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposMovieSceneSequence.h"
#include "EposSequenceEditorToolkit.h"
#include "Export/ImageSequence/ExportImageSequenceSettings.h"
#include "Export/PDF/ExportPDFSettings.h"
#include "FilmOverlayToolkit2.h"
#include "Import/ImportImageSequenceSettings.h"
#include "LayerStack/Layers/LayerImageRaster/OdysseyAnimationLayerImageRaster.h"
#include "Misc/EposSequenceEditorPlaybackContext.h"
#include "Misc/EposSequenceEditorSpawnRegister.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationFactory.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerCell.h"
#include "OdysseyLayerStack.h"
#include "Settings/EposSequenceEditorSettings.h"
#include "Settings/EposTracksEditorSettings.h"
#include "Settings/NamingConventionSettings.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "StoryboardCreationDialog/StoryboardSettings.h"
#include "StoryboardViewport/FilmOverlays.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/Access/EposTracksEditorTestAccess_Exported.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Flags of the automation tests of the Epos sequence editor. */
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

//---
// Helpers of the prototypes (Tests/Core/EposSequenceEditorCore_Spike_Tests.cpp). Remove with them: the other tests use FTestSequences and FTestSpawningSequencer.

/**
 * Create an empty package for a test object.
 *
 * @param BaseName      The start of the name of the package: a unique suffix is added.
 * @param bTransient    Flag the package as transient.
 */
inline UPackage*
CreateTestPackage( const TCHAR* BaseName, bool bTransient = true )
{
    const FString PackageName = FString::Printf( TEXT( "/Temp/EposSequenceEditorTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
    UPackage* Package = CreatePackage( *PackageName );
    if( bTransient )
    {
        Package->SetFlags( RF_Transient );
    }

    return Package;
}

/**
 * Create a board sequence with an empty board track, like the factory of the boards does, in its own package.
 *
 * Only for the prototypes: the other tests create their boards with FTestSequences, which destroys them.
 *
 * @param bTransient    Flag the package and the board as transient.
 */
inline UBoardSequence*
CreateTestBoard( bool bTransient = true )
{
    const EObjectFlags Flags = RF_Public | RF_Standalone | RF_Transactional | ( bTransient ? RF_Transient : RF_NoFlags );
    UBoardSequence* Board = NewObject<UBoardSequence>( CreateTestPackage( TEXT( "Board" ), bTransient ), TEXT( "TestBoard" ), Flags );
    Board->Initialize( TestTickRate, TestDisplayRate );
    Board->GetMovieScene()->AddTrack<UMovieSceneCinematicBoardTrack>();

    return Board;
}

/**
 * Create an empty shot sequence, in its own package.
 *
 * Only for the prototypes: the other tests create their shots with FTestSequences, which destroys them.
 *
 * @param bTransient    Flag the package and the shot as transient.
 */
inline UShotSequence*
CreateTestShot( bool bTransient = true )
{
    const EObjectFlags Flags = RF_Public | RF_Standalone | RF_Transactional | ( bTransient ? RF_Transient : RF_NoFlags );
    UShotSequence* Shot = NewObject<UShotSequence>( CreateTestPackage( TEXT( "Shot" ), bTransient ), TEXT( "TestShot" ), Flags );
    Shot->Initialize( TestTickRate, TestDisplayRate );

    return Shot;
}

/**
 * Add a sequence at the end of the board track of a test board.
 *
 * Only for the prototypes: the other tests add their sections with FTestSequences::AddSection.
 *
 * @param Board             The board receiving the section.
 * @param Sequence          The board or shot the new section plays.
 * @param DurationInFrames  The duration of the new section, in displayed frames.
 * @return                  The new section, or null if it is not created.
 */
inline UMovieSceneSubSection*
AddTestSection( UBoardSequence* Board, UMovieSceneSequence* Sequence, int32 DurationInFrames )
{
    UMovieSceneCinematicBoardTrack* BoardTrack = Board->GetMovieScene()->FindTrack<UMovieSceneCinematicBoardTrack>();
    if( !BoardTrack )
        return nullptr;

    FFrameNumber StartFrame( 0 );
    const TArray<UMovieSceneSection*>& Sections = BoardTrack->GetAllSections();
    if( Sections.Num() > 0 )
    {
        StartFrame = Sections.Last()->GetExclusiveEndFrame();
    }

    return BoardTrack->AddSequence( Sequence, StartFrame, DurationInFrames * TestTicksPerFrame );
}

/** Destroy a test sequence of the prototypes: it no more counts as an asset, and the next garbage collection frees it. */
inline void
DestroyTestSequence( UMovieSceneSequence* Sequence )
{
    if( !Sequence )
        return;

    Sequence->ClearFlags( RF_Public | RF_Standalone );
    Sequence->MarkAsGarbage();
}

/**
 * A Sequencer opened on a test sequence without any asset editor and without spawn register, closed on destruction.
 *
 * Only for the prototypes: the other tests use FTestSpawningSequencer.
 * Its settings are stored under their own name: the settings of the Epos sequence editor of the user are not touched.
 */
struct FTestBareSequencer
{
    explicit FTestBareSequencer( UMovieSceneSequence* RootSequence )
    {
        FSequencerInitParams InitParams;
        InitParams.RootSequence = RootSequence;
        InitParams.PlaybackContext = GEditor->GetEditorWorldContext().World();
        InitParams.ViewParams.UniqueName = TEXT( "EposSequenceEditorTests" );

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

//---
// Sequences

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
 * No asset is written on disk. The in-memory assets are withdrawn from the asset registry on destruction.
 *
 * The board track of a created board arranges its sections the way given to CreateBoard() (on one row by default),
 * whatever the setting of the user is (UEposTracksSettings::BoardTrackSettings): the way is forced on the track, the setting is not touched.
 *
 * How to use it: declare it first in a test, before the fixture of the Sequencer or of the editor, which must be closed before the sequences are destroyed.
 *
 * Limits: the tools creating an asset through the naming convention (insertion of a board or of a shot, clone, take, note, animation asset)
 * put it next to the root sequence, so OUTSIDE any test folder for these sequences: such a test is of the kind Assets and uses FTestStoryboardSandbox.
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

    /**
     * Create a board with an empty board track, like the factory of the boards does, in its own package.
     *
     * @param Kind              How the board is known by the editor.
     * @param ArrangeSections   The way the board track arranges its sections, forced on the track.
     */
    UBoardSequence* CreateBoard( ETestSequenceKind Kind = ETestSequenceKind::Transient, EArrangeSections ArrangeSections = EArrangeSections::OnOneRow )
    {
        UBoardSequence* Board = NewObject<UBoardSequence>( CreateSequencePackage( TEXT( "Board" ), Kind ), TEXT( "TestBoard" ), GetObjectFlags( Kind ) );
        Board->Initialize( TestTickRate, TestDisplayRate );
        Board->GetMovieScene()->AddTrack<UMovieSceneCinematicBoardTrack>()->SetArrangeSections( ArrangeSections );
        Register( Board, Kind );

        return Board;
    }

    /**
     * Create an empty shot, like the factory of the shots does, in its own package.
     *
     * @param Kind              How the shot is known by the editor.
     * @param DurationInFrames  The duration of the playback range of the shot, in displayed frames; 0 keeps the range of a new sequence.
     */
    UShotSequence* CreateShot( ETestSequenceKind Kind = ETestSequenceKind::Transient, int32 DurationInFrames = 0 )
    {
        UShotSequence* Shot = NewObject<UShotSequence>( CreateSequencePackage( TEXT( "Shot" ), Kind ), TEXT( "TestShot" ), GetObjectFlags( Kind ) );
        Shot->Initialize( TestTickRate, TestDisplayRate );
        if( DurationInFrames > 0 )
        {
            Shot->Resize( FramesToTicks( DurationInFrames ) );
        }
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
    static UPackage* CreateSequencePackage( const TCHAR* BaseName, ETestSequenceKind Kind )
    {
        const FString PackageName = FString::Printf( TEXT( "/Temp/EposSequenceEditorTests/%s_%s" ), BaseName, *FGuid::NewGuid().ToString() );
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

//---
// Settings

/**
 * Keeps the values of every property of an object, and gives them back to the object on destruction.
 *
 * Nothing is saved to a configuration file. The properties are the reflected ones (UPROPERTY) of the class of the object and of its parents.
 *
 * How to use it: for a settings object which is not the default object of its class (the settings of a Sequencer:
 * USequencerSettingsContainer::GetOrCreate<USequencerSettings>( Name )). For the settings read through GetDefault<>(), use TTestSettingsGuard.
 *
 * Limits: a member which is not a property is not restored; an object referenced only by a kept value is not protected from the garbage collection;
 * a setter of the object which saves the configuration file (USequencerSettings::Set...()) still saves it: write the members, or use the reflection.
 */
struct FTestObjectPropertiesGuard
{
    explicit FTestObjectPropertiesGuard( UObject* InObject )
        : Object( InObject )
    {
        for( TFieldIterator<FProperty> PropertyIterator( InObject->GetClass() ); PropertyIterator; ++PropertyIterator )
        {
            const FProperty* Property = *PropertyIterator;
            void* Value = Property->AllocateAndInitializeValue();
            Property->CopyCompleteValue( Value, Property->ContainerPtrToValuePtr<void>( InObject ) );
            Values.Emplace( Property, Value );
        }
    }

    ~FTestObjectPropertiesGuard()
    {
        UObject* RestoredObject = Object.Get();
        for( const TPair<const FProperty*, void*>& Value : Values )
        {
            if( RestoredObject )
            {
                Value.Key->CopyCompleteValue( Value.Key->ContainerPtrToValuePtr<void>( RestoredObject ), Value.Value );
            }
            Value.Key->DestroyAndFreeValue( Value.Value );
        }
    }

    FTestObjectPropertiesGuard( const FTestObjectPropertiesGuard& ) = delete;
    FTestObjectPropertiesGuard& operator=( const FTestObjectPropertiesGuard& ) = delete;

private:
    /** The object whose properties are kept. */
    TWeakObjectPtr<UObject> Object;

    /** The value of each property when the fixture was created. */
    TArray<TPair<const FProperty*, void*>> Values;
};

/**
 * Keeps the values of the settings object of a class (its default object), and restores them on destruction.
 *
 * Nothing is saved to the configuration file. It fits any settings class the module reads through GetDefault<>() or GetMutableDefault<>():
 * UEposSequenceEditorSettings, UEposTracksEditorSettings, UEposTracksSettings, UNamingConventionSettings, UExportImageSequenceSettings, UExportPDFSettings,
 * UImportImageSequenceSettings, UStoryboardSettings, UExportImageSequenceUISettings, UImportImageSequenceUISettings, UCurveEditorSettings,
 * ULevelSequenceEditorSettings, UMovieRenderPipelineProjectSettings, UMoviePipelineCommandLineEncoderSettings.
 *
 * How to use it: TTestSettingsGuard<UStoryboardSettings> Guard; Guard.Settings->StoryboardName = TEXT( "Name" );
 * The fixtures below (FTestSequenceEditorSettings, ...) also give known values, which do not depend on the settings of the user: prefer them when they exist.
 *
 * Limits: those of FTestObjectPropertiesGuard. The code under test which saves the settings itself still writes the configuration file:
 * SetThumbnailScaleMultiplier() of the two UI settings classes, UEposTracksEditorSettings::SetDefaultSectionDuration(), the dialogs (export, import, new storyboard),
 * the menu of the storyboard viewport settings and any property edition. Do not test them with this fixture alone.
 */
template<typename SettingsType>
struct TTestSettingsGuard
{
    TTestSettingsGuard()
        : Settings( GetMutableDefault<SettingsType>() )
        , PropertiesGuard( Settings )
    {
    }

    TTestSettingsGuard( const TTestSettingsGuard& ) = delete;
    TTestSettingsGuard& operator=( const TTestSettingsGuard& ) = delete;

    /** The settings object of the editor: change a value through Settings-><member>. */
    SettingsType* Settings;

private:
    /** Restores the values of the user. */
    FTestObjectPropertiesGuard PropertiesGuard;
};

/**
 * Gives to the settings of the Epos sequence editor the values written in the code, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file. Change a value through Settings-><member>.
 *
 * The values:
 * - new boards and new shots: 24000 ticks per second, displayed at 24 frames per second (1000 ticks per displayed frame, like the test sequences);
 * - notes: shown neither in the viewport nor as overlay;
 * - info bar: the default pattern of 3 lines ("{current-frame.in-storyboard}", "{sequence.name} ({current-frame.in-sequence})",
 *   "{subsequence.name} ({current-frame.in-subsequence}) [{start-frame-of-subsequence.in-sequence}-{stop-frame-of-subsequence.in-sequence}]"), separator " - ";
 * - storyboard viewport: playback track, playback controls, sequence infos, actor controls, camera bounds and piloting indication shown,
 *   shade of the camera bounds black at 80 percent.
 */
struct FTestSequenceEditorSettings : TTestSettingsGuard<UEposSequenceEditorSettings>
{
    FTestSequenceEditorSettings()
    {
        Settings->BoardSettings = FBoardSettings();
        Settings->ShotSettings = FShotSettings();
        Settings->NoteSettings = FNoteSettings();
        Settings->InfoBarSettings = FInfoBarSettings();
        Settings->ViewportSettings = FStoryboardViewportSettings();
    }
};

/**
 * Gives known values to the settings of the Epos tracks editor, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file: change a value through Settings-><member>, never through
 * UEposTracksEditorSettings::SetDefaultSectionDuration() nor a property edition, which save the file.
 * It is the copy, for this module, of the fixture of the tests of the module EposTracksEditor.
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
struct FTestTracksEditorSettings : TTestSettingsGuard<UEposTracksEditorSettings>
{
    FTestTracksEditorSettings()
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
struct FTestNamingConventionSettings : TTestSettingsGuard<UNamingConventionSettings>
{
    FTestNamingConventionSettings()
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
};

/**
 * Gives to the settings of the export as an image sequence the options written in the code, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file. Change a value through Settings->Options.<member>.
 * The options: no export path, 1920 x 1080 pixels, lit, PNG, the default pattern of the code, panel index on 4 digits, a panel on each animation cut only.
 * A test of the export gives its own options (path inside FTestFileSandbox) to the code under test: this fixture only protects the settings of the user
 * from the code which stores the last options used.
 */
struct FTestExportImageSequenceSettings : TTestSettingsGuard<UExportImageSequenceSettings>
{
    FTestExportImageSequenceSettings()
    {
        Settings->Options = FExportImageSequenceOptions();
    }
};

/**
 * Gives to the settings of the export as a PDF the options written in the code, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file. Change a value through Settings->Options.<member>.
 * The options: no export path, no file name, the landscape thumbnails layout of the plugin, a panel on each animation cut only.
 */
struct FTestExportPDFSettings : TTestSettingsGuard<UExportPDFSettings>
{
    FTestExportPDFSettings()
    {
        Settings->Options = FExportPDFOptions();
    }
};

/**
 * Gives to the settings of the import of an image sequence the options written in the code, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file. Change a value through Settings->Options.<member>.
 * The options: no folder, no file pattern, the duration of the panels not overridden (64 frames when it is), spawnable actors.
 */
struct FTestImportImageSequenceSettings : TTestSettingsGuard<UImportImageSequenceSettings>
{
    FTestImportImageSequenceSettings()
    {
        Settings->Options = FImportImageSequenceOptions();
    }
};

/**
 * Gives to the settings of the creation of a storyboard the values written in the code, and restores the values of the user on destruction.
 *
 * Nothing is saved to the configuration file. Change a value through Settings-><member>.
 * The values: storyboard "MyStoryboard" in "/Game", in the current level, level "MyLevel" in "/Game".
 */
struct FTestStoryboardSettings : TTestSettingsGuard<UStoryboardSettings>
{
    FTestStoryboardSettings()
    {
        Settings->StoryboardName = TEXT( "MyStoryboard" );
        Settings->StoryboardPath.Path = TEXT( "/Game" );
        Settings->LevelDestination = ELevelDestination::CurrentLevel;
        Settings->LevelName = TEXT( "MyLevel" );
        Settings->LevelPath.Path = TEXT( "/Game" );
    }
};

//---
// World of the editor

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
 * Keeps the world of the editor as it is before a test, and restores it on destruction.
 *
 * The libraries and the tools spawn actors in the world of the editor, select them and open transactions.
 * On destruction, this fixture:
 * - destroys every actor of the world of the editor which did not exist when the fixture was created;
 * - forgets the transactions of the editor, which refer to the objects of the test;
 * - selects again the actors which were selected when the fixture was created;
 * - gives back to the package of the world its modified state.
 *
 * No game is started: the world is the one of the editor, as opened by the host project.
 *
 * How to use it: declare it after FTestSequences and before the Sequencer or the editor of the test (FTestSpawningSequencer, FTestSequenceEditorToolkit),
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
        GEditor->ResetTransaction( FText::FromString( TEXT( "Test of the Epos sequence editor" ) ) );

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
 * Empties the history of the actors selected by the user, which the tools of the shots keep for the whole session, and gives it back on destruction.
 *
 * The tools select the actors they create, and the customizations of the boards and of the shots add each camera and animation actor selected in the editor
 * to this history, which then chooses the actor selected when the time changes: without this fixture, a test would depend on the actors selected by the
 * tests run before it, and would leave its own actors in the history read by the next ones.
 *
 * The history is a protected static member of ShotSequenceTools (module EposTracksEditor): it is reached through the wrappers this module exports
 * for the tests of the other modules (Tests/Access/EposTracksEditorTestAccess_Exported.h). It is only emptied and given back: no test reads it.
 *
 * How to use it: declare it before the Sequencer of the test.
 */
struct FTestSelectionHistory
{
    FTestSelectionHistory()
        : PreviousHistory( TracksEditorTests::CopyShotSequenceToolsSelectedHistory() )
    {
        TracksEditorTests::ResetShotSequenceToolsSelectedHistory();
    }

    ~FTestSelectionHistory()
    {
        TracksEditorTests::RestoreShotSequenceToolsSelectedHistory( PreviousHistory );
    }

    FTestSelectionHistory( const FTestSelectionHistory& ) = delete;
    FTestSelectionHistory& operator=( const FTestSelectionHistory& ) = delete;

private:
    /** The history when the fixture was created. */
    TSharedRef<const TracksEditorTests::FShotSequenceToolsSelectedHistoryCopy> PreviousHistory;
};

/**
 * A level viewport client without any viewport, made the current one of the editor, with a known view; the previous current one is restored on destruction.
 *
 * It works without rendering. The tools of the cameras read it through GCurrentLevelEditingViewportClient:
 * they spawn the cameras and the animations in its world (the world of the editor) at its view location and rotation,
 * snap a camera to its view, and lock a camera to it (pilot) or unlock it (eject).
 * Like the level viewports of the editor, it is a perspective view which allows the cinematic control.
 * The spawn register of the Epos sequence editor (FTestSpawningSequencer, FTestSequenceEditorToolkit) listens to it like to any level viewport client.
 *
 * How to use it: declare it before the Sequencer of the test. Change the view with Client->SetViewLocation() and Client->SetViewRotation().
 * Ask Client->IsActorLocked( Camera ) to know whether a camera is piloted.
 *
 * Limits: no SLevelViewport and no FViewport exist, so nothing is drawn, and the code reading the size of the viewport,
 * its widget (SStoryboardLevelViewport) or the active level viewport of the level editor module is not covered.
 * Do not declare it before FTestSequenceEditorToolkit when the test is about the switch of the level viewport to the storyboard type:
 * ToolkitHelpers::SetStoryboardViewport() takes the first perspective client allowing the cinematic control, and does nothing when this one has no widget.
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
 * Keeps the type ("Default", "Storyboard") of each level viewport of the level editor, and restores it on destruction.
 *
 * The editor of the Epos sequences switches a level viewport to the type "Storyboard" when it opens (ToolkitHelpers::SetStoryboardViewport()),
 * and never switches it back. A switch rebuilds the layout of the viewports: their widgets and their clients are destroyed and created again,
 * and the current viewport client of the editor (GCurrentLevelEditingViewportClient) becomes the one of the new layout.
 * On destruction, each viewport gets its previous type back; the previous current viewport client is made current again when it still exists.
 *
 * How to use it: declare it before what switches the viewports. SetTypes() gives a known type to every viewport: a test about the switch starts with
 * SetTypes( TEXT( "Default" ) ), because the type the host project starts with is the one saved by its user.
 * GetTypes() gives the type of each viewport, by the name of its place in the layout.
 *
 * Limits:
 * - it works on the level viewports which have a widget (the test client of FTestLevelViewportClient has none), in the first level editor;
 * - a pointer to a level viewport or to its client kept across a switch is dangling: read them again after;
 * - each switch writes the key "<place>.TypeWithinLayout" of the layout section of the EditorPerProjectUserSettings.ini kept in memory by the editor
 *   (FLevelViewportTabContent::OnUIActionSetViewportTypeWithinLayout): after the restore, it holds the previous type again;
 * - each switch also saves the settings of the switched viewport (entry "PerInstanceSettings" of its place, section
 *   [/Script/UnrealEd.LevelEditorViewportSettings] of the same file), and the new viewport reads them: the show flags of its game view
 *   are saved as the storyboard viewport, always in game view, left them. Seen in the host project after a switch to "Default" and back:
 *   "Selection" and "SelectionOutline" of GameShowFlagsString went from 1 to 0 (the level viewport sets them again at the first actor selected
 *   in game view). The view, the view mode and the editor show flags came back unchanged. The fixture cannot restore this entry:
 *   the engine gives no way to make a level viewport read its settings again;
 * - without level viewport (commandlet), it does nothing.
 */
struct FTestLevelViewportTypes
{
    FTestLevelViewportTypes()
        : PreviousTypes( GetTypes() )
        , PreviousCurrentClient( GCurrentLevelEditingViewportClient )
    {
    }

    ~FTestLevelViewportTypes()
    {
        const bool bLayoutChanged = ApplyTypes( PreviousTypes );

        // After a switch, the previous client is destroyed: the layout already chose the current one
        if( !bLayoutChanged && GEditor->GetLevelViewportClients().Contains( PreviousCurrentClient ) )
        {
            GCurrentLevelEditingViewportClient = PreviousCurrentClient;
        }
    }

    FTestLevelViewportTypes( const FTestLevelViewportTypes& ) = delete;
    FTestLevelViewportTypes& operator=( const FTestLevelViewportTypes& ) = delete;

    /** Return the type of each level viewport which has a widget, by the name of its place in the layout. */
    static TMap<FName, FName> GetTypes()
    {
        TMap<FName, FName> Types;
        const TArray<FLevelEditorViewportClient*>& Clients = GEditor->GetLevelViewportClients();
        for( const FLevelEditorViewportClient* Client : Clients )
        {
            const TSharedPtr<SLevelViewport> LevelViewport = Client ? StaticCastSharedPtr<SLevelViewport>( Client->GetEditorViewportWidget() ) : nullptr;
            if( LevelViewport.IsValid() )
            {
                Types.Add( LevelViewport->GetConfigKey(), SStoryboardLevelViewport::GetLevelViewportType( LevelViewport ) );
            }
        }

        return Types;
    }

    /**
     * Give a type to every level viewport which has a widget.
     *
     * @param Type  The name of a registered type of viewport: "Default" or "Storyboard".
     * @return      Whether every viewport now has the type.
     */
    static bool SetTypes( FName Type )
    {
        TMap<FName, FName> Types = GetTypes();
        for( TPair<FName, FName>& ViewportType : Types )
        {
            ViewportType.Value = Type;
        }
        ApplyTypes( Types );

        for( const TPair<FName, FName>& ViewportType : GetTypes() )
        {
            if( ViewportType.Value != Type )
            {
                return false;
            }
        }

        return true;
    }

private:
    /** Give to each level viewport the type given for its place, and return whether a viewport was switched. */
    static bool ApplyTypes( const TMap<FName, FName>& Types )
    {
        bool bLayoutChanged = false;

        // A switch rebuilds the layout: the viewports are looked for again after each one
        for( int32 Pass = 0; Pass < Types.Num(); ++Pass )
        {
            if( !SwitchFirstViewportOfAnotherType( Types ) )
            {
                break;
            }
            bLayoutChanged = true;
        }

        return bLayoutChanged;
    }

    /** Switch the first level viewport whose type is not the one given for its place, and return whether one was switched. */
    static bool SwitchFirstViewportOfAnotherType( const TMap<FName, FName>& Types )
    {
        const TArray<FLevelEditorViewportClient*>& Clients = GEditor->GetLevelViewportClients();
        for( const FLevelEditorViewportClient* Client : Clients )
        {
            TSharedPtr<FUICommandList> CommandList;
            FName Type;
            {
                // Released before the switch: a level viewport kept alive across the rebuild of the layout stays registered to the editor
                const TSharedPtr<SLevelViewport> LevelViewport = Client ? StaticCastSharedPtr<SLevelViewport>( Client->GetEditorViewportWidget() ) : nullptr;
                if( !LevelViewport.IsValid() )
                {
                    continue;
                }

                const FName* WantedType = Types.Find( LevelViewport->GetConfigKey() );
                if( !WantedType || WantedType->IsNone() || SStoryboardLevelViewport::GetLevelViewportType( LevelViewport ) == *WantedType )
                {
                    continue;
                }

                Type = *WantedType;
                CommandList = LevelViewport->GetCommandList();
            }

            TSharedPtr<FUICommandInfo> ActivationCommand;
            FModuleManager::GetModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).IterateViewportTypes(
                [&ActivationCommand, Type]( const FName TypeName, const FViewportTypeDefinition& Definition )
                {
                    if( TypeName == Type )
                    {
                        ActivationCommand = Definition.ActivationCommand;
                    }
                } );

            return ActivationCommand.IsValid() && CommandList.IsValid() && CommandList->TryExecuteAction( ActivationCommand.ToSharedRef() );
        }

        return false;
    }

private:
    /** The type of each level viewport when the fixture was created. */
    TMap<FName, FName> PreviousTypes;

    /** The current viewport client of the editor when the fixture was created: only compared, never dereferenced. */
    FLevelEditorViewportClient* PreviousCurrentClient;
};

//---
// Cameras and animations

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

/**
 * Give to a test shot a single camera cut track whose camera cut shows a binding: it starts at the frame 0, and spans the playback range of the shot.
 *
 * @return  The section of the camera cut, or null if it is not created.
 */
inline UMovieSceneSingleCameraCutSection*
AddTestSingleCameraCut( UShotSequence& Shot, const FGuid& CameraGuid )
{
    UMovieSceneSingleCameraCutTrack* Track = Cast<UMovieSceneSingleCameraCutTrack>( Shot.GetMovieScene()->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() ) );
    if( !Track )
    {
        return nullptr;
    }

    return Track->AddNewSingleCameraCut( UE::MovieScene::FRelativeObjectBindingID( CameraGuid ), FrameToTick( 0 ) );
}

/**
 * Creates the animations of a test, and destroys them on destruction.
 *
 * An animation is created like the factory of the animation assets does (one raster layer holding one cell), without rendering,
 * as a transient object in a transient package: no asset is written on disk nor declared to the asset registry.
 * It is the copy, for this module, of the fixture of the tests of the module EposTracksEditor.
 *
 * How to use it: give the animation to the tools creating an animation actor through FAnimationArgs::mAnimation.
 * Without it, the tools create an animation ASSET through the naming convention, next to the root sequence: a Core test must always give its animation.
 * The functions of the Blueprint libraries creating an animation (CreateAnimation, CreateCameraWithAnimation) give none: they are tests of the kind Assets.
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

        const FString PackageName = FString::Printf( TEXT( "/Temp/EposSequenceEditorTests/Animation_%s" ), *FGuid::NewGuid().ToString() );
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
     * Create an animation (see Create()) whose only cell lasts a number of frames, from the frame 0.
     *
     * @param FrameCount    The number of frames of the cell.
     * @return              The animation, or null if it is not created, or if its layer does not hold exactly one cell.
     */
    UOdysseyAnimation* CreateWithOneCell( int32 FrameCount )
    {
        UOdysseyAnimation* Animation = Create();
        UOdysseyLayer* Layer = Animation ? Animation->GetLayerStack()->GetCurrentLayer() : nullptr;
        if( !Layer || Layer->GetCells().Num() != 1 )
            return nullptr;

        Layer->GetCells()[0]->SetExposure( FrameCount );

        return Animation;
    }

private:
    /** Every animation created: flagged RF_Standalone, so alive until the destruction. */
    TArray<UOdysseyAnimation*> Animations;
};

//---
// Sequencer

/**
 * A Sequencer opened on a test sequence WITHOUT the editor of the Epos sequences, closed on destruction.
 *
 * It is built like the editor builds its own: with the spawn register (FEposSequenceEditorSpawnRegister) and the playback context
 * (FEposSequenceEditorPlaybackContext) of this module. So the spawnable cameras and animation actors of the played sequences are really spawned
 * in the world of the editor, and destroyed when the Sequencer is closed. The Epos customizations of the boards and of the shots are active on it:
 * it is the current Sequencer of the Epos Blueprint libraries (UEposSequenceEditorBlueprintLibrary and the ones of the boards and of the shots)
 * while it is opened, and the libraries have none once it is closed.
 *
 * Its settings are an object of their own name ("EposSequenceEditorSpawningTests"): the settings of the Epos sequence editor of the user
 * ("EposSequencerEditor") are not touched. Each time the fixture is created, they get the default values of the engine, then the values the plugin
 * gives to the Epos sequence editor (section [EposSequencerEditor SequencerSettings] of Config/BaseOdyssey.ini): key all, auto key,
 * auto set track defaults, infinite key areas, play range kept in the section bounds, frames displayed on 4 digits.
 * Nothing is saved by the fixture; a test must not call the setters of the Sequencer or of its settings, which save the configuration file:
 * change a value with SetSetting(). The engine itself writes a section "EposSequenceEditorSpawningTests SequencerSettings" in the
 * EditorPerProjectUserSettings.ini of the user when the Sequencer is created (known, accepted).
 *
 * How to use it:
 * - on a root shot: FTestSpawningSequencer TestSequencer( Shot );
 * - on a board: create the board and its sequences (FTestSequences, as ETestSequenceKind::InMemoryAsset when the code under test looks for the parent
 *   of a sequence, like the tools of BoardSequenceTools do), add the sections, then open the Sequencer on the board;
 * - after any change made without the tools (track, section, binding added by the test), call Refresh() before reading the hierarchy or the spawned actors;
 * - GoToFrame() moves the time: a spawnable is spawned only while the time is inside the section playing its shot;
 * - Focus() enters the sequence of a section of the focused board, FocusRoot() comes back to the root sequence.
 *
 * Declare it after FTestSequences, FTestEditorWorldScope and FTestLevelViewportClient: it must be closed before they are destroyed.
 *
 * Limits:
 * - only ONE Sequencer on a board, and one on a shot, may exist at a time (EPOS-BUG-055: the customizations assert otherwise):
 *   never open two fixtures, nor this fixture and FTestSequenceEditorToolkit, together;
 * - it is not hosted by the editor of the Epos sequences and not registered to the level editor: no selection synchronization with the outliner,
 *   no "save as", no storyboard viewport, and UEposSequenceEditorBlueprintLibrary::CloseEposSequence() closes nothing;
 * - the playback context takes as playback client a selected actor which implements IMovieScenePlaybackClient (EPOS-BUG-081): select none;
 * - nothing is rendered (the tests run with -nullrhi): the thumbnails of the board sections and the content of the animations are not covered.
 */
struct FTestSpawningSequencer
{
    explicit FTestSpawningSequencer( UMovieSceneSequence* RootSequence )
        : SpawnRegister( MakeShared<FEposSequenceEditorSpawnRegister>() )
        , PlaybackContext( MakeShared<FEposSequenceEditorPlaybackContext>( Cast<UEposMovieSceneSequence>( RootSequence ) ) )
    {
        ResetSettings();

        FSequencerInitParams InitParams;
        InitParams.RootSequence = RootSequence;
        InitParams.SpawnRegister = SpawnRegister;
        // Bound, like the editor does: the Sequencer forgets a playback context which is only a value, and then finds no world to spawn into
        InitParams.PlaybackContext.Bind( PlaybackContext, &FEposSequenceEditorPlaybackContext::GetPlaybackContextAsObject );
        InitParams.PlaybackClient.Bind( PlaybackContext, &FEposSequenceEditorPlaybackContext::GetPlaybackClientAsInterface );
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
        return TEXT( "EposSequenceEditorSpawningTests" );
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
    /** The spawn register of the Sequencer: the one of the Epos sequence editor. */
    TSharedRef<FEposSequenceEditorSpawnRegister> SpawnRegister;

    /** The playback context of the Sequencer: the one of the Epos sequence editor, which gives the world of the editor. */
    TSharedRef<FEposSequenceEditorPlaybackContext> PlaybackContext;

    /** The Sequencer, null once closed. */
    TSharedPtr<ISequencer> Sequencer;
};

/**
 * A hierarchy of empty test sequences, several boards deep, played by a Sequencer opened on the root board (Boards[0]):
 *
 *   Boards[0] (root):    [0, 24) Boards[1]      [24, 48) SideShot
 *   Boards[1]:           [0, 24) Boards[2]
 *   ...
 *   Boards[last]:        [0, 24) LeafShot
 *
 * With one board, the root board plays LeafShot over [0, 24) and SideShot over [24, 48).
 * Sections[N] is the section of Boards[N] starting at the frame 0: it plays Boards[N + 1], or LeafShot for the last board.
 * Every shot lasts 24 frames and holds nothing. The playback range of the root board is [0, 48), the one of the other boards [0, 24).
 * The sections are arranged on one row.
 *
 * How to use it: FTestBoardHierarchy Hierarchy( 3 ); if( !Hierarchy.IsBuilt() ) { AddError( ... ); return true; }
 * then call the code under test: the Epos Blueprint libraries work on Hierarchy.GetSequencer(). FocusSection( N ) enters the sequence of Sections[N].
 * A fixture adding content to the shots derives from it or adds it after: it calls TestSequencer->Refresh() once the content is added.
 *
 * Limits: those of FTestSpawningSequencer. With ETestSequenceKind::Transient no board is found as the parent of a sequence (BoardHelpers::FindParent).
 */
struct FTestBoardHierarchy
{
    /**
     * @param BoardCount    The number of boards, from the root one to the one playing LeafShot: 1 or more.
     * @param Kind          How the sequences are known by the editor.
     */
    explicit FTestBoardHierarchy( int32 BoardCount = 2, ETestSequenceKind Kind = ETestSequenceKind::Transient )
    {
        LeafShot = Sequences.CreateShot( Kind, 24 );
        SideShot = Sequences.CreateShot( Kind, 24 );

        for( int32 BoardIndex = 0; BoardIndex < BoardCount; ++BoardIndex )
        {
            Boards.Add( Sequences.CreateBoard( Kind ) );
        }
        Sections.SetNumZeroed( BoardCount );

        // From the deepest board to the root one: a board is complete before a section plays it
        for( int32 BoardIndex = BoardCount - 1; BoardIndex >= 0; --BoardIndex )
        {
            UMovieSceneSequence* PlayedSequence = LeafShot;
            if( BoardIndex + 1 < BoardCount )
            {
                PlayedSequence = Boards[BoardIndex + 1];
            }
            Sections[BoardIndex] = FTestSequences::AddSection( Boards[BoardIndex], PlayedSequence, 0, 24 );

            if( BoardIndex == 0 )
            {
                SideShotSection = FTestSequences::AddSection( Boards[0], SideShot, 24, 24 );
            }
            Boards[BoardIndex]->Resize( FramesToTicks( BoardIndex == 0 ? 48 : 24 ) );
        }

        TestSequencer = MakeUnique<FTestSpawningSequencer>( Boards[0] );
    }

    FTestBoardHierarchy( const FTestBoardHierarchy& ) = delete;
    FTestBoardHierarchy& operator=( const FTestBoardHierarchy& ) = delete;

    /** Return whether the sections are created, the Sequencer is opened and its hierarchy is compiled with every played sequence. */
    bool IsBuilt() const
    {
        return GetBuildFailure().IsEmpty();
    }

    /** Return what is missing for the hierarchy to be usable by a test, or an empty text when it is built: to write in the error of a test which cannot run. */
    FString GetBuildFailure() const
    {
        if( !SideShotSection || Sections.Contains( nullptr ) )
        {
            return TEXT( "a section of a board is not created" );
        }

        if( !TestSequencer.IsValid() || !TestSequencer->Sequencer.IsValid() )
        {
            return TEXT( "the Sequencer is not opened" );
        }

        // Without compiled hierarchy, the helpers return nothing and the tools refuse everything: a test expecting nothing or a refusal would pass without testing anything
        const FMovieSceneSequenceHierarchy* CompiledHierarchy = TestSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();
        if( !CompiledHierarchy )
        {
            return TEXT( "the Sequencer has no compiled hierarchy" );
        }

        if( !CompiledHierarchy->FindSubData( SideShotSection->GetSequenceID() ) )
        {
            return TEXT( "the compiled hierarchy does not hold the side shot" );
        }

        for( int32 SectionIndex = 0; SectionIndex < Sections.Num(); ++SectionIndex )
        {
            if( !CompiledHierarchy->FindSubData( GetSequenceID( SectionIndex ) ) )
            {
                return FString::Printf( TEXT( "the compiled hierarchy does not hold the sequence played by the section %d" ), SectionIndex );
            }
        }

        return FString();
    }

    /** Return the Sequencer playing the root board. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer->Sequencer.Get();
    }

    /** Return the root board. */
    UBoardSequence* GetRootBoard() const
    {
        return Boards[0];
    }

    /**
     * Return the id, in the hierarchy of the Sequencer, of the sequence played by Sections[SectionIndex].
     *
     * The engine gives a sequence played by the root the id of its section, and combines the id of a deeper section
     * with the id of each section above it, from the nearest one to the one of the root (FMovieSceneRootOverridePath::ResolveChildSequenceID).
     */
    FMovieSceneSequenceID GetSequenceID( int32 SectionIndex ) const
    {
        FMovieSceneSequenceID SequenceID = Sections[SectionIndex]->GetSequenceID();
        for( int32 ParentIndex = SectionIndex - 1; ParentIndex >= 0; --ParentIndex )
        {
            SequenceID = SequenceID.AccumulateParentID( Sections[ParentIndex]->GetSequenceID() );
        }

        return SequenceID;
    }

    /**
     * Focus the sequence played by Sections[SectionIndex], entering each board from the root one.
     *
     * @return  Whether this sequence is now the focused one.
     */
    bool FocusSection( int32 SectionIndex )
    {
        TestSequencer->FocusRoot();
        for( int32 Index = 0; Index <= SectionIndex; ++Index )
        {
            if( !TestSequencer->Focus( *Sections[Index] ) )
            {
                return false;
            }
        }

        return true;
    }

    FTestSequences Sequences;

    /** The boards, from the root one to the one playing LeafShot. */
    TArray<UBoardSequence*> Boards;

    /** The section of each board starting at the frame 0: it plays the next board, or LeafShot for the last board. */
    TArray<UMovieSceneSubSection*> Sections;

    /** The shot played by the last board, over its frames [0, 24). */
    UShotSequence* LeafShot = nullptr;

    /** The shot played by the root board, over its frames [24, 48). */
    UShotSequence* SideShot = nullptr;

    /** The section of the root board playing SideShot, or null if it is not created. */
    UMovieSceneSubSection* SideShotSection = nullptr;

    /** Declared last: the Sequencer is closed before the sequences are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

//---
// Widgets

/** Return the first widget of a widget tree, the root included, accepted by a predicate, or null. */
inline TSharedPtr<SWidget>
FindWidget( const TSharedRef<SWidget>& Root, TFunctionRef<bool( const TSharedRef<SWidget>& )> Predicate )
{
    if( Predicate( Root ) )
        return Root;

    FChildren* Children = Root->GetAllChildren();
    for( int32 ChildIndex = 0; Children && ChildIndex < Children->Num(); ++ChildIndex )
    {
        const TSharedPtr<SWidget> Found = FindWidget( Children->GetChildAt( ChildIndex ), Predicate );
        if( Found.IsValid() )
            return Found;
    }

    return nullptr;
}

/** Return the first widget of a widget tree with a type name, like SButton, or null. */
inline TSharedPtr<SWidget>
FindWidgetOfType( const TSharedRef<SWidget>& Root, FName TypeName )
{
    return FindWidget( Root, [TypeName]( const TSharedRef<SWidget>& Widget ) { return Widget->GetType() == TypeName; } );
}

/** Return true if a widget has an id (see FindWidgetById()). */
inline bool
HasWidgetId( const TSharedRef<SWidget>& Widget, FName Id )
{
    const TArray<TSharedRef<FDriverIdMetaData>> WidgetIds = Widget->GetAllMetaData<FDriverIdMetaData>();

    return WidgetIds.ContainsByPredicate( [Id]( const TSharedRef<FDriverIdMetaData>& WidgetId ) { return WidgetId->Id == Id; } );
}

/**
 * Return the first widget of a widget tree with an id, or null.
 *
 * The widgets created by the Epos sequence editor have ids, declared
 * by the class creating them in its struct FSlateDriverId (see
 * SLATEDRIVER_IDS_BEGIN()): they are found by their id. The widgets
 * created by the engine have none: they are found by their type and
 * their content, in the widget with an id holding them.
 */
inline TSharedPtr<SWidget>
FindWidgetById( const TSharedRef<SWidget>& Root, FName Id )
{
    return FindWidget( Root, [Id]( const TSharedRef<SWidget>& Widget ) { return HasWidgetId( Widget, Id ); } );
}

/**
 * Return the first widget of a widget tree holding a text block with
 * a text, and accepted by a predicate, or null: an engine widget is
 * found by its type and its content.
 *
 * @param Text  The text in the language of the code (the source of a LOCTEXT): the editor may show a translation of it.
 */
inline TSharedPtr<SWidget>
FindWidgetWithText( const TSharedRef<SWidget>& Root, const FString& Text, TFunctionRef<bool( const TSharedRef<SWidget>& )> Predicate )
{
    return FindWidget( Root, [&Text, &Predicate]( const TSharedRef<SWidget>& Widget )
    {
        if( !Predicate( Widget ) )
            return false;

        return FindWidget( Widget, [&Text]( const TSharedRef<SWidget>& Child )
        {
            return Child->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Child )->GetText().BuildSourceString() == Text;
        } ).IsValid();
    } );
}

/**
 * Add the texts of the text blocks of a widget tree which are not
 * hidden, from its top (see GetShownTexts()).
 */
inline void
AddShownTexts( const TSharedRef<SWidget>& Root, TArray<FString>& OutTexts )
{
    // A hidden or collapsed widget hides everything it holds
    if( !Root->GetVisibility().IsVisible() )
        return;

    if( Root->GetType() == FName( TEXT( "STextBlock" ) ) )
    {
        const FString Text = StaticCastSharedRef<STextBlock>( Root )->GetText().BuildSourceString();
        if( !Text.IsEmpty() )
        {
            OutTexts.Add( Text );
        }
    }

    FChildren* Children = Root->GetAllChildren();
    for( int32 ChildIndex = 0; Children && ChildIndex < Children->Num(); ++ChildIndex )
    {
        AddShownTexts( Children->GetChildAt( ChildIndex ), OutTexts );
    }
}

/**
 * Return the texts a widget tree shows, from its top: the ones of its
 * text blocks which are neither hidden nor collapsed, nor inside a
 * hidden or collapsed widget. The widget tree needs no window.
 *
 * The empty texts are left out. The texts are in the language of the
 * code (the source of a LOCTEXT), whatever the language of the editor.
 */
inline TArray<FString>
GetShownTexts( const TSharedRef<SWidget>& Root )
{
    TArray<FString> Texts;
    AddShownTexts( Root, Texts );

    return Texts;
}

/**
 * Return the check box of the entry of a menu which can be checked
 * (toggle button) and has a label, or null. The menu needs no window:
 * the widget FMenuBuilder::MakeWidget() returns is enough.
 *
 * Only the entries of the menu are looked at: a line of the menu
 * holding a widget may have the same label as an entry.
 *
 * @param Root   The menu, or a widget holding it.
 * @param Label  The label of the entry in the language of the code (the source of a LOCTEXT).
 */
inline TSharedPtr<SCheckBox>
FindMenuEntryCheckBox( const TSharedRef<SWidget>& Root, const FString& Label )
{
    const TSharedPtr<SWidget> Entry = FindWidgetWithText( Root, Label, []( const TSharedRef<SWidget>& Widget ) { return Widget->GetType() == FName( TEXT( "SMenuEntryBlock" ) ); } );

    return Entry.IsValid() ? StaticCastSharedPtr<SCheckBox>( FindWidgetOfType( Entry.ToSharedRef(), FName( TEXT( "SCheckBox" ) ) ) ) : nullptr;
}

//---
// Creation dialog of a storyboard

/**
 * The widget of the creation dialog of a storyboard, with settings which do not depend on the user, in a window which is never shown unless the test gives
 * its own window and shows it (the driven tests: see FDrivenTestNewStoryboardDialog).
 *
 * The widget reads the settings objects of the editor each time it is asked for a text: change a value through the guards, after the creation as well.
 * The values of the user are restored on destruction; nothing is saved to the configuration file.
 *
 * The values:
 * - storyboard "NewStoryboardTestBoard" in "/Game/EposSequenceEditorTestsMissingFolder", in the current level;
 * - level "NewStoryboardTestLevel" in "/Game/EposSequenceEditorTestsMissingFolder" (a folder which does not exist: no such storyboard, no such level);
 * - naming convention: those of FTestNamingConventionSettings (studio "GlobalStudio" (GS), production "GlobalProduction" (GP));
 * - new boards and new shots: those of FTestSequenceEditorSettings (24000 ticks per second).
 */
struct FTestNewStoryboardCreationDialog
{
    /** @param InWindow  The window given to the widget as its parent window. */
    explicit FTestNewStoryboardCreationDialog( const TSharedRef<SWindow>& InWindow = SNew( SWindow ) )
        : Window( InWindow )
        , Widget( MakeNewStoryboardCreationSettings( Window ) )
    {
        Storyboard.Settings->StoryboardName = TEXT( "NewStoryboardTestBoard" );
        Storyboard.Settings->StoryboardPath.Path = TEXT( "/Game/EposSequenceEditorTestsMissingFolder" );
        Storyboard.Settings->LevelName = TEXT( "NewStoryboardTestLevel" );
        Storyboard.Settings->LevelPath.Path = TEXT( "/Game/EposSequenceEditorTestsMissingFolder" );
    }

    FTestNewStoryboardCreationDialog( const FTestNewStoryboardCreationDialog& ) = delete;
    FTestNewStoryboardCreationDialog& operator=( const FTestNewStoryboardCreationDialog& ) = delete;

    /** Return the text of the error line of the dialog, in the language of the code. */
    FString GetErrorString() const
    {
        return CallNewStoryboardSettingsGetErrorText( Widget.Get() ).BuildSourceString();
    }

    /** Return the text of the warning line of the dialog, in the language of the code. */
    FString GetWarningString() const
    {
        return CallNewStoryboardSettingsGetWarningText( Widget.Get() ).BuildSourceString();
    }

    /** Return whether the button creating the storyboard is enabled. */
    bool CanCreate() const
    {
        return CallNewStoryboardSettingsCanCreateStoryboard( Widget.Get() );
    }

    /** The settings of the creation of a storyboard. */
    FTestStoryboardSettings Storyboard;

    /** The naming convention settings. */
    FTestNamingConventionSettings Naming;

    /** The settings of the Epos sequence editor. */
    FTestSequenceEditorSettings SequenceEditor;

    /** The window given to the widget. */
    TSharedRef<SWindow> Window;

    /** The widget of the dialog: destroyed before the settings are restored. */
    TSharedRef<SNewStoryboardSettings> Widget;
};

//---
// Film overlays

/**
 * Isolates a test from the film overlays registered in the editor, and gives them back on destruction.
 *
 * On creation: keeps the overlays registered in UFilmOverlayToolkit2 (primary and toggleable), the tint and the enabled state of each one,
 * the size of the default safe frames and the ratio of the default letterbox; then disables every toggleable overlay, so that a paint of
 * SFilmOverlay only shows what the test enables.
 * On destruction: registers again the kept overlay of each name the test replaced, unregisters the names the test added (the default overlays
 * included, when the test is the first to register them), and restores the kept tints, enabled states, sizes and ratio.
 *
 * How to use it: declare it first in the test, then register test overlays under names of the test, or call SFilmOverlayOptions::RegisterDefaultOverlays().
 *
 * Limits: a test must not unregister a name which was registered before it (the place of the name in the menus would change, and the default
 * frames would be lost for the scripts): it replaces the overlay of the name instead. The default overlays keep the sizes, ratio and tints they
 * have in the editor: a test sets the values it needs.
 */
struct FTestFilmOverlaysRegistry
{
    FTestFilmOverlaysRegistry()
        : PrimaryOverlays( UFilmOverlayToolkit2::GetPrimaryFilmOverlays() )
        , ToggleableOverlays( UFilmOverlayToolkit2::GetToggleableFilmOverlays() )
        , LetterboxAspectRatio( UE::EposSequenceEditor::FilmOverlays::GetLetterboxAspectRatio() )
    {
        KeepStates( PrimaryOverlays );
        KeepStates( ToggleableOverlays );

        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : ToggleableOverlays )
        {
            const TOptional<int32> SafeFrameSize = UE::EposSequenceEditor::FilmOverlays::GetSafeFrameSize( Pair.Key );
            if( SafeFrameSize.IsSet() )
            {
                SafeFrameSizes.Add( Pair.Key, SafeFrameSize.GetValue() );
            }

            if( Pair.Value.IsValid() )
            {
                Pair.Value->SetEnabled( false );
            }
        }
    }

    ~FTestFilmOverlaysRegistry()
    {
        RestoreRegistry( /* bPrimary */ true, PrimaryOverlays );
        RestoreRegistry( /* bPrimary */ false, ToggleableOverlays );

        for( const FState& State : States )
        {
            State.Overlay->SetTint( State.Tint );
            State.Overlay->SetEnabled( State.bEnabled );
        }

        for( const TPair<FName, int32>& SafeFrameSize : SafeFrameSizes )
        {
            UE::EposSequenceEditor::FilmOverlays::SetSafeFrameSize( SafeFrameSize.Key, SafeFrameSize.Value );
        }

        if( LetterboxAspectRatio.IsSet() )
        {
            const FVector2D& Ratio = LetterboxAspectRatio.GetValue();
            UE::EposSequenceEditor::FilmOverlays::SetLetterboxAspectRatio( static_cast<float>( Ratio.X ), static_cast<float>( Ratio.Y ) );
        }
    }

    FTestFilmOverlaysRegistry( const FTestFilmOverlaysRegistry& ) = delete;
    FTestFilmOverlaysRegistry& operator=( const FTestFilmOverlaysRegistry& ) = delete;

private:
    /** The tint and the enabled state of an overlay when the fixture was created. */
    struct FState
    {
        /** The overlay, kept alive until the fixture is destroyed. */
        TSharedPtr<IFilmOverlay> Overlay;

        /** Its tint. */
        FLinearColor Tint;

        /** Whether it was enabled. */
        bool bEnabled;
    };

    /** The primary (bPrimary) or toggleable overlays registered now. */
    static const TMap<FName, TSharedPtr<IFilmOverlay>>&
    GetRegistry( bool bPrimary )
    {
        return bPrimary ? UFilmOverlayToolkit2::GetPrimaryFilmOverlays() : UFilmOverlayToolkit2::GetToggleableFilmOverlays();
    }

    /** Keep the tint and the enabled state of each overlay of the given registry. */
    void
    KeepStates( const TMap<FName, TSharedPtr<IFilmOverlay>>& Overlays )
    {
        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : Overlays )
        {
            if( Pair.Value.IsValid() )
            {
                States.Add( FState{ Pair.Value, Pair.Value->GetTint(), Pair.Value->IsEnabled() } );
            }
        }
    }

    /** Give back to a registry (primary or toggleable) the overlays it had, and withdraw the names it did not have. */
    void
    RestoreRegistry( bool bPrimary, const TMap<FName, TSharedPtr<IFilmOverlay>>& PreviousOverlays )
    {
        const TMap<FName, TSharedPtr<IFilmOverlay>>& Registry = GetRegistry( bPrimary );

        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : PreviousOverlays )
        {
            const TSharedPtr<IFilmOverlay>* CurrentOverlay = Registry.Find( Pair.Key );
            if( CurrentOverlay && *CurrentOverlay == Pair.Value )
            {
                continue;
            }

            // Registering a name which is still there replaces its overlay and keeps its place
            if( bPrimary )
            {
                UFilmOverlayToolkit2::RegisterPrimaryFilmOverlay( Pair.Key, Pair.Value );
            }
            else
            {
                UFilmOverlayToolkit2::RegisterToggleableFilmOverlay( Pair.Key, Pair.Value );
            }
        }

        TArray<FName> NewNames;
        for( const TPair<FName, TSharedPtr<IFilmOverlay>>& Pair : Registry )
        {
            if( !PreviousOverlays.Contains( Pair.Key ) )
            {
                NewNames.Add( Pair.Key );
            }
        }

        for( const FName& NewName : NewNames )
        {
            if( bPrimary )
            {
                UFilmOverlayToolkit2::UnregisterPrimaryFilmOverlay( NewName );
            }
            else
            {
                UFilmOverlayToolkit2::UnregisterToggleableFilmOverlay( NewName );
            }
        }
    }

    /** The primary overlays registered when the fixture was created. */
    TMap<FName, TSharedPtr<IFilmOverlay>> PrimaryOverlays;

    /** The toggleable overlays registered when the fixture was created. */
    TMap<FName, TSharedPtr<IFilmOverlay>> ToggleableOverlays;

    /** The tint and the enabled state of each of these overlays. */
    TArray<FState> States;

    /** The size of each default safe frame reachable when the fixture was created, by name. */
    TMap<FName, int32> SafeFrameSizes;

    /** The ratio of the default letterbox, unset if it was not reachable when the fixture was created. */
    TOptional<FVector2D> LetterboxAspectRatio;
};

//---
// Editor of the Epos sequences

/**
 * THE REAL EDITOR of the Epos sequences (FEposSequenceEditorToolkit) opened on a test board or shot, closed on destruction,
 * which then gives back to the level editor what the editor changed.
 *
 * The editor is opened like the opening of a board or shot asset does: Initialize( EToolkitMode::WorldCentric, the first level editor, { RootSequence } ).
 * It needs no asset on disk: a transient sequence of FTestSequences is enough. While it is opened: its Sequencer is the current one of the Epos
 * Blueprint libraries, it is registered to the asset editor subsystem (UEposSequenceEditorBlueprintLibrary::CloseEposSequence() closes it),
 * it is attached to the level editor (Sequencer tab, selection and actor events of the level), and a level viewport is switched to the type "Storyboard".
 *
 * What the fixture restores on destruction:
 * - the editor is closed through the asset editor subsystem, and destroyed: the libraries have no more Sequencer, the Sequencer tab is closed;
 * - the type of each level viewport ("Default" / "Storyboard"), and the current viewport client when it still exists (FTestLevelViewportTypes);
 * - the settings of the Sequencer of the Epos sequence editor (object "EposSequencerEditor"): every property gets its previous value in memory,
 *   and the movie renderer, which the editor forces to its own when it is neither the Epos one nor the export one, gets its previous name;
 * - the actors spawned in the world of the editor, the selection, the transactions and the modified state of the world (FTestEditorWorldScope).
 *
 * What is written to the configuration of the user, because the editor gives no way to name its settings (the name "EposSequencerEditor" is written in
 * FEposSequenceEditorToolkit::Initialize):
 * - the section [EposSequencerEditor SequencerSettings] of EditorPerProjectUserSettings.ini is saved by the editor itself when it forces the movie renderer
 *   (USequencerSettings::SetMovieRendererName), and saved again by this fixture when it gives the previous name back: the section ends with the values
 *   the settings had in memory before the test;
 * - the type of the switched level viewport, which ends with its previous value, and the settings of this viewport saved by each switch
 *   (see the limits of FTestLevelViewportTypes).
 * When the movie renderer is already the Epos one and the viewport already of the type "Storyboard", nothing is written.
 *
 * How to use it:
 *
 *   FTestSequences Sequences;
 *   UBoardSequence* Board = Sequences.CreateBoard();
 *   FTestSequenceEditorToolkit Editor( Board );
 *   if( !Editor.IsOpened() ) { AddError( ... ); return true; }
 *   ... Editor.GetSequencer(), the Blueprint libraries, Editor.Toolkit ...
 *
 * Declare it after FTestSequences. Close() closes the editor before the end of the test.
 *
 * Limits:
 * - only ONE Sequencer on a board, and one on a shot, may exist at a time (EPOS-BUG-055): never together with FTestSpawningSequencer or FTestBoardHierarchy;
 * - it needs the level editor: in a commandlet IsOpened() is false. Standalone mode is not possible (the engine asserts without host);
 * - nothing is rendered (the tests run with -nullrhi): the storyboard viewport exists as a widget, its content is not covered;
 * - the extension of the toolbar of the level viewports added by the editor is removed with the one of the level sequence editor (EPOS-BUG-078).
 */
struct FTestSequenceEditorToolkit
{
    explicit FTestSequenceEditorToolkit( UEposMovieSceneSequence* InRootSequence )
        : RootSequence( InRootSequence )
        , SequencerSettings( USequencerSettingsContainer::GetOrCreate<USequencerSettings>( TEXT( "EposSequencerEditor" ) ) )
        , SequencerSettingsGuard( SequencerSettings )
        , PreviousMovieRendererName( SequencerSettings->GetMovieRendererName() )
    {
        const TSharedPtr<ILevelEditor> LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetFirstLevelEditor();
        if( !LevelEditor.IsValid() || !RootSequence )
        {
            return;
        }

        Toolkit = MakeShareable( new FEposSequenceEditorToolkit() );
        Toolkit->Initialize( EToolkitMode::WorldCentric, LevelEditor, { RootSequence } );
    }

    ~FTestSequenceEditorToolkit()
    {
        Close();

        // Saves the section of the settings, like the editor did when it forced its renderer
        if( SequencerSettings->GetMovieRendererName() != PreviousMovieRendererName )
        {
            SequencerSettings->SetMovieRendererName( PreviousMovieRendererName );
        }
    }

    FTestSequenceEditorToolkit( const FTestSequenceEditorToolkit& ) = delete;
    FTestSequenceEditorToolkit& operator=( const FTestSequenceEditorToolkit& ) = delete;

    /** Return whether the editor is opened with its Sequencer. */
    bool IsOpened() const
    {
        return Toolkit.IsValid() && Toolkit->GetSequencer().IsValid();
    }

    /** Return the Sequencer of the editor, or null once closed. */
    TSharedPtr<ISequencer> GetSequencer() const
    {
        return Toolkit.IsValid() ? Toolkit->GetSequencer() : nullptr;
    }

    /** Close the editor through the asset editor subsystem, like the user closing its tab, and destroy it. */
    void Close()
    {
        if( Toolkit.IsValid() )
        {
            GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseAllEditorsForAsset( RootSequence );
            Toolkit.Reset();
        }
    }

    /**
     * Give a value to a setting of the Sequencer of the editor, in memory only: the Sequencer reads its settings each time it needs them,
     * and the value of the user is given back on destruction.
     *
     * The setters of the settings are not used: they save the configuration file. The editor itself may still save its settings while the value
     * is there (see what the fixture writes): a test giving a value keeps the section [EposSequencerEditor SequencerSettings] of the settings
     * file of the user with its own guard (FDrivenTestUserConfigSectionGuard for the driven tests).
     *
     * @param PropertyName  The name of the property of USequencerSettings, like "FrameNumberDisplayFormat".
     * @param Value         The value, written like in a configuration file: "true", "Frames", "4".
     * @return              Whether the property exists and accepts the value.
     */
    bool SetSequencerSetting( const TCHAR* PropertyName, const TCHAR* Value )
    {
        const FProperty* Property = USequencerSettings::StaticClass()->FindPropertyByName( PropertyName );

        return Property && Property->ImportText_InContainer( Value, SequencerSettings, SequencerSettings, PPF_None ) != nullptr;
    }

    /** Compile again the hierarchy of the played sequences and evaluate it: to call after a change made without the tools. */
    void Refresh()
    {
        const TSharedPtr<ISequencer> Sequencer = GetSequencer();
        Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        Sequencer->ForceEvaluate();
    }

    /** Move the time to a displayed frame of the focused sequence, and evaluate. */
    void GoToFrame( int32 Frame )
    {
        const TSharedPtr<ISequencer> Sequencer = GetSequencer();
        Sequencer->SetLocalTime( FFrameTime( FrameToTick( Frame ) ) );
        Sequencer->ForceEvaluate();
    }

    /** The sequence the editor is opened on. */
    UEposMovieSceneSequence* RootSequence;

    /** The editor, null when it could not be opened and once closed. */
    TSharedPtr<FEposSequenceEditorToolkit> Toolkit;

private:
    /** The settings of the Sequencer of the Epos sequence editor: the editor gives no way to use another object. */
    USequencerSettings* SequencerSettings;

    /** Restores the settings of the Sequencer of the Epos sequence editor, in memory. */
    FTestObjectPropertiesGuard SequencerSettingsGuard;

    /** The movie renderer of the settings when the fixture was created. */
    FString PreviousMovieRendererName;

    /** Restores the type of the level viewports: destroyed after the editor is closed. */
    FTestLevelViewportTypes LevelViewportTypes;

    /** Restores the world of the editor and the selection: destroyed after the editor is closed. */
    FTestEditorWorldScope WorldScope;
};

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
