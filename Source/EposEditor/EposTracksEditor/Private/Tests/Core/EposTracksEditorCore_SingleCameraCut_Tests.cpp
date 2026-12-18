// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "Containers/Map.h"
#include "EntitySystem/MovieSceneSharedPlaybackState.h"
#include "Math/Range.h"
#include "Math/RangeBound.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameTime.h"
#include "Misc/Guid.h"
#include "Misc/QualifiedFrameTime.h"
#include "MovieScene.h"
#include "MovieSceneCommonHelpers.h"
#include "MovieSceneFrameMigration.h"
#include "MovieSceneObjectBindingID.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-027: the range of a locked or read-only camera cut section set through SetRange;
// - EPOS-BUG-028: a camera cut added to an empty track after the end of the playback range;
// - EPOS-BUG-035, EPOS-BUG-036: the blend and the null section of the track instance (not reachable from here anyway).

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Binding of the first camera of the single camera cut tests. */
const FGuid SingleCameraCutTestFirstCameraGuid( 0x11111111, 0x11111111, 0x11111111, 0x11111111 );

/** Binding of the second camera of the single camera cut tests. */
const FGuid SingleCameraCutTestSecondCameraGuid( 0x22222222, 0x22222222, 0x22222222, 0x22222222 );

/** Binding which no section of the single camera cut tests uses. */
const FGuid SingleCameraCutTestUnusedCameraGuid( 0x33333333, 0x33333333, 0x33333333, 0x33333333 );

/**
 * A transient shot of 48 frames with an empty single camera cut track, added like the track editor does.
 *
 * The track is the camera cut track of the movie scene: this is how the shot finds it when it is resized.
 */
