// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the undo and of the redo of the tools of the cameras (Private/Tools/EposSequenceTools_Camera.cpp):
// camera snapped to the viewport, key of the camera deleted.
//
// Unlike the Core tests of these tools, these tests undo or redo the transaction
// each tool opens itself: they are in the Undo folder, and their names hold Undo.

#include "Channels/MovieSceneChannelHandle.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "Containers/Array.h"
#include "Curves/KeyHandle.h"
#include "Editor.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "LevelEditorViewport.h"
#include "Math/Vector.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneTrack.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "EposSequenceHelpers.h"
#include "OdysseyAnimation.h"
#include "Shot/ShotSequence.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tests/EposTracksEditorUndoTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-145: the undo of DeleteCameraKey with a handle which is not the one of a key of a double channel.
// Not tested either:
// - the location of the camera in the world after the undo of a snap: the tool moves the camera without saving it in the transaction.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/**
 * A test shot of 48 frames opened as the root sequence of a Sequencer spawning its actors, whose camera is created by the tool.
 *
 * The transactions of the editor are forgotten once the camera is created: the next transaction is the one of the tool under test.
 * The view of the current viewport is at (100, 200, 300).
 */
struct FToolsCameraUndoTestShot
{
    FToolsCameraUndoTestShot()
        : Shot( CreateShot( Sequences ) )
        , TestSequencer( Shot )
    {
        FCameraArgs CameraArgs;
        CameraArgs.mSpawnable = true;

        FAnimationArgs AnimationArgs;
        AnimationArgs.mAnimation = Animations.Create();
        AnimationArgs.mSpawnable = true;

        ShotSequenceTools::CreateCameraWithAnimation( GetSequencer(), CameraArgs, AnimationArgs );

        // The creation of the camera is not the edition under test
        ResetTestTransactions();
    }

    FToolsCameraUndoTestShot( const FToolsCameraUndoTestShot& ) = delete;
    FToolsCameraUndoTestShot& operator=( const FToolsCameraUndoTestShot& ) = delete;

    /** Create a test shot of 48 frames without any track. */
    static UShotSequence* CreateShot( FTestSequences& TestSequences )
    {
        UShotSequence* NewShot = TestSequences.CreateShot();
        NewShot->Resize( FramesToTicks( 48 ) );

        return NewShot;
    }

    /** Return the Sequencer playing the shot. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.Sequencer.Get();
    }

    /** Return the transform section of the camera of the shot, or null without it. */
    UMovieSceneSection* GetCameraTransformSection() const
    {
        const FGuid CameraBinding = ShotSequenceHelpers::GetCameraBinding( TestSequencer.GetPlayer(), Shot, MovieSceneSequenceID::Root );
        if( !CameraBinding.IsValid() )
        {
            return nullptr;
        }

        const UMovieSceneTrack* TransformTrack = Shot->GetMovieScene()->FindTrack( UMovieScene3DTransformTrack::StaticClass(), CameraBinding );
        if( !TransformTrack )
        {
            return nullptr;
        }

        const TArray<UMovieSceneSection*>& TransformSections = TransformTrack->GetAllSections();

        return TransformSections.Num() == 1 ? TransformSections[0] : nullptr;
    }

    /** Return the channel of the X location of the camera of the shot, or null without it. */
    FMovieSceneDoubleChannel* GetCameraLocationXChannel() const
    {
        const UMovieSceneSection* TransformSection = GetCameraTransformSection();

        return TransformSection ? TransformSection->GetChannelProxy().GetChannel<FMovieSceneDoubleChannel>( 0 ) : nullptr;
    }

    /** Return the number of keys of the X location of the camera of the shot, or -1 without its channel. */
    int32 GetCameraLocationXKeyCount() const
    {
        const FMovieSceneDoubleChannel* LocationX = GetCameraLocationXChannel();

        return LocationX ? LocationX->GetNumKeys() : -1;
    }

    /** Move the view of the viewport to a location, then snap the camera of the shot to it at a displayed frame, with the tool. */
    void SnapCamera( int32 Frame, const FVector& ViewLocation )
    {
        Viewport.Client->SetViewLocation( ViewLocation );
        ShotSequenceTools::SnapCameraToViewport( GetSequencer(), FrameToTick( Frame ) );
    }

