// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Prototypes of the fixtures the Epos tests rest on (step 0 of the Epos test plan).
// Each test checks one assumption made by reading the code, and logs what it observed.
// Remove with the real fixtures of the Epos modules (pass 1 of the Epos test plan).

#include "AssetRegistry/AssetRegistryModule.h"
#include "ILevelEditor.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSequenceID.h"
#include "Rendering/DrawElements.h"
#include "SLevelViewport.h"
#include "SequencerSettings.h"
#include "Subsystems/AssetEditorSubsystem.h"

#include "Board/BoardHelpers.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceEditorToolkit.h"
#include "FilmOverlayToolkit2.h"
#include "StoryboardViewport/FilmOverlays.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSpikeBareSequencerOpensOnTransientBoardTest, "Odyssey.Epos.Spike.BareSequencerOpensOnTransientBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSpikeBareSequencerOpensOnTransientBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UBoardSequence* Board = CreateTestBoard();
    UShotSequence* Shot = CreateTestShot();
    UMovieSceneSubSection* ShotSection = AddTestSection( Board, Shot, 48 );
    if( !TestNotNull( TEXT( "The shot section is added to the board" ), ShotSection ) )
        return true;

    {
        FTestBareSequencer BareSequencer( Board );
        if( TestTrue( TEXT( "The Sequencer opens on the transient board" ), BareSequencer.Sequencer.IsValid() ) )
        {
            ISequencer* Sequencer = BareSequencer.Sequencer.Get();

            TestTrue( TEXT( "The board is the root sequence of the Sequencer" ), Sequencer->GetRootMovieSceneSequence() == Board );
            TestTrue( TEXT( "The customization of the boards gives the Sequencer to the Epos library" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == BareSequencer.Sequencer );

            Sequencer->FocusSequenceInstance( *ShotSection );

            TestTrue( TEXT( "The shot is the focused sequence after focusing its section" ), Sequencer->GetFocusedMovieSceneSequence() == Shot );
            TestTrue( TEXT( "The focused sequence is not the root one" ), Sequencer->GetFocusedTemplateID() != MovieSceneSequenceID::Root );
            TestTrue( TEXT( "The customization of the shots keeps the Sequencer in the Epos library" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == BareSequencer.Sequencer );
        }
    }

    TestFalse( TEXT( "The Epos library has no more Sequencer once it is closed" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() );

    DestroyTestSequence( Board );
    DestroyTestSequence( Shot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSpikeToolkitOpensOnTransientBoardTest, "Odyssey.Epos.Spike.ToolkitOpensOnTransientBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSpikeToolkitOpensOnTransientBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UBoardSequence* Board = CreateTestBoard();
    UShotSequence* Shot = CreateTestShot();
    AddTestSection( Board, Shot, 48 );

    // What opening the editor changes outside the test: kept, to restore it
    USequencerSettings* EposSequencerSettings = USequencerSettingsContainer::GetOrCreate<USequencerSettings>( TEXT( "EposSequencerEditor" ) );
    const FString PreviousMovieRendererName = EposSequencerSettings->GetMovieRendererName();

    FLevelEditorModule& LevelEditorModule = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) );
    const TSharedPtr<SLevelViewport> PreviousLevelViewport = LevelEditorModule.GetFirstActiveLevelViewport();
    const FName PreviousViewportType = SStoryboardLevelViewport::GetLevelViewportType( PreviousLevelViewport );

    AddInfo( FString::Printf( TEXT( "Before opening: %d level viewport clients, an active level viewport: %s, of type '%s'" ), GEditor->GetLevelViewportClients().Num(), PreviousLevelViewport.IsValid() ? TEXT( "yes" ) : TEXT( "no" ), *PreviousViewportType.ToString() ) );

    // Like the opening of a board asset does: the editor lives in the level editor
    const TSharedPtr<ILevelEditor> LevelEditor = LevelEditorModule.GetFirstLevelEditor();
    if( !TestTrue( TEXT( "The level editor exists" ), LevelEditor.IsValid() ) )
        return true;

    {
        const TSharedRef<FEposSequenceEditorToolkit> Toolkit = MakeShareable( new FEposSequenceEditorToolkit() );
        Toolkit->Initialize( EToolkitMode::WorldCentric, LevelEditor, { Board } );

        const TSharedPtr<ISequencer> Sequencer = Toolkit->GetSequencer();
        if( TestTrue( TEXT( "The editor of the Epos sequences opens a Sequencer on the transient board" ), Sequencer.IsValid() ) )
        {
            TestTrue( TEXT( "The board is the root sequence of the Sequencer of the editor" ), Sequencer->GetRootMovieSceneSequence() == Board );
            TestTrue( TEXT( "The Epos library knows the Sequencer of the editor" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer() == Sequencer );
        }

        const TSharedPtr<SLevelViewport> OpenedLevelViewport = LevelEditorModule.GetFirstActiveLevelViewport();
        AddInfo( FString::Printf( TEXT( "While opened: %d level viewport clients, an active level viewport: %s, of type '%s'" ), GEditor->GetLevelViewportClients().Num(), OpenedLevelViewport.IsValid() ? TEXT( "yes" ) : TEXT( "no" ), *SStoryboardLevelViewport::GetLevelViewportType( OpenedLevelViewport ).ToString() ) );

        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseAllEditorsForAsset( Board );
    }

    TestFalse( TEXT( "The Epos library has no more Sequencer once the editor is closed" ), UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() );

    // Restore
    const TSharedPtr<SLevelViewport> ClosedLevelViewport = LevelEditorModule.GetFirstActiveLevelViewport();
    if( ClosedLevelViewport.IsValid() && !PreviousViewportType.IsNone() && SStoryboardLevelViewport::GetLevelViewportType( ClosedLevelViewport ) != PreviousViewportType )
    {
        const bool bViewportTypeIsRestored = SStoryboardLevelViewport::SetLevelViewportType( ClosedLevelViewport, PreviousViewportType );
        AddInfo( FString::Printf( TEXT( "The type of the level viewport is restored: %s" ), bViewportTypeIsRestored ? TEXT( "yes" ) : TEXT( "no" ) ) );
    }
    if( EposSequencerSettings->GetMovieRendererName() != PreviousMovieRendererName )
    {
        AddInfo( FString::Printf( TEXT( "The editor changed the movie renderer from '%s' to '%s': restored" ), *PreviousMovieRendererName, *EposSequencerSettings->GetMovieRendererName() ) );
        EposSequencerSettings->SetMovieRendererName( PreviousMovieRendererName );
    }

    DestroyTestSequence( Board );
    DestroyTestSequence( Shot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSpikeTransientParentIsNotFoundTest, "Odyssey.Epos.Spike.TransientParentIsNotFound", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSpikeTransientParentIsNotFoundTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UBoardSequence* Board = CreateTestBoard();
    UShotSequence* Shot = CreateTestShot();
    AddTestSection( Board, Shot, 48 );

    const double StartSeconds = FPlatformTime::Seconds();
    const TArray<UEposMovieSceneSequence*> Hierarchy = BoardHelpers::FindParents( Shot );
    AddInfo( FString::Printf( TEXT( "FindParents of a shot in a transient board: %d sequence(s), in %.3f s" ), Hierarchy.Num(), FPlatformTime::Seconds() - StartSeconds ) );

    TestEqual( TEXT( "The hierarchy of a shot in a transient board only holds the shot: the transient board is not an asset" ), Hierarchy.Num(), 1 );

    DestroyTestSequence( Board );
    DestroyTestSequence( Shot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSpikeInMemoryParentIsFoundTest, "Odyssey.Epos.Spike.InMemoryParentIsFound", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSpikeInMemoryParentIsFoundTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Not transient, never saved: only known by the asset registry as in-memory assets
    UBoardSequence* Board = CreateTestBoard( /* bTransient */ false );
    UShotSequence* Shot = CreateTestShot( /* bTransient */ false );
    FAssetRegistryModule::AssetCreated( Board );
    FAssetRegistryModule::AssetCreated( Shot );

    AddTestSection( Board, Shot, 48 );

    const TArray<UEposMovieSceneSequence*> Hierarchy = BoardHelpers::FindParents( Shot );
    AddInfo( FString::Printf( TEXT( "FindParents of a shot in an in-memory board: %d sequence(s)" ), Hierarchy.Num() ) );

    if( TestEqual( TEXT( "The hierarchy of a shot in an in-memory board holds the board and the shot" ), Hierarchy.Num(), 2 ) )
    {
        TestTrue( TEXT( "The board is the root of the hierarchy" ), Hierarchy[0] == Board );
        TestTrue( TEXT( "The shot is the leaf of the hierarchy" ), Hierarchy[1] == Shot );
    }

    FAssetRegistryModule::AssetDeleted( Board );
    FAssetRegistryModule::AssetDeleted( Shot );
    Board->GetPackage()->SetDirtyFlag( false );
    Shot->GetPackage()->SetDirtyFlag( false );
    DestroyTestSequence( Board );
    DestroyTestSequence( Shot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSpikeTestViewportClientIsCurrentTest, "Odyssey.Epos.Spike.TestViewportClientIsCurrent", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSpikeTestViewportClientIsCurrentTest::RunTest( const FString& Parameters )
{
    const int32 PreviousClientCount = GEditor->GetLevelViewportClients().Num();
    AddInfo( FString::Printf( TEXT( "Before: %d level viewport clients, a current one: %s" ), PreviousClientCount, GCurrentLevelEditingViewportClient ? TEXT( "yes" ) : TEXT( "no" ) ) );

    {
        const TSharedRef<FLevelEditorViewportClient> ViewportClient = MakeShareable( new FLevelEditorViewportClient( nullptr ) );
        const TGuardValue<FLevelEditorViewportClient*> CurrentClientGuard( GCurrentLevelEditingViewportClient, &ViewportClient.Get() );

        TestEqual( TEXT( "A viewport client made without viewport is known by the editor" ), GEditor->GetLevelViewportClients().Num(), PreviousClientCount + 1 );

        ViewportClient->SetViewLocation( FVector( 100., 200., 300. ) );
        TestEqual( TEXT( "The current viewport client gives the location set on the test one" ), GCurrentLevelEditingViewportClient->GetViewLocation(), FVector( 100., 200., 300. ) );
        TestTrue( TEXT( "The test viewport client works in the world of the editor" ), ViewportClient->GetWorld() == GEditor->GetEditorWorldContext().World() );
    }

    TestEqual( TEXT( "The test viewport client is forgotten by the editor once destroyed" ), GEditor->GetLevelViewportClients().Num(), PreviousClientCount );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSpikeGridOverlayPaintsReadableLinesTest, "Odyssey.Epos.Spike.GridOverlayPaintsReadableLines", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSpikeGridOverlayPaintsReadableLinesTest::RunTest( const FString& Parameters )
{
    SFilmOverlayOptions::RegisterDefaultOverlays();

    const TSharedPtr<IFilmOverlay> Grid = UFilmOverlayToolkit2::GetPrimaryFilmOverlays().FindRef( TEXT( "Grid3x3" ) );
    if( !TestTrue( TEXT( "The 3x3 grid is a default overlay" ), Grid.IsValid() ) )
        return true;

    const FGeometry Geometry = FGeometry::MakeRoot( FVector2D( 300., 150. ), FSlateLayoutTransform() );
    FSlateWindowElementList DrawElements( nullptr );
    Grid->Paint( Geometry, FSlateRect( 0.f, 0.f, 300.f, 150.f ), DrawElements, 0 );

    const FSlateDrawElementArray<FSlateLineElement>& Lines = DrawElements.GetUncachedDrawElements().Get<static_cast<uint8>( EElementType::ET_Line )>();
    if( TestEqual( TEXT( "A 3x3 grid paints 4 lines" ), Lines.Num(), 4 ) )
    {
        const TArray<FVector2f>& FirstVerticalPoints = Lines[0].GetPoints();
        if( TestEqual( TEXT( "A line of the grid has 2 points" ), FirstVerticalPoints.Num(), 2 ) )
        {
            TestEqual( TEXT( "The first vertical line starts at the first third of the width, at the top" ), FirstVerticalPoints[0], FVector2f( 100.f, 0.f ) );
            TestEqual( TEXT( "The first vertical line ends at the first third of the width, at the bottom" ), FirstVerticalPoints[1], FVector2f( 100.f, 150.f ) );
        }

        const TArray<FVector2f>& LastHorizontalPoints = Lines[3].GetPoints();
        if( TestEqual( TEXT( "The last line of the grid has 2 points" ), LastHorizontalPoints.Num(), 2 ) )
        {
            TestEqual( TEXT( "The last horizontal line starts at the left, at the second third of the height" ), LastHorizontalPoints[0], FVector2f( 0.f, 100.f ) );
            TestEqual( TEXT( "The last horizontal line ends at the right, at the second third of the height" ), LastHorizontalPoints[1], FVector2f( 300.f, 100.f ) );
        }
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
