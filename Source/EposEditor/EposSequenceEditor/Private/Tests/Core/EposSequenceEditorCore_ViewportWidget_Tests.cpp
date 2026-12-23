// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Editor.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "ILevelEditor.h"
#include "ISequencer.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/Geometry.h"
#include "Layout/Visibility.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Math/Box2D.h"
#include "Math/InverseRotationMatrix.h"
#include "Math/Matrix.h"
#include "Math/Rotator.h"
#include "Math/Vector2D.h"
#include "Misc/Attribute.h"
#include "Misc/AutomationTest.h"
#include "Misc/Optional.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "SLevelViewport.h"
#include "Sections/MovieSceneSubSection.h"
#include "Styling/SlateTypes.h"
#include "Templates/SharedPointer.h"
#include "ToolMenu.h"
#include "ToolMenuContext.h"
#include "ToolMenuEntry.h"
#include "ToolMenuSection.h"
#include "Types/SlateAttributeMetaData.h"
#include "Types/SlateEnums.h"
#include "UObject/NameTypes.h"
#include "UObject/Package.h"
#include "Widgets/Input/NumericTypeInterface.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Board/BoardSequence.h"
#include "Settings/EposSequenceEditorSettings.h"
#include "Shot/ShotSequence.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "StoryboardViewport/SStoryboardViewportSettings.h"
#include "StoryboardViewport/StoryboardLevelViewportToolbarContext.h"
#include "StoryboardViewport/StoryboardViewportZoomController.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/Access/EposSequenceEditorTestAccess_StoryboardLevelViewport.h"
#include "Tests/Access/EposSequenceEditorTestAccess_StoryboardLevelViewportClient.h"
#include "Tests/Access/EposSequenceEditorTestAccess_StoryboardViewportSettings.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// The storyboard viewport widget (SStoryboardLevelViewport) builds a real level viewport: no test creates one.
// The first tests cover what works without it: the keyboard listener of the widget, the viewport client without widget,
// and the guards of the functions reading and switching the type of a level viewport.
// The tests using the access of the tests (Tests/Access) follow:
// - the view matrix of the viewport client with the size of the widget a drawn canvas would give (nothing is drawn with -nullrhi);
//   its visible area and the pan of its zoom controller with this size are in EposSequenceEditorCore_ViewportGeometry_Tests.cpp;
// - the functions and the types which exist only in SStoryboardLevelViewport.cpp (entries of the toolbar, list of the live viewports, time interface);
// - the storyboard viewport the real editor of the Epos sequences shows (FTestSequenceEditorToolkit): the tests read it, move the time
//   of the Sequencer of the test, select actors of the test, change the display settings in memory, or call what its camera row does
//   (lock to the camera cuts, committed focal length). None changes the zoom, the rotation or the type of the viewport.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-119: the pan of the zoom controller of the viewport client while the size of the viewport widget is zero;
// - EPOS-BUG-120: the visible area of a viewport client whose widget size is zero;
// - EPOS-BUG-481: the aspect ratio of the scene view while the size of the viewport widget is zero;
// - EPOS-BUG-121 to EPOS-BUG-130: the camera bounds setting, the time set without Sequencer, the distance and focal length sliders,
//   the pan / zoom / rotate gestures, the actor picking, the choice of the Sequencer among several, the notes of a destroyed section.
//
// Not tested either:
// - the gestures (pan, zoom, rotation with a key held): the key comes from the keyboard listener of the widget, which only Slate feeds;
// - the texts cached at each tick (times, names): they depend on the time format of the settings of the Sequencer of the user;
// - the desired size of the viewport: it depends on the height of the controls, known only once the widget is laid out.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Give to a storyboard viewport client the size a drawn canvas would give to it: a widget of 800 x 400 units,
 * whose camera view covers the abscissas 100 to 700 over the whole height (a camera of ratio 1.5 centered in a widget of ratio 2).
 *
 * The center of the widget is at (400, 200).
 */
static void
SetViewportWidgetTestGeometry( FStoryboardLevelViewportClient& Client )
{
    FStoryboardViewportGeometry& ViewportGeometry = FStoryboardLevelViewportClient::FTest::GetViewportGeometry( Client );
    ViewportGeometry.WidgetSize = FVector2D( 800., 400. );
    ViewportGeometry.CameraBounds = FBox2D( FVector2D( 100., 0. ), FVector2D( 700., 400. ) );
}

/**
 * Find a level viewport of the level editor of a given type.
 *
 * @param Type  The registered type looked for ("Default", "Storyboard").
 * @return      The first level viewport of this type, or null if the level editor has none.
 */
static TSharedPtr<SLevelViewport>
FindViewportWidgetTestLevelViewportOfType( FName Type )
{
    const TSharedPtr<ILevelEditor> LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetFirstLevelEditor();
    if( !LevelEditor.IsValid() )
    {
        return nullptr;
    }

    const TArray<TSharedPtr<SLevelViewport>> LevelViewports = LevelEditor->GetViewports();
    for( const TSharedPtr<SLevelViewport>& LevelViewport : LevelViewports )
    {
        if( LevelViewport.IsValid() && SStoryboardLevelViewport::GetLevelViewportType( LevelViewport ) == Type )
        {
            return LevelViewport;
        }
    }

    return nullptr;
}

/**
 * Create a menu of the tool menus which is registered nowhere, optionally with the context of the toolbar of a storyboard viewport.
 *
 * @param ToolbarContext    The context given to the menu, or null for a menu without storyboard viewport context.
 * @return                  The menu, without any section.
 */
static UToolMenu*
CreateViewportWidgetTestMenu( UStoryboardLevelViewportToolbarContext* ToolbarContext )
{
    UToolMenu* Menu = NewObject<UToolMenu>( GetTransientPackage() );
    if( ToolbarContext )
    {
        Menu->Context.AddObject( ToolbarContext );
    }

    return Menu;
}

/**
 * Find an entry of a menu by its name, in any of its sections.
 *
 * @return  The entry, or null if no section of the menu has it.
 */
static const FToolMenuEntry*
FindViewportWidgetTestMenuEntry( const UToolMenu& Menu, FName EntryName )
{
    for( const FToolMenuSection& Section : Menu.Sections )
    {
        if( const FToolMenuEntry* Entry = Section.FindEntry( EntryName ) )
        {
            return Entry;
        }
    }

    return nullptr;
}

/** Create a test board whose frames [0, 48) play a test shot. */
static UBoardSequence*
CreateViewportWidgetTestBoard( FTestSequences& Sequences )
{
    UBoardSequence* Board = Sequences.CreateBoard();
    FTestSequences::AddSection( Board, Sequences.CreateShot( ETestSequenceKind::Transient, 48 ), 0, 48 );

    return Board;
}

/**
 * The real editor of the Epos sequences opened on a test board, with a storyboard viewport the level editor shows.
 *
 * The board plays one shot over its frames [0, 48): 48000 ticks, the tick resolution of the test sequences being 24000 ticks per second.
 * The editor switches a level viewport to the storyboard type when it opens, and its fixture switches it back: the viewport is only held
 * while the editor is opened (declared last, so released first).
 *
 * How to use it: check IsBuilt() first. Never together with another Sequencer fixture (EPOS-BUG-055).
 */
struct FTestViewportWidgetOpenedEditor
{
    FTestViewportWidgetOpenedEditor()
        : Board( CreateViewportWidgetTestBoard( Sequences ) )
        , Editor( Board )
    {
        if( !Editor.IsOpened() )
        {
            return;
        }

        const TArray<TSharedRef<SStoryboardLevelViewport>> OpenViewports = SStoryboardLevelViewport::GetOpenViewports();
        if( OpenViewports.Num() > 0 )
        {
            Viewport = OpenViewports[0];
        }
    }

