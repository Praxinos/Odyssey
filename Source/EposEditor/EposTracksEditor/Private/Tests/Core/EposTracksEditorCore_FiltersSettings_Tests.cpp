// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CineCameraSettings.h"
#include "Filters/ISequencerTrackFilters.h"
#include "Filters/SequencerFilterBase.h"
#include "Filters/SequencerTrackFilterBase.h"
#include "ISequencer.h"
#include "ISequencerTrackEditor.h"
#include "LevelSequence.h"
#include "Misc/AutomationTest.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Templates/SharedPointer.h"
#include "UObject/Class.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "Filters/CinematicBoardSequencerFilters.h"
#include "Filters/NoteSequencerFilters.h"
#include "Filters/SingleCameraCutSequencerFilters.h"
#include "NoteTrack/MovieSceneNoteTrack.h"
#include "Settings/EposTracksEditorSettings.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-189: the commands of a filter unregistered while another filter of the same class is alive (two Sequencers opened, one closed);
// - EPOS-BUG-190: the note filter and the single camera cut filter asked about a null sequence;
// - EPOS-BUG-191: a default section duration which is null or negative.
//
// Not tested either:
// - UEposTracksEditorSettings::SetDefaultSectionDuration() and an edition which is not interactive: both save the configuration file of the user;
// - the tracks a filter keeps in the outliner of the Sequencer: it needs the items of the outliner, which are not proven to exist without a window.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** The filters of the tracks, as the filter interface of a Sequencer gives them. */
using FFiltersSettingsTestFilter = FSequencerFilterBase<FSequencerTrackFilterType>;

/**
 * Find a filter of the tracks offered by a Sequencer.
 *
 * The filters offered are the ones kept by the Sequencer for its root sequence when it is opened.
 *
 * @param Sequencer     The Sequencer.
 * @param FilterName    The name of the filter (not its displayed name), such as "Note".
 * @return              The filter, or null if the Sequencer does not offer it.
 */
static TSharedPtr<FFiltersSettingsTestFilter>
FindFiltersSettingsTestFilter( const ISequencer& Sequencer, const FString& FilterName )
{
    const TSharedRef<ISequencerTrackFilters> FilterInterface = Sequencer.GetFilterInterface();
    const TArray<TSharedRef<FFiltersSettingsTestFilter>> Filters = FilterInterface->GetCommonFilters<FSequencerTrackFilterType>();
    for( const TSharedRef<FFiltersSettingsTestFilter>& Filter : Filters )
    {
        if( Filter->GetName() == FilterName )
        {
            return Filter;
        }
    }

    return nullptr;
}

/**
 * Find a filter of the tracks a Sequencer must offer, and fail the test if it does not.
 *
 * @param Test          The running test, which gets an error when the filter is not found.
 * @param Sequencer     The Sequencer.
 * @param FilterName    The name of the filter (not its displayed name), such as "Note".
 * @return              The filter, or null if the Sequencer does not offer it.
 */
static TSharedPtr<FFiltersSettingsTestFilter>
FindFiltersSettingsTestExpectedFilter( FAutomationTestBase& Test, const ISequencer& Sequencer, const FString& FilterName )
{
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestFilter( Sequencer, FilterName );
    if( !Filter.IsValid() )
    {
        Test.AddError( FString::Printf( TEXT( "The Sequencer does not offer the filter '%s', so the test cannot ask it" ), *FilterName ) );
    }

    return Filter;
}

/**
 * Create a sequence of a class which is neither a board, nor a shot, nor a level sequence: an animation of a widget.
 *
 * The class is found by its path: the module does not depend on the module of the widgets.
 *
 * @param Test  The running test, which gets an error when the class is not loaded.
 * @return      The sequence, transient, or null if its class is not loaded.
 */
static UMovieSceneSequence*
CreateFiltersSettingsTestOtherSequence( FAutomationTestBase& Test )
{
    const TCHAR* ClassPath = TEXT( "/Script/UMG.WidgetAnimation" );
    UClass* SequenceClass = FindObject<UClass>( nullptr, ClassPath );
    if( !SequenceClass )
    {
        Test.AddError( FString::Printf( TEXT( "The class '%s' is not loaded, so the test cannot create a sequence of it" ), ClassPath ) );
        return nullptr;
    }

    return NewObject<UMovieSceneSequence>( GetTransientPackage(), SequenceClass, NAME_None, RF_Transient );
}

/**
 * Create a track of a class which belongs to no sequence.
 *
 * A Sequencer chooses the editor of a track from the class of the track only.
 */
