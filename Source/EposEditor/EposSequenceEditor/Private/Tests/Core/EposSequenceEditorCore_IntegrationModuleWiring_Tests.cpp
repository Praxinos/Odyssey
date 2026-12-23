// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "module wiring": what a module registers when it starts, and which another module relies on
// without including it, while the user works on a storyboard.
//
// Modules crossed: EposSequence (the boards and the shots, the list of the naming formatters, the tracks a board declares for its shots),
// EposNamingConvention (the formatters it registers), EposTracks and EposTracksEditor (the note track and its editor),
// OdysseyAnimationTracks and OdysseyAnimationTracksEditor (the timeline track of the animations and its editor), and the Sequencer
// of the engine, which holds the registrations of the track editors.
//
// Links guarded:
// - naming formatters: EposSequence gives to every board and shot a formatter it does not own; EposNamingConvention, which created it,
//   must keep it alive for as long as the sequences use it;
// - track editors: a Sequencer keeps the track editors accepting its ROOT sequence only, so the root board of a storyboard must make
//   the Sequencer keep the editors of the tracks which only exist in its shots.
//
// Tests of the kind Core: the sequences are transient objects, nothing is written on disk and no transaction is opened.

#include "ISequencer.h"
#include "ISequencerTrackEditor.h"
#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneTrack.h"
#include "Templates/SharedPointer.h"
#include "UObject/Class.h"
#include "UObject/GarbageCollection.h"
#include "UObject/Object.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "EposSequenceModule.h"
#include "INamingFormatter.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "OdysseyAnimationTimelineTrack.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-011: the formatter read once by the constructor of a sequence and used without check (sequences created before the formatters are registered,
//   formatter unregistered while sequences still point to it);
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-178: the editors of the note track and of the single camera cut track asked about no sequence.
// Not tested either, because the tests of each module already fail for every change breaking them:
// - the name a board or a shot shows through the formatter (Odyssey.Epos.NamingConvention.DisplayName.*, Odyssey.Epos.Integration.CreateStoryboard.Assets.Inserted*IsNamedAfter*);
// - the editors of the board track and of the single camera cut track kept by a Sequencer opened on a board, and the ones kept on a shot
//   (Odyssey.Epos.TracksEditor.Module.*);
// - the filters offered by a Sequencer (Odyssey.Epos.TracksEditor.Filters.*, Odyssey.Epos.Sequence.Board.IsFilterSupported.*);
// - the Board and Shot customizations of the Sequencer, the asset definitions and the editor they open (Odyssey.Epos.SequenceEditor.*Customization.*,
//   Odyssey.Epos.SequenceEditor.AssetDefinition.*, Odyssey.Epos.Integration.CreateStoryboard.Assets.OpenedStoryboardIsTheRootBoardOfTheEposLibraries);
// - the keywords the patterns of the naming convention accept (Odyssey.Epos.NamingConvention.Settings.*).
// Not tested here, because it only involves one module (a test of EposNamingConvention, not an integration test):
// - the property customizations EposNamingConvention registers for its four pattern structs.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Run a full garbage collection, like the editor does from time to time, and tell whether an object is still alive after it.
 *
 * @param Object    The object, held by no reference of the test.
 * @return          Whether the object survived the garbage collection.
 */
static bool
IsIntegrationModuleWiringObjectKeptByGarbageCollection( UObject* Object )
{
    const TWeakObjectPtr<UObject> WeakObject( Object );

    CollectGarbage( GARBAGE_COLLECTION_KEEPFLAGS );

    return WeakObject.IsValid();
}

/**
 * Create a track of a class which belongs to no sequence.
 *
 * A Sequencer chooses the editor of a track from the class of the track only.
 */