    FTestViewportWidgetOpenedEditor( const FTestViewportWidgetOpenedEditor& ) = delete;
    FTestViewportWidgetOpenedEditor& operator=( const FTestViewportWidgetOpenedEditor& ) = delete;

    /** Return whether the editor is opened and the level editor shows a storyboard viewport. */
    bool IsBuilt() const
    {
        return Editor.IsOpened() && Viewport.IsValid();
    }

    /**
     * Give a working range to the board: [0.5 s, 1.5 s], which are the ticks 12000 to 36000 and the displayed frames 12 to 36.
     * The time spin box of the viewport is limited to it.
     */
    void SetWorkingRange()
    {
        FMovieSceneEditorData& EditorData = Board->GetMovieScene()->GetEditorData();
        EditorData.WorkStart = 0.5;
        EditorData.WorkEnd = 1.5;
    }

    /** Return the tick of the time of the Sequencer of the editor, in the board. */
    int32 GetSequencerTick() const
    {
        return Editor.GetSequencer()->GetLocalTime().Time.GetFrame().Value;
    }

    FTestSequences Sequences;

    /** The board the editor is opened on. */
    UBoardSequence* Board = nullptr;

    FTestSequenceEditorToolkit Editor;

    /** The first storyboard viewport of the level editor, or null if it shows none. */
    TSharedPtr<SStoryboardLevelViewport> Viewport;
};

/**
 * Make the event of a key of the keyboard, pressed or released with no modifier key held.
 *
 * @param Key  The key of the event.
 * @return     The event, as Slate gives it to the input processors.
 */
static FKeyEvent
MakeViewportWidgetTestKeyEvent( const FKey& Key )
{
    const uint32 UserIndex = 0;
    const uint32 CharacterCode = 0;
    const uint32 KeyCode = 0;

    return FKeyEvent( Key, FModifierKeysState(), UserIndex, false, CharacterCode, KeyCode );
}

/**
 * Find a level viewport of the level editor, whatever its type.
 *
 * @return  The first level viewport of the first level editor, or null without level editor (commandlet).
 */
static TSharedPtr<SLevelViewport>
FindViewportWidgetTestLevelViewport()
{
    const TSharedPtr<ILevelEditor> LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetFirstLevelEditor();
    if( !LevelEditor.IsValid() )
    {
        return nullptr;
    }

    const TArray<TSharedPtr<SLevelViewport>> LevelViewports = LevelEditor->GetViewports();
    for( const TSharedPtr<SLevelViewport>& LevelViewport : LevelViewports )
    {
        if( LevelViewport.IsValid() )
        {
            return LevelViewport;
        }
    }

    return nullptr;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Keyboard listener of the storyboard viewport: it remembers the key held down, which the widget reads with the modifier keys
// when a mouse button is pressed, to recognize the "hold to pan / zoom" and "hold to rotate" chords.
// Its handlers are private: they are called as Slate calls them, through IInputProcessor.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportInputKeyPressedIsRememberedTest, "Odyssey.Epos.SequenceEditor.ViewportInput.KeyPressedIsRemembered", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportInputKeyPressedIsRememberedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( !FSlateApplication::IsInitialized() )
    {
        AddError( TEXT( "The Slate application is not initialized: the test cannot run" ) );
        return true;
    }

    const TSharedRef<FStoryboardLevelViewportInputProcessor> Processor = MakeShared<FStoryboardLevelViewportInputProcessor>();
    IInputProcessor& InputProcessor = Processor.Get();

    InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );

    TestTrue( TEXT( "After the key R is pressed, the key held down is R" ), Processor->GetKey() == EKeys::R );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportInputModifierKeyPressedIsNotRememberedTest, "Odyssey.Epos.SequenceEditor.ViewportInput.ModifierKeyPressedKeepsTheRememberedKey", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportInputModifierKeyPressedIsNotRememberedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( !FSlateApplication::IsInitialized() )
    {
        AddError( TEXT( "The Slate application is not initialized: the test cannot run" ) );
        return true;
    }

    const TSharedRef<FStoryboardLevelViewportInputProcessor> Processor = MakeShared<FStoryboardLevelViewportInputProcessor>();
    IInputProcessor& InputProcessor = Processor.Get();
    InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );

    // The modifier keys are read apart, from the state of the keyboard: a chord like Shift+R needs R to stay the key held down
    InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::LeftShift ) );

    TestTrue( TEXT( "After R then the left Shift key are pressed, the key held down is still R" ), Processor->GetKey() == EKeys::R );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportInputSecondKeyPressedReplacesTheFirstTest, "Odyssey.Epos.SequenceEditor.ViewportInput.SecondKeyPressedReplacesTheRememberedKey", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportInputSecondKeyPressedReplacesTheFirstTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( !FSlateApplication::IsInitialized() )
    {
        AddError( TEXT( "The Slate application is not initialized: the test cannot run" ) );
        return true;
    }

    const TSharedRef<FStoryboardLevelViewportInputProcessor> Processor = MakeShared<FStoryboardLevelViewportInputProcessor>();
    IInputProcessor& InputProcessor = Processor.Get();
    InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );

    InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::T ) );

    TestTrue( TEXT( "After R then T are pressed, the key held down is T" ), Processor->GetKey() == EKeys::T );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportInputReleaseForgetsTheKeyTest, "Odyssey.Epos.SequenceEditor.ViewportInput.ReleaseOfTheRememberedKeyForgetsIt", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportInputReleaseForgetsTheKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( !FSlateApplication::IsInitialized() )
    {
        AddError( TEXT( "The Slate application is not initialized: the test cannot run" ) );
        return true;
    }

    const TSharedRef<FStoryboardLevelViewportInputProcessor> Processor = MakeShared<FStoryboardLevelViewportInputProcessor>();
    IInputProcessor& InputProcessor = Processor.Get();
    InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );

    InputProcessor.HandleKeyUpEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );

    TestEqual( TEXT( "After the key R is pressed then released, no key is held down" ), Processor->GetKey().GetFName(), FName( NAME_None ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportInputReleaseOfAnotherKeyTest, "Odyssey.Epos.SequenceEditor.ViewportInput.ReleaseOfAnotherKeyKeepsTheRememberedKey", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportInputReleaseOfAnotherKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( !FSlateApplication::IsInitialized() )
    {
        AddError( TEXT( "The Slate application is not initialized: the test cannot run" ) );
        return true;
    }

    const TSharedRef<FStoryboardLevelViewportInputProcessor> Processor = MakeShared<FStoryboardLevelViewportInputProcessor>();
    IInputProcessor& InputProcessor = Processor.Get();
    InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );

    InputProcessor.HandleKeyUpEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::T ) );

    TestTrue( TEXT( "After R is pressed and T is released, the key held down is still R" ), Processor->GetKey() == EKeys::R );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportInputKeysAreLeftToTheEditorTest, "Odyssey.Epos.SequenceEditor.ViewportInput.KeysAreLeftToTheEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportInputKeysAreLeftToTheEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( !FSlateApplication::IsInitialized() )
    {
        AddError( TEXT( "The Slate application is not initialized: the test cannot run" ) );
        return true;
    }

    const TSharedRef<FStoryboardLevelViewportInputProcessor> Processor = MakeShared<FStoryboardLevelViewportInputProcessor>();
    IInputProcessor& InputProcessor = Processor.Get();

    // The listener sees every key of the editor before its widgets: a key it reports as handled never reaches them
    const bool bKeyDownIsHandled = InputProcessor.HandleKeyDownEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );
    const bool bKeyUpIsHandled = InputProcessor.HandleKeyUpEvent( FSlateApplication::Get(), MakeViewportWidgetTestKeyEvent( EKeys::R ) );

    TestFalse( TEXT( "The key R pressed is not reported as handled by the listener of the storyboard viewport" ), bKeyDownIsHandled );
    TestFalse( TEXT( "The key R released is not reported as handled by the listener of the storyboard viewport" ), bKeyUpIsHandled );

    return true;
}

