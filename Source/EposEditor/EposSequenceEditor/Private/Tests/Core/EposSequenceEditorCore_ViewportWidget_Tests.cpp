// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplication.h"
#include "ILevelEditor.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "LevelEditor.h"
#include "LevelEditorViewport.h"
#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "SLevelViewport.h"
#include "Templates/SharedPointer.h"
#include "UObject/NameTypes.h"

#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// The storyboard viewport widget (SStoryboardLevelViewport) builds a real level viewport: it is never created here.
// These tests cover what works without it: the keyboard listener of the widget, the viewport client without widget,
// and the guards of the functions reading and switching the type of a level viewport.
//
// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-119: the pan of the zoom controller of the viewport client while the size of the viewport widget is zero;
// - EPOS-BUG-120: the visible area of a viewport client whose widget size is zero;
// - EPOS-BUG-121 to EPOS-BUG-130: the storyboard viewport widget itself (camera bounds setting, time spin box, distance and focal length sliders,
//   pan / zoom / rotate gestures, actor picking, choice of the Sequencer, notes), which also needs the widget.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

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

#endif // WITH_DEV_AUTOMATION_TESTS
