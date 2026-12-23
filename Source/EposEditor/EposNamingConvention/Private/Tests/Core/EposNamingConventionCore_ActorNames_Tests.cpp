// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Misc/AutomationTest.h"
#include "CineCameraActor.h"
#include "Internationalization/Text.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneSequenceID.h"

#include "NamingConvention.h"
#include "OdysseyAnimationActor.h"
#include "Tests/EposNamingConventionTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-040: a camera or animation pattern without its index keyword (endless loop when the name exists);
// - EPOS-BUG-041: a pattern holding regex metacharacters, and a label which only contains the pattern
//   (the tests use the patterns "tc_{camera-index}" and "ta_{animation-index}", and labels which are exactly a name of the pattern, or hold no part of it);
// - EPOS-BUG-042: an existing label whose index has another number of digits than the settings (the labels of the tests have the digits of the settings).
// Not tested either:
// - the folder of the camera given to a new animation actor: setting the folder of an actor creates a folder in the outliner of the world of the editor,
//   which a test cannot remove through the modules this one depends on;
// - the cameras and the animation actors created by a spawnable binding: only possessed actors of the world of the editor are used here;
// - UEposNamingConventionBlueprintLibrary::GenerateNoteAssetPathName: it reads the Sequencer registered by the Epos sequence editor, and this module cannot create one.
//
// The values of the settings come from FTestNamingSettings: the first camera is "tc_009", then by steps of 4; the first animation is "ta_02", then by steps of 3.
// The name of a test shot of index 20 and take index 1 is "ts_00020_001".

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraActorPathOfRootTest, "Odyssey.Epos.NamingConvention.CameraActor.PathIsTheNameOfTheStoryboard", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraActorPathOfRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraPath/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraPath/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateCameraActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "Without sub-folder asked, the folder of a new camera is the asset name of the root board" ), Path, FString( TEXT( "Storyboard" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraActorSubpathOfShotTest, "Odyssey.Epos.NamingConvention.CameraActor.SubFolderIsTheNameOfTheShot", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraActorSubpathOfShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraSubpath/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraSubpath/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateCameraActorPathName( Player, *Shot, ShotID, true, Path, Name );

    TestEqual( TEXT( "With a sub-folder asked, the folder of a new camera is the asset name of the root board, then the displayed name of the shot" ), Path, FString( TEXT( "Storyboard/ts_00020_001" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraActorSubpathOfRootTest, "Odyssey.Epos.NamingConvention.CameraActor.SubFolderIsNotAddedForTheRoot", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraActorSubpathOfRootTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraSubpathRoot/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraSubpathRoot/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateCameraActorPathName( Player, *Root, MovieSceneSequenceID::Root, true, Path, Name );

    TestEqual( TEXT( "With a sub-folder asked for the root board itself, the folder of a new camera is only the asset name of the root board" ), Path, FString( TEXT( "Storyboard" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraActorNameStartTest, "Odyssey.Epos.NamingConvention.CameraActor.Name.StartsAtTheStartNumber", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraActorNameStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraNameStart/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraNameStart/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateCameraActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "The first camera of a storyboard is named by the pattern of the cameras, with their start number on their number of digits" ), Name, FString( TEXT( "tc_009" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraActorPathNameTest, "Odyssey.Epos.NamingConvention.CameraActor.PathNameIsTheFolderThenTheName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraActorPathNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraPathName/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraPathName/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    const FString PathName = NamingConvention::GenerateCameraActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "The path name of a new camera is its folder followed by its name" ), PathName, FString( TEXT( "Storyboard/tc_009" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraActorNameNextTest, "Odyssey.Epos.NamingConvention.CameraActor.Name.FollowsTheHighestCamera", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraActorNameNextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    FTestEditorActors Actors;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraNameNext/Storyboard" ) );
    UShotSequence* OtherShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraNameNext/OtherShot" ), 10, 1 );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraNameNext/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, OtherShot, 0, 24 );
    FTestSequences::AddSection( Root, Shot, 24, 24 );
    ACineCameraActor* OtherCamera = Actors.Spawn<ACineCameraActor>( TEXT( "tc_050" ) );
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>( TEXT( "tc_020" ) );
    if( !OtherCamera || !Camera )
    {
        AddError( TEXT( "The cameras of the test are not spawned in the world of the editor" ) );
        return false;
    }
    const FGuid OtherCameraBinding = FTestEditorActors::Possess( *OtherShot, OtherCamera );
    const FGuid CameraBinding = FTestEditorActors::Possess( *Shot, Camera );
    if( !OtherCameraBinding.IsValid() || !CameraBinding.IsValid() )
    {
        AddError( TEXT( "The shots of the test do not possess their camera" ) );
        return false;
    }
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateCameraActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "With the cameras 'tc_050' and 'tc_020' in the shots of the storyboard, a new camera gets the index 50 plus the increment of the cameras" ), Name, FString( TEXT( "tc_054" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraActorNameOtherLabelsTest, "Odyssey.Epos.NamingConvention.CameraActor.Name.CameraNamedOtherwiseIsNotCounted", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraActorNameOtherLabelsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    FTestEditorActors Actors;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraNameOther/Storyboard" ) );
    UShotSequence* OtherShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraNameOther/OtherShot" ), 10, 1 );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraNameOther/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, OtherShot, 0, 24 );
    FTestSequences::AddSection( Root, Shot, 24, 24 );
    ACineCameraActor* OtherCamera = Actors.Spawn<ACineCameraActor>( TEXT( "Wide_999" ) );
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>( TEXT( "tc_020" ) );
    if( !OtherCamera || !Camera )
    {
        AddError( TEXT( "The cameras of the test are not spawned in the world of the editor" ) );
        return false;
    }
    const FGuid OtherCameraBinding = FTestEditorActors::Possess( *OtherShot, OtherCamera );
    const FGuid CameraBinding = FTestEditorActors::Possess( *Shot, Camera );
    if( !OtherCameraBinding.IsValid() || !CameraBinding.IsValid() )
    {
        AddError( TEXT( "The shots of the test do not possess their camera" ) );
        return false;
    }
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateCameraActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "With the cameras 'Wide_999' and 'tc_020', a new camera follows the index 20 of the only camera named by the pattern" ), Name, FString( TEXT( "tc_024" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationActorPathOfNewCameraTest, "Odyssey.Epos.NamingConvention.AnimationActor.PathIsTheOneOfANewCameraWithoutCamera", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationActorPathOfNewCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationPath/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationPath/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationActorPathName( Player, *Shot, ShotID, true, Path, Name );

    TestEqual( TEXT( "In a shot without camera, the folder of a new animation actor is the one a new camera would get: the asset name of the root board, then the displayed name of the shot" ), Path, FString( TEXT( "Storyboard/ts_00020_001" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationActorNameStartTest, "Odyssey.Epos.NamingConvention.AnimationActor.Name.StartsAtTheStartNumber", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationActorNameStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationNameStart/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationNameStart/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "The first animation actor of a shot is named by the pattern of the animations, with their start number on their number of digits" ), Name, FString( TEXT( "ta_02" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationActorPathNameTest, "Odyssey.Epos.NamingConvention.AnimationActor.PathNameIsTheFolderThenTheName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationActorPathNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationPathName/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationPathName/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    const FString PathName = NamingConvention::GenerateAnimationActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "The path name of a new animation actor is its folder followed by its name" ), PathName, FString( TEXT( "Storyboard/ta_02" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationActorNameNextTest, "Odyssey.Epos.NamingConvention.AnimationActor.Name.FollowsTheHighestBindingOfTheShot", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationActorNameNextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationNameNext/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationNameNext/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    Shot->GetMovieScene()->AddPossessable( TEXT( "ta_08" ), AOdysseyAnimationActor::StaticClass() );
    Shot->GetMovieScene()->AddPossessable( TEXT( "ta_04" ), AOdysseyAnimationActor::StaticClass() );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "With the bindings 'ta_08' and 'ta_04' in the shot, a new animation actor gets the index 8 plus the increment of the animations" ), Name, FString( TEXT( "ta_11" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationActorNameOtherShotsTest, "Odyssey.Epos.NamingConvention.AnimationActor.Name.BindingsOfTheOtherShotsAreNotCounted", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationActorNameOtherShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationNameOtherShots/Storyboard" ) );
    UShotSequence* OtherShot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationNameOtherShots/OtherShot" ), 10, 1 );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationNameOtherShots/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, OtherShot, 0, 24 );
    FTestSequences::AddSection( Root, Shot, 24, 24 );
    OtherShot->GetMovieScene()->AddPossessable( TEXT( "ta_08" ), AOdysseyAnimationActor::StaticClass() );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "The first animation actor of a shot gets the start number of the animations, whatever the animations of the other shots" ), Name, FString( TEXT( "ta_02" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationActorNameRenamedTest, "Odyssey.Epos.NamingConvention.AnimationActor.Name.RenamedBindingIsCountedByItsDisplayedName", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationActorNameRenamedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationNameRenamed/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationNameRenamed/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    UMovieScene* ShotMovieScene = Shot->GetMovieScene();
    const FGuid RenamedBinding = ShotMovieScene->AddPossessable( TEXT( "Drawing" ), AOdysseyAnimationActor::StaticClass() );
    ShotMovieScene->SetObjectDisplayName( RenamedBinding, FText::FromString( TEXT( "ta_08" ) ) );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "With a binding created as 'Drawing' and shown as 'ta_08', a new animation actor gets the index 8 plus the increment of the animations" ), Name, FString( TEXT( "ta_11" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationActorNameOtherNamesTest, "Odyssey.Epos.NamingConvention.AnimationActor.Name.BindingNamedOtherwiseIsNotCounted", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationActorNameOtherNamesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationNameOther/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationNameOther/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    Shot->GetMovieScene()->AddPossessable( TEXT( "Drawing_99" ), AOdysseyAnimationActor::StaticClass() );
    Shot->GetMovieScene()->AddPossessable( TEXT( "ta_04" ), AOdysseyAnimationActor::StaticClass() );
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    FString Path;
    FString Name;
    NamingConvention::GenerateAnimationActorPathName( Player, *Shot, ShotID, false, Path, Name );

    TestEqual( TEXT( "With the bindings 'Drawing_99' and 'ta_04', a new animation actor follows the index 4 of the only binding named by the pattern" ), Name, FString( TEXT( "ta_07" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingCameraTrackNameTest, "Odyssey.Epos.NamingConvention.CameraTrack.NameIsTheLabelOfTheCamera", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingCameraTrackNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/CameraTrackName/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/CameraTrackName/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    FTestEditorActors Actors;
    ACineCameraActor* Camera = Actors.Spawn<ACineCameraActor>( TEXT( "TestTrackCamera" ) );
    if( !Camera )
    {
        AddError( TEXT( "The camera of the test is not spawned in the world of the editor" ) );
        return false;
    }
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    const FString TrackName = NamingConvention::GenerateCameraTrackName( Player, *Shot, ShotID, Camera );

    TestEqual( TEXT( "The track of a camera is named by the label of the camera actor" ), TrackName, FString( TEXT( "TestTrackCamera" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposNamingAnimationTrackNameTest, "Odyssey.Epos.NamingConvention.AnimationTrack.NameIsTheLabelOfTheAnimationActor", Odyssey::Epos::NamingConventionTests::TestFlags )

bool
FEposNamingAnimationTrackNameTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::NamingConventionTests;

    const FTestNamingSettings NamingSettings;
    FTestSequences Sequences;
    UBoardSequence* Root = Sequences.CreateBoard( TEXT( "/Temp/EposNamingConventionTests/AnimationTrackName/Storyboard" ) );
    UShotSequence* Shot = Sequences.CreateShot( TEXT( "/Temp/EposNamingConventionTests/AnimationTrackName/Shot" ), 20, 1 );
    FTestSequences::AddSection( Root, Shot, 0, 24 );
    FTestEditorActors Actors;
    AOdysseyAnimationActor* Animation = Actors.Spawn<AOdysseyAnimationActor>( TEXT( "TestTrackAnimation" ) );
    if( !Animation )
    {
        AddError( TEXT( "The animation actor of the test is not spawned in the world of the editor" ) );
        return false;
    }
    const FTestNamingPlayer Player( Root );
    const FMovieSceneSequenceID ShotID = Player.FindSequenceID( Shot );
    if( !ShotID.IsValid() )
    {
        AddError( TEXT( "The test player has not compiled the shot of the storyboard" ) );
        return false;
    }

    const FString TrackName = NamingConvention::GenerateAnimationTrackName( Player, *Shot, ShotID, Animation );

    TestEqual( TEXT( "The track of an animation is named by the label of the animation actor" ), TrackName, FString( TEXT( "TestTrackAnimation" ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