static UMovieSceneTrack*
CreateFiltersSettingsTestTrack( UClass* TrackClass )
{
    return NewObject<UMovieSceneTrack>( GetTransientPackage(), TrackClass, NAME_None, RF_Transient );
}

/**
 * Create settings of the Epos tracks editor which are not the ones of the editor, with a known camera.
 *
 * The settings of the user are not touched and nothing is saved.
 * The camera: sensor 36 x 24 mm (aspect ratio 1.5), focal length 18 mm inside a lens from 4 to 1000 mm (horizontal field of view 90 degrees),
 * aperture 2.8 inside a lens from 1.2 to 22.
 */
static UEposTracksEditorSettings*
CreateFiltersSettingsTestSettings()
{
    UEposTracksEditorSettings* Settings = NewObject<UEposTracksEditorSettings>( GetTransientPackage(), NAME_None, RF_Transient );

    FCameraSettings& CameraSettings = Settings->CameraSettings;
    CameraSettings.Filmback.SensorWidth = 36.f;
    CameraSettings.Filmback.SensorHeight = 24.f;
    CameraSettings.Filmback.SensorAspectRatio = 1.5f;
    CameraSettings.LensSettings.MinFocalLength = 4.f;
    CameraSettings.LensSettings.MaxFocalLength = 1000.f;
    CameraSettings.LensSettings.MinFStop = 1.2f;
    CameraSettings.LensSettings.MaxFStop = 22.f;
    CameraSettings.CurrentFocalLength = 18.f;
    CameraSettings.CurrentAperture = 2.8f;
    CameraSettings.CurrentHorizontalFOV = 90.f;

    return Settings;
}

/**
 * Validate the camera of settings, like a Blueprint or a script does after changing it.
 *
 * The validation function is private: it is called by its name.
 *
 * @param Test      The running test, which gets an error when the function is not found.
 * @param Settings  The settings to validate.
 * @return          Whether the validation ran.
 */
static bool
UpdateFiltersSettingsTestValues( FAutomationTestBase& Test, UEposTracksEditorSettings* Settings )
{
    UFunction* UpdateFunction = Settings->FindFunction( FName( TEXT( "UpdateValues" ) ) );
    if( !UpdateFunction )
    {
        Test.AddError( TEXT( "The settings of the Epos tracks editor have no function 'UpdateValues', so the test cannot validate them" ) );
        return false;
    }

    Settings->ProcessEvent( UpdateFunction, nullptr );

    return true;
}

/**
 * Tell settings that one of their properties is being edited, like the details panel does while a slider is dragged.
 *
 * The edition is interactive: the settings save their configuration file after any other kind of edition.
 *
 * @param Test          The running test, which gets an error when the property is not found.
 * @param Settings      The settings whose property is edited.
 * @param Struct        The structure declaring the property.
 * @param PropertyName  The name of the property.
 * @return              Whether the settings were told.
 */
static bool
NotifyFiltersSettingsTestEdition( FAutomationTestBase& Test, UEposTracksEditorSettings* Settings, const UScriptStruct* Struct, FName PropertyName )
{
    FProperty* Property = Struct->FindPropertyByName( PropertyName );
    if( !Property )
    {
        Test.AddError( FString::Printf( TEXT( "The structure '%s' has no property '%s', so the test cannot edit it" ), *Struct->GetName(), *PropertyName.ToString() ) );
        return false;
    }

    FPropertyChangedEvent PropertyChangedEvent( Property, EPropertyChangeType::Interactive );

    // The notification is only reachable through the base class
    UObject* Object = Settings;
    Object->PostEditChangeProperty( PropertyChangedEvent );

    return true;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// The names of the filters, which a board lists in UBoardSequence::IsFilterSupportedImpl() without including the filters
// (the names listed by a shot are tested with the shot: Odyssey.Epos.Sequence.ShotSequence.IsFilterSupported...)

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersBoardSequenceKnowsNameOfBoardFilterTest, "Odyssey.Epos.TracksEditor.Filters.BoardSequenceKnowsNameOfBoardFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersBoardSequenceKnowsNameOfBoardFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board supports the filter named like the filter of the board tracks" ), Board->IsFilterSupported( FSequencerTrackFilter_CinematicBoard::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersBoardSequenceKnowsNameOfNoteFilterTest, "Odyssey.Epos.TracksEditor.Filters.BoardSequenceKnowsNameOfNoteFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersBoardSequenceKnowsNameOfNoteFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board supports the filter named like the filter of the note tracks" ), Board->IsFilterSupported( FSequencerTrackFilter_Note::StaticName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersBoardSequenceKnowsNameOfSingleCameraCutFilterTest, "Odyssey.Epos.TracksEditor.Filters.BoardSequenceKnowsNameOfSingleCameraCutFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersBoardSequenceKnowsNameOfSingleCameraCutFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    const UBoardSequence* Board = Sequences.CreateBoard();

    TestTrue( TEXT( "A board supports the filter named like the filter of the single camera cut tracks of its shots" ), Board->IsFilterSupported( FSequencerTrackFilter_SingleCameraCut::StaticName() ) );

    return true;
}

