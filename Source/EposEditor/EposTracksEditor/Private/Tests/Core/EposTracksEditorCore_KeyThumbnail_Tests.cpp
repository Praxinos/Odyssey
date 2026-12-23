// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Application/ThrottleManager.h"
#include "Containers/Array.h"
#include "Delegates/Delegate.h"
#include "ISequencer.h"
#include "Layout/Geometry.h"
#include "Math/IntPoint.h"
#include "Math/Range.h"
#include "Math/Vector2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/Optional.h"
#include "MovieSceneSection.h"
#include "MovieSceneToolsUserSettings.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Sections/MovieSceneSubSection.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Templates/UnrealTemplate.h"
#include "TrackEditorThumbnail/TrackEditorThumbnail.h"
#include "TrackEditorThumbnail/TrackEditorThumbnailPool.h"
#include "UObject/UObjectGlobals.h"

#include "Board/BoardSequence.h"
#include "KeyThumbnail/KeyThumbnailSection.h"
#include "KeyThumbnail/TrackEditorKeyThumbnail.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposTracksEditorTestAccess_TrackEditorKeyThumbnailCache.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-176: the width of a thumbnail limited by a camera ratio hard-coded to 16/9, and the last key of a list moved back by DELTA
//   (so the thumbnails are asked 16 x 16, a size no ratio above 1 changes, and the time of the last key of a list of several keys is never asserted);
// - EPOS-BUG-177: 'Set Thumbnail Time' changing and saving the settings of the user, a section created without Sequencer.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A cache of key thumbnails which draws nothing: its pool has no Sequencer and is never asked to draw, its client does nothing.
 *
 * The thumbnails are asked 16 x 16 pixels, at the normal quality, in an area 32 pixels high.
 */
struct FKeyThumbnailTestCache
{
    FKeyThumbnailTestCache()
        : Pool( MakeShared<FTrackEditorThumbnailPool>( TSharedPtr<ISequencer>() ) )
        , Cache( Pool, &Client )
    {
    }

    FKeyThumbnailTestCache( const FKeyThumbnailTestCache& ) = delete;
    FKeyThumbnailTestCache& operator=( const FKeyThumbnailTestCache& ) = delete;

    /**
     * Give the state of a section to the cache, like the tick of a section does.
     *
     * @param TimeRange         The range of the section, in seconds.
     * @param VisibleRange      The range of the view, in seconds.
     * @param Keys              The times of the keys, in seconds.
     * @param AllottedWidth     The width of the section, in pixels.
     * @param CurrentTime       The time of the application, in seconds: the cache computes again only 0.25 second after its last computation.
     */
    void Update( const TRange<double>& TimeRange, const TRange<double>& VisibleRange, const TArray<double>& Keys, int32 AllottedWidth, double CurrentTime )
    {
        Cache.Update( TimeRange, VisibleRange, Keys, FIntPoint( AllottedWidth, 32 ), FIntPoint( 16, 16 ), EThumbnailQuality::Normal, CurrentTime );
    }

    /** The client of the cache: it has no camera and does nothing. */
    IViewportThumbnailClient Client;

    /** The pool receiving the thumbnails to draw: never asked to draw them. */
    TSharedPtr<FTrackEditorThumbnailPool> Pool;

    /** The cache under test. */
    FTrackEditorKeyThumbnailCache Cache;
};

/** A section of key thumbnails whose keys are given by the test, and which counts the times its keys are asked to be built. */
class FKeyThumbnailTestSection
    : public FKeyThumbnailSection
{
public:
    FKeyThumbnailTestSection( TSharedPtr<ISequencer> InSequencer, TSharedPtr<FTrackEditorThumbnailPool> InThumbnailPool, UMovieSceneSection& InSection )
        : FKeyThumbnailSection( InSequencer, InThumbnailPool, InSection )
    {
    }

    //~ Begin FThumbnailSection interface
    virtual void SetSingleTime( double GlobalTime ) override
    {
    }
    //~ End FThumbnailSection interface

    //~ Begin FKeyThumbnailSection interface
    virtual void BuildThumbnailKeys() override
    {
        ++BuildCount;
    }

    virtual TArray<double> GetThumbnailKeys() const override
    {
        return Keys;
    }
    //~ End FKeyThumbnailSection interface

    /** Return the thumbnails of the cache of the section. */
    const TArray<TSharedPtr<FTrackEditorThumbnail>>& GetTestThumbnails() const
    {
        return KeyThumbnailCache.GetThumbnails();
    }

    /** The number of times the keys were asked to be built. */
    int32 BuildCount = 0;

    /** The times of the keys the section gives to its cache, in seconds. */
    TArray<double> Keys;
};

