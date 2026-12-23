// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"

#include "Channels/MovieSceneBoolChannel.h"
#include "Channels/MovieSceneChannel.h"
#include "Channels/MovieSceneChannelData.h"
#include "Channels/MovieSceneChannelEditorData.h"
#include "Channels/MovieSceneChannelHandle.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/Map.h"
#include "Curves/KeyHandle.h"
#include "ISequencerModule.h"
#include "MVVM/Views/KeyDrawParams.h"
#include "Math/Color.h"
#include "Math/Range.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/FrameTime.h"
#include "Misc/Optional.h"
#include "Modules/ModuleManager.h"
#include "MovieSceneSection.h"
#include "Sections/MovieSceneFloatSection.h"
#include "Styling/AppStyle.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "CinematicBoardTrack/MetaChannelProxy.h"
#include "EposSequenceHelpers.h"
#include "Tests/Access/EposTracksEditorTestAccess_MetaChannel.h"
#include "Tests/EposTracksEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-155: a meta channel built twice;
// - EPOS-BUG-156: groups of keys whose average times are the same, a key near two groups (the result depends on the order of the keys);
// - EPOS-BUG-157: a move of an empty meta channel, a move with an empty range;
// - EPOS-BUG-158: the end of the range of a move when the keys have an offset to the moved time
//   (only a key without offset is moved against the end of a range here), a range shorter than the span of the moved keys.
//
// Not tested: the channel editor searched for a channel type which has none. The Sequencer module reports it with an ensure
// (ISequencerModule::FindChannelEditorInterface), which fails an automation test.
//
// The times of these tests are ticks: the channels have no sequence. Only the snap of a move uses a tick resolution and a display rate.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A section and the float channels a test gives to a meta channel for it.
 *
 * The channels belong to the fixture, not to the section: the section only names them in the map given to the meta channel.
 * Declare it before the meta channels of the test: they point to its channels.
 */
struct FMetaChannelTestSection
{
    FMetaChannelTestSection()
        : Section( NewObject<UMovieSceneFloatSection>( GetTransientPackage(), NAME_None, RF_Transient ) )
    {
    }

    /** Add an empty float channel, and return it: its address does not change. */
    FMovieSceneFloatChannel& AddChannel()
    {
        return *Channels.Add_GetRef( MakeUnique<FMovieSceneFloatChannel>() );
    }

    /**
     * Add to a map the proxy of the channels added until now, for the section.
     *
     * @param ChannelProxyMap The map given to FMetaChannel::Build().
     */
    void AddProxyTo( FChannelProxyBySectionMap& ChannelProxyMap ) const
    {
        FMovieSceneChannelProxyData ProxyData;
        for( const TUniquePtr<FMovieSceneFloatChannel>& Channel : Channels )
        {
            ProxyData.Add( *Channel, FMovieSceneChannelMetaData(), TMovieSceneExternalValue<float>() );
        }

        const TWeakObjectPtr<UMovieSceneSection> SectionKey( Section );
        const TSharedPtr<FMovieSceneChannelProxy> ChannelProxy = MakeShared<FMovieSceneChannelProxy>( MoveTemp( ProxyData ) );
        ChannelProxyMap.Add( SectionKey, ChannelProxy );
    }

    /** The section owning the channels in the map. */
    UMovieSceneSection* Section;

private:
    /** The channels: allocated one by one, so that adding one does not move the other ones. */
    TArray<TUniquePtr<FMovieSceneFloatChannel>> Channels;
};

/** Return the times of the keys of a channel, in ticks, in the order of the time. */
static TArray<int32>
GetMetaChannelTestKeyTicks( const FMovieSceneFloatChannel& Channel )
{
    TArray<int32> Ticks;
    const TArrayView<const FFrameNumber> Times = Channel.GetTimes();
    for( const FFrameNumber& Time : Times )
    {
        Ticks.Add( Time.Value );
    }

    return Ticks;
}

