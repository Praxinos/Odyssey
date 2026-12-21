// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the opacity tools of ShotSequenceTools (Private/Tools/EposSequenceTools_Opacity.cpp):
// CreateOpacity, DeleteOpacity, SetOpacity.
//
// Unlike the Core tests of these tools, these tests undo or redo the transactions the tools open:
// they are in the Undo folder, and their names hold Undo.
//
// The tools open their transaction themselves: each test calls the tool, closes the Sequencer, then undoes.
// The Sequencer is closed before the undo because its answer to an undo is not verified without a window:
// the tests show what the transaction of the tool saved, not the refresh of the Sequencer.

#include "Misc/AutomationTest.h"

#include "Channels/MovieSceneChannelHandle.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "Curves/KeyHandle.h"
#include "Editor.h"
#include "ISequencer.h"
#include "Materials/MaterialParameters.h"
#include "Math/Range.h"
#include "Math/UnrealMathUtility.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneComponentMaterialParameterSection.h"
#include "Templates/Casts.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieSceneMaterialTrack.h"
#include "UObject/NameTypes.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "OdysseyAnimationActor.h"
#include "OdysseyAnimationComponent.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-015: the undo of the creation of the material track of an animation (the animation of these tests already has its material track and its section);
// - EPOS-BUG-145: the undo of DeleteOpacity and of SetOpacity when one of the given keys is not valid;
// - EPOS-BUG-217: the undo of the first opacity key in a material section with an end.
// Not tested either:
// - the undo of the tools of BoardSequenceTools: they only find the shot of a section, then call the tools of ShotSequenceTools tested here;
// - the answer of an opened Sequencer to the undo (see above).

// Every frame below is a displayed frame: 1 displayed frame = 1000 ticks. The keys are written "tick=opacity in percent".

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Name of the scalar parameter of the material of an animation holding its opacity. */
static const TCHAR* const UndoToolsOpacityParameterName = TEXT( "DrawingOpacity" );

/** Add an opacity key to the material section of the animation of a test shot, without the tools: the opacity parameter is created if needed. */
static void
AddUndoToolsOpacityKey( UMovieSceneComponentMaterialParameterSection* Section, int32 Frame, float Opacity )
{
    Section->AddScalarParameterKey( FMaterialParameterInfo( UndoToolsOpacityParameterName ), FrameToTick( Frame ), Opacity, FString(), FString() );
}

/**
 * Return the opacity keys of a material section, in the order of their times, as "tick=opacity in percent" separated by commas.
 *
 * The text is empty when the section has no opacity parameter, or when the parameter has no key.
 */
static FString
UndoToolsOpacityKeysToString( const UMovieSceneComponentMaterialParameterSection* Section )
{
    TArray<FString> Keys;
    for( const FScalarMaterialParameterInfoAndCurve& Parameter : Section->ScalarParameterInfosAndCurves )
    {
        if( Parameter.ParameterInfo.Name != FName( UndoToolsOpacityParameterName ) )
        {
            continue;
        }

        const TArrayView<const FFrameNumber> Times = Parameter.ParameterCurve.GetTimes();
        const TArrayView<const FMovieSceneFloatValue> Values = Parameter.ParameterCurve.GetValues();
        for( int32 KeyIndex = 0; KeyIndex < Times.Num(); ++KeyIndex )
        {
            Keys.Add( FString::Printf( TEXT( "%d=%d" ), Times[KeyIndex].Value, FMath::RoundToInt( Values[KeyIndex].Value * 100.f ) ) );
        }
    }

    return FString::Join( Keys, TEXT( "," ) );
}

/** Return the handle of the opacity key of a material section at a frame, invalid if the section does not have exactly one opacity key there. */
static FKeyHandle
FindUndoToolsOpacityKeyHandle( UMovieSceneComponentMaterialParameterSection* Section, int32 Frame )
{
    for( FScalarMaterialParameterInfoAndCurve& Parameter : Section->ScalarParameterInfosAndCurves )
    {
        if( Parameter.ParameterInfo.Name != FName( UndoToolsOpacityParameterName ) )
        {
            continue;
        }

        TArray<FKeyHandle> KeyHandles;
        Parameter.ParameterCurve.GetKeys( TRange<FFrameNumber>( FrameToTick( Frame ) ), nullptr, &KeyHandles );

        return KeyHandles.Num() == 1 ? KeyHandles[0] : FKeyHandle::Invalid();
    }

    return FKeyHandle::Invalid();
}

/** The opacity keys given to DeleteOpacity and SetOpacity: a section, a channel and a key handle by key. */
struct FTestUndoToolsOpacityKeys
{
    /**
     * Add the opacity key of a material section at a frame.
     *
     * The opacity parameter must be the only scalar parameter of the section: its channel is then the first float channel of the section.
     */
    void Add( UMovieSceneComponentMaterialParameterSection* Section, int32 Frame )
    {
        const FMovieSceneChannelHandle ChannelHandle = Section->GetChannelProxy().MakeHandle<FMovieSceneFloatChannel>( 0 );

        Sections.Emplace( Section );
        ChannelHandles.Add( ChannelHandle );
        KeyHandles.Add( FindUndoToolsOpacityKeyHandle( Section, Frame ) );
    }