//---
// The filters a Sequencer offers: each one is added by its extension class, then kept or not for the root sequence

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersSequencerOnBoardOffersBoardFilterTest, "Odyssey.Epos.TracksEditor.Filters.SequencerOnBoardOffersBoardFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersSequencerOnBoardOffersBoardFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateBoard() );

    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestFilter( *BareSequencer.Sequencer, FSequencerTrackFilter_CinematicBoard::StaticName() );

    TestTrue( TEXT( "A Sequencer opened on a board offers the filter of the board tracks" ), Filter.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersSequencerOnBoardOffersSingleCameraCutFilterTest, "Odyssey.Epos.TracksEditor.Filters.SequencerOnBoardOffersSingleCameraCutFilterOfItsShots", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersSequencerOnBoardOffersSingleCameraCutFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateBoard() );

    // The filters are chosen for the root sequence only: the board asks for the filter its shots need, by its name
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestFilter( *BareSequencer.Sequencer, FSequencerTrackFilter_SingleCameraCut::StaticName() );

    TestTrue( TEXT( "A Sequencer opened on a board offers the filter of the single camera cut tracks, for the shots of the board" ), Filter.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersSequencerOnShotOffersSingleCameraCutFilterTest, "Odyssey.Epos.TracksEditor.Filters.SequencerOnShotOffersSingleCameraCutFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersSequencerOnShotOffersSingleCameraCutFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );

    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestFilter( *BareSequencer.Sequencer, FSequencerTrackFilter_SingleCameraCut::StaticName() );

    TestTrue( TEXT( "A Sequencer opened on a shot offers the filter of the single camera cut tracks" ), Filter.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersSequencerOnShotOffersNoteFilterTest, "Odyssey.Epos.TracksEditor.Filters.SequencerOnShotOffersNoteFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersSequencerOnShotOffersNoteFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );

    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestFilter( *BareSequencer.Sequencer, FSequencerTrackFilter_Note::StaticName() );

    TestTrue( TEXT( "A Sequencer opened on a shot offers the filter of the note tracks" ), Filter.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersSequencerOnShotDoesNotOfferBoardFilterTest, "Odyssey.Epos.TracksEditor.Filters.SequencerOnShotDoesNotOfferBoardFilter", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersSequencerOnShotDoesNotOfferBoardFilterTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );

    // The list of the filters must be a live one: a filter a shot is offered is found in it
    if( !FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_Note::StaticName() ).IsValid() )
    {
        return false;
    }

    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestFilter( *BareSequencer.Sequencer, FSequencerTrackFilter_CinematicBoard::StaticName() );

    TestFalse( TEXT( "A Sequencer opened on a shot does not offer the filter of the board tracks" ), Filter.IsValid() );

    return true;
}