/**
 * A section of key thumbnails on a section of 2 seconds (from 0 to 2 s) of a test board, with a Sequencer whose view goes from 0 to 2 s.
 *
 * The Sequencer is opened on the shot the section plays, not on the board: no other section of thumbnails exists for the section.
 * The thumbnail settings of the user get known values (thumbnails drawn, 16 x 16 pixels, normal quality), restored on destruction; nothing is saved.
 * Nothing is drawn: the pool of the thumbnails is never asked to draw.
 */
struct FKeyThumbnailTestSectionFixture
{
    FKeyThumbnailTestSectionFixture()
        : ThumbnailSettings( GetMutableDefault<UMovieSceneUserThumbnailSettings>() )
        , DrawThumbnailsGuard( ThumbnailSettings->bDrawThumbnails, true )
        , ThumbnailSizeGuard( ThumbnailSettings->ThumbnailSize, FIntPoint( 16, 16 ) )
        , QualityGuard( ThumbnailSettings->Quality, EThumbnailQuality::Normal )
    {
        UShotSequence* Shot = Sequences.CreateShot();
        UBoardSequence* Board = Sequences.CreateBoard();
        UMovieSceneSubSection* SubSection = FTestSequences::AddSection( Board, Shot, 0, 48 );

        BareSequencer = MakeUnique<FTestBareSequencer>( Shot );
        if( SubSection && BareSequencer->Sequencer.IsValid() )
        {
            BareSequencer->Sequencer->SetViewRange( TRange<double>( 0., 2. ), EViewRangeInterpolation::Immediate );

            Pool = MakeShared<FTrackEditorThumbnailPool>( BareSequencer->Sequencer );
            Section = MakeShared<FKeyThumbnailTestSection>( BareSequencer->Sequencer, Pool, *SubSection );
        }
    }

    FKeyThumbnailTestSectionFixture( const FKeyThumbnailTestSectionFixture& ) = delete;
    FKeyThumbnailTestSectionFixture& operator=( const FKeyThumbnailTestSectionFixture& ) = delete;

    /** Return whether the Sequencer and the section of thumbnails are created. */
    bool IsValid() const
    {
        return Section.IsValid();
    }

    /**
     * Tick the section of thumbnails with a geometry 256 pixels wide and 64 pixels high.
     *
     * @param CurrentTime   The time of the application, in seconds.
     */
    void Tick( double CurrentTime )
    {
        const FGeometry Geometry = FGeometry::MakeRoot( FVector2f( 256.f, 64.f ), FSlateLayoutTransform() );
        Section->Tick( Geometry, Geometry, CurrentTime, 0.f );
    }

    /** The thumbnail settings of the user. */
    UMovieSceneUserThumbnailSettings* ThumbnailSettings;

    /** Restores whether the thumbnails are drawn. */
    TGuardValue<bool> DrawThumbnailsGuard;

    /** Restores the size of the thumbnails. */
    TGuardValue<FIntPoint> ThumbnailSizeGuard;

    /** Restores the quality of the thumbnails. */
    TGuardValue<EThumbnailQuality> QualityGuard;

    /** The board holding the section, and the shot it plays: destroyed after the Sequencer and the section of thumbnails. */
    FTestSequences Sequences;

    /** The Sequencer of the section of thumbnails, opened on the shot. */
    TUniquePtr<FTestBareSequencer> BareSequencer;

    /** The pool receiving the thumbnails to draw: never asked to draw them. */
    TSharedPtr<FTrackEditorThumbnailPool> Pool;