    /** Return whether every key added exists, with its channel. */
    bool IsValid() const
    {
        for( const FMovieSceneChannelHandle& ChannelHandle : ChannelHandles )
        {
            if( !ChannelHandle.Get() )
            {
                return false;
            }
        }

        return !KeyHandles.Contains( FKeyHandle::Invalid() );
    }

    /** Return the message of the error raised when a key of a test is not found. */
    static const TCHAR* GetNotValidMessage()
    {
        return TEXT( "An opacity key of the test, or its channel, is not found: the test cannot run" );
    }

    /** The section of each key. */
    TArray<TWeakObjectPtr<UMovieSceneSection>> Sections;

    /** The channel of each key. */
    TArray<FMovieSceneChannelHandle> ChannelHandles;

    /** The handle of each key. */
    TArray<FKeyHandle> KeyHandles;
};

/**
 * A test shot of 48 frames played alone by a Sequencer, with one animation whose opacity can be keyed:
 * the binding of an animation actor, the binding of its component as a child, and a material track on the component
 * with one section without end and without any parameter.
 *
 * The bindings are bound to no object: no actor is spawned. Nothing of it is created inside a transaction.
 * The transactions of the editor are forgotten at the creation and on destruction.
 */
struct FTestUndoToolsOpacityShot
{
    FTestUndoToolsOpacityShot()
    {
        Shot = Sequences.CreateShot();
        UMovieScene* MovieScene = Shot->GetMovieScene();
        MovieScene->SetPlaybackRange( FramesToRange( 0, 48 ) );

        AnimationGuid = MovieScene->AddPossessable( FString( TEXT( "Animation" ) ), AOdysseyAnimationActor::StaticClass() );
        const FGuid ComponentGuid = MovieScene->AddPossessable( FString( TEXT( "AnimationComponent" ) ), UOdysseyAnimationComponent::StaticClass() );
        MovieScene->FindPossessable( ComponentGuid )->SetParent( AnimationGuid, MovieScene );

        UMovieSceneTrack* MaterialTrack = MovieScene->AddTrack<UMovieSceneComponentMaterialTrack>( ComponentGuid );
        UMovieSceneSection* MaterialSection = MaterialTrack ? MaterialTrack->CreateNewSection() : nullptr;
        if( MaterialSection )
        {
            MaterialSection->SetRange( TRange<FFrameNumber>::All() );
            MaterialTrack->AddSection( *MaterialSection );
        }
        Section = Cast<UMovieSceneComponentMaterialParameterSection>( MaterialSection );

        BareSequencer = MakeUnique<FTestBareSequencer>( Shot );
    }

    FTestUndoToolsOpacityShot( const FTestUndoToolsOpacityShot& ) = delete;
    FTestUndoToolsOpacityShot& operator=( const FTestUndoToolsOpacityShot& ) = delete;

    /** Return the message of the error raised when the shot of a test is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The material section of the animation of the test shot is not created, or its Sequencer is not opened: the test cannot run" );
    }

    /** Return whether the material section of the animation is created and the Sequencer is opened. */
    bool IsBuilt() const
    {
        return Section && BareSequencer.IsValid() && BareSequencer->Sequencer.IsValid();
    }

    /** Return the Sequencer playing the shot, null once closed. */
    ISequencer* GetSequencer() const
    {
        return BareSequencer->Sequencer.Get();
    }

    /** Close the Sequencer: to call after the tool and before the undo. */
    void CloseSequencer()
    {
        BareSequencer->Close();
    }

    FTestSequences Sequences;

    /** Declared after the sequences: the transactions are forgotten while the objects they refer to are still alive. */
    FTestTransactions Transactions;

    /** The shot: its playback range is the frames 0 to 48. */
    UShotSequence* Shot = nullptr;

    /** The binding of the animation actor: the one given to the tools. */
    FGuid AnimationGuid;

    /** The section without end of the material track of the component of the animation, or null if it is not created. It holds the opacity parameter once keyed. */
    UMovieSceneComponentMaterialParameterSection* Section = nullptr;