//---
// The sequences each filter says it supports

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersBoardFilterSupportsBoardTest, "Odyssey.Epos.TracksEditor.Filters.BoardFilterSupportsBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersBoardFilterSupportsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestBareSequencer BareSequencer( Board );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_CinematicBoard::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }

    TestTrue( TEXT( "The filter of the board tracks supports a board" ), Filter->SupportsSequence( Board ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersBoardFilterRefusesShotTest, "Odyssey.Epos.TracksEditor.Filters.BoardFilterRefusesShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersBoardFilterRefusesShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestBareSequencer BareSequencer( Sequences.CreateBoard() );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_CinematicBoard::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }

    TestFalse( TEXT( "The filter of the board tracks does not support a shot, which accepts no board track" ), Filter->SupportsSequence( Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersNoteFilterSupportsBoardTest, "Odyssey.Epos.TracksEditor.Filters.NoteFilterSupportsBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersNoteFilterSupportsBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_Note::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }

    TestTrue( TEXT( "The filter of the note tracks supports a board" ), Filter->SupportsSequence( Board ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersNoteFilterSupportsShotTest, "Odyssey.Epos.TracksEditor.Filters.NoteFilterSupportsShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersNoteFilterSupportsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestBareSequencer BareSequencer( Shot );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_Note::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }

    TestTrue( TEXT( "The filter of the note tracks supports a shot" ), Filter->SupportsSequence( Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersNoteFilterSupportsLevelSequenceTest, "Odyssey.Epos.TracksEditor.Filters.NoteFilterSupportsLevelSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersNoteFilterSupportsLevelSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_Note::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }
    ULevelSequence* LevelSequence = NewObject<ULevelSequence>( GetTransientPackage(), NAME_None, RF_Transient );

    TestTrue( TEXT( "The filter of the note tracks supports a level sequence" ), Filter->SupportsSequence( LevelSequence ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersNoteFilterRefusesAnotherSequenceClassTest, "Odyssey.Epos.TracksEditor.Filters.NoteFilterRefusesAnotherSequenceClass", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersNoteFilterRefusesAnotherSequenceClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_Note::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }
    UMovieSceneSequence* WidgetAnimation = CreateFiltersSettingsTestOtherSequence( *this );
    if( !WidgetAnimation )
    {
        return false;
    }

    TestFalse( TEXT( "The filter of the note tracks does not support a sequence which is neither a board, nor a shot, nor a level sequence" ), Filter->SupportsSequence( WidgetAnimation ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersSingleCameraCutFilterSupportsShotTest, "Odyssey.Epos.TracksEditor.Filters.SingleCameraCutFilterSupportsShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersSingleCameraCutFilterSupportsShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestBareSequencer BareSequencer( Shot );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_SingleCameraCut::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }

    TestTrue( TEXT( "The filter of the single camera cut tracks supports a shot" ), Filter->SupportsSequence( Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorFiltersSingleCameraCutFilterRefusesBoardTest, "Odyssey.Epos.TracksEditor.Filters.SingleCameraCutFilterRefusesBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorFiltersSingleCameraCutFilterRefusesBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    const TSharedPtr<FFiltersSettingsTestFilter> Filter = FindFiltersSettingsTestExpectedFilter( *this, *BareSequencer.Sequencer, FSequencerTrackFilter_SingleCameraCut::StaticName() );
    if( !Filter.IsValid() )
    {
        return false;
    }

    // A board accepts the single camera cut track, for its shots, but holds none itself
    TestFalse( TEXT( "The filter of the single camera cut tracks does not support a board, although a board accepts the single camera cut track" ), Filter->SupportsSequence( Board ) );

    return true;
}

//---
// The track editors the module registers: a Sequencer opened on an Epos sequence has the editor of each Epos track.
// Each of these track classes is accepted by its Epos editor only, so finding an editor proves the registration.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorModuleSequencerOnBoardHasEditorOfBoardTrackTest, "Odyssey.Epos.TracksEditor.Module.SequencerOnBoardHasEditorOfBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorModuleSequencerOnBoardHasEditorOfBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestBareSequencer BareSequencer( Board );

    const TSharedPtr<ISequencerTrackEditor> TrackEditor = BareSequencer.Sequencer->GetTrackEditor( FTestSequences::GetBoardTrack( Board ) );

    TestTrue( TEXT( "A Sequencer opened on a board has an editor for the board track" ), TrackEditor.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorModuleSequencerOnBoardHasEditorOfSingleCameraCutTrackTest, "Odyssey.Epos.TracksEditor.Module.SequencerOnBoardHasEditorOfSingleCameraCutTrackOfItsShots", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorModuleSequencerOnBoardHasEditorOfSingleCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateBoard() );
    UMovieSceneTrack* SingleCameraCutTrack = CreateFiltersSettingsTestTrack( UMovieSceneSingleCameraCutTrack::StaticClass() );

    // The track editors are chosen for the root sequence only: the board must keep the editor its shots need
    const TSharedPtr<ISequencerTrackEditor> TrackEditor = BareSequencer.Sequencer->GetTrackEditor( SingleCameraCutTrack );

    TestTrue( TEXT( "A Sequencer opened on a board has an editor for the single camera cut track of the shots of the board" ), TrackEditor.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorModuleSequencerOnShotHasEditorOfSingleCameraCutTrackTest, "Odyssey.Epos.TracksEditor.Module.SequencerOnShotHasEditorOfSingleCameraCutTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorModuleSequencerOnShotHasEditorOfSingleCameraCutTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    UMovieSceneTrack* SingleCameraCutTrack = CreateFiltersSettingsTestTrack( UMovieSceneSingleCameraCutTrack::StaticClass() );

    const TSharedPtr<ISequencerTrackEditor> TrackEditor = BareSequencer.Sequencer->GetTrackEditor( SingleCameraCutTrack );

    TestTrue( TEXT( "A Sequencer opened on a shot has an editor for the single camera cut track" ), TrackEditor.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorModuleSequencerOnShotHasEditorOfNoteTrackTest, "Odyssey.Epos.TracksEditor.Module.SequencerOnShotHasEditorOfNoteTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorModuleSequencerOnShotHasEditorOfNoteTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    FTestBareSequencer BareSequencer( Sequences.CreateShot() );
    UMovieSceneTrack* NoteTrack = CreateFiltersSettingsTestTrack( UMovieSceneNoteTrack::StaticClass() );

    const TSharedPtr<ISequencerTrackEditor> TrackEditor = BareSequencer.Sequencer->GetTrackEditor( NoteTrack );

    TestTrue( TEXT( "A Sequencer opened on a shot has an editor for the note track" ), TrackEditor.IsValid() );

    return true;
}

//---
// The validation of the camera of the settings

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateRaisesMaximumFocalLengthTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesRaisesMaximumFocalLengthToMinimum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateRaisesMaximumFocalLengthTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.LensSettings.MinFocalLength = 50.f;
    Settings->CameraSettings.LensSettings.MaxFocalLength = 20.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "A maximum focal length of 20 under a minimum of 50 is raised to 50" ), Settings->CameraSettings.LensSettings.MaxFocalLength, 50.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateRaisesFocalLengthTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesRaisesFocalLengthToLensMinimum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateRaisesFocalLengthTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.CurrentFocalLength = 2.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "A focal length of 2 with a lens from 4 to 1000 is raised to 4" ), Settings->CameraSettings.CurrentFocalLength, 4.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateLowersFocalLengthTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesLowersFocalLengthToLensMaximum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateLowersFocalLengthTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.CurrentFocalLength = 2000.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "A focal length of 2000 with a lens from 4 to 1000 is lowered to 1000" ), Settings->CameraSettings.CurrentFocalLength, 1000.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateRaisesApertureTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesRaisesApertureToLensMinimum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateRaisesApertureTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.CurrentAperture = 1.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "An aperture of 1 with a lens from 1.2 to 22 is raised to 1.2" ), Settings->CameraSettings.CurrentAperture, 1.2f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateLowersApertureTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesLowersApertureToLensMaximum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateLowersApertureTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.CurrentAperture = 32.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "An aperture of 32 with a lens from 1.2 to 22 is lowered to 22" ), Settings->CameraSettings.CurrentAperture, 22.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateComputesSensorAspectRatioTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesComputesSensorAspectRatio", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateComputesSensorAspectRatioTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.Filmback.SensorWidth = 48.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "The aspect ratio of a sensor of 48 x 24 is 2" ), Settings->CameraSettings.Filmback.SensorAspectRatio, 2.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateSensorWithoutHeightTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesGivesNoAspectRatioToSensorWithoutHeight", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateSensorWithoutHeightTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.Filmback.SensorHeight = 0.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "The aspect ratio of a sensor whose height is 0 is 0" ), Settings->CameraSettings.Filmback.SensorAspectRatio, 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateComputesFieldOfViewTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesComputesHorizontalFieldOfView", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateComputesFieldOfViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.CurrentHorizontalFOV = 10.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    // 2 * atan( 36 / ( 2 * 18 ) ) = 2 * atan( 1 ) = 90 degrees
    TestEqual( TEXT( "The horizontal field of view of a sensor 36 wide behind a focal length of 18 is 90 degrees" ), Settings->CameraSettings.CurrentHorizontalFOV, 90.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateFieldOfViewOfClampedFocalLengthTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesComputesFieldOfViewFromClampedFocalLength", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateFieldOfViewOfClampedFocalLengthTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.LensSettings.MinFocalLength = 18.f;
    Settings->CameraSettings.CurrentFocalLength = 5.f;
    Settings->CameraSettings.CurrentHorizontalFOV = 10.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    // The focal length of 5 is first raised to the minimum of the lens, 18: 2 * atan( 36 / ( 2 * 18 ) ) = 90 degrees
    TestEqual( TEXT( "The horizontal field of view is the one of the focal length raised to the minimum of the lens, 90 degrees" ), Settings->CameraSettings.CurrentHorizontalFOV, 90.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsUpdateFieldOfViewWithoutFocalLengthTest, "Odyssey.Epos.TracksEditor.Settings.UpdateValuesGivesNoFieldOfViewWithoutFocalLength", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsUpdateFieldOfViewWithoutFocalLengthTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.LensSettings.MinFocalLength = 0.f;
    Settings->CameraSettings.CurrentFocalLength = 0.f;

    if( !UpdateFiltersSettingsTestValues( *this, Settings ) )
    {
        return false;
    }

    TestEqual( TEXT( "The horizontal field of view of a focal length of 0 is 0" ), Settings->CameraSettings.CurrentHorizontalFOV, 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsNewSettingsValidateTheirCameraTest, "Odyssey.Epos.TracksEditor.Settings.NewSettingsValidateTheirCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsNewSettingsValidateTheirCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The values new settings start from, like the ones read from a configuration file: not validated
    UEposTracksEditorSettings* SourceSettings = CreateFiltersSettingsTestSettings();
    SourceSettings->CameraSettings.LensSettings.MinFocalLength = 50.f;
    SourceSettings->CameraSettings.LensSettings.MaxFocalLength = 20.f;

    const UEposTracksEditorSettings* Settings = NewObject<UEposTracksEditorSettings>( GetTransientPackage(), UEposTracksEditorSettings::StaticClass(), NAME_None, RF_Transient, SourceSettings );

    TestEqual( TEXT( "New settings starting with a maximum focal length of 20 under a minimum of 50 raise it to 50" ), Settings->CameraSettings.LensSettings.MaxFocalLength, 50.f );

    return true;
}

//---
// The edition of the settings

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsEditedMaximumFocalLengthIsKeptTest, "Odyssey.Epos.TracksEditor.Settings.EditedMaximumFocalLengthLowersMinimum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsEditedMaximumFocalLengthIsKeptTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.LensSettings.MinFocalLength = 50.f;
    Settings->CameraSettings.LensSettings.MaxFocalLength = 20.f;

    if( !NotifyFiltersSettingsTestEdition( *this, Settings, FCameraLensSettings::StaticStruct(), GET_MEMBER_NAME_CHECKED( FCameraLensSettings, MaxFocalLength ) ) )
    {
        return false;
    }

    TestEqual( TEXT( "A maximum focal length edited to 20 under a minimum of 50 is kept" ), Settings->CameraSettings.LensSettings.MaxFocalLength, 20.f );
    TestEqual( TEXT( "A maximum focal length edited to 20 lowers the minimum of 50 to 20" ), Settings->CameraSettings.LensSettings.MinFocalLength, 20.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsEditedMinimumFocalLengthIsKeptTest, "Odyssey.Epos.TracksEditor.Settings.EditedMinimumFocalLengthRaisesMaximum", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsEditedMinimumFocalLengthIsKeptTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.LensSettings.MinFocalLength = 50.f;
    Settings->CameraSettings.LensSettings.MaxFocalLength = 20.f;

    if( !NotifyFiltersSettingsTestEdition( *this, Settings, FCameraLensSettings::StaticStruct(), GET_MEMBER_NAME_CHECKED( FCameraLensSettings, MinFocalLength ) ) )
    {
        return false;
    }

    TestEqual( TEXT( "A minimum focal length edited to 50 over a maximum of 20 is kept" ), Settings->CameraSettings.LensSettings.MinFocalLength, 50.f );
    TestEqual( TEXT( "A minimum focal length edited to 50 raises the maximum of 20 to 50" ), Settings->CameraSettings.LensSettings.MaxFocalLength, 50.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorSettingsEditionValidatesCameraTest, "Odyssey.Epos.TracksEditor.Settings.EditionValidatesCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorSettingsEditionValidatesCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    UEposTracksEditorSettings* Settings = CreateFiltersSettingsTestSettings();
    Settings->CameraSettings.Filmback.SensorWidth = 48.f;

    if( !NotifyFiltersSettingsTestEdition( *this, Settings, FCameraFilmbackSettings::StaticStruct(), GET_MEMBER_NAME_CHECKED( FCameraFilmbackSettings, SensorWidth ) ) )
    {
        return false;
    }

    TestEqual( TEXT( "After the width of a sensor is edited to 48 with a height of 24, the aspect ratio of the sensor is 2" ), Settings->CameraSettings.Filmback.SensorAspectRatio, 2.f );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