    /** The section of thumbnails under test, null if the fixture is not valid. */
    TSharedPtr<FKeyThumbnailTestSection> Section;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheCreatesOneThumbnailPerKeyTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheCreatesOneThumbnailPerKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheCreatesOneThumbnailPerKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;

    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section entirely visible with 3 keys gets 3 thumbnails" ), Thumbnails.Num(), 3 ) )
    {
        TestEqual( TEXT( "The first thumbnail is the picture at the time of the first key" ), Thumbnails[0]->GetEvalPosition(), 2. );
        TestEqual( TEXT( "The second thumbnail is the picture at the time of the second key" ), Thumbnails[1]->GetEvalPosition(), 6. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheThumbnailCoversItsWidthFromItsKeyTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheThumbnailCoversItsWidthFromItsKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheThumbnailCoversItsWidthFromItsKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;

    // 16 seconds on 128 pixels: 0.125 second per pixel, so a thumbnail 16 pixels wide lasts 2 seconds
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 12. }, 128, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section entirely visible with 2 keys gets 2 thumbnails" ), Thumbnails.Num(), 2 ) )
    {
        const TRange<double> TimeRange = Thumbnails[0]->GetTimeRange();
        TestEqual( TEXT( "The thumbnail of the key at 2 s starts at 2 s" ), TimeRange.GetLowerBoundValue(), 2. );
        TestEqual( TEXT( "The thumbnail of the key at 2 s, 16 pixels wide at 0.125 second per pixel, ends at 4 s" ), TimeRange.GetUpperBoundValue(), 4. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheThumbnailPassingTheSectionEndIsMovedBackTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheThumbnailPassingTheSectionEndIsMovedBack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheThumbnailPassingTheSectionEndIsMovedBackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;

    // A thumbnail lasts 2 seconds: the one of the key at 15 s would go from 15 s to 17 s, 1 second after the end of the section
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 15., 15.5 }, 128, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section entirely visible with 2 keys gets 2 thumbnails" ), Thumbnails.Num(), 2 ) )
    {
        const TRange<double> TimeRange = Thumbnails[0]->GetTimeRange();
        TestEqual( TEXT( "The thumbnail of the key at 15 s, moved back by 1 second, starts at 14 s" ), TimeRange.GetLowerBoundValue(), 14. );
        TestEqual( TEXT( "The thumbnail of the key at 15 s ends with the section, at 16 s" ), TimeRange.GetUpperBoundValue(), 16. );
        TestEqual( TEXT( "The thumbnail moved back still is the picture at the time of its key" ), Thumbnails[0]->GetEvalPosition(), 15. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheOnlyThumbnailWiderThanTheSectionIsCentredTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheOnlyThumbnailWiderThanTheSectionIsCentred", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheOnlyThumbnailWiderThanTheSectionIsCentredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;

    // 1 second on 8 pixels: 0.125 second per pixel, so the thumbnail 16 pixels wide lasts 2 seconds, 1 second more than the section
    Fixture.Update( TRange<double>( 0., 1. ), TRange<double>( 0., 1. ), { 0. }, 8, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section with 1 key gets 1 thumbnail" ), Thumbnails.Num(), 1 ) )
    {
        const TRange<double> TimeRange = Thumbnails[0]->GetTimeRange();
        TestEqual( TEXT( "The thumbnail of the key at the start of the section starts half of the second in excess before the section, at -0.5 s" ), TimeRange.GetLowerBoundValue(), -0.5 );
        TestEqual( TEXT( "The thumbnail of the key at the start of the section ends half of the second in excess after the section, at 1.5 s" ), TimeRange.GetUpperBoundValue(), 1.5 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheKeyFarFromTheViewGetsNoThumbnailTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheKeyFarFromTheViewGetsNoThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheKeyFarFromTheViewGetsNoThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;

    // The view from 16 s to 24 s lasts 8 seconds: the thumbnails are made from 8 s to 32 s, one view before and one view after
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 4., 20., 40., 60. }, 512, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "Only the key at 20 s, the single one between 8 s and 32 s, gets a thumbnail" ), Thumbnails.Num(), 1 ) )
    {
        TestEqual( TEXT( "The thumbnail is the picture at 20 s" ), Thumbnails[0]->GetEvalPosition(), 20. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheKeyOneViewAwayFromTheViewGetsAThumbnailTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheKeyOneViewAwayFromTheViewGetsAThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheKeyOneViewAwayFromTheViewGetsAThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;

    // The view from 16 s to 24 s lasts 8 seconds: the thumbnails are made from 8 s to 32 s, one view before and one view after
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 10., 20., 60. }, 512, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The keys at 10 s and 20 s, both between 8 s and 32 s, get a thumbnail" ), Thumbnails.Num(), 2 ) )
    {
        TestEqual( TEXT( "The first thumbnail is the picture at 10 s, before the view" ), Thumbnails[0]->GetEvalPosition(), 10. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheVisibleThumbnailIsDrawnBeforeAHiddenOneTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheVisibleThumbnailIsDrawnBeforeAHiddenOne", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheVisibleThumbnailIsDrawnBeforeAHiddenOneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;

    // The thumbnail of the key at 10 s goes from 10 s to 12 s, out of the view; the one of the key at 20 s goes from 20 s to 22 s, in the view
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 10., 20., 60. }, 512, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The keys at 10 s and 20 s get a thumbnail" ), Thumbnails.Num(), 2 ) )
    {
        // The pool draws first the thumbnails of the lowest sort order: only their order matters, not their values
        TestTrue( TEXT( "The thumbnail in the view is drawn before the one created earlier out of the view" ), Thumbnails[1]->SortOrder < Thumbnails[0]->SortOrder );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheScrollingKeepsTheThumbnailsStillNearTheViewTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheScrollingKeepsTheThumbnailsStillNearTheView", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheScrollingKeepsTheThumbnailsStillNearTheViewTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 10., 20., 60. }, 512, 1. );
    const TArray<TSharedPtr<FTrackEditorThumbnail>> PreviousThumbnails = Fixture.Cache.GetThumbnails();
    if( !TestEqual( TEXT( "The keys at 10 s and 20 s get a thumbnail before the view moves" ), PreviousThumbnails.Num(), 2 ) )
    {
        return false;
    }

    // The view from 8 s to 16 s: the thumbnails are made from 0 s to 24 s, where both keys still are
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 8., 16. ), { 10., 20., 60. }, 512, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The keys at 10 s and 20 s still have a thumbnail after the view moved" ), Thumbnails.Num(), 2 ) )
    {
        TestTrue( TEXT( "The thumbnail of the key at 10 s is not made again when the view moves" ), Thumbnails[0] == PreviousThumbnails[0] );
        TestTrue( TEXT( "The thumbnail of the key at 20 s is not made again when the view moves" ), Thumbnails[1] == PreviousThumbnails[1] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheScrollingGivesTheDrawPriorityToTheThumbnailNowVisibleTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheScrollingGivesTheDrawPriorityToTheThumbnailNowVisible", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheScrollingGivesTheDrawPriorityToTheThumbnailNowVisibleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 10., 20., 60. }, 512, 1. );

    // The view from 8 s to 16 s shows the thumbnail going from 10 s to 12 s, and not anymore the one going from 20 s to 22 s
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 8., 16. ), { 10., 20., 60. }, 512, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The keys at 10 s and 20 s have a thumbnail after the view moved" ), Thumbnails.Num(), 2 ) )
    {
        // The pool draws first the thumbnails of the lowest sort order: only their order matters, not their values
        TestTrue( TEXT( "The thumbnail which entered the view is drawn before the one which left it" ), Thumbnails[0]->SortOrder < Thumbnails[1]->SortOrder );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheKeyLeftFarBehindByTheViewLosesItsThumbnailTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheKeyLeftFarBehindByTheViewLosesItsThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheKeyLeftFarBehindByTheViewLosesItsThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 20., 60. }, 512, 1. );
    if( !TestEqual( TEXT( "The key at 20 s gets a thumbnail before the view moves" ), Fixture.Cache.GetThumbnails().Num(), 1 ) )
    {
        return false;
    }

    // The view from 40 s to 48 s: the thumbnails are made from 32 s to 56 s, where no key is
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 40., 48. ), { 20., 60. }, 512, 2. );

    TestEqual( TEXT( "No thumbnail is left once the view is more than one view away from the key at 20 s" ), Fixture.Cache.GetThumbnails().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheUpdateRightAfterAComputationKeepsTheThumbnailsTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheUpdateRightAfterAComputationKeepsTheThumbnails", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheUpdateRightAfterAComputationKeepsTheThumbnailsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    // The view from 16 s to 24 s: the thumbnails are made from 8 s to 32 s, for the key at 20 s only
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 20., 44., 60. }, 512, 1. );

    // The view from 40 s to 48 s asks for the key at 44 s only, but in the same instant as the last computation
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 40., 48. ), { 20., 44., 60. }, 512, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The cache still holds 1 thumbnail when the view moves in the same instant as a computation" ), Thumbnails.Num(), 1 ) )
    {
        TestEqual( TEXT( "The thumbnail still is the one of the key at 20 s, of the view before the move" ), Thumbnails[0]->GetEvalPosition(), 20. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCachePostponedComputationIsDoneByALaterUpdateTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CachePostponedComputationIsDoneByALaterUpdate", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCachePostponedComputationIsDoneByALaterUpdateTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 16., 24. ), { 20., 44., 60. }, 512, 1. );
    // The computation for the moved view is postponed: asked in the same instant as the last one
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 40., 48. ), { 20., 44., 60. }, 512, 1. );

    // Nothing changes anymore, 1 second after the last computation
    Fixture.Update( TRange<double>( 0., 64. ), TRange<double>( 40., 48. ), { 20., 44., 60. }, 512, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The cache holds 1 thumbnail once the postponed computation is done" ), Thumbnails.Num(), 1 ) )
    {
        TestEqual( TEXT( "The thumbnail is the one of the key at 44 s, the only key from 32 s to 56 s around the moved view" ), Thumbnails[0]->GetEvalPosition(), 44. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheMovedKeyGetsItsThumbnailAtItsNewTimeTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheMovedKeyGetsItsThumbnailAtItsNewTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheMovedKeyGetsItsThumbnailAtItsNewTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );
    if( !TestEqual( TEXT( "The 3 keys get a thumbnail before a key moves" ), Fixture.Cache.GetThumbnails().Num(), 3 ) )
    {
        return false;
    }

    // Only the middle key moves, from 6 s to 7 s
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 7., 12. }, 128, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The 3 keys have 3 thumbnails after the middle key moved, none left at its previous time" ), Thumbnails.Num(), 3 ) )
    {
        TestEqual( TEXT( "The thumbnail of the moved key is the picture at its new time, 7 s" ), Thumbnails[1]->GetEvalPosition(), 7. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheRemovedKeyLosesItsThumbnailTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheRemovedKeyLosesItsThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheRemovedKeyLosesItsThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );

    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 12. }, 128, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "2 thumbnails are left once the key at 6 s is removed from the 3 keys" ), Thumbnails.Num(), 2 ) )
    {
        TestEqual( TEXT( "The first thumbnail left is the one of the key at 2 s" ), Thumbnails[0]->GetEvalPosition(), 2. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheEmptyTimeRangeClearsTheThumbnailsTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheEmptyTimeRangeClearsTheThumbnails", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheEmptyTimeRangeClearsTheThumbnailsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );
    if( !TestEqual( TEXT( "The 3 keys get a thumbnail before the section becomes empty" ), Fixture.Cache.GetThumbnails().Num(), 3 ) )
    {
        return false;
    }

    Fixture.Update( TRange<double>::Empty(), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 2. );

    TestEqual( TEXT( "No thumbnail is left for a section whose range is empty" ), Fixture.Cache.GetThumbnails().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheForceRedrawReplacesTheThumbnailsTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheForceRedrawReplacesTheThumbnails", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheForceRedrawReplacesTheThumbnailsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );
    // The previous thumbnails are kept alive, so that a new thumbnail never gets the address of a previous one
    const TArray<TSharedPtr<FTrackEditorThumbnail>> PreviousThumbnails = Fixture.Cache.GetThumbnails();
    if( !TestEqual( TEXT( "The 3 keys get a thumbnail before the redraw is asked" ), PreviousThumbnails.Num(), 3 ) )
    {
        return false;
    }

    Fixture.Cache.ForceRedraw();
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "The 3 keys have a thumbnail after the redraw" ), Thumbnails.Num(), 3 ) )
    {
        TestFalse( TEXT( "The first thumbnail is made again by the update following a forced redraw, though nothing else changed" ), Thumbnails[0] == PreviousThumbnails[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheSingleReferenceFrameGivesOneThumbnailTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheSingleReferenceFrameGivesOneThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheSingleReferenceFrameGivesOneThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Cache.SetSingleReferenceFrame( 8. );

    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section with a single reference frame gets 1 thumbnail, whatever its 3 keys" ), Thumbnails.Num(), 1 ) )
    {
        TestEqual( TEXT( "The thumbnail is the picture at the reference frame, 8 s" ), Thumbnails[0]->GetEvalPosition(), 8. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheSingleThumbnailIsCentredOnTheReferenceFrameTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheSingleThumbnailIsCentredOnTheReferenceFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheSingleThumbnailIsCentredOnTheReferenceFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Cache.SetSingleReferenceFrame( 8. );

    // 16 seconds on 128 pixels: 0.125 second per pixel, so a thumbnail 16 pixels wide lasts 2 seconds
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section with a single reference frame gets 1 thumbnail" ), Thumbnails.Num(), 1 ) )
    {
        const TRange<double> TimeRange = Thumbnails[0]->GetTimeRange();
        TestEqual( TEXT( "The thumbnail of 2 seconds starts 1 second before the reference frame at 8 s, at 7 s" ), TimeRange.GetLowerBoundValue(), 7. );
        TestEqual( TEXT( "The thumbnail of 2 seconds ends 1 second after the reference frame at 8 s, at 9 s" ), TimeRange.GetUpperBoundValue(), 9. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheChangedReferenceFrameReplacesTheSingleThumbnailTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheChangedReferenceFrameReplacesTheSingleThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheChangedReferenceFrameReplacesTheSingleThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Cache.SetSingleReferenceFrame( 8. );
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );

    Fixture.Cache.SetSingleReferenceFrame( 4. );
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section whose single reference frame moved still has 1 thumbnail" ), Thumbnails.Num(), 1 ) )
    {
        TestEqual( TEXT( "The thumbnail is the picture at the new reference frame, 4 s" ), Thumbnails[0]->GetEvalPosition(), 4. );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheScrollingKeepsTheSingleThumbnailTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheScrollingKeepsTheSingleThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheScrollingKeepsTheSingleThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Cache.SetSingleReferenceFrame( 8. );
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );
    const TArray<TSharedPtr<FTrackEditorThumbnail>> PreviousThumbnails = Fixture.Cache.GetThumbnails();
    if( !TestEqual( TEXT( "A section with a single reference frame gets 1 thumbnail before the view moves" ), PreviousThumbnails.Num(), 1 ) )
    {
        return false;
    }

    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 4., 12. ), { 2., 6., 12. }, 128, 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Cache.GetThumbnails();
    if( TestEqual( TEXT( "A section with a single reference frame still has 1 thumbnail after the view moved" ), Thumbnails.Num(), 1 ) )
    {
        TestTrue( TEXT( "The single thumbnail is not made again when only the view moves" ), Thumbnails[0] == PreviousThumbnails[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheDataKeepsAKeyAtTheEndOfTheBoundaryTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheDataKeepsAKeyAtTheEndOfTheBoundary", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheDataKeepsAKeyAtTheEndOfTheBoundaryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 8., 12. }, 128, 1. );

    // The boundary from 4 s to 8 s does not contain its end, 8 s
    const TArray<FTrackEditorKeyThumbnailCache::FTest::FThumbnailData> Data = FTrackEditorKeyThumbnailCache::FTest::GenerateData( Fixture.Cache, TRange<double>( 4., 8. ) );

    if( TestEqual( TEXT( "The data of a cache with 3 keys have 3 entries" ), Data.Num(), 3 ) )
    {
        TestFalse( TEXT( "The key at 8 s, right at the end of the boundary from 4 s to 8 s, is not marked as removed" ), Data[1].mRemoved );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailCacheDataMarksEveryKeyAsRemovedForAnEmptyBoundaryTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.CacheDataMarksEveryKeyAsRemovedForAnEmptyBoundary", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailCacheDataMarksEveryKeyAsRemovedForAnEmptyBoundaryTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestCache Fixture;
    Fixture.Update( TRange<double>( 0., 16. ), TRange<double>( 0., 16. ), { 2., 6., 12. }, 128, 1. );

    // A boundary holding no time; no key is at 0 s, the value of both bounds of this empty range
    const TArray<FTrackEditorKeyThumbnailCache::FTest::FThumbnailData> Data = FTrackEditorKeyThumbnailCache::FTest::GenerateData( Fixture.Cache, TRange<double>::Empty() );

    if( TestEqual( TEXT( "The data of a cache with 3 keys have 3 entries, even for an empty boundary" ), Data.Num(), 3 ) )
    {
        TestTrue( TEXT( "The first key is marked as removed for an empty boundary" ), Data[0].mRemoved );
        TestTrue( TEXT( "The second key is marked as removed for an empty boundary" ), Data[1].mRemoved );
        TestTrue( TEXT( "The third key is marked as removed for an empty boundary" ), Data[2].mRemoved );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailSectionBuildsItsKeysWhenTheSequencerDataChangeTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.SectionBuildsItsKeysWhenTheSequencerDataChange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailSectionBuildsItsKeysWhenTheSequencerDataChangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestSectionFixture Fixture;
    if( !TestTrue( TEXT( "The Sequencer and the section of thumbnails of the test are created" ), Fixture.IsValid() ) )
    {
        return false;
    }
    const int32 PreviousBuildCount = Fixture.Section->BuildCount;

    // This kind of change is notified once, without refreshing the tree of the Sequencer
    Fixture.BareSequencer->Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::TrackValueChanged );

    TestEqual( TEXT( "The keys of the thumbnails are built once more when the Sequencer notifies one change of its data" ), Fixture.Section->BuildCount - PreviousBuildCount, 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailSectionDestroyedForgetsTheSequencerTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.SectionDestroyedForgetsTheSequencer", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailSectionDestroyedForgetsTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestSectionFixture Fixture;
    if( !TestTrue( TEXT( "The Sequencer and the section of thumbnails of the test are created" ), Fixture.IsValid() ) )
    {
        return false;
    }
    // The address the section registers itself with: only compared, never read once the section is destroyed
    const FKeyThumbnailSection* SectionAddress = Fixture.Section.Get();
    ISequencer::FOnMovieSceneDataChanged& OnDataChanged = Fixture.BareSequencer->Sequencer->OnMovieSceneDataChanged();
    if( !TestTrue( TEXT( "A section of thumbnails listens to the data changes of its Sequencer" ), OnDataChanged.IsBoundToObject( SectionAddress ) ) )
    {
        return false;
    }

    Fixture.Section.Reset();

    TestFalse( TEXT( "A destroyed section of thumbnails is not called anymore by the data changes of its Sequencer" ), OnDataChanged.IsBoundToObject( SectionAddress ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailSectionDestroyedForgetsTheRedrawRequestsTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.SectionDestroyedForgetsTheRedrawRequests", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailSectionDestroyedForgetsTheRedrawRequestsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestSectionFixture Fixture;
    if( !TestTrue( TEXT( "The Sequencer and the section of thumbnails of the test are created" ), Fixture.IsValid() ) )
    {
        return false;
    }
    // The address the section registers itself with: only compared, never read once the section is destroyed
    const FKeyThumbnailSection* SectionAddress = Fixture.Section.Get();
    UMovieSceneUserThumbnailSettings::FOnForceRedraw& OnForceRedraw = Fixture.ThumbnailSettings->OnForceRedraw();
    if( !TestTrue( TEXT( "A section of thumbnails listens to the redraw requests of the thumbnail settings" ), OnForceRedraw.IsBoundToObject( SectionAddress ) ) )
    {
        return false;
    }

    Fixture.Section.Reset();

    TestFalse( TEXT( "A destroyed section of thumbnails is not called anymore by the redraw requests of the thumbnail settings" ), OnForceRedraw.IsBoundToObject( SectionAddress ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailSectionTickMakesTheThumbnailsOfItsKeysTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.SectionTickMakesTheThumbnailsOfItsKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailSectionTickMakesTheThumbnailsOfItsKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestSectionFixture Fixture;
    if( !TestTrue( TEXT( "The Sequencer and the section of thumbnails of the test are created" ), Fixture.IsValid() ) )
    {
        return false;
    }
    if( !FSlateThrottleManager::Get().IsAllowingExpensiveTasks() )
    {
        AddError( TEXT( "The interface is throttled (a drag is running): a section of thumbnails updates nothing, the test cannot run" ) );
        return false;
    }
    Fixture.Section->Keys = { 0.5, 1., 1.5 };

    // The section from 0 s to 2 s is entirely in the view of the Sequencer, from 0 s to 2 s
    Fixture.Tick( 1. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Section->GetTestThumbnails();
    if( TestEqual( TEXT( "A ticked section giving 3 keys gets 3 thumbnails" ), Thumbnails.Num(), 3 ) )
    {
        TestEqual( TEXT( "The first thumbnail is the picture at the time of the first key the section gives" ), Thumbnails[0]->GetEvalPosition(), 0.5 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailSectionTickMakesNoThumbnailWhenTheyAreNotDrawnTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.SectionTickMakesNoThumbnailWhenTheyAreNotDrawn", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailSectionTickMakesNoThumbnailWhenTheyAreNotDrawnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestSectionFixture Fixture;
    if( !TestTrue( TEXT( "The Sequencer and the section of thumbnails of the test are created" ), Fixture.IsValid() ) )
    {
        return false;
    }
    if( !FSlateThrottleManager::Get().IsAllowingExpensiveTasks() )
    {
        AddError( TEXT( "The interface is throttled (a drag is running): a section of thumbnails updates nothing, the test would pass whatever the setting" ) );
        return false;
    }
    Fixture.Section->Keys = { 0.5, 1., 1.5 };
    // Restored by the fixture
    Fixture.ThumbnailSettings->bDrawThumbnails = false;

    Fixture.Tick( 1. );

    TestEqual( TEXT( "A ticked section giving 3 keys gets no thumbnail when the settings ask not to draw the thumbnails" ), Fixture.Section->GetTestThumbnails().Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorKeyThumbnailSectionRedrawRequestReplacesItsThumbnailsTest, "Odyssey.Epos.TracksEditor.KeyThumbnail.SectionRedrawRequestReplacesItsThumbnails", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorKeyThumbnailSectionRedrawRequestReplacesItsThumbnailsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FKeyThumbnailTestSectionFixture Fixture;
    if( !TestTrue( TEXT( "The Sequencer and the section of thumbnails of the test are created" ), Fixture.IsValid() ) )
    {
        return false;
    }
    if( !FSlateThrottleManager::Get().IsAllowingExpensiveTasks() )
    {
        AddError( TEXT( "The interface is throttled (a drag is running): a section of thumbnails updates nothing, the test cannot run" ) );
        return false;
    }
    Fixture.Section->Keys = { 0.5, 1., 1.5 };
    Fixture.Tick( 1. );
    // The previous thumbnails are kept alive, so that a new thumbnail never gets the address of a previous one
    const TArray<TSharedPtr<FTrackEditorThumbnail>> PreviousThumbnails = Fixture.Section->GetTestThumbnails();
    if( !TestEqual( TEXT( "A ticked section giving 3 keys gets 3 thumbnails before the redraw is asked" ), PreviousThumbnails.Num(), 3 ) )
    {
        return false;
    }

    // What 'Refresh All' of the menu of a section does: every section of thumbnails of the editor is asked to redraw
    Fixture.ThumbnailSettings->BroadcastRedrawThumbnails();
    Fixture.Tick( 2. );

    const TArray<TSharedPtr<FTrackEditorThumbnail>>& Thumbnails = Fixture.Section->GetTestThumbnails();
    if( TestEqual( TEXT( "The section still has 3 thumbnails after the redraw" ), Thumbnails.Num(), 3 ) )
    {
        TestFalse( TEXT( "The first thumbnail is made again by the tick following a redraw request, though nothing else changed" ), Thumbnails[0] == PreviousThumbnails[0] );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