    /** Declared last: the Sequencer is closed before the transactions are forgotten and the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityUndoOfCreateOpacityRemovesTheKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.Undo.UndoOfCreateOpacityRemovesTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityUndoOfCreateOpacityRemovesTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestUndoToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestUndoToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddUndoToolsOpacityKey( TestShot.Section, 20, 0.5f );
    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.AnimationGuid, 0.75f );
    if( UndoToolsOpacityKeysToString( TestShot.Section ) != TEXT( "10000=75,20000=50" ) )
    {
        AddError( TEXT( "The opacity key of the frame 10 is not created: its undo cannot be tested" ) );
        return false;
    }
    TestShot.CloseSequencer();

    TestTrue( TEXT( "The creation of the opacity key is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "An animation keyed at the frame 20 has only this key once the creation of an opacity key at the frame 10 is undone" ), UndoToolsOpacityKeysToString( TestShot.Section ), FString( TEXT( "20000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityUndoOfFirstCreateOpacityRemovesTheKeyTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.Undo.UndoOfFirstCreateOpacityRemovesTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityUndoOfFirstCreateOpacityRemovesTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestUndoToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestUndoToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }

    // The material section of the animation has no opacity parameter yet: the tool creates it, then the key
    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.AnimationGuid, 0.75f );
    if( UndoToolsOpacityKeysToString( TestShot.Section ) != TEXT( "10000=75" ) )
    {
        AddError( TEXT( "The first opacity key of the animation is not created: its undo cannot be tested" ) );
        return false;
    }
    TestShot.CloseSequencer();

    TestTrue( TEXT( "The creation of the first opacity key is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "An animation without opacity has no opacity key once the creation of its first opacity key is undone" ), UndoToolsOpacityKeysToString( TestShot.Section ), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityRedoOfCreateOpacityAddsTheKeyAgainTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.Undo.RedoOfCreateOpacityAddsTheKeyAgain", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityRedoOfCreateOpacityAddsTheKeyAgainTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestUndoToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestUndoToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddUndoToolsOpacityKey( TestShot.Section, 20, 0.5f );
    ShotSequenceTools::CreateOpacity( TestShot.GetSequencer(), FrameToTick( 10 ), TestShot.AnimationGuid, 0.75f );
    TestShot.CloseSequencer();
    GEditor->UndoTransaction();
    if( UndoToolsOpacityKeysToString( TestShot.Section ) != TEXT( "20000=50" ) )
    {
        AddError( TEXT( "The creation of the opacity key of the frame 10 is not undone: its redo cannot be tested" ) );
        return false;
    }

    TestTrue( TEXT( "The creation of the opacity key is redone" ), GEditor->RedoTransaction() );

    TestEqual( TEXT( "An animation keyed at the frame 20 has the key of 75 percent of the frame 10 again once its creation is redone" ), UndoToolsOpacityKeysToString( TestShot.Section ), FString( TEXT( "10000=75,20000=50" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityUndoOfDeleteOpacityRestoresTheKeysTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.Undo.UndoOfDeleteOpacityRestoresTheKeys", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityUndoOfDeleteOpacityRestoresTheKeysTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestUndoToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestUndoToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddUndoToolsOpacityKey( TestShot.Section, 10, 0.25f );
    AddUndoToolsOpacityKey( TestShot.Section, 20, 0.5f );
    AddUndoToolsOpacityKey( TestShot.Section, 30, 0.75f );
    FTestUndoToolsOpacityKeys Keys;
    Keys.Add( TestShot.Section, 10 );
    Keys.Add( TestShot.Section, 30 );
    if( !Keys.IsValid() )
    {
        AddError( FTestUndoToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }
    ShotSequenceTools::DeleteOpacity( TestShot.GetSequencer(), Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles );
    if( UndoToolsOpacityKeysToString( TestShot.Section ) != TEXT( "20000=50" ) )
    {
        AddError( TEXT( "The opacity keys of the frames 10 and 30 are not deleted: their undo cannot be tested" ) );
        return false;
    }
    TestShot.CloseSequencer();

    // The two keys are deleted by one call of the tool: one undo brings both back
    TestTrue( TEXT( "The deletion of the opacity keys is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The opacity keys of the frames 10 and 30 are back with their values once their deletion is undone" ), UndoToolsOpacityKeysToString( TestShot.Section ), FString( TEXT( "10000=25,20000=50,30000=75" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsOpacityUndoOfSetOpacityRestoresTheValuesTest, "Odyssey.Epos.TracksEditor.ToolsOpacity.Undo.UndoOfSetOpacityRestoresTheValues", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsOpacityUndoOfSetOpacityRestoresTheValuesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestUndoToolsOpacityShot TestShot;
    if( !TestShot.IsBuilt() )
    {
        AddError( FTestUndoToolsOpacityShot::GetNotBuiltMessage() );
        return false;
    }
    AddUndoToolsOpacityKey( TestShot.Section, 10, 0.25f );
    AddUndoToolsOpacityKey( TestShot.Section, 20, 0.5f );
    FTestUndoToolsOpacityKeys Keys;
    Keys.Add( TestShot.Section, 10 );
    Keys.Add( TestShot.Section, 20 );
    if( !Keys.IsValid() )
    {
        AddError( FTestUndoToolsOpacityKeys::GetNotValidMessage() );
        return false;
    }
    ShotSequenceTools::SetOpacity( TestShot.GetSequencer(), Keys.Sections, Keys.ChannelHandles, Keys.KeyHandles, 0.75f );
    if( UndoToolsOpacityKeysToString( TestShot.Section ) != TEXT( "10000=75,20000=75" ) )
    {
        AddError( TEXT( "The opacity keys of the frames 10 and 20 are not set to 0.75: their undo cannot be tested" ) );
        return false;
    }
    TestShot.CloseSequencer();

    // The two keys are set by one call of the tool: one undo gives both their previous value
    TestTrue( TEXT( "The change of the opacity keys is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The opacity keys of the frames 10 and 20 have their values of 25 and 50 percent again once their change is undone" ), UndoToolsOpacityKeysToString( TestShot.Section ), FString( TEXT( "10000=25,20000=50" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
