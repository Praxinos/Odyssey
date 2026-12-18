// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Editor.h"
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
#include "Shot/ShotSequence.h"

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

/** Destroy a test sequence: it no more counts as an asset, and the next garbage collection frees it. */
inline void
DestroyTestSequence( UMovieSceneSequence* Sequence )
{
    if( !Sequence )
        return;

    Sequence->ClearFlags( RF_Public | RF_Standalone );
    Sequence->MarkAsGarbage();
}

/**
 * A Sequencer opened on a test sequence without any asset editor, closed on destruction.
 *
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

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