//---
// Viewport client of the storyboard viewport, created without viewport and without storyboard widget: nothing is drawn.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportClientAllowsCinematicControlTest, "Odyssey.Epos.SequenceEditor.ViewportClient.ClientAllowsTheSequencerToControlItsView", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportClientAllowsCinematicControlTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();

    // A level viewport client refuses it by default: the camera cuts of the Sequencer would then never show in the storyboard viewport
    TestTrue( TEXT( "A new storyboard viewport client allows the cinematic control of its view" ), Client->AllowsCinematicControl() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportClientFieldOfViewWithoutWidgetTest, "Odyssey.Epos.SequenceEditor.ViewportClient.FieldOfViewWithoutStoryboardWidgetIs90Degrees", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportClientFieldOfViewWithoutWidgetTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    Client->FOVAngle = 40.f;

    TestEqual( TEXT( "The field of view of a storyboard viewport client without storyboard widget, whose own angle is 40 degrees" ), Client->GetFOV(), 90.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportClientCameraCutWithoutWidgetTest, "Odyssey.Epos.SequenceEditor.ViewportClient.CameraCutIsNotEnabledWithoutStoryboardWidget", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportClientCameraCutWithoutWidgetTest::RunTest( const FString& Parameters )
{
    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();

    TestFalse( TEXT( "A storyboard viewport client without storyboard widget reports the camera cut as not enabled" ), Client->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---
// Type of a level viewport within its layout ("Default", "Storyboard"): only the cases which switch nothing.
// The switch itself rebuilds the layout of the user: it is covered by the proofs of the fixtures (FTestLevelViewportTypes, FTestSequenceEditorToolkit).

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTypeOfNoLevelViewportTest, "Odyssey.Epos.SequenceEditor.ViewportType.TypeOfNoLevelViewportIsNone", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTypeOfNoLevelViewportTest::RunTest( const FString& Parameters )
{
    const FName Type = SStoryboardLevelViewport::GetLevelViewportType( TSharedPtr<SLevelViewport>() );

    TestEqual( TEXT( "The type read without level viewport" ), Type, FName( NAME_None ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTypeSetOnNoLevelViewportTest, "Odyssey.Epos.SequenceEditor.ViewportType.SetTypeOfNoLevelViewportFails", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTypeSetOnNoLevelViewportTest::RunTest( const FString& Parameters )
{
    const bool bIsSwitched = SStoryboardLevelViewport::SetLevelViewportType( TSharedPtr<SLevelViewport>(), FName( TEXT( "Storyboard" ) ) );

    TestFalse( TEXT( "The switch to the storyboard type asked without level viewport is reported as done" ), bIsSwitched );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTypeUnregisteredTypeIsRefusedTest, "Odyssey.Epos.SequenceEditor.ViewportType.SetUnregisteredTypeFails", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTypeUnregisteredTypeIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // A level viewport the level editor already shows: none is created, and a refused switch leaves the layout as it is
    const TSharedPtr<SLevelViewport> LevelViewport = FindViewportWidgetTestLevelViewport();
    if( !LevelViewport.IsValid() )
    {
        AddError( TEXT( "The level editor has no level viewport: the test cannot run" ) );
        return true;
    }

    const bool bIsSwitched = SStoryboardLevelViewport::SetLevelViewportType( LevelViewport, FName( TEXT( "EposSequenceEditorTestsUnregisteredViewportType" ) ) );

    TestFalse( TEXT( "The switch of a level viewport to a type which is not registered is reported as done" ), bIsSwitched );

    return true;
}

//---
// Viewport client with the size of the widget a drawn canvas would give (SetViewportWidgetTestGeometry).
// Its visible area and the pan of its zoom controller with this size are covered by EposSequenceEditorCore_ViewportGeometry_Tests.cpp.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportClientControllingActorViewRollTest, "Odyssey.Epos.SequenceEditor.ViewportClient.RollOfTheControllingActorViewIsReducedByTheRotationOfTheView", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportClientControllingActorViewRollTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<FStoryboardLevelViewportClient> Client = MakeShared<FStoryboardLevelViewportClient>();
    SetViewportWidgetTestGeometry( Client.Get() );
    Client->GetZoomController().SetRotation( 30.f );

    // The rotation of the viewport is shown by rolling the camera the other way: a camera rolled by 30 degrees, seen in a view turned by 30 degrees, shows no roll
    const FMatrix ViewRotationMatrix = Client->CalcViewRotationMatrixForControllingActorView( FRotator( 10., 20., 30. ) );

    const FMatrix ExpectedMatrix = FInverseRotationMatrix( FRotator( 10., 20., 0. ) );
    TestTrue( TEXT( "The view matrix of a pitch of 10, a yaw of 20 and a roll of 30 degrees, in a view turned by 30 degrees, is the one of the same pitch and yaw without roll" ), ViewRotationMatrix.Equals( ExpectedMatrix, 1.e-4 ) );

    return true;
}

//---
// Time interface of the time spin box of the storyboard viewport: it relays the time format of the Sequencer of the viewport.
// Created here with no Sequencer interface behind it, as it is between the creation of the widget and the first Sequencer.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTimeInterfaceValueWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.ViewportTimeInterface.ValueWithoutSequencerInterfaceIsShownAsAnEmptyText", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTimeInterfaceValueWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<INumericTypeInterface<double>> TimeInterface = MakeTypeInterfaceProxy();

    TestEqual( TEXT( "The text of the time 12 given by a time interface without Sequencer interface" ), TimeInterface->ToString( 12. ), FString() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTimeInterfaceTextWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.ViewportTimeInterface.TextWithoutSequencerInterfaceGivesNoValue", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTimeInterfaceTextWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<INumericTypeInterface<double>> TimeInterface = MakeTypeInterfaceProxy();

    const TOptional<double> Value = TimeInterface->FromString( TEXT( "12" ), 5. );

    // The existing value is not given back either: the spin box then keeps its value by itself
    TestFalse( TEXT( "The text '12' read by a time interface without Sequencer interface gives a value" ), Value.IsSet() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTimeInterfaceCharacterWithoutSequencerTest, "Odyssey.Epos.SequenceEditor.ViewportTimeInterface.NoCharacterIsValidWithoutSequencerInterface", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTimeInterfaceCharacterWithoutSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<INumericTypeInterface<double>> TimeInterface = MakeTypeInterfaceProxy();

    TestFalse( TEXT( "The digit 1 is accepted by a time interface without Sequencer interface" ), TimeInterface->IsCharacterValid( TEXT( '1' ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTimeInterfaceMinFractionalDigitsTest, "Odyssey.Epos.SequenceEditor.ViewportTimeInterface.MinimumOfFractionalDigitsAskedIsIgnored", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTimeInterfaceMinFractionalDigitsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<INumericTypeInterface<double>> TimeInterface = MakeTypeInterfaceProxy();

    // A spin box asks its own digits to its interface: the time is a number of frames, never shown with a fraction
    TimeInterface->SetMinFractionalDigits( TAttribute<TOptional<int32>>( TOptional<int32>( 3 ) ) );

    TestEqual( TEXT( "The minimum of fractional digits of the time interface, after 3 are asked" ), TimeInterface->GetMinFractionalDigits(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportTimeInterfaceMaxFractionalDigitsTest, "Odyssey.Epos.SequenceEditor.ViewportTimeInterface.MaximumOfFractionalDigitsAskedIsIgnored", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportTimeInterfaceMaxFractionalDigitsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const TSharedRef<INumericTypeInterface<double>> TimeInterface = MakeTypeInterfaceProxy();

    TimeInterface->SetMaxFractionalDigits( TAttribute<TOptional<int32>>( TOptional<int32>( 3 ) ) );

    TestEqual( TEXT( "The maximum of fractional digits of the time interface, after 3 are asked" ), TimeInterface->GetMaxFractionalDigits(), 0 );

    return true;
}

//---
// Entries the storyboard viewport adds to the toolbar of its level viewport. The toolbar menu is shared by every level viewport:
// the entries are only for the menus carrying the context of a storyboard viewport (UStoryboardLevelViewportToolbarContext).
// The menus of the tests are registered nowhere.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportToolbarOverlayOptionsWithoutContextTest, "Odyssey.Epos.SequenceEditor.ViewportToolbar.OverlayOptionsAreNotAddedToAMenuWithoutStoryboardViewportContext", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportToolbarOverlayOptionsWithoutContextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UToolMenu* Menu = CreateViewportWidgetTestMenu( nullptr );

    CallAddOverlayOptionsEntry( Menu );

    TestEqual( TEXT( "The number of sections of a menu without storyboard viewport context, after the film overlay options are added" ), Menu->Sections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportToolbarSettingsWithoutContextTest, "Odyssey.Epos.SequenceEditor.ViewportToolbar.DisplaySettingsAreNotAddedToAMenuWithoutStoryboardViewportContext", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportToolbarSettingsWithoutContextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UToolMenu* Menu = CreateViewportWidgetTestMenu( nullptr );

    CallAddStoryboardSettingsEntry( Menu );

    TestEqual( TEXT( "The number of sections of a menu without storyboard viewport context, after the viewport display settings are added" ), Menu->Sections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportToolbarPanZoomRotateWithoutContextTest, "Odyssey.Epos.SequenceEditor.ViewportToolbar.RotationAndZoomAreNotAddedToAMenuWithoutStoryboardViewportContext", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportToolbarPanZoomRotateWithoutContextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    UToolMenu* Menu = CreateViewportWidgetTestMenu( nullptr );

    CallAddPanZoomRotateEntry( Menu );

    TestEqual( TEXT( "The number of sections of a menu without storyboard viewport context, after the rotation and zoom entries are added" ), Menu->Sections.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportToolbarOverlayOptionsWithContextTest, "Odyssey.Epos.SequenceEditor.ViewportToolbar.OverlayOptionsAreAddedToAMenuWithStoryboardViewportContext", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportToolbarOverlayOptionsWithContextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The context names no viewport: the entry is a sub-menu, which only looks for its viewport when it is opened
    UToolMenu* Menu = CreateViewportWidgetTestMenu( NewObject<UStoryboardLevelViewportToolbarContext>( GetTransientPackage() ) );

    CallAddOverlayOptionsEntry( Menu );

    TestTrue( TEXT( "A menu with storyboard viewport context has the entry 'OverlayOptions' after the film overlay options are added" ), FindViewportWidgetTestMenuEntry( *Menu, FName( TEXT( "OverlayOptions" ) ) ) != nullptr );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportToolbarSettingsWithContextTest, "Odyssey.Epos.SequenceEditor.ViewportToolbar.DisplaySettingsAreAddedToAMenuWithStoryboardViewportContext", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportToolbarSettingsWithContextTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The context names no viewport: the entry is a sub-menu, which only looks for its viewport when it is opened
    UToolMenu* Menu = CreateViewportWidgetTestMenu( NewObject<UStoryboardLevelViewportToolbarContext>( GetTransientPackage() ) );

    CallAddStoryboardSettingsEntry( Menu );

    TestTrue( TEXT( "A menu with storyboard viewport context has the entry 'StoryboardViewportDisplaySettings' after the viewport display settings are added" ), FindViewportWidgetTestMenuEntry( *Menu, FName( TEXT( "StoryboardViewportDisplaySettings" ) ) ) != nullptr );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportToolbarPanZoomRotateWithoutViewportTest, "Odyssey.Epos.SequenceEditor.ViewportToolbar.RotationAndZoomAreNotAddedOnceTheStoryboardViewportIsDestroyed", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportToolbarPanZoomRotateWithoutViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The rotation and zoom entries are widgets built by the viewport itself: a context whose viewport is gone gives nothing to build them
    UToolMenu* Menu = CreateViewportWidgetTestMenu( NewObject<UStoryboardLevelViewportToolbarContext>( GetTransientPackage() ) );

    CallAddPanZoomRotateEntry( Menu );

    TestEqual( TEXT( "The number of sections of a menu whose storyboard viewport is destroyed, after the rotation and zoom entries are added" ), Menu->Sections.Num(), 0 );

    return true;
}

//---
// List of the live storyboard viewports, kept by SStoryboardLevelViewport.cpp to find the storyboard viewport wrapping a level viewport.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorLiveViewportsDestroyedViewportIsForgottenTest, "Odyssey.Epos.SequenceEditor.LiveViewports.DestroyedViewportIsForgottenAtTheNextSearch", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorLiveViewportsDestroyedViewportIsForgottenTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    TArray<TWeakPtr<SStoryboardLevelViewport>>& WeakLiveViewports = GetWeakLiveViewports();

    // The size of the list is read on purpose: forgetting a destroyed viewport has no other result a test can read,
    // a list which keeps one only shows by a crash at the next search with a level viewport.
    // A first search forgets the viewports destroyed before the test: the count then only holds the viewports alive
    CallFindLiveViewport( TSharedPtr<SLevelViewport>() );
    const int32 PreviousCount = WeakLiveViewports.Num();

    // A weak pointer which points to nothing is what the list keeps of a destroyed viewport
    WeakLiveViewports.Add( TWeakPtr<SStoryboardLevelViewport>() );

    CallFindLiveViewport( TSharedPtr<SLevelViewport>() );

    const int32 Count = WeakLiveViewports.Num();

    // The list is the one of the editor: the entry of the test is removed whatever the result is
    WeakLiveViewports.RemoveAll( []( const TWeakPtr<SStoryboardLevelViewport>& WeakViewport )
                                 {
                                     return !WeakViewport.IsValid();
                                 } );

    TestEqual( TEXT( "The number of live storyboard viewports after a search, compared with the number before a destroyed viewport was listed" ), Count, PreviousCount );

    return true;
}

//---
// Color block of the camera bounds in the display settings of the viewport. Only the buttons which open nothing: the left one opens the color picker.

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsRightClickOnTheColorTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.RightClickOnTheCameraBoundsColorIsNotHandled", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsRightClickOnTheColorTest::RunTest( const FString& Parameters )
{
    const FVector2D ScreenPosition( 10., 10. );
    TSet<FKey> PressedButtons;
    PressedButtons.Add( EKeys::RightMouseButton );
    const FPointerEvent RightClick( 0, ScreenPosition, ScreenPosition, PressedButtons, EKeys::RightMouseButton, 0.f, FModifierKeysState() );

    // The color block is inside a menu: a click it takes would never reach the menu
    const FReply Reply = SStoryboardViewportSettings::FTest::OnCameraBoundsColorBlockMouseButtonDown( FGeometry(), RightClick, TSharedPtr<SBox>() );

    TestFalse( TEXT( "A right click on the color block of the camera bounds is reported as handled" ), Reply.IsEventHandled() );

    return true;
}

//---
// Menu of the display settings of the viewport (SStoryboardViewportSettings::GetMenuContent(), the content of the sub menu 'Viewport Display Settings'
// of the tool bar of the storyboard viewport). The menu is only built and read, without any window: an entry clicked, or a color picked, saves the settings of the user.
// The settings are the ones of FTestSequenceEditorSettings: everything is displayed but the notes.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Return the labels of the checked entries of the menu of the display
 * settings of the viewport, from its top, joined with " | ".
 *
 * The labels are in the language of the code (the source of a
 * LOCTEXT), whatever the language of the editor.
 */
static FString
GetViewportSettingsCheckedEntries( const TSharedRef<SWidget>& Menu )
{
    TArray<FString> Labels;
    FindWidget( Menu, [&Labels]( const TSharedRef<SWidget>& Widget )
    {
        if( Widget->GetType() == FName( TEXT( "SMenuEntryBlock" ) ) )
        {
            const TSharedPtr<SWidget> CheckBox = FindWidgetOfType( Widget, FName( TEXT( "SCheckBox" ) ) );
            const TSharedPtr<SWidget> Label = FindWidgetOfType( Widget, FName( TEXT( "STextBlock" ) ) );
            if( CheckBox.IsValid() && Label.IsValid() && StaticCastSharedPtr<SCheckBox>( CheckBox )->IsChecked() )
            {
                Labels.Add( StaticCastSharedPtr<STextBlock>( Label )->GetText().BuildSourceString() );
            }
        }

        // Every entry is visited
        return false;
    } );

    return FString::Join( Labels, TEXT( " | " ) );
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheSequenceInfosTurnedOffTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsUncheckedTheSequenceInfosTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheSequenceInfosTurnedOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->ViewportSettings.DisplaySequenceInfos = false;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while only the sequence infos are not displayed" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Actor Controls | Playback Track | Playback Controls | Camera Bounds | Camera Piloting" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheActorControlsTurnedOffTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsUncheckedTheActorControlsTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheActorControlsTurnedOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->ViewportSettings.DisplayActorControls = false;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while only the actor controls are not displayed" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Sequence Infos | Playback Track | Playback Controls | Camera Bounds | Camera Piloting" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsUncheckedThePlaybackTrackTurnedOffTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsUncheckedThePlaybackTrackTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsUncheckedThePlaybackTrackTurnedOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->ViewportSettings.DisplayPlaybackTrack = false;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while only the playback track is not displayed" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Sequence Infos | Actor Controls | Playback Controls | Camera Bounds | Camera Piloting" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsUncheckedThePlaybackControlsTurnedOffTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsUncheckedThePlaybackControlsTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsUncheckedThePlaybackControlsTurnedOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->ViewportSettings.DisplayPlaybackControls = false;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while only the playback controls are not displayed" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Sequence Infos | Actor Controls | Playback Track | Camera Bounds | Camera Piloting" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsCheckedTheNotesInViewportTurnedOnTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsCheckedTheNotesInViewportTurnedOn", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsCheckedTheNotesInViewportTurnedOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->NoteSettings.DisplayNoteInViewport = true;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while the notes are displayed in the viewport and not as overlay" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Sequence Infos | Actor Controls | Playback Track | Playback Controls | Notes in Viewport | Camera Bounds | Camera Piloting" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsCheckedTheNotesAsOverlayTurnedOnTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsCheckedTheNotesAsOverlayTurnedOn", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsCheckedTheNotesAsOverlayTurnedOnTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->NoteSettings.DisplayNoteAsOverlay = true;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while the notes are displayed as overlay and not in the viewport" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Sequence Infos | Actor Controls | Playback Track | Playback Controls | Notes as Overlay | Camera Bounds | Camera Piloting" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheCameraBoundsTurnedOffTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsUncheckedTheCameraBoundsTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheCameraBoundsTurnedOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->ViewportSettings.bDisplayCameraBounds = false;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while only the camera bounds are not displayed" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Sequence Infos | Actor Controls | Playback Track | Playback Controls | Camera Piloting" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheCameraPilotingTurnedOffTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuShowsUncheckedTheCameraPilotingTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuShowsUncheckedTheCameraPilotingTurnedOffTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    SequenceEditorSettings.Settings->ViewportSettings.bDisplayPilotingCameraHUD = false;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    TestEqual( TEXT( "The checked entries of the menu of the display settings, from its top, while only the piloting indication is not displayed" ), GetViewportSettingsCheckedEntries( Menu ), FString( TEXT( "Sequence Infos | Actor Controls | Playback Track | Playback Controls | Camera Bounds" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsCheckMarkFollowsASettingChangedTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.CheckMarkFollowsASettingChangedAfterTheMenuIsBuilt", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsCheckMarkFollowsASettingChangedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    const TSharedPtr<SCheckBox> PlaybackTrackCheckBox = FindMenuEntryCheckBox( Menu, TEXT( "Playback Track" ) );
    if( !TestTrue( TEXT( "The menu of the display settings has the entry 'Playback Track' with a check box" ), PlaybackTrackCheckBox.IsValid() ) )
        return false;
    if( !TestTrue( TEXT( "The entry 'Playback Track' of the menu is checked while the playback track is displayed" ), PlaybackTrackCheckBox->IsChecked() ) )
        return false;

    // The setting changes behind the built menu, like the settings of the project do while the menu is opened
    SequenceEditorSettings.Settings->ViewportSettings.DisplayPlaybackTrack = false;

    TestFalse( TEXT( "The entry 'Playback Track' of the menu is checked once the playback track is not displayed anymore" ), PlaybackTrackCheckBox->IsChecked() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuHoldsTheColorBlockTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuHoldsTheColorBlockOfTheShadeOfTheCameraBounds", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuHoldsTheColorBlockTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    // The box is only looked at: a color picked in its color picker would save the settings of the user
    const TSharedPtr<SWidget> ColorBox = FindWidgetById( Menu, SStoryboardViewportSettings::FSlateDriverId::CameraBoundsColorBox );
    if( !TestTrue( TEXT( "The menu of the display settings has the box of the shade of the camera bounds" ), ColorBox.IsValid() ) )
        return false;

    TestTrue( TEXT( "The box of the shade of the camera bounds holds a color block" ), FindWidgetOfType( ColorBox.ToSharedRef(), FName( TEXT( "SColorBlock" ) ) ).IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportSettingsMenuListsTheEntriesTest, "Odyssey.Epos.SequenceEditor.ViewportSettings.MenuListsTheDisplayEntriesThenTheCameraEntries", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportSettingsMenuListsTheEntriesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;

    const TSharedRef<SWidget> Menu = SStoryboardViewportSettings::GetMenuContent();

    // The second 'Camera Bounds' is the label of the line of the color of the shade
    TestEqual( TEXT( "The texts shown by the menu of the display settings, from its top" ), FString::Join( GetShownTexts( Menu ), TEXT( " | " ) ), FString( TEXT( "Display | Sequence Infos | Actor Controls | Playback Track | Playback Controls | Notes in Viewport | Notes as Overlay | Camera | Camera Bounds | Camera Bounds | Camera Piloting" ) ) );

    return true;
}

//---
// Storyboard viewport shown by the level editor while the real editor of the Epos sequences is opened on a board (FTestViewportWidgetOpenedEditor).
// The times of the viewport are ticks of the focused sequence: 1000 ticks per displayed frame in the test sequences.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** The error of a test whose editor or storyboard viewport is missing. */
static const TCHAR* const ViewportWidgetTestNotBuiltError = TEXT( "The editor of the Epos sequences is not opened on the test board, or the level editor shows no storyboard viewport: the test cannot run" );

/**
 * Give the visibility of the widget of a storyboard viewport with an id, read like the attribute pass of Slate does before a widget is laid out.
 *
 * Without this pass, the widget would still give the visibility read when it was laid out last: the setting it follows is only read by this pass.
 *
 * @param Id             The id of the widget: SStoryboardLevelViewport::FSlateDriverId::<Role>.
 * @param OutVisibility  The visibility of the widget itself, whatever the one of the widgets holding it.
 * @return               False if the viewport has no widget with this id.
 */
static bool
GetViewportWidgetTestVisibility( const TSharedRef<SStoryboardLevelViewport>& Viewport, FName Id, EVisibility& OutVisibility )
{
    const TSharedPtr<SWidget> Widget = FindWidgetById( Viewport, Id );
    if( !Widget.IsValid() )
    {
        return false;
    }

    FSlateAttributeMetaData::UpdateAllAttributes( *Widget, FSlateAttributeMetaData::EInvalidationPermission::DenyInvalidation );
    OutVisibility = Widget->GetVisibility();

    return true;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetSequencerOfTheOpenedEditorTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.OpenedEditorGivesItsSequencerToTheStoryboardViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetSequencerOfTheOpenedEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const ISequencer* ViewportSequencer = SStoryboardLevelViewport::FTest::GetSequencer( *OpenedEditor.Viewport );

    TestTrue( TEXT( "The Sequencer of the storyboard viewport is the one of the editor opened last" ), ViewportSequencer == OpenedEditor.Editor.GetSequencer().Get() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetControlsWithAnOpenedEditorTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.ControlsAreVisibleWhileAnEditorIsOpened", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetControlsWithAnOpenedEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const EVisibility ControlsVisibility = SStoryboardLevelViewport::FTest::GetControlsVisibility( *OpenedEditor.Viewport );

    TestTrue( TEXT( "The controls under the storyboard viewport are visible while an editor of the Epos sequences is opened" ), ControlsVisibility == EVisibility::Visible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetSceneWithAnOpenedEditorTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.SceneIsShownWhileAnEditorIsOpened", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetSceneWithAnOpenedEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    // The storyboard viewport switches between its scene (index 0) and the message asking to open a board or a shot (index 1)
    const int32 VisibleWidgetIndex = SStoryboardLevelViewport::FTest::GetVisibleWidgetIndex( *OpenedEditor.Viewport );

    TestEqual( TEXT( "The index of the widget shown by the storyboard viewport while an editor of the Epos sequences is opened" ), VisibleWidgetIndex, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetMinTimeTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.MinTimeIsTheStartOfTheWorkingRangeInTicks", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetMinTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    OpenedEditor.SetWorkingRange();

    const TOptional<double> MinTime = SStoryboardLevelViewport::FTest::GetMinTime( *OpenedEditor.Viewport );

    if( !MinTime.IsSet() )
    {
        AddError( TEXT( "The storyboard viewport of an opened editor gives no minimum to its time spin box" ) );
        return true;
    }

    TestEqual( TEXT( "The minimum of the time spin box, for a working range starting at 0.5 s in a board of 24000 ticks per second" ), MinTime.GetValue(), 12000. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetMaxTimeTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.MaxTimeIsTheEndOfTheWorkingRangeInTicks", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetMaxTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    OpenedEditor.SetWorkingRange();

    const TOptional<double> MaxTime = SStoryboardLevelViewport::FTest::GetMaxTime( *OpenedEditor.Viewport );

    if( !MaxTime.IsSet() )
    {
        AddError( TEXT( "The storyboard viewport of an opened editor gives no maximum to its time spin box" ) );
        return true;
    }

    TestEqual( TEXT( "The maximum of the time spin box, for a working range ending at 1.5 s in a board of 24000 ticks per second" ), MaxTime.GetValue(), 36000. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetSetTimeAboveTheWorkingRangeTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.SetTimeAboveTheWorkingRangeGoesToItsEnd", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetSetTimeAboveTheWorkingRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    OpenedEditor.SetWorkingRange();

    // The spin box has no limit of its own: the viewport limits the time it is given
    SStoryboardLevelViewport::FTest::SetTime( *OpenedEditor.Viewport, 100000. );

    TestEqual( TEXT( "The tick of the Sequencer after the time 100000 is set, the working range ending at the tick 36000" ), OpenedEditor.GetSequencerTick(), 36000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetSetTimeBelowTheWorkingRangeTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.SetTimeBelowTheWorkingRangeGoesToItsStart", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetSetTimeBelowTheWorkingRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    OpenedEditor.SetWorkingRange();
    // Away from the expected tick: the test must not pass with a time which does not move
    OpenedEditor.Editor.GoToFrame( 24 );

    SStoryboardLevelViewport::FTest::SetTime( *OpenedEditor.Viewport, 1000. );

    TestEqual( TEXT( "The tick of the Sequencer after the time 1000 is set, the working range starting at the tick 12000" ), OpenedEditor.GetSequencerTick(), 12000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetSetTimeInsideTheWorkingRangeTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.SetTimeInsideTheWorkingRangeGoesToThatTime", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetSetTimeInsideTheWorkingRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    OpenedEditor.SetWorkingRange();

    // The tick of the displayed frame 30
    SStoryboardLevelViewport::FTest::SetTime( *OpenedEditor.Viewport, 30000. );

    TestEqual( TEXT( "The tick of the Sequencer after the time 30000 is set, the working range being the ticks 12000 to 36000" ), OpenedEditor.GetSequencerTick(), 30000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetTimeOfTheSequencerTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.TimeIsTheTimeOfTheSequencerInTicks", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetTimeOfTheSequencerTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    OpenedEditor.Editor.GoToFrame( 12 );

    const double Time = SStoryboardLevelViewport::FTest::GetTime( *OpenedEditor.Viewport );

    TestEqual( TEXT( "The time of the time spin box while the Sequencer is at the displayed frame 12 of a board of 1000 ticks per frame" ), Time, 12000. );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetOnlySelectedCameraTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.TickKeepsTheOnlySelectedCameraForTheFocalLength", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetOnlySelectedCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera is not spawned in the world of the editor: the test cannot run" ) );
        return true;
    }

    // The selection of the editor is given back by the fixture of the editor
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );
    GEditor->SelectActor( Camera, /* bInSelected */ true, /* bNotify */ false, /* bSelectEvenIfHidden */ true );

    OpenedEditor.Viewport->Tick( FGeometry(), 0., 0.f );

    TestTrue( TEXT( "The camera of the focal length slider is the only camera selected, after a tick of the storyboard viewport" ), SStoryboardLevelViewport::FTest::GetCameraToFocalLength( *OpenedEditor.Viewport ).Get() == Camera );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetTwoSelectedCamerasTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.TickKeepsNoCameraForTheFocalLengthWhenTwoAreSelected", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetTwoSelectedCamerasTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    FTestEditorActors Actors;
    ACineCameraActor* FirstCamera = SpawnTestCineCamera( Actors );
    ACineCameraActor* SecondCamera = SpawnTestCineCamera( Actors );
    if( !FirstCamera || !SecondCamera )
    {
        AddError( TEXT( "The two cameras are not spawned in the world of the editor: the test cannot run" ) );
        return true;
    }

    // First a tick with one camera selected: the slider then has a camera, which the second tick must forget
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );
    GEditor->SelectActor( FirstCamera, /* bInSelected */ true, /* bNotify */ false, /* bSelectEvenIfHidden */ true );
    OpenedEditor.Viewport->Tick( FGeometry(), 0., 0.f );
    if( SStoryboardLevelViewport::FTest::GetCameraToFocalLength( *OpenedEditor.Viewport ).Get() != FirstCamera )
    {
        AddError( TEXT( "The focal length slider has no camera after a tick with one camera selected: the test cannot run" ) );
        return true;
    }

    GEditor->SelectActor( SecondCamera,/* bInSelected */ true, /* bNotify */ false, /* bSelectEvenIfHidden */ true );

    OpenedEditor.Viewport->Tick( FGeometry(), 0., 0.f );

    TestFalse( TEXT( "The focal length slider has a camera while two cameras are selected, after a tick of the storyboard viewport" ), SStoryboardLevelViewport::FTest::GetCameraToFocalLength( *OpenedEditor.Viewport ).IsValid() );

    return true;
}

//---

// Widgets under the scene of the storyboard viewport which follow the display settings of the viewport (menu 'Viewport Display Settings' of its tool bar).
// The settings are the ones of FTestSequenceEditorSettings: everything is displayed but the notes. The widgets are found by their ids, and their visibility
// is read without any layout (GetViewportWidgetTestVisibility()).

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetSequenceInfosCollapsedTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.SequenceInfosAreCollapsedOnceTheirSettingIsTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetSequenceInfosCollapsedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedRef<SStoryboardLevelViewport> Viewport = OpenedEditor.Viewport.ToSharedRef();
    EVisibility Visibility = EVisibility::Collapsed;
    if( !GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::SequenceInfos, Visibility ) || Visibility != EVisibility::Visible )
    {
        AddError( TEXT( "The sequence infos of the storyboard viewport are not visible while their setting is on: the test cannot run" ) );
        return true;
    }

    // In memory only, like the entry of the menu of the display settings does before it saves
    SequenceEditorSettings.Settings->ViewportSettings.DisplaySequenceInfos = false;

    GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::SequenceInfos, Visibility );

    TestTrue( TEXT( "The sequence infos of the storyboard viewport are collapsed once their setting is turned off" ), Visibility == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetActorControlsCollapsedTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.ActorControlsAreCollapsedOnceTheirSettingIsTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetActorControlsCollapsedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedRef<SStoryboardLevelViewport> Viewport = OpenedEditor.Viewport.ToSharedRef();
    EVisibility Visibility = EVisibility::Collapsed;
    if( !GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::ActorControls, Visibility ) || Visibility != EVisibility::Visible )
    {
        AddError( TEXT( "The actor controls of the storyboard viewport are not visible while their setting is on: the test cannot run" ) );
        return true;
    }

    // In memory only, like the entry of the menu of the display settings does before it saves
    SequenceEditorSettings.Settings->ViewportSettings.DisplayActorControls = false;

    GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::ActorControls, Visibility );

    TestTrue( TEXT( "The actor controls of the storyboard viewport are collapsed once their setting is turned off" ), Visibility == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetPlaybackTrackCollapsedTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.PlaybackTrackIsCollapsedOnceItsSettingIsTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetPlaybackTrackCollapsedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedRef<SStoryboardLevelViewport> Viewport = OpenedEditor.Viewport.ToSharedRef();
    EVisibility Visibility = EVisibility::Collapsed;
    if( !GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::TransportRange, Visibility ) || Visibility != EVisibility::Visible )
    {
        AddError( TEXT( "The playback track of the storyboard viewport is not visible while its setting is on: the test cannot run" ) );
        return true;
    }

    // In memory only, like the entry of the menu of the display settings does before it saves
    SequenceEditorSettings.Settings->ViewportSettings.DisplayPlaybackTrack = false;

    GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::TransportRange, Visibility );

    TestTrue( TEXT( "The playback track of the storyboard viewport is collapsed once its setting is turned off" ), Visibility == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetPlaybackControlsCollapsedTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.PlaybackControlsAreCollapsedOnceTheirSettingIsTurnedOff", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetPlaybackControlsCollapsedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedRef<SStoryboardLevelViewport> Viewport = OpenedEditor.Viewport.ToSharedRef();
    EVisibility Visibility = EVisibility::Collapsed;
    if( !GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::PlaybackControls, Visibility ) || Visibility != EVisibility::Visible )
    {
        AddError( TEXT( "The playback controls of the storyboard viewport are not visible while their setting is on: the test cannot run" ) );
        return true;
    }

    // In memory only, like the entry of the menu of the display settings does before it saves
    SequenceEditorSettings.Settings->ViewportSettings.DisplayPlaybackControls = false;

    GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::PlaybackControls, Visibility );

    TestTrue( TEXT( "The playback controls of the storyboard viewport are collapsed once their setting is turned off" ), Visibility == EVisibility::Collapsed );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetNotesPaneVisibleTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.NotesPaneIsVisibleOnceItsSettingIsTurnedOn", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetNotesPaneVisibleTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequenceEditorSettings SequenceEditorSettings;
    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedRef<SStoryboardLevelViewport> Viewport = OpenedEditor.Viewport.ToSharedRef();
    EVisibility Visibility = EVisibility::Visible;
    if( !GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::NotesInViewport, Visibility ) || Visibility != EVisibility::Collapsed )
    {
        AddError( TEXT( "The pane of the notes of the storyboard viewport is not collapsed while its setting is off: the test cannot run" ) );
        return true;
    }

    // In memory only, like the entry of the menu of the display settings does before it saves
    SequenceEditorSettings.Settings->NoteSettings.DisplayNoteInViewport = true;

    GetViewportWidgetTestVisibility( Viewport, SStoryboardLevelViewport::FSlateDriverId::NotesInViewport, Visibility );

    TestTrue( TEXT( "The pane of the notes of the storyboard viewport is visible once its setting is turned on, while an editor of the Epos sequences is opened" ), Visibility == EVisibility::Visible );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetTimeBoxInsideThePlaybackControlsTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.TimeBoxIsInsideThePlaybackControls", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetTimeBoxInsideThePlaybackControlsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedPtr<SWidget> PlaybackControls = FindWidgetById( OpenedEditor.Viewport.ToSharedRef(), SStoryboardLevelViewport::FSlateDriverId::PlaybackControls );
    if( !PlaybackControls.IsValid() )
    {
        AddError( TEXT( "The storyboard viewport has no playback controls: the test cannot run" ) );
        return true;
    }

    // The viewport gives its time box to the time range of the Sequencer, which it puts in its playback controls: the time box is hidden with them
    const TSharedPtr<SWidget> TimeBox = FindWidgetById( PlaybackControls.ToSharedRef(), SStoryboardLevelViewport::FSlateDriverId::TimeBox );

    TestTrue( TEXT( "The time box of the storyboard viewport is inside its playback controls while an editor of the Epos sequences is opened" ), TimeBox.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetSetTimeOfAFocusedShotTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.SetTimeWhileAShotOfTheBoardIsFocusedIsLocalToTheShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetSetTimeOfAFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UShotSequence* FirstShot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::Transient, 24 );
    // The board keeps its sections one after the other from the frame 0: a first shot takes the frames 0 to 23
    FTestSequences::AddSection( Board, FirstShot, 0, 24 );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 24, 24 );
    if( !ShotSection || ShotSection->GetInclusiveStartFrame() != FrameToTick( 24 ) )
    {
        AddError( TEXT( "The section of the second shot does not start at the frame 24 of the board: the test cannot run" ) );
        return true;
    }

    FTestSequenceEditorToolkit Editor( Board );
    // Only held while the editor is opened: declared after it
    const TArray<TSharedRef<SStoryboardLevelViewport>> OpenViewports = SStoryboardLevelViewport::GetOpenViewports();
    if( !Editor.IsOpened() || OpenViewports.IsEmpty() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    Editor.GetSequencer()->FocusSequenceInstance( *ShotSection );
    if( Editor.GetSequencer()->GetFocusedMovieSceneSequence() != Shot )
    {
        AddError( TEXT( "The shot of the board is not the focused sequence of the Sequencer: the test cannot run" ) );
        return true;
    }

    // The tick of the displayed frame 5 of the shot
    SStoryboardLevelViewport::FTest::SetTime( *OpenViewports[0], 5000. );

    // The shot starts at the frame 24 of the board: its frame 5 is the frame 29 of the board, 1000 ticks per displayed frame
    TestEqual( TEXT( "The time of the Sequencer, in ticks of the board, after the time 5000 is set while the shot starting at the frame 24 of the board is focused" ), Editor.GetSequencer()->GetGlobalTime().Time.FrameNumber.Value, 29000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetLockCameraViewCheckedTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.LockCameraViewCheckedLocksTheViewportsToTheCameraCuts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetLockCameraViewCheckedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedPtr<ISequencer> Sequencer = OpenedEditor.Editor.GetSequencer();
    Sequencer->SetPerspectiveViewportCameraCutEnabled( false );

    OpenedEditor.Viewport->OnLockCameraViewClicked( ECheckBoxState::Checked );

    TestTrue( TEXT( "The Sequencer, which did not lock the viewports to the camera cuts, locks them once the lock button of the storyboard viewport is checked" ), Sequencer->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetLockCameraViewUncheckedTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.LockCameraViewUncheckedUnlocksTheViewportsFromTheCameraCuts", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetLockCameraViewUncheckedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    const TSharedPtr<ISequencer> Sequencer = OpenedEditor.Editor.GetSequencer();
    Sequencer->SetPerspectiveViewportCameraCutEnabled( true );

    OpenedEditor.Viewport->OnLockCameraViewClicked( ECheckBoxState::Unchecked );

    TestFalse( TEXT( "The Sequencer, which locked the viewports to the camera cuts, locks them once the lock button of the storyboard viewport is unchecked" ), Sequencer->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportWidgetFocalLengthCommittedTest, "Odyssey.Epos.SequenceEditor.ViewportWidget.FocalLengthCommittedSetsTheFocalLengthOfTheOnlySelectedCamera", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportWidgetFocalLengthCommittedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    // The test lens: focal length 18 mm, inside a lens from 4 to 1000 mm
    FTestEditorActors Actors;
    ACineCameraActor* Camera = SpawnTestCineCamera( Actors );
    if( !Camera )
    {
        AddError( TEXT( "The camera is not spawned in the world of the editor: the test cannot run" ) );
        return true;
    }

    // The selection of the editor is given back by the fixture of the editor
    GEditor->SelectNone( /* bNoteSelectionChange */ false, /* bDeselectBSPSurfs */ true );
    GEditor->SelectActor( Camera, /* bInSelected */ true, /* bNotify */ false, /* bSelectEvenIfHidden */ true );
    // The tick keeps the only selected camera as the one of the focal length box
    OpenedEditor.Viewport->Tick( FGeometry(), 0., 0.f );
    if( SStoryboardLevelViewport::FTest::GetCameraToFocalLength( *OpenedEditor.Viewport ).Get() != Camera )
    {
        AddError( TEXT( "The focal length box has not the selected camera after a tick of the storyboard viewport: the test cannot run" ) );
        return true;
    }

    // What the focal length box does when a typed value is validated
    OpenedEditor.Viewport->SetCameraFocalLengthCommitted( 50.f, ETextCommit::OnEnter );

    TestEqual( TEXT( "The focal length of the only selected camera, which was 18 mm, after the focal length 50 is committed" ), Camera->GetCineCameraComponent()->CurrentFocalLength, 50.f );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorViewportToolbarPanZoomRotateOfALiveViewportTest, "Odyssey.Epos.SequenceEditor.ViewportToolbar.RotationAndZoomAreAddedToAMenuOfALiveStoryboardViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorViewportToolbarPanZoomRotateOfALiveViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    UStoryboardLevelViewportToolbarContext* ToolbarContext = NewObject<UStoryboardLevelViewportToolbarContext>( GetTransientPackage() );
    ToolbarContext->StoryboardLevelViewport = OpenedEditor.Viewport;
    UToolMenu* Menu = CreateViewportWidgetTestMenu( ToolbarContext );

    CallAddPanZoomRotateEntry( Menu );

    const bool bHasRotationEntry = FindViewportWidgetTestMenuEntry( *Menu, FName( TEXT( "StoryboardViewportRotate" ) ) ) != nullptr;
    const bool bHasZoomEntry = FindViewportWidgetTestMenuEntry( *Menu, FName( TEXT( "StoryboardViewportZoom" ) ) ) != nullptr;

    // The entries hold widgets of the viewport: they are released before the editor is closed
    Menu->Sections.Empty();

    TestTrue( TEXT( "A menu of a live storyboard viewport has the entry 'StoryboardViewportRotate' after the rotation and zoom entries are added" ), bHasRotationEntry );
    TestTrue( TEXT( "A menu of a live storyboard viewport has the entry 'StoryboardViewportZoom' after the rotation and zoom entries are added" ), bHasZoomEntry );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorLiveViewportsLevelViewportOfAnotherTypeTest, "Odyssey.Epos.SequenceEditor.LiveViewports.LevelViewportOfTheDefaultTypeHasNoStoryboardViewport", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorLiveViewportsLevelViewportOfAnotherTypeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The storyboard viewport of the opened editor is alive in the list which is searched: a search which finds it for any level viewport fails the test
    FTestViewportWidgetOpenedEditor OpenedEditor;
    if( !OpenedEditor.IsBuilt() )
    {
        AddError( ViewportWidgetTestNotBuiltError );
        return true;
    }

    // The editor switches one level viewport only: the others the level editor shows keep their type
    const TSharedPtr<SLevelViewport> LevelViewport = FindViewportWidgetTestLevelViewportOfType( FName( TEXT( "Default" ) ) );
    if( !LevelViewport.IsValid() )
    {
        AddWarning( TEXT( "SKIPPED: the level editor shows no level viewport of the default type next to the storyboard one (the layout of the host project has a single viewport, or only storyboard ones)" ) );
        return true;
    }

    const TSharedPtr<SStoryboardLevelViewport> StoryboardViewport = CallFindLiveViewport( LevelViewport );

    TestFalse( TEXT( "A storyboard viewport is found for a level viewport of the default type, while another level viewport is a storyboard one" ), StoryboardViewport.IsValid() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