/** Return the sub key of a meta key which is a key of a channel, or null if the meta key has none. */
static const FMetaKey::FSubKey*
FindMetaChannelTestSubKey( const FMetaKey& MetaKey, const FMovieSceneFloatChannel& Channel )
{
    const FMovieSceneChannel* SearchedChannel = &Channel;
    for( const FMetaKey::FSubKey& SubKey : MetaKey.mSubKeys )
    {
        if( SubKey.mChannelHandle.Get() == SearchedChannel )
        {
            return &SubKey;
        }
    }

    return nullptr;
}

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildWithoutKeyGivesNoMetaKeyTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildWithoutKeyGivesNoMetaKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildWithoutKeyGivesNoMetaKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel();
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    TestEqual( TEXT( "A meta channel built from a channel without key has no meta key" ), MetaChannel.NumMetaKeys(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildGroupsKeysOfSeveralChannelsAtOneTimeTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildGroupsKeysOfSeveralChannelsAtOneTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildGroupsKeysOfSeveralChannelsAtOneTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 2000 ), 0.f );
    Section.AddChannel().AddLinearKey( FFrameNumber( 2000 ), 0.f );
    Section.AddChannel().AddLinearKey( FFrameNumber( 2000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    TestEqual( TEXT( "Three channels with a key at the tick 2000 give 1 meta key" ), MetaChannel.NumMetaKeys(), 1 );
    const FMetaKey* MetaKey = MetaChannel.GetMetaKeys().Find( FFrameNumber( 2000 ) );
    if( TestNotNull( TEXT( "The meta key of three keys at the tick 2000 is at the tick 2000" ), MetaKey ) )
    {
        TestEqual( TEXT( "The meta key of three channels with a key at the same time has 3 sub keys" ), MetaKey->mSubKeys.Num(), 3 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildGivesOneMetaKeyPerKeyTimeTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildGivesOneMetaKeyPerKeyTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildGivesOneMetaKeyPerKeyTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 0 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 2000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 5000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TMap<FFrameNumber, FMetaKey>& MetaKeys = MetaChannel.GetMetaKeys();
    TestEqual( TEXT( "A channel with keys at the ticks 0, 2000 and 5000 gives 3 meta keys" ), MetaChannel.NumMetaKeys(), 3 );
    TestTrue( TEXT( "A meta key is at the tick 0 of the first key" ), MetaKeys.Contains( FFrameNumber( 0 ) ) );
    TestTrue( TEXT( "A meta key is at the tick 2000 of the second key" ), MetaKeys.Contains( FFrameNumber( 2000 ) ) );
    TestTrue( TEXT( "A meta key is at the tick 5000 of the third key" ), MetaKeys.Contains( FFrameNumber( 5000 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildMergesKeysDistantOfTheToleranceTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildMergesKeysDistantOfTheTolerance", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildMergesKeysDistantOfTheToleranceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Section.AddChannel().AddLinearKey( FFrameNumber( 1100 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 100 ) );
    MetaChannel.Build( ChannelProxyMap );

    TestEqual( TEXT( "Keys at the ticks 1000 and 1100 merged with a tolerance of 100 ticks give 1 meta key" ), MetaChannel.NumMetaKeys(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildSeparatesKeysBeyondTheToleranceTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildSeparatesKeysBeyondTheTolerance", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildSeparatesKeysBeyondTheToleranceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Section.AddChannel().AddLinearKey( FFrameNumber( 1101 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 100 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TMap<FFrameNumber, FMetaKey>& MetaKeys = MetaChannel.GetMetaKeys();
    TestEqual( TEXT( "Keys at the ticks 1000 and 1101 merged with a tolerance of 100 ticks give 2 meta keys" ), MetaChannel.NumMetaKeys(), 2 );
    TestTrue( TEXT( "The key at the tick 1000 has its meta key at the tick 1000" ), MetaKeys.Contains( FFrameNumber( 1000 ) ) );
    TestTrue( TEXT( "The key at the tick 1101 has its meta key at the tick 1101" ), MetaKeys.Contains( FFrameNumber( 1101 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildPutsTheMetaKeyAtTheAverageTimeOfItsSubKeysTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildPutsTheMetaKeyAtTheAverageTimeOfItsSubKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildPutsTheMetaKeyAtTheAverageTimeOfItsSubKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Section.AddChannel().AddLinearKey( FFrameNumber( 1030 ), 0.f );
    Section.AddChannel().AddLinearKey( FFrameNumber( 1060 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 100 ) );
    MetaChannel.Build( ChannelProxyMap );

    // ( 1000 + 1030 + 1060 ) / 3 = 1030
    const FMetaKey* MetaKey = MetaChannel.GetMetaKeys().Find( FFrameNumber( 1030 ) );
    if( TestNotNull( TEXT( "The meta key of the keys at the ticks 1000, 1030 and 1060 is at the tick 1030" ), MetaKey ) )
    {
        TestEqual( TEXT( "The meta key at the average time has the 3 merged keys as sub keys" ), MetaKey->mSubKeys.Num(), 3 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildGathersTheKeysOfSeveralSectionsTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildGathersTheKeysOfSeveralSections", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildGathersTheKeysOfSeveralSectionsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection FirstSection;
    FMovieSceneFloatChannel& FirstChannel = FirstSection.AddChannel();
    FirstChannel.AddLinearKey( FFrameNumber( 2000 ), 0.f );
    FMetaChannelTestSection SecondSection;
    FMovieSceneFloatChannel& SecondChannel = SecondSection.AddChannel();
    SecondChannel.AddLinearKey( FFrameNumber( 2000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    FirstSection.AddProxyTo( ChannelProxyMap );
    SecondSection.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const FMetaKey* MetaKey = MetaChannel.GetMetaKeys().Find( FFrameNumber( 2000 ) );
    if( !TestNotNull( TEXT( "The keys of two sections at the tick 2000 have a meta key at the tick 2000" ), MetaKey ) )
    {
        return false;
    }
    TestEqual( TEXT( "The meta key of two sections with a key at the same time has 2 sub keys" ), MetaKey->mSubKeys.Num(), 2 );

    const FMetaKey::FSubKey* FirstSubKey = FindMetaChannelTestSubKey( *MetaKey, FirstChannel );
    if( TestNotNull( TEXT( "The key of the first section is a sub key of the meta key" ), FirstSubKey ) )
    {
        TestTrue( TEXT( "The sub key of the channel of the first section knows the first section" ), FirstSubKey->mSection.Get() == FirstSection.Section );
    }
    const FMetaKey::FSubKey* SecondSubKey = FindMetaChannelTestSubKey( *MetaKey, SecondChannel );
    if( TestNotNull( TEXT( "The key of the second section is a sub key of the meta key" ), SecondSubKey ) )
    {
        TestTrue( TEXT( "The sub key of the channel of the second section knows the second section" ), SecondSubKey->mSection.Get() == SecondSection.Section );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildLinksEachSubKeyToItsChannelTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildLinksEachSubKeyToItsChannel", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildLinksEachSubKeyToItsChannelTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& FirstChannel = Section.AddChannel();
    FirstChannel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FMovieSceneFloatChannel& SecondChannel = Section.AddChannel();
    SecondChannel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TMap<FFrameNumber, FMetaKey>& MetaKeys = MetaChannel.GetMetaKeys();
    const FMovieSceneChannel* ExpectedFirstChannel = &FirstChannel;
    const FMovieSceneChannel* ExpectedSecondChannel = &SecondChannel;

    const FMetaKey* FirstMetaKey = MetaKeys.Find( FFrameNumber( 1000 ) );
    if( TestNotNull( TEXT( "The key of the first channel has a meta key at the tick 1000" ), FirstMetaKey ) && TestEqual( TEXT( "The meta key at the tick 1000 has 1 sub key" ), FirstMetaKey->mSubKeys.Num(), 1 ) )
    {
        TestTrue( TEXT( "The sub key at the tick 1000 is a key of the first channel" ), FirstMetaKey->mSubKeys[0].mChannelHandle.Get() == ExpectedFirstChannel );
    }
    const FMetaKey* SecondMetaKey = MetaKeys.Find( FFrameNumber( 3000 ) );
    if( TestNotNull( TEXT( "The key of the second channel has a meta key at the tick 3000" ), SecondMetaKey ) && TestEqual( TEXT( "The meta key at the tick 3000 has 1 sub key" ), SecondMetaKey->mSubKeys.Num(), 1 ) )
    {
        TestTrue( TEXT( "The sub key at the tick 3000 is a key of the second channel" ), SecondMetaKey->mSubKeys[0].mChannelHandle.Get() == ExpectedSecondChannel );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildLinksEachSubKeyToItsKeyTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildLinksEachSubKeyToItsKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildLinksEachSubKeyToItsKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    // The keys of a channel are stored in the order of their times: the key at the tick 3000 is the second one
    const FKeyHandle SecondKeyHandle = Channel.GetData().GetHandle( 1 );
    const FMetaKey* SecondMetaKey = MetaChannel.GetMetaKeys().Find( FFrameNumber( 3000 ) );
    if( TestNotNull( TEXT( "The second key of the channel has a meta key at the tick 3000" ), SecondMetaKey ) && TestEqual( TEXT( "The meta key at the tick 3000 has 1 sub key" ), SecondMetaKey->mSubKeys.Num(), 1 ) )
    {
        TestTrue( TEXT( "The sub key at the tick 3000 is the second key of the channel" ), SecondMetaKey->mSubKeys[0].mKeyHandle == SecondKeyHandle );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildDrawsAMetaKeyOfIdenticalKeysLikeItsKeysTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildDrawsAMetaKeyOfIdenticalKeysLikeItsKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildDrawsAMetaKeyOfIdenticalKeysLikeItsKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 2000 ), 0.f );
    Section.AddChannel().AddLinearKey( FFrameNumber( 2000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const FMetaKey* MetaKey = MetaChannel.GetMetaKeys().Find( FFrameNumber( 2000 ) );
    if( !TestNotNull( TEXT( "Two linear keys at the tick 2000 have a meta key at the tick 2000" ), MetaKey ) || !TestEqual( TEXT( "The meta key of two linear keys has 2 sub keys" ), MetaKey->mSubKeys.Num(), 2 ) )
    {
        return false;
    }

    // A key which was never drawn has no brush: the sub keys get theirs from the editor of their channel
    TestNotNull( TEXT( "The sub key of a linear key gets the brush of its channel editor" ), MetaKey->mSubKeys[0].mKeyDrawParam.FillBrush );
    TestTrue( TEXT( "The meta key of two linear keys is not flagged as partial" ), MetaKey->mFlags == FMetaKey::EFlags::kNone );
    TestTrue( TEXT( "The meta key of two linear keys is drawn like its first sub key" ), MetaKey->mMetaKeyDrawParam == MetaKey->mSubKeys[0].mKeyDrawParam );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelBuildFlagsAMetaKeyOfDifferentKeysAsPartialTest, "Odyssey.Epos.TracksEditor.MetaChannel.BuildFlagsAMetaKeyOfDifferentKeysAsPartial", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelBuildFlagsAMetaKeyOfDifferentKeysAsPartialTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // A linear key and a constant key are not drawn the same way by the editor of the float channels
    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 2000 ), 0.f );
    Section.AddChannel().AddConstantKey( FFrameNumber( 2000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );

    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const FMetaKey* MetaKey = MetaChannel.GetMetaKeys().Find( FFrameNumber( 2000 ) );
    if( !TestNotNull( TEXT( "A linear key and a constant key at the tick 2000 have a meta key at the tick 2000" ), MetaKey ) )
    {
        return false;
    }

    TestTrue( TEXT( "The meta key of a linear key and a constant key is flagged as partial" ), MetaKey->mFlags == FMetaKey::EFlags::kPartial );
    TestTrue( TEXT( "The meta key of a linear key and a constant key is filled with the brush of the partial keys" ), MetaKey->mMetaKeyDrawParam.FillBrush == FAppStyle::Get().GetBrush( "Sequencer.PartialKey" ) );
    TestEqual( TEXT( "The meta key of a linear key and a constant key does not keep the tint of its first sub key" ), MetaKey->mMetaKeyDrawParam.FillTint, FLinearColor::White );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeKeepsOnlyTheMetaKeyAtTheTimeTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeKeepsOnlyTheMetaKeyAtTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeKeepsOnlyTheMetaKeyAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 5000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 3000 ), FFrameNumber( 0 ) );

    if( !TestTrue( TEXT( "A meta channel is created from the tick 3000" ), MetaChannelAtTime.IsValid() ) )
    {
        return false;
    }
    TestEqual( TEXT( "The meta channel created from the tick 3000 of meta keys at the ticks 1000, 3000 and 5000 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 );
    TestTrue( TEXT( "The meta channel created from the tick 3000 has the meta key at the tick 3000" ), MetaChannelAtTime->GetMetaKeys().Contains( FFrameNumber( 3000 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeFindsAMetaKeyDistantOfTheToleranceTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeFindsAMetaKeyDistantOfTheTolerance", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeFindsAMetaKeyDistantOfTheToleranceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TSharedPtr<FMetaChannel> MetaChannelBefore = MetaChannel.CreateFromTime( FFrameNumber( 900 ), FFrameNumber( 100 ) );
    const TSharedPtr<FMetaChannel> MetaChannelAfter = MetaChannel.CreateFromTime( FFrameNumber( 1100 ), FFrameNumber( 100 ) );

    if( TestTrue( TEXT( "A meta channel is created from the tick 900" ), MetaChannelBefore.IsValid() ) )
    {
        TestTrue( TEXT( "The meta key at the tick 1000 is found from the tick 900 with a tolerance of 100 ticks" ), MetaChannelBefore->GetMetaKeys().Contains( FFrameNumber( 1000 ) ) );
    }
    if( TestTrue( TEXT( "A meta channel is created from the tick 1100" ), MetaChannelAfter.IsValid() ) )
    {
        TestTrue( TEXT( "The meta key at the tick 1000 is found from the tick 1100 with a tolerance of 100 ticks" ), MetaChannelAfter->GetMetaKeys().Contains( FFrameNumber( 1000 ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeIgnoresAMetaKeyBeyondTheToleranceTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeIgnoresAMetaKeyBeyondTheTolerance", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeIgnoresAMetaKeyBeyondTheToleranceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TSharedPtr<FMetaChannel> MetaChannelBefore = MetaChannel.CreateFromTime( FFrameNumber( 899 ), FFrameNumber( 100 ) );
    const TSharedPtr<FMetaChannel> MetaChannelAfter = MetaChannel.CreateFromTime( FFrameNumber( 1101 ), FFrameNumber( 100 ) );

    if( TestTrue( TEXT( "A meta channel is created from the tick 899" ), MetaChannelBefore.IsValid() ) )
    {
        TestEqual( TEXT( "The meta key at the tick 1000 is not found from the tick 899 with a tolerance of 100 ticks" ), MetaChannelBefore->NumMetaKeys(), 0 );
    }
    if( TestTrue( TEXT( "A meta channel is created from the tick 1101" ), MetaChannelAfter.IsValid() ) )
    {
        TestEqual( TEXT( "The meta key at the tick 1000 is not found from the tick 1101 with a tolerance of 100 ticks" ), MetaChannelAfter->NumMetaKeys(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeKeepsTheClosestMetaKeyTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeKeepsTheClosestMetaKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeKeepsTheClosestMetaKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 1150 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    // Both meta keys are within 200 ticks of the tick 1100: the first one at 100 ticks, the second one at 50 ticks
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1100 ), FFrameNumber( 200 ) );

    if( !TestTrue( TEXT( "A meta channel is created from the tick 1100" ), MetaChannelAtTime.IsValid() ) )
    {
        return false;
    }
    TestEqual( TEXT( "The meta channel created from a time with two meta keys within the tolerance has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 );
    TestTrue( TEXT( "Of the meta keys at the ticks 1000 and 1150, the one kept from the tick 1100 is at the tick 1150" ), MetaChannelAtTime->GetMetaKeys().Contains( FFrameNumber( 1150 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeGivesToEachSubKeyItsOffsetToTheTimeTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeGivesToEachSubKeyItsOffsetToTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeGivesToEachSubKeyItsOffsetToTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& FirstChannel = Section.AddChannel();
    FirstChannel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FMovieSceneFloatChannel& SecondChannel = Section.AddChannel();
    SecondChannel.AddLinearKey( FFrameNumber( 1100 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    // The two keys are merged in one meta key at the tick ( 1000 + 1100 ) / 2 = 1050
    FMetaChannel MetaChannel( FFrameNumber( 100 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1060 ), FFrameNumber( 50 ) );

    if( !TestTrue( TEXT( "A meta channel is created from the tick 1060" ), MetaChannelAtTime.IsValid() ) )
    {
        return false;
    }
    const FMetaKey* MetaKey = MetaChannelAtTime->GetMetaKeys().Find( FFrameNumber( 1050 ) );
    if( !TestNotNull( TEXT( "The meta key at the tick 1050 is found from the tick 1060 with a tolerance of 50 ticks" ), MetaKey ) )
    {
        return false;
    }

    const FMetaKey::FSubKey* FirstSubKey = FindMetaChannelTestSubKey( *MetaKey, FirstChannel );
    if( TestNotNull( TEXT( "The key of the first channel is a sub key of the meta key" ), FirstSubKey ) )
    {
        TestEqual( TEXT( "The sub key at the tick 1000 is 60 ticks before the tick 1060" ), FirstSubKey->mOffset.GetFrame().Value, 60 );
        TestEqual( TEXT( "The offset of the sub key at the tick 1000 has no sub frame" ), FirstSubKey->mOffset.GetSubFrame(), 0.f );
    }
    const FMetaKey::FSubKey* SecondSubKey = FindMetaChannelTestSubKey( *MetaKey, SecondChannel );
    if( TestNotNull( TEXT( "The key of the second channel is a sub key of the meta key" ), SecondSubKey ) )
    {
        TestEqual( TEXT( "The sub key at the tick 1100 is 40 ticks after the tick 1060" ), SecondSubKey->mOffset.GetFrame().Value, -40 );
        TestEqual( TEXT( "The offset of the sub key at the tick 1100 has no sub frame" ), SecondSubKey->mOffset.GetSubFrame(), 0.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeAndBeyondAddsTheLaterMetaKeysTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeAndBeyondAddsTheLaterMetaKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeAndBeyondAddsTheLaterMetaKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 5000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 7000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TSharedPtr<FMetaChannel> MetaChannelBeyond = MetaChannel.CreateFromTimeAndBeyond( FFrameNumber( 3000 ), FFrameNumber( 0 ) );

    if( !TestTrue( TEXT( "A meta channel is created from the tick 3000 and beyond" ), MetaChannelBeyond.IsValid() ) )
    {
        return false;
    }
    const TMap<FFrameNumber, FMetaKey>& MetaKeys = MetaChannelBeyond->GetMetaKeys();
    TestEqual( TEXT( "The meta channel created from the tick 3000 and beyond of meta keys at the ticks 1000, 3000, 5000 and 7000 has 3 meta keys" ), MetaChannelBeyond->NumMetaKeys(), 3 );
    TestTrue( TEXT( "The meta channel created from the tick 3000 and beyond has the meta key at the tick 3000" ), MetaKeys.Contains( FFrameNumber( 3000 ) ) );
    TestTrue( TEXT( "The meta channel created from the tick 3000 and beyond has the meta key at the tick 5000" ), MetaKeys.Contains( FFrameNumber( 5000 ) ) );
    TestTrue( TEXT( "The meta channel created from the tick 3000 and beyond has the meta key at the tick 7000" ), MetaKeys.Contains( FFrameNumber( 7000 ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeAndBeyondIsEmptyWithoutMetaKeyAtTheTimeTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeAndBeyondIsEmptyWithoutMetaKeyAtTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeAndBeyondIsEmptyWithoutMetaKeyAtTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TSharedPtr<FMetaChannel> MetaChannelBeyond = MetaChannel.CreateFromTimeAndBeyond( FFrameNumber( 2000 ), FFrameNumber( 0 ) );

    if( TestTrue( TEXT( "A meta channel is created from the tick 2000 and beyond" ), MetaChannelBeyond.IsValid() ) )
    {
        TestEqual( TEXT( "Without meta key at the tick 2000, the meta key at the tick 3000 after it is not kept" ), MetaChannelBeyond->NumMetaKeys(), 0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelCreateFromTimeAndBeyondGivesToTheLaterSubKeysTheirOffsetToTheTimeTest, "Odyssey.Epos.TracksEditor.MetaChannel.CreateFromTimeAndBeyondGivesToTheLaterSubKeysTheirOffsetToTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelCreateFromTimeAndBeyondGivesToTheLaterSubKeysTheirOffsetToTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 5000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );

    const TSharedPtr<FMetaChannel> MetaChannelBeyond = MetaChannel.CreateFromTimeAndBeyond( FFrameNumber( 3000 ), FFrameNumber( 0 ) );

    if( !TestTrue( TEXT( "A meta channel is created from the tick 3000 and beyond" ), MetaChannelBeyond.IsValid() ) )
    {
        return false;
    }
    const FMetaKey* LaterMetaKey = MetaChannelBeyond->GetMetaKeys().Find( FFrameNumber( 5000 ) );
    if( TestNotNull( TEXT( "The meta key at the tick 5000 is kept from the tick 3000 and beyond" ), LaterMetaKey ) && TestEqual( TEXT( "The meta key at the tick 5000 has 1 sub key" ), LaterMetaKey->mSubKeys.Num(), 1 ) )
    {
        TestEqual( TEXT( "The sub key at the tick 5000 is 2000 ticks after the tick 3000" ), LaterMetaKey->mSubKeys[0].mOffset.GetFrame().Value, -2000 );
        TestEqual( TEXT( "The offset of the sub key at the tick 5000 has no sub frame" ), LaterMetaKey->mSubKeys[0].mOffset.GetSubFrame(), 0.f );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveGivesTheTimeToTheKeyTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveGivesTheTimeToTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveGivesTheTimeToTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1000 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1000" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1000 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    MetaChannelAtTime->Move( FFrameNumber( 2500 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TOptional<TRange<FFrameNumber>>() );

    const TArray<int32> KeyTicks = GetMetaChannelTestKeyTicks( Channel );
    if( TestEqual( TEXT( "The channel still has its 2 keys after the move of one of them" ), KeyTicks.Num(), 2 ) )
    {
        TestEqual( TEXT( "The key at the tick 1000 moved to the tick 2500 is at the tick 2500" ), KeyTicks[0], 2500 );
        TestEqual( TEXT( "The key at the tick 3000, which is not in the moved meta channel, stays at the tick 3000" ), KeyTicks[1], 3000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveReturnsTheNewTimeOfTheKeyTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveReturnsTheNewTimeOfTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveReturnsTheNewTimeOfTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    // The time is 40 ticks after the key: the key follows the moved time 40 ticks before it
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1040 ), FFrameNumber( 100 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1040" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1040 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    const FFrameTime NewKeyTime = MetaChannelAtTime->Move( FFrameNumber( 2540 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TOptional<TRange<FFrameNumber>>() );

    TestEqual( TEXT( "The move to the tick 2540 of a key 40 ticks before the moved time returns the tick 2500 of the key" ), NewKeyTime.GetFrame().Value, 2500 );
    TestEqual( TEXT( "The time returned by the move has no sub frame" ), NewKeyTime.GetSubFrame(), 0.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveKeepsTheOffsetBetweenTheTimeAndTheKeyTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveKeepsTheOffsetBetweenTheTimeAndTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveKeepsTheOffsetBetweenTheTimeAndTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1040 ), FFrameNumber( 100 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1040" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1040 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    MetaChannelAtTime->Move( FFrameNumber( 2040 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TOptional<TRange<FFrameNumber>>() );

    const TArray<int32> KeyTicks = GetMetaChannelTestKeyTicks( Channel );
    if( TestEqual( TEXT( "The channel still has its key after the move" ), KeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The key at the tick 1000 caught at the tick 1040 and moved to the tick 2040 is at the tick 2000" ), KeyTicks[0], 2000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveKeepsTheDistanceBetweenTheSubKeysTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveKeepsTheDistanceBetweenTheSubKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveKeepsTheDistanceBetweenTheSubKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& FirstChannel = Section.AddChannel();
    FirstChannel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FMovieSceneFloatChannel& SecondChannel = Section.AddChannel();
    SecondChannel.AddLinearKey( FFrameNumber( 1100 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    // The two keys are merged in one meta key at the tick ( 1000 + 1100 ) / 2 = 1050
    FMetaChannel MetaChannel( FFrameNumber( 100 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1050 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1050" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1050 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    MetaChannelAtTime->Move( FFrameNumber( 3050 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TOptional<TRange<FFrameNumber>>() );

    const TArray<int32> FirstKeyTicks = GetMetaChannelTestKeyTicks( FirstChannel );
    if( TestEqual( TEXT( "The first channel still has its key after the move" ), FirstKeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The sub key at the tick 1000 of a meta key moved by 2000 ticks is at the tick 3000" ), FirstKeyTicks[0], 3000 );
    }
    const TArray<int32> SecondKeyTicks = GetMetaChannelTestKeyTicks( SecondChannel );
    if( TestEqual( TEXT( "The second channel still has its key after the move" ), SecondKeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The sub key at the tick 1100 of a meta key moved by 2000 ticks is at the tick 3100" ), SecondKeyTicks[0], 3100 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveWithSnapPutsTheKeyOnADisplayedFrameTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveWithSnapPutsTheKeyOnADisplayedFrame", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveWithSnapPutsTheKeyOnADisplayedFrameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1000 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1000" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1000 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    // 24000 ticks per second displayed at 24 frames per second: a displayed frame lasts 1000 ticks, and the tick 2700 is inside the displayed frame 2
    MetaChannelAtTime->Move( FFrameNumber( 2700 ), /* iSnap */ true, FFrameRate( 24000, 1 ), FFrameRate( 24, 1 ), TOptional<TRange<FFrameNumber>>() );

    const TArray<int32> KeyTicks = GetMetaChannelTestKeyTicks( Channel );
    if( TestEqual( TEXT( "The channel still has its key after the move" ), KeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The key moved with snap to the tick 2700 is at the tick 2000, the start of the displayed frame 2" ), KeyTicks[0], 2000 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveKeepsTheKeyBeforeTheEndOfTheRangeTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveKeepsTheKeyBeforeTheEndOfTheRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveKeepsTheKeyBeforeTheEndOfTheRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1000 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1000" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1000 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    // The range holds the ticks 0 to 4999
    MetaChannelAtTime->Move( FFrameNumber( 7000 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TRange<FFrameNumber>( FFrameNumber( 0 ), FFrameNumber( 5000 ) ) );

    const TArray<int32> KeyTicks = GetMetaChannelTestKeyTicks( Channel );
    if( TestEqual( TEXT( "The channel still has its key after the move" ), KeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The key moved to the tick 7000 in the range [0, 5000) is at the tick 4999" ), KeyTicks[0], 4999 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveKeepsTheKeyAfterTheStartOfTheRangeTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveKeepsTheKeyAfterTheStartOfTheRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveKeepsTheKeyAfterTheStartOfTheRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1000 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1000" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1000 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    MetaChannelAtTime->Move( FFrameNumber( -500 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TRange<FFrameNumber>( FFrameNumber( 200 ), FFrameNumber( 5000 ) ) );

    const TArray<int32> KeyTicks = GetMetaChannelTestKeyTicks( Channel );
    if( TestEqual( TEXT( "The channel still has its key after the move" ), KeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The key moved to the tick -500 in the range [200, 5000) is at the tick 200" ), KeyTicks[0], 200 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveKeepsTheDistanceBetweenTheSubKeysAtTheStartOfTheRangeTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveKeepsTheDistanceBetweenTheSubKeysAtTheStartOfTheRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveKeepsTheDistanceBetweenTheSubKeysAtTheStartOfTheRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& FirstChannel = Section.AddChannel();
    FirstChannel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FMovieSceneFloatChannel& SecondChannel = Section.AddChannel();
    SecondChannel.AddLinearKey( FFrameNumber( 1100 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    // The two keys are merged in one meta key at the tick ( 1000 + 1100 ) / 2 = 1050
    FMetaChannel MetaChannel( FFrameNumber( 100 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1050 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1050" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1050 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    // The first sub key stops at the start of the range: the second one stays 100 ticks after it
    MetaChannelAtTime->Move( FFrameNumber( -1000 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TRange<FFrameNumber>( FFrameNumber( 200 ), FFrameNumber( 5000 ) ) );

    const TArray<int32> FirstKeyTicks = GetMetaChannelTestKeyTicks( FirstChannel );
    if( TestEqual( TEXT( "The first channel still has its key after the move" ), FirstKeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The first sub key of a meta key moved before the range [200, 5000) is at the tick 200" ), FirstKeyTicks[0], 200 );
    }
    const TArray<int32> SecondKeyTicks = GetMetaChannelTestKeyTicks( SecondChannel );
    if( TestEqual( TEXT( "The second channel still has its key after the move" ), SecondKeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The second sub key, 100 ticks after the first one stopped at the tick 200, is at the tick 300" ), SecondKeyTicks[0], 300 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveInARangeWithoutEndKeepsTheKeyAfterItsStartTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveInARangeWithoutEndKeepsTheKeyAfterItsStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveInARangeWithoutEndKeepsTheKeyAfterItsStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelAtTime = MetaChannel.CreateFromTime( FFrameNumber( 1000 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 1000" ), MetaChannelAtTime.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 1000 has 1 meta key" ), MetaChannelAtTime->NumMetaKeys(), 1 ) )
    {
        return false;
    }

    MetaChannelAtTime->Move( FFrameNumber( -500 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TRange<FFrameNumber>::AtLeast( FFrameNumber( 200 ) ) );

    const TArray<int32> KeyTicks = GetMetaChannelTestKeyTicks( Channel );
    if( TestEqual( TEXT( "The channel still has its key after the move" ), KeyTicks.Num(), 1 ) )
    {
        TestEqual( TEXT( "The key moved to the tick -500 in the range starting at the tick 200 without end is at the tick 200" ), KeyTicks[0], 200 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelMoveShiftsTheLaterKeysOfAMetaChannelCreatedBeyondATimeTest, "Odyssey.Epos.TracksEditor.MetaChannel.MoveShiftsTheLaterKeysOfAMetaChannelCreatedBeyondATime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelMoveShiftsTheLaterKeysOfAMetaChannelCreatedBeyondATimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    FMovieSceneFloatChannel& Channel = Section.AddChannel();
    Channel.AddLinearKey( FFrameNumber( 1000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 3000 ), 0.f );
    Channel.AddLinearKey( FFrameNumber( 5000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    const TSharedPtr<FMetaChannel> MetaChannelBeyond = MetaChannel.CreateFromTimeAndBeyond( FFrameNumber( 3000 ), FFrameNumber( 0 ) );
    if( !TestTrue( TEXT( "A meta channel is created from the tick 3000 and beyond" ), MetaChannelBeyond.IsValid() ) || !TestEqual( TEXT( "The meta channel created from the tick 3000 and beyond has 2 meta keys" ), MetaChannelBeyond->NumMetaKeys(), 2 ) )
    {
        return false;
    }

    MetaChannelBeyond->Move( FFrameNumber( 3500 ), /* iSnap */ false, TestTickRate, TestDisplayRate, TOptional<TRange<FFrameNumber>>() );

    const TArray<int32> KeyTicks = GetMetaChannelTestKeyTicks( Channel );
    if( TestEqual( TEXT( "The channel still has its 3 keys after the move" ), KeyTicks.Num(), 3 ) )
    {
        TestEqual( TEXT( "The key at the tick 1000, before the moved time, stays at the tick 1000" ), KeyTicks[0], 1000 );
        TestEqual( TEXT( "The key at the tick 3000 moved to the tick 3500 is at the tick 3500" ), KeyTicks[1], 3500 );
        TestEqual( TEXT( "The key at the tick 5000, after the key moved by 500 ticks, is at the tick 5500" ), KeyTicks[2], 5500 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelFindChannelEditorInterfaceGivesTheEditorOfTheChannelTypeTest, "Odyssey.Epos.TracksEditor.MetaChannel.FindChannelEditorInterfaceGivesTheEditorOfTheChannelType", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelFindChannelEditorInterfaceGivesTheEditorOfTheChannelTypeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // The editor is searched from the type named by the handle only: the handle needs no channel
    const FName BoolChannelTypeName = FMovieSceneBoolChannel::StaticStruct()->GetFName();
    const FMovieSceneChannelHandle BoolChannelHandle( TWeakPtr<FMovieSceneChannelProxy>(), BoolChannelTypeName, 0 );
    const ISequencerModule& SequencerModule = FModuleManager::LoadModuleChecked<ISequencerModule>( "Sequencer" );
    const ISequencerChannelInterface* BoolChannelEditor = SequencerModule.FindChannelEditorInterface( BoolChannelTypeName );
    if( !TestNotNull( TEXT( "The Sequencer module has a channel editor for the bool channels" ), BoolChannelEditor ) )
    {
        return false;
    }
    const FMetaChannel MetaChannel( FFrameNumber( 0 ) );

    const ISequencerChannelInterface* FoundChannelEditor = FMetaChannel::FTest::FindChannelEditorInterface( MetaChannel, BoolChannelHandle );

    TestTrue( TEXT( "The channel editor found for the handle of a bool channel is the one the Sequencer module has for the bool channels" ), FoundChannelEditor == BoolChannelEditor );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelFindFirstChannelEditorInterfaceIsNullWithoutMetaKeyTest, "Odyssey.Epos.TracksEditor.MetaChannel.FindFirstChannelEditorInterfaceIsNullWithoutMetaKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelFindFirstChannelEditorInterfaceIsNullWithoutMetaKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    const FMetaChannel MetaChannel( FFrameNumber( 0 ) );

    const ISequencerChannelInterface* FoundChannelEditor = FMetaChannel::FTest::FindFirstChannelEditorInterface( MetaChannel );

    TestNull( TEXT( "A meta channel without meta key has no channel editor" ), FoundChannelEditor );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorMetaChannelFindFirstChannelEditorInterfaceGivesTheEditorOfTheSubKeyChannelsTest, "Odyssey.Epos.TracksEditor.MetaChannel.FindFirstChannelEditorInterfaceGivesTheEditorOfTheSubKeyChannels", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorMetaChannelFindFirstChannelEditorInterfaceGivesTheEditorOfTheSubKeyChannelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FMetaChannelTestSection Section;
    Section.AddChannel().AddLinearKey( FFrameNumber( 2000 ), 0.f );
    FChannelProxyBySectionMap ChannelProxyMap;
    Section.AddProxyTo( ChannelProxyMap );
    FMetaChannel MetaChannel( FFrameNumber( 0 ) );
    MetaChannel.Build( ChannelProxyMap );
    if( !TestEqual( TEXT( "A float channel with a key at the tick 2000 gives 1 meta key" ), MetaChannel.NumMetaKeys(), 1 ) )
    {
        return false;
    }
    const ISequencerModule& SequencerModule = FModuleManager::LoadModuleChecked<ISequencerModule>( "Sequencer" );
    const ISequencerChannelInterface* FloatChannelEditor = SequencerModule.FindChannelEditorInterface( FMovieSceneFloatChannel::StaticStruct()->GetFName() );
    if( !TestNotNull( TEXT( "The Sequencer module has a channel editor for the float channels" ), FloatChannelEditor ) )
    {
        return false;
    }

    const ISequencerChannelInterface* FoundChannelEditor = FMetaChannel::FTest::FindFirstChannelEditorInterface( MetaChannel );

    TestTrue( TEXT( "The channel editor of a meta channel whose sub key is a key of a float channel is the one the Sequencer module has for the float channels" ), FoundChannelEditor == FloatChannelEditor );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