    /** Delete the first key of the X location of the camera of the shot, with the tool. */
    void DeleteFirstCameraLocationXKey()
    {
        UMovieSceneSection* TransformSection = GetCameraTransformSection();
        FMovieSceneDoubleChannel* LocationX = GetCameraLocationXChannel();
        if( !TransformSection || !LocationX || LocationX->GetNumKeys() == 0 )
        {
            return;
        }

        TArray<TWeakObjectPtr<UMovieSceneSection>> Sections;
        Sections.Add( TransformSection );
        TArray<FMovieSceneChannelHandle> ChannelHandles;
        ChannelHandles.Add( TransformSection->GetChannelProxy().MakeHandle( FMovieSceneDoubleChannel::StaticStruct()->GetFName(), 0 ) );
        TArray<FKeyHandle> KeyHandles;
        KeyHandles.Add( LocationX->GetData().GetHandle( 0 ) );

        ShotSequenceTools::DeleteCameraKey( GetSequencer(), Sections, ChannelHandles, KeyHandles );
    }

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;

    /** The shot: the root sequence of the Sequencer. */
    UShotSequence* Shot;

    FTestTransactions Transactions;
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer;
};

/** Message of the error of an Undo test whose camera has no key on its X location after the snap of its setup. */
static const TCHAR* const ToolsCameraUndoTestNoKeyMessage = TEXT( "The X location of the camera of the test does not have 1 key" );

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraUndoSnapUndoRemovesTheKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.Undo.SnapCameraToViewportUndoRemovesTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraUndoSnapUndoRemovesTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraUndoTestShot TestShot;
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    if( TestShot.GetCameraLocationXKeyCount() != 1 )
    {
        AddError( ToolsCameraUndoTestNoKeyMessage );
        return false;
    }

    TestTrue( TEXT( "The snap of the camera to the viewport is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The X location of the camera has no key once its snap is undone" ), TestShot.GetCameraLocationXKeyCount(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraUndoSnapRedoRestoresTheKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.Undo.SnapCameraToViewportRedoRestoresTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraUndoSnapRedoRestoresTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraUndoTestShot TestShot;
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    if( TestShot.GetCameraLocationXKeyCount() != 1 )
    {
        AddError( ToolsCameraUndoTestNoKeyMessage );
        return false;
    }
    GEditor->UndoTransaction();

    TestTrue( TEXT( "The snap of the camera to the viewport is redone" ), GEditor->RedoTransaction() );

    TestEqual( TEXT( "The X location of the camera has its key again once its snap is redone" ), TestShot.GetCameraLocationXKeyCount(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraUndoDeleteCameraKeyUndoRestoresTheKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.Undo.DeleteCameraKeyUndoRestoresTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraUndoDeleteCameraKeyUndoRestoresTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraUndoTestShot TestShot;
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    if( TestShot.GetCameraLocationXKeyCount() != 1 )
    {
        AddError( ToolsCameraUndoTestNoKeyMessage );
        return false;
    }
    // The snap of the camera is not the edition under test
    ResetTestTransactions();
    TestShot.DeleteFirstCameraLocationXKey();
    if( TestShot.GetCameraLocationXKeyCount() != 0 )
    {
        AddError( TEXT( "The key of the X location of the camera of the test is not deleted" ) );
        return false;
    }

    TestTrue( TEXT( "The deletion of the key of the camera is undone" ), GEditor->UndoTransaction() );

    TestEqual( TEXT( "The X location of the camera has its key again once its deletion is undone" ), TestShot.GetCameraLocationXKeyCount(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorToolsCameraUndoDeleteCameraKeyRedoRemovesTheKeyTest, "Odyssey.Epos.TracksEditor.ToolsCamera.Undo.DeleteCameraKeyRedoRemovesTheKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorToolsCameraUndoDeleteCameraKeyRedoRemovesTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FToolsCameraUndoTestShot TestShot;
    TestShot.SnapCamera( 10, FVector( -50., 60., 70. ) );
    if( TestShot.GetCameraLocationXKeyCount() != 1 )
    {
        AddError( ToolsCameraUndoTestNoKeyMessage );
        return false;
    }
    // The snap of the camera is not the edition under test
    ResetTestTransactions();
    TestShot.DeleteFirstCameraLocationXKey();
    GEditor->UndoTransaction();

    TestTrue( TEXT( "The deletion of the key of the camera is redone" ), GEditor->RedoTransaction() );

    TestEqual( TEXT( "The X location of the camera has no key once the deletion of its key is redone" ), TestShot.GetCameraLocationXKeyCount(), 0 );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