static UMovieSceneTrack*
CreateIntegrationModuleWiringLooseTrack( UClass* TrackClass )
{
    return NewObject<UMovieSceneTrack>( GetTransientPackage(), TrackClass, NAME_None, RF_Transient );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Naming formatters: created by EposNamingConvention, listed by EposSequence without any reference the garbage collector knows
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationModuleWiringBoardFormatterSurvivesAGarbageCollectionTest, "Odyssey.Epos.Integration.ModuleWiring.BoardFormatterOfTheSequencesSurvivesAGarbageCollection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationModuleWiringBoardFormatterSurvivesAGarbageCollectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The formatter every new board takes from the module of the sequences, to build its displayed name
    FEposSequenceModule& SequenceModule = FModuleManager::LoadModuleChecked<FEposSequenceModule>( TEXT( "EposSequence" ) );
    UNamingFormatter* BoardFormatter = SequenceModule.GetNamingFormatter<UNamingFormatterBoard>();
    if( !BoardFormatter )
    {
        AddError( TEXT( "The module of the sequences has no naming formatter for the boards: the test cannot run" ) );
        return true;
    }

    // The module of the sequences only lists the formatter: the module which registered it is the one keeping it alive
    TestTrue( TEXT( "The naming formatter the boards take from the module of the sequences is still alive after a garbage collection" ), IsIntegrationModuleWiringObjectKeptByGarbageCollection( BoardFormatter ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationModuleWiringShotFormatterSurvivesAGarbageCollectionTest, "Odyssey.Epos.Integration.ModuleWiring.ShotFormatterOfTheSequencesSurvivesAGarbageCollection", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationModuleWiringShotFormatterSurvivesAGarbageCollectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The formatter every new shot takes from the module of the sequences, to build its displayed name
    FEposSequenceModule& SequenceModule = FModuleManager::LoadModuleChecked<FEposSequenceModule>( TEXT( "EposSequence" ) );
    UNamingFormatter* ShotFormatter = SequenceModule.GetNamingFormatter<UNamingFormatterShot>();
    if( !ShotFormatter )
    {
        AddError( TEXT( "The module of the sequences has no naming formatter for the shots: the test cannot run" ) );
        return true;
    }

    // The module of the sequences only lists the formatter: the module which registered it is the one keeping it alive
    TestTrue( TEXT( "The naming formatter the shots take from the module of the sequences is still alive after a garbage collection" ), IsIntegrationModuleWiringObjectKeptByGarbageCollection( ShotFormatter ) );

    return true;
}

//---
// Track editors: kept by a Sequencer for its root sequence only, so the root board answers for the tracks of its shots
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationModuleWiringSequencerOfABoardHasTheEditorOfTheNoteTrackOfItsShotsTest, "Odyssey.Epos.Integration.ModuleWiring.SequencerOfABoardHasTheEditorOfTheNoteTrackOfItsShots", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationModuleWiringSequencerOfABoardHasTheEditorOfTheNoteTrackOfItsShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The Sequencer is opened on the root board, which plays the leaf shot over its frames [0, 24)
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    UMovieSceneNoteTrack* NoteTrack = Hierarchy.LeafShot->GetMovieScene()->AddTrack<UMovieSceneNoteTrack>();
    if( !NoteTrack )
    {
        AddError( TEXT( "The note track is not added to the shot played by the board: the test cannot run" ) );
        return true;
    }

    // Without editor, the Sequencer raises "Unable to find a track editor" and the notes of the shot have no row
    const TSharedPtr<ISequencerTrackEditor> TrackEditor = Hierarchy.GetSequencer()->GetTrackEditor( NoteTrack );

    TestTrue( TEXT( "A Sequencer opened on a board has an editor for the note track of a shot played by the board" ), TrackEditor.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationModuleWiringSequencerOfABoardHasTheEditorOfTheAnimationTimelineTrackOfItsShotsTest, "Odyssey.Epos.Integration.ModuleWiring.SequencerOfABoardHasTheEditorOfTheAnimationTimelineTrackOfItsShots", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationModuleWiringSequencerOfABoardHasTheEditorOfTheAnimationTimelineTrackOfItsShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The Sequencer is opened on the root board
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }

    // The track playing the animation of an animation actor of a shot: a board declares no support for it, its editor must accept the board anyway
    UMovieSceneTrack* TimelineTrack = CreateIntegrationModuleWiringLooseTrack( UOdysseyAnimationTimelineTrack::StaticClass() );

    const TSharedPtr<ISequencerTrackEditor> TrackEditor = Hierarchy.GetSequencer()->GetTrackEditor( TimelineTrack );

    TestTrue( TEXT( "A Sequencer opened on a board has an editor for the timeline track of the animations of the shots of the board" ), TrackEditor.IsValid() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