struct FSingleCameraCutTestShot
{
    FSingleCameraCutTestShot()
    {
        Shot = Sequences.CreateShot();
        MovieScene = Shot->GetMovieScene();
        MovieScene->SetPlaybackRange( FramesToRange( 0, 48 ) );
        Track = Cast<UMovieSceneSingleCameraCutTrack>( MovieScene->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() ) );
        BaseTrack = Track;
    }

    FSingleCameraCutTestShot( const FSingleCameraCutTestShot& ) = delete;
    FSingleCameraCutTestShot& operator=( const FSingleCameraCutTestShot& ) = delete;

    /** Add a camera cut switching to a camera, at a displayed frame of the shot. */
    UMovieSceneSingleCameraCutSection* AddCut( const FGuid& CameraGuid, int32 Frame )
    {
        return Track->AddNewSingleCameraCut( UE::MovieScene::FRelativeObjectBindingID( CameraGuid ), FrameToTick( Frame ) );
    }

    /** Owner of the shot. */
    FTestSequences Sequences;

    /** The shot holding the track. */
    UShotSequence* Shot = nullptr;

    /** The movie scene of the shot. */
    UMovieScene* MovieScene = nullptr;

    /** The single camera cut track, null if the movie scene refuses it. */
    UMovieSceneSingleCameraCutTrack* Track = nullptr;

    /** The same track seen as an engine track: the functions of the engine interface are called through it, like the Sequencer does. */
    UMovieSceneTrack* BaseTrack = nullptr;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutEndTimeOfEmptyTrackIsPlaybackEndTest, "Odyssey.Epos.Tracks.SingleCameraCut.EndTimeOfEmptyTrackIsPlaybackEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutEndTimeOfEmptyTrackIsPlaybackEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }

    const FFrameNumber EndTime = TestShot.Track->FindEndTimeForCameraCut( FrameToTick( 10 ) );

    TestEqual( TEXT( "A camera cut added to an empty track of a shot of 48 frames ends at frame 48" ), EndTime.Value, 48000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutEndTimeIsEndOfExistingSectionTest, "Odyssey.Epos.Tracks.SingleCameraCut.EndTimeIsEndOfExistingSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutEndTimeIsEndOfExistingSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    // The end is moved without telling the track: the playback range still ends at frame 48.
    Section->SetEndFrame( TRangeBound<FFrameNumber>::Exclusive( FrameToTick( 24 ) ) );

    const FFrameNumber EndTime = TestShot.Track->FindEndTimeForCameraCut( FrameToTick( 10 ) );

    TestEqual( TEXT( "A camera cut added to a track whose section ends at frame 24 ends at frame 24" ), EndTime.Value, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutFirstCutSpansPlaybackRangeTest, "Odyssey.Epos.Tracks.SingleCameraCut.FirstCutSpansPlaybackRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutFirstCutSpansPlaybackRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }

    const UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 10 );

    TestTrue( TEXT( "The first camera cut of a shot of 48 frames, asked at frame 10, spans the frames [0, 48)" ), Section->GetRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutCutAtSameTimeSwapsCameraTest, "Odyssey.Epos.Tracks.SingleCameraCut.CutAtSameTimeSwapsCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutCutAtSameTimeSwapsCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const UMovieSceneSingleCameraCutSection* FirstSection = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    const UMovieSceneSingleCameraCutSection* SecondSection = TestShot.AddCut( SingleCameraCutTestSecondCameraGuid, 0 );

    TestTrue( TEXT( "A camera cut added at the start of the existing section reuses this section" ), SecondSection == FirstSection );
    TestTrue( TEXT( "The reused section switches to the camera of the new cut" ), FirstSection->GetCameraBindingID().GetGuid() == SingleCameraCutTestSecondCameraGuid );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutCutAtAnotherTimeReplacesSectionTest, "Odyssey.Epos.Tracks.SingleCameraCut.CutAtAnotherTimeReplacesSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutCutAtAnotherTimeReplacesSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    const UMovieSceneSingleCameraCutSection* FirstSection = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    const UMovieSceneSingleCameraCutSection* SecondSection = TestShot.AddCut( SingleCameraCutTestSecondCameraGuid, 10 );

    const TArray<UMovieSceneSection*>& AllSections = TestShot.BaseTrack->GetAllSections();
    if( TestEqual( TEXT( "The track holds 1 section after a second camera cut asked at frame 10" ), AllSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The section of the track is the one of the second camera cut" ), AllSections[0] == SecondSection );
    }
    TestFalse( TEXT( "The section of the first camera cut is no longer in the track" ), TestShot.BaseTrack->HasSection( *FirstSection ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutAddedCutResizesShotTest, "Odyssey.Epos.Tracks.SingleCameraCut.AddedCutResizesShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutAddedCutResizesShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    // The end is moved without telling the track: the playback range still ends at frame 48.
    Section->SetEndFrame( TRangeBound<FFrameNumber>::Exclusive( FrameToTick( 24 ) ) );

    TestShot.AddCut( SingleCameraCutTestSecondCameraGuid, 0 );

    TestTrue( TEXT( "Adding a camera cut to a track whose section spans the frames [0, 24) gives the shot the playback range [0, 24)" ), TestShot.MovieScene->GetPlaybackRange() == FramesToRange( 0, 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutAddSectionReplacesSectionTest, "Odyssey.Epos.Tracks.SingleCameraCut.AddSectionReplacesSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutAddSectionReplacesSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSection* FirstSection = TestShot.BaseTrack->CreateNewSection();
    UMovieSceneSection* SecondSection = TestShot.BaseTrack->CreateNewSection();
    if( !TestNotNull( TEXT( "The track creates a first section" ), FirstSection ) || !TestNotNull( TEXT( "The track creates a second section" ), SecondSection ) )
    {
        return false;
    }

    TestShot.BaseTrack->AddSection( *FirstSection );
    TestShot.BaseTrack->AddSection( *SecondSection );

    const TArray<UMovieSceneSection*>& AllSections = TestShot.BaseTrack->GetAllSections();
    if( TestEqual( TEXT( "The track holds 1 section after 2 sections are added" ), AllSections.Num(), 1 ) )
    {
        TestTrue( TEXT( "The section of the track is the last one added" ), AllSections[0] == SecondSection );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutAddSectionIgnoresOtherClassTest, "Odyssey.Epos.Tracks.SingleCameraCut.AddSectionIgnoresOtherClass", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutAddSectionIgnoresOtherClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSubSection* OtherSection = NewObject<UMovieSceneSubSection>( TestShot.Track, NAME_None, RF_Transactional );

    TestShot.BaseTrack->AddSection( *OtherSection );

    TestTrue( TEXT( "The track stays empty when a section which is not a single camera cut section is added" ), TestShot.BaseTrack->IsEmpty() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSupportsOnlyItsSectionClassTest, "Odyssey.Epos.Tracks.SingleCameraCut.SupportsOnlyItsSectionClass", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSupportsOnlyItsSectionClassTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }

    TestTrue( TEXT( "The track supports the single camera cut sections" ), TestShot.BaseTrack->SupportsType( UMovieSceneSingleCameraCutSection::StaticClass() ) );
    TestFalse( TEXT( "The track does not support the sections of another class" ), TestShot.BaseTrack->SupportsType( UMovieSceneSubSection::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutRemoveSectionEmptiesTrackTest, "Odyssey.Epos.Tracks.SingleCameraCut.RemoveSectionEmptiesTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutRemoveSectionEmptiesTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    TestShot.BaseTrack->RemoveSection( *Section );

    TestTrue( TEXT( "The track is empty once its camera cut section is removed" ), TestShot.BaseTrack->IsEmpty() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutRemoveSectionAtEmptiesTrackTest, "Odyssey.Epos.Tracks.SingleCameraCut.RemoveSectionAtEmptiesTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutRemoveSectionAtEmptiesTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    TestShot.BaseTrack->RemoveSectionAt( 0 );

    TestTrue( TEXT( "The track is empty once its section of index 0 is removed" ), TestShot.BaseTrack->IsEmpty() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutRemoveAllAnimationDataEmptiesTrackTest, "Odyssey.Epos.Tracks.SingleCameraCut.RemoveAllAnimationDataEmptiesTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutRemoveAllAnimationDataEmptiesTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    TestShot.BaseTrack->RemoveAllAnimationData();

    TestTrue( TEXT( "The track is empty once all its animation data is removed" ), TestShot.BaseTrack->IsEmpty() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutReleasedResizeResizesShotTest, "Odyssey.Epos.Tracks.SingleCameraCut.ReleasedResizeResizesShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutReleasedResizeResizesShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    Section->SetEndFrame( TRangeBound<FFrameNumber>::Exclusive( FrameToTick( 24 ) ) );

    const EMovieSceneSectionMovedResult Result = TestShot.BaseTrack->OnSectionMoved( *Section, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );

    TestTrue( TEXT( "The release of the resize of the camera cut section tells that the sections changed" ), Result == EMovieSceneSectionMovedResult::SectionsChanged );
    TestTrue( TEXT( "The release of a camera cut section resized to the frames [0, 24) gives the shot the playback range [0, 24)" ), TestShot.MovieScene->GetPlaybackRange() == FramesToRange( 0, 24 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutInteractiveResizeKeepsShotDurationTest, "Odyssey.Epos.Tracks.SingleCameraCut.InteractiveResizeKeepsShotDuration", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutInteractiveResizeKeepsShotDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    Section->SetEndFrame( TRangeBound<FFrameNumber>::Exclusive( FrameToTick( 24 ) ) );

    const EMovieSceneSectionMovedResult Result = TestShot.BaseTrack->OnSectionMoved( *Section, FMovieSceneSectionMovedParams( EPropertyChangeType::Interactive ) );

    TestTrue( TEXT( "A step of the resize of the camera cut section tells that nothing significant changed" ), Result == EMovieSceneSectionMovedResult::None );
    TestTrue( TEXT( "The shot keeps the playback range [0, 48) while its camera cut section is being resized to the frames [0, 24)" ), TestShot.MovieScene->GetPlaybackRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutMoveOfOtherClassIsIgnoredTest, "Odyssey.Epos.Tracks.SingleCameraCut.MoveOfOtherClassIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutMoveOfOtherClassIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    Section->SetEndFrame( TRangeBound<FFrameNumber>::Exclusive( FrameToTick( 24 ) ) );
    UMovieSceneSubSection* OtherSection = NewObject<UMovieSceneSubSection>( TestShot.Track, NAME_None, RF_Transactional );

    const EMovieSceneSectionMovedResult Result = TestShot.BaseTrack->OnSectionMoved( *OtherSection, FMovieSceneSectionMovedParams( EPropertyChangeType::ValueSet ) );

    TestTrue( TEXT( "The move of a section which is not a single camera cut section tells that nothing significant changed" ), Result == EMovieSceneSectionMovedResult::None );
    TestTrue( TEXT( "The shot keeps the playback range [0, 48) after the move of a section which is not a single camera cut section" ), TestShot.MovieScene->GetPlaybackRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionSetRangeStartsAtZeroTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.SetRangeStartsAtZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionSetRangeStartsAtZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    Section->SetRange( FramesToRange( 10, 30 ) );

    TestTrue( TEXT( "A camera cut section given the frames [10, 30) spans the frames [0, 30)" ), Section->GetRange() == FramesToRange( 0, 30 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionSetStartFrameIsIgnoredTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.SetStartFrameIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionSetStartFrameIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    Section->SetStartFrame( TRangeBound<FFrameNumber>::Inclusive( FrameToTick( 10 ) ) );

    TestTrue( TEXT( "A camera cut section of the frames [0, 48) whose start is set to frame 10 still spans the frames [0, 48)" ), Section->GetRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionTrimLeftIsIgnoredTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.TrimLeftIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionTrimLeftIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    Section->TrimSection( FQualifiedFrameTime( FFrameTime( FrameToTick( 10 ) ), TestTickRate ), true, false );

    TestTrue( TEXT( "A camera cut section of the frames [0, 48) trimmed on its left at frame 10 still spans the frames [0, 48)" ), Section->GetRange() == FramesToRange( 0, 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionTrimRightMovesEndTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.TrimRightMovesEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionTrimRightMovesEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    Section->TrimSection( FQualifiedFrameTime( FFrameTime( FrameToTick( 10 ) ), TestTickRate ), false, false );

    TestTrue( TEXT( "A camera cut section of the frames [0, 48) trimmed on its right at frame 10 spans the frames [0, 10)" ), Section->GetRange() == FramesToRange( 0, 10 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionCannotBeSplitTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.CannotBeSplit", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionCannotBeSplitTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    const UMovieSceneSection* SplitSection = Section->SplitSection( FQualifiedFrameTime( FFrameTime( FrameToTick( 10 ) ), TestTickRate ), false );

    TestNull( TEXT( "Splitting a camera cut section creates no section" ), SplitSection );
    TestTrue( TEXT( "A camera cut section of the frames [0, 48) split at frame 10 still spans the frames [0, 48)" ), Section->GetRange() == FramesToRange( 0, 48 ) );
    TestEqual( TEXT( "The track still holds 1 section after the split" ), TestShot.BaseTrack->GetAllSections().Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionEditedRangeStartsAtZeroTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.EditedRangeStartsAtZero", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionEditedRangeStartsAtZeroTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    // Like the details panel does: the value of the property is written directly, then the section is told about it.
    FStructProperty* RangeProperty = FindFProperty<FStructProperty>( UMovieSceneSection::StaticClass(), TEXT( "SectionRange" ) );
    if( !TestNotNull( TEXT( "The sections have a SectionRange property" ), RangeProperty ) )
    {
        return false;
    }
    RangeProperty->ContainerPtrToValuePtr<FMovieSceneFrameRange>( Section )->Value = FramesToRange( 5, 30 );

    FPropertyChangedEvent RangeChangedEvent( RangeProperty, EPropertyChangeType::ValueSet );
    Section->PostEditChangeProperty( RangeChangedEvent );

    TestTrue( TEXT( "A camera cut section whose range property is edited to the frames [5, 30) spans the frames [0, 30)" ), Section->GetRange() == FramesToRange( 0, 30 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionReferencesItsCameraTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.ReferencesItsCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionReferencesItsCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );

    TArray<FGuid> ReferencedBindings;
    Section->GetReferencedBindings( ReferencedBindings );

    if( TestEqual( TEXT( "A camera cut section references 1 binding" ), ReferencedBindings.Num(), 1 ) )
    {
        TestTrue( TEXT( "The binding referenced by a camera cut section is the one of its camera" ), ReferencedBindings[0] == SingleCameraCutTestFirstCameraGuid );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionRemappedBindingIsRewrittenTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.RemappedBindingIsRewritten", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionRemappedBindingIsRewrittenTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    UMovieSceneSection* BaseSection = Section;
    TMap<UE::MovieScene::FFixedObjectBindingID, UE::MovieScene::FFixedObjectBindingID> OldToNewBindings;
    OldToNewBindings.Add(
        UE::MovieScene::FFixedObjectBindingID( SingleCameraCutTestFirstCameraGuid, MovieSceneSequenceID::Root ),
        UE::MovieScene::FFixedObjectBindingID( SingleCameraCutTestSecondCameraGuid, MovieSceneSequenceID::Root ) );
    const TSharedRef<UE::MovieScene::FSharedPlaybackState> PlaybackState = MovieSceneHelpers::CreateTransientSharedPlaybackState( FTestEditorActors::GetWorld(), TestShot.Shot );

    BaseSection->OnBindingIDsUpdated( OldToNewBindings, MovieSceneSequenceID::Root, PlaybackState );

    const FMovieSceneObjectBindingID ExpectedBinding{ UE::MovieScene::FRelativeObjectBindingID( SingleCameraCutTestSecondCameraGuid ) };
    TestTrue( TEXT( "A camera cut section whose camera binding is replaced uses the new binding, relative to its own sequence" ), Section->GetCameraBindingID() == ExpectedBinding );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksSingleCameraCutSectionOtherRemappedBindingIsKeptTest, "Odyssey.Epos.Tracks.SingleCameraCut.Section.OtherRemappedBindingIsKept", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksSingleCameraCutSectionOtherRemappedBindingIsKeptTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FSingleCameraCutTestShot TestShot;
    if( !TestNotNull( TEXT( "The single camera cut track is added to the shot" ), TestShot.Track ) )
    {
        return false;
    }
    UMovieSceneSingleCameraCutSection* Section = TestShot.AddCut( SingleCameraCutTestFirstCameraGuid, 0 );
    UMovieSceneSection* BaseSection = Section;
    TMap<UE::MovieScene::FFixedObjectBindingID, UE::MovieScene::FFixedObjectBindingID> OldToNewBindings;
    OldToNewBindings.Add(
        UE::MovieScene::FFixedObjectBindingID( SingleCameraCutTestUnusedCameraGuid, MovieSceneSequenceID::Root ),
        UE::MovieScene::FFixedObjectBindingID( SingleCameraCutTestSecondCameraGuid, MovieSceneSequenceID::Root ) );
    const TSharedRef<UE::MovieScene::FSharedPlaybackState> PlaybackState = MovieSceneHelpers::CreateTransientSharedPlaybackState( FTestEditorActors::GetWorld(), TestShot.Shot );

    BaseSection->OnBindingIDsUpdated( OldToNewBindings, MovieSceneSequenceID::Root, PlaybackState );

    const FMovieSceneObjectBindingID ExpectedBinding{ UE::MovieScene::FRelativeObjectBindingID( SingleCameraCutTestFirstCameraGuid ) };
    TestTrue( TEXT( "A camera cut section keeps its camera binding when another binding is replaced" ), Section->GetCameraBindingID() == ExpectedBinding );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
