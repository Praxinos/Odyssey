// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Containers/Map.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/MetaData/DriverIdMetaData.h"
#include "GameFramework/Actor.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "HAL/PlatformTime.h"
#include "ISequencer.h"
#include "Input/DragAndDrop.h"
#include "Input/Events.h"
#include "Input/HittestGrid.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "MVVM/Extensions/IOutlinerExtension.h"
#include "MVVM/ViewModelPtr.h"
#include "MVVM/ViewModels/ObjectBindingModel.h"
#include "MVVM/ViewModels/SequencerEditorViewModel.h"
#include "MVVM/ViewModels/TrackModel.h"
#include "MVVM/Views/SOutlinerView.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Styling/SlateTypes.h"
#include "Templates/UniquePtr.h"
#include "Types/ISlateMetaData.h"
#include "ViewRangeInterpolation.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/ITableRow.h"

#include "EposMovieSceneSequence.h"
#include "StoryboardViewport/SStoryboardLevelViewport.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/EposSequenceEditorTestUtils.h"
#include "Tests/EposSequenceEditorUndoTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Return true if the interface can be driven: the widgets are only
 * drawn, and so only found under the mouse, by an editor which
 * renders (run with -RenderOffScreen, not with -nullrhi).
 */
inline bool
CanDriveInterface()
{
    return FApp::CanEverRender() && FSlateApplication::IsInitialized();
}

/** Return the message of a driven test which does nothing, because the interface cannot be driven (see CanDriveInterface()). */
inline const TCHAR*
GetCannotDriveInterfaceMessage()
{
    return TEXT( "SKIPPED: the interface is only driven in an editor which renders (-RenderOffScreen)" );
}

/**
 * Tell that a driven test is skipped, if the interface cannot be driven (see CanDriveInterface()).
 *
 * The skip is a warning of the test, starting with SKIPPED: a run without rendering (-nullrhi) must not read as a run of the driven tests.
 *
 * @param Test  Test to skip.
 * @return      True if the test is skipped: it must return true without doing anything.
 */
inline bool
SkipIfCannotDriveInterface( FAutomationTestBase& Test )
{
    if( CanDriveInterface() )
        return false;

    Test.AddWarning( GetCannotDriveInterfaceMessage() );

    return true;
}

/** Time given to the editor to draw its widgets, in seconds: a widget is only found under the mouse once it is drawn. */
inline constexpr float DrawDelay = 1.f;

/** Time given to the editor after a gesture whose effect comes on a next tick, in seconds: an opened menu, an edition in place which starts. */
inline constexpr float GestureDelay = 0.3f;

/** Time given to the editor between two moves of a drag, in seconds (see AddDragSteps()). */
inline constexpr float DragMoveDelay = 0.1f;

/** Longest time given to the editor to draw its widgets, in seconds: a step waiting for it ends as soon as they are drawn (see AddDrawWaitStep()). */
inline constexpr float DrawTimeout = 10.f;

/** Longest time given to the editor to show the effect of a gesture, in seconds: a step waiting for it ends as soon as it is shown (see AddGestureWaitStep()). */
inline constexpr float GestureTimeout = 5.f;

/** Delay of a latent step which runs as soon as the step before it ends: a step waiting for a condition (see AddDrawWaitStep(), AddGestureWaitStep()). */
inline constexpr float NoDelay = 0.f;

/**
 * A window of a fixed size showing a widget of a driven test: the
 * widgets under test are only found under the mouse once they are
 * drawn in a window.
 *
 * The gestures move the cursor, and the window takes the keyboard:
 * both are given back by Close(), which the destructor calls too.
 */
struct FDrivenTestWindow
{
    FDrivenTestWindow() = default;

    ~FDrivenTestWindow()
    {
        Close();
    }

    FDrivenTestWindow( const FDrivenTestWindow& ) = delete;
    FDrivenTestWindow& operator=( const FDrivenTestWindow& ) = delete;

    /** Create the window, not shown yet: for a content which needs its window to be built. Then call Show(). */
    void Create( const FVector2D& ClientSize )
    {
        Window = SNew( SWindow )
            .Title( FText::FromString( TEXT( "Driven tests of the Epos sequence editor" ) ) )
            .AutoCenter( EAutoCenter::None )
            .ScreenPosition( FVector2D( 100., 100. ) )
            .ClientSize( ClientSize )
            .SizingRule( ESizingRule::FixedSize )
            .SupportsMaximize( false )
            .SupportsMinimize( false );
    }

    /** Show the created window with a content. */
    void Show( const TSharedRef<SWidget>& Content )
    {
        CursorPointBeforeShow = FSlateApplication::Get().GetCursorPos();
        FocusedWidgetBeforeShow = FSlateApplication::Get().GetKeyboardFocusedWidget();

        Window->SetContent( Content );
        FSlateApplication::Get().AddWindow( Window.ToSharedRef() );
    }

    /** Create the window and show it with a content. */
    void Open( const TSharedRef<SWidget>& Content, const FVector2D& ClientSize = FVector2D( 1600., 900. ) )
    {
        Create( ClientSize );
        Show( Content );
    }

    /**
     * Close the menus and the window.
     *
     * The cursor goes back where it was before the window was shown,
     * and the keyboard to the widget which had it, if it still exists.
     */
    void Close()
    {
        if( FSlateApplication::IsInitialized() )
        {
            FSlateApplication::Get().DismissAllMenus();
            FSlateApplication::Get().CloseToolTip();
        }

        if( Window.IsValid() )
        {
            // The content is released by the window before what the content shows is closed
            FSlateApplication::Get().ClearKeyboardFocus( EFocusCause::SetDirectly );
            Window->SetContent( SNullWidget::NullWidget );
            Window->RequestDestroyWindow();
            Window.Reset();
        }

        if( CursorPointBeforeShow.IsSet() )
        {
            FSlateApplication::Get().SetCursorPos( CursorPointBeforeShow.GetValue() );
            CursorPointBeforeShow.Reset();

            const TSharedPtr<SWidget> FocusedWidget = FocusedWidgetBeforeShow.Pin();
            if( FocusedWidget.IsValid() )
            {
                FSlateApplication::Get().SetKeyboardFocus( FocusedWidget, EFocusCause::SetDirectly );
            }
            FocusedWidgetBeforeShow.Reset();
        }
    }

    /** The window, null until Create() and once closed. */
    TSharedPtr<SWindow> Window;

    /** Where the cursor was when the window was shown: set from Show() to Close(), which puts the cursor back there. */
    TOptional<FVector2D> CursorPointBeforeShow;

    /** The widget which had the keyboard when the window was shown, if any: Close() gives the keyboard back to it. */
    TWeakPtr<SWidget> FocusedWidgetBeforeShow;
};

/**
 * Keeps a section of the settings file of the user kept in memory by
 * the editor (EditorPerProjectUserSettings.ini), and gives it back on
 * destruction: the keys added since are removed, the changed and the
 * removed ones get their previous values.
 *
 * Some widgets of the engine write this file by themselves once they
 * are drawn, which a test cannot prevent: a details view writes the
 * state of its categories in [DetailCategories], the Sequencer of the
 * Epos sequence editor writes the columns of its outliner in
 * [EposSequencerEditor SequencerSettings]. When the section changed,
 * the fixture gives it back in memory, then makes the editor write
 * the file on disk again: the file of the user ends as it was.
 *
 * How to use it: create it before the widget is created, destroy it
 * once the widget is destroyed.
 */
struct FDrivenTestUserConfigSectionGuard
{
    explicit FDrivenTestUserConfigSectionGuard( const TCHAR* InSectionName )
        : SectionName( InSectionName )
        , PreviousValues( ReadValues() )
    {
    }

    ~FDrivenTestUserConfigSectionGuard()
    {
        const TMap<FString, TArray<FString>> CurrentValues = ReadValues();
        bool bIsSectionRestored = false;

        for( const TPair<FString, TArray<FString>>& Current : CurrentValues )
        {
            const TArray<FString>* Previous = PreviousValues.Find( Current.Key );
            if( Previous && *Previous == Current.Value )
                continue;

            GConfig->RemoveKeyFromSection( *SectionName, FName( *Current.Key ), GEditorPerProjectIni );
            if( Previous )
            {
                AddValues( Current.Key, *Previous );
            }
            bIsSectionRestored = true;
        }

        for( const TPair<FString, TArray<FString>>& Previous : PreviousValues )
        {
            if( !CurrentValues.Contains( Previous.Key ) )
            {
                AddValues( Previous.Key, Previous.Value );
                bIsSectionRestored = true;
            }
        }

        // The widget may have written the file on disk already (a settings object saving itself): the file is written again, as it was
        if( bIsSectionRestored )
        {
            GConfig->Flush( /* bRemoveFromCache */ false, GEditorPerProjectIni );
        }
    }

    FDrivenTestUserConfigSectionGuard( const FDrivenTestUserConfigSectionGuard& ) = delete;
    FDrivenTestUserConfigSectionGuard& operator=( const FDrivenTestUserConfigSectionGuard& ) = delete;

private:
    /** Return the values of each key of the section, in the order of the file: a key written several times has several values. */
    TMap<FString, TArray<FString>> ReadValues() const
    {
        TArray<FString> Lines;
        GConfig->GetSection( *SectionName, Lines, GEditorPerProjectIni );

        TMap<FString, TArray<FString>> Values;
        for( const FString& Line : Lines )
        {
            FString Key;
            FString Value;
            if( Line.Split( TEXT( "=" ), &Key, &Value ) )
            {
                Values.FindOrAdd( Key ).Add( Value );
            }
        }

        return Values;
    }

    void AddValues( const FString& Key, const TArray<FString>& Values ) const
    {
        for( const FString& Value : Values )
        {
            GConfig->AddToSection( *SectionName, FName( *Key ), Value, GEditorPerProjectIni );
        }
    }

    /** The name of the section, without its brackets. */
    FString SectionName;

    /** The values of each key of the section when the fixture was created. */
    TMap<FString, TArray<FString>> PreviousValues;
};

/**
 * A widget starting a real drag and drop of Slate when the mouse is
 * dragged from it, like a row of the outliner of the level or an
 * asset of the content browser does: the dragged operation is created
 * by the test.
 *
 * The drop is then done by the real widgets: the widget under the
 * mouse when the button is released receives the operation.
 */
class SDrivenTestDragSource : public SLeafWidget
{
public:
    DECLARE_DELEGATE_RetVal( TSharedPtr<FDragDropOperation>, FOnCreateOperation );

    SLATE_BEGIN_ARGS( SDrivenTestDragSource )
        {}
        /** Create the dragged operation: called when the drag starts. */
        SLATE_EVENT( FOnCreateOperation, OnCreateOperation )
    SLATE_END_ARGS()

    void Construct( const FArguments& InArgs )
    {
        OnCreateOperation = InArgs._OnCreateOperation;
    }

    virtual FVector2D ComputeDesiredSize( float LayoutScaleMultiplier ) const override
    {
        return FVector2D( 200., 40. );
    }

    virtual int32 OnPaint( const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled ) const override
    {
        return LayerId;
    }

    virtual FReply OnMouseButtonDown( const FGeometry& MyGeometry, const FPointerEvent& MouseEvent ) override
    {
        return FReply::Handled().DetectDrag( SharedThis( this ), EKeys::LeftMouseButton );
    }

    virtual FReply OnDragDetected( const FGeometry& MyGeometry, const FPointerEvent& MouseEvent ) override
    {
        const TSharedPtr<FDragDropOperation> Operation = OnCreateOperation.IsBound() ? OnCreateOperation.Execute() : nullptr;

        return Operation.IsValid() ? FReply::Handled().BeginDragDrop( Operation.ToSharedRef() ) : FReply::Unhandled();
    }

private:
    FOnCreateOperation OnCreateOperation;
};

/**
 * The real widget of a Sequencer opened on a test sequence, shown in
 * a window of its own, shared by the steps of a driven test which
 * lets the editor draw between two steps.
 *
 * The Sequencer is the one of FTestSpawningSequencer (spawn register
 * and playback context of the Epos sequence editor, Board and Shot
 * customizations, settings of its own never saved), and its widget
 * (ISequencer::GetSequencerWidget()) is the content of a window of a
 * fixed size, without the tabs of the Epos sequence editor: its tool
 * bar (with the buttons added by the customizations), its outliner
 * and its track area are the real ones.
 *
 * Above the widget of the Sequencer, the window has a strip holding
 * DragSource, from which a test starts a real drag and drop (see
 * SDrivenTestDragSource and AddDragSteps()): the test sets
 * DraggedOperation, created when the drag starts.
 *
 * How to use it:
 * - create it with MakeShared, and give it to each latent step of the test;
 * - create the sequences of the test with Sequences, add their tracks and their sections, then call Open() on the root sequence;
 * - let the editor draw before finding a widget: wait for the widget of the first gesture with AddDrawWaitStep() (or a first latent step after DrawDelay);
 * - call Close() in the last latent step. The destructor closes too: nothing is left behind by a test whose steps stop early.
 *
 * Like with FTestSpawningSequencer: never another Sequencer on an Epos
 * sequence at the same time (EPOS-BUG-055), and a test must not call
 * the setters of the Sequencer or of its settings, which save the
 * configuration file.
 *
 * The section of the settings file of the user holding the settings
 * of this Sequencer ([EposSequenceEditorSpawningTests
 * SequencerSettings]), which its widget writes once it is drawn, is
 * given back by Close().
 */
struct FDrivenTestSequencer
{
    FDrivenTestSequencer() = default;

    ~FDrivenTestSequencer()
    {
        Close();
    }

    FDrivenTestSequencer( const FDrivenTestSequencer& ) = delete;
    FDrivenTestSequencer& operator=( const FDrivenTestSequencer& ) = delete;

    /**
     * Open a Sequencer on a sequence, and show its widget in a new window.
     *
     * @param RootSequence  The board or the shot the Sequencer plays, created with Sequences.
     * @return              False if the Sequencer has no widget.
     */
    bool Open( UMovieSceneSequence* RootSequence )
    {
        ResetTestTransactions();

        // The Sequencer writes the columns, the filters and the side bar of its widget once drawn, under the name of its settings
        SequencerSettingsGuard = MakeUnique<FDrivenTestUserConfigSectionGuard>( *FString::Printf( TEXT( "%s SequencerSettings" ), FTestSpawningSequencer::GetSettingsName() ) );

        TestSequencer = MakeUnique<FTestSpawningSequencer>( RootSequence );
        if( !TestSequencer->Sequencer.IsValid() )
            return false;

        DragSource = SNew( SDrivenTestDragSource )
            .OnCreateOperation_Lambda( [this]()
            {
                const TSharedPtr<FDragDropOperation> Operation = DraggedOperation ? DraggedOperation() : nullptr;
                DraggedContent = Operation;

                return Operation;
            } );

        TestWindow.Open(
            SNew( SVerticalBox )
            + SVerticalBox::Slot()
            .AutoHeight()
            .HAlign( HAlign_Left )
            [
                DragSource.ToSharedRef()
            ]
            + SVerticalBox::Slot()
            .FillHeight( 1.f )
            [
                TestSequencer->Sequencer->GetSequencerWidget()
            ] );

        return true;
    }

    /**
     * Close the menus, the window and the Sequencer, and forget the
     * transactions of the gestures of the test.
     */
    void Close()
    {
        TestWindow.Close();
        DragSource.Reset();
        DraggedOperation = nullptr;
        DraggedContent.Reset();

        TestSequencer.Reset();
        SequencerSettingsGuard.Reset();

        // The transactions opened by the gestures hold the objects of the test
        ResetTestTransactions();
    }

    /** Return the Sequencer, or null once closed. */
    ISequencer* GetSequencer() const
    {
        return TestSequencer.IsValid() ? TestSequencer->Sequencer.Get() : nullptr;
    }

    /**
     * Show a range of displayed frames of the focused sequence in the
     * track area, at once: a section is only clicked when it is in
     * the shown range.
     */
    void ShowFrames( int32 StartFrame, int32 EndFrame )
    {
        const double StartTime = TestDisplayRate.AsSeconds( FFrameTime( FFrameNumber( StartFrame ) ) );
        const double EndTime = TestDisplayRate.AsSeconds( FFrameTime( FFrameNumber( EndFrame ) ) );
        TestSequencer->Sequencer->SetViewRange( TRange<double>( StartTime, EndTime ), EViewRangeInterpolation::Immediate );
    }

    /** Sequences of the test: destroyed after the Sequencer is closed. */
    FTestSequences Sequences;

    /** Gives back the section of the settings file of the user the drawn Sequencer writes: set from Open() to Close(). Destroyed after the Sequencer. */
    TUniquePtr<FDrivenTestUserConfigSectionGuard> SequencerSettingsGuard;

    /** The Sequencer, null until Open() and once closed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;

    /** The window showing the drag source and the widget of the Sequencer. */
    FDrivenTestWindow TestWindow;

    /** The widget a drag and drop of the test starts from, above the Sequencer: null until Open() and once closed. */
    TSharedPtr<SDrivenTestDragSource> DragSource;

    /** Creates the operation dragged from DragSource (FActorDragDropOp::New(), FAssetDragDropOp::New(), ...): set by the test before the drag. */
    TFunction<TSharedPtr<FDragDropOperation>()> DraggedOperation;

    /** The operation DraggedOperation created when the last drag started from DragSource, while it exists: a test compares it with the operation the editor drags. */
    TWeakPtr<FDragDropOperation> DraggedContent;
};

/**
 * The widget of the creation dialog of a storyboard
 * (SNewStoryboardSettings, the content of the window opened by
 * NewStoryboardDialog::OpenCreationDialog()), shown in a window of
 * the same size which is NOT modal: the steps of the test run while
 * it is opened.
 *
 * The settings the dialog reads have the values of
 * FTestNewStoryboardCreationDialog, and get the values of the user
 * back on destruction.
 *
 * How to use it:
 * - create it with MakeShared, give it to each latent step, call Open();
 * - find the widgets from Dialog->Window: the dialog has no id (its class is in a .cpp), its engine widgets are found by type and content
 *   (a tab is the SCheckBox holding its label: FindCheckBoxWithText());
 * - read the state with the wrappers of Tests/Access/EposSequenceEditorTestAccess_CppOnly.h on GetWidget();
 * - call Close() in the last latent step.
 *
 * Never edit a property of the first details view (name, path, level
 * of the storyboard), nor click on 'Create Storyboard': the dialog
 * then saves the settings of the user, or opens the editor of the new
 * board (list of the recent assets of the user). The state of the
 * categories of the details views, which the engine writes in the
 * settings file of the user once they are drawn, is given back by
 * Close().
 */
struct FDrivenTestNewStoryboardDialog
{
    FDrivenTestNewStoryboardDialog() = default;

    ~FDrivenTestNewStoryboardDialog()
    {
        Close();
    }

    FDrivenTestNewStoryboardDialog( const FDrivenTestNewStoryboardDialog& ) = delete;
    FDrivenTestNewStoryboardDialog& operator=( const FDrivenTestNewStoryboardDialog& ) = delete;

    /** Create the dialog widget with the test settings, and show it in its window. */
    void Open()
    {
        // The details views of the dialog write the state of their categories once drawn
        DetailCategoriesGuard = MakeUnique<FDrivenTestUserConfigSectionGuard>( TEXT( "DetailCategories" ) );

        // The size of the window of the real dialog
        TestWindow.Create( FVector2D( 800., 900. ) );
        Dialog = MakeUnique<FTestNewStoryboardCreationDialog>( TestWindow.Window.ToSharedRef() );
        TestWindow.Show( AsWidget( Dialog->Widget ) );
    }

    /** Close the window, destroy the dialog widget and give the settings of the user back. */
    void Close()
    {
        TestWindow.Close();
        Dialog.Reset();
        DetailCategoriesGuard.Reset();
    }

    /** Return the dialog widget. Only valid while opened. */
    SNewStoryboardSettings& GetWidget() const
    {
        return Dialog->Widget.Get();
    }

    /** The window of the dialog. */
    FDrivenTestWindow TestWindow;

    /** The dialog widget and the guards of the settings it reads: null until Open() and once closed. */
    TUniquePtr<FTestNewStoryboardCreationDialog> Dialog;

    /** Gives back the section of the settings file of the user the details views of the dialog write: set from Open() to Close(). */
    TUniquePtr<FDrivenTestUserConfigSectionGuard> DetailCategoriesGuard;
};

/**
 * THE REAL EDITOR of the Epos sequences opened on a test sequence
 * (FTestSequenceEditorToolkit), for the tests driving the storyboard
 * viewport of the level editor (SStoryboardLevelViewport): its
 * controls under the 3D scene, its playback track, its tool bar.
 *
 * The storyboard viewport must already exist when the test starts
 * (a level viewport of the type "Storyboard", like 'Viewport 1' of
 * the host project): the fixture never switches the type of a
 * viewport, which would leave a trace in the settings of the user.
 * Open() fails otherwise, and the test must fail with a message
 * saying it cannot run.
 *
 * The settings of the Epos sequence editor have the values of
 * FTestSequenceEditorSettings (everything shown under the viewport)
 * until the fixture is destroyed. The Sequencer of the editor shows
 * and reads the times as frame numbers, whatever the time format of
 * the user is, which Close() gives back.
 *
 * How to use it:
 * - create it with MakeShared, give it to each latent step;
 * - create the sequences with Sequences, then: FString Failure; if( !Driven->Open( Shot, Failure ) ) { AddError( Failure ); Driven->Close(); return false; }
 * - let the editor draw (AddDrawWaitStep() with CanClickOnWidget() on the widget of the first gesture), then find the widgets from Viewport
 *   with FindWidgetById( ..., SStoryboardLevelViewport::FSlateDriverId::... );
 * - call Close() in the last latent step.
 *
 * The section [EposSequencerEditor SequencerSettings] of the settings
 * file of the user, which the Sequencer of the editor writes once it
 * is drawn (columns of its outliner), is given back by Close().
 *
 * Limits: those of FTestSequenceEditorToolkit (never together with
 * another Sequencer on an Epos sequence). Never click on an entry of
 * the menu 'Viewport Display Settings' of the tool bar: each one
 * saves the settings of the user.
 */
struct FDrivenTestStoryboardViewport
{
    FDrivenTestStoryboardViewport() = default;

    ~FDrivenTestStoryboardViewport()
    {
        Close();
    }

    FDrivenTestStoryboardViewport( const FDrivenTestStoryboardViewport& ) = delete;
    FDrivenTestStoryboardViewport& operator=( const FDrivenTestStoryboardViewport& ) = delete;

    /**
     * Open the editor of the Epos sequences on a sequence.
     *
     * @param RootSequence  The board or the shot, created with Sequences.
     * @param OutFailure    Why the test cannot run, when false is returned.
     */
    bool Open( UEposMovieSceneSequence* RootSequence, FString& OutFailure )
    {
        if( SStoryboardLevelViewport::GetOpenViewports().IsEmpty() )
        {
            OutFailure = TEXT( "The test cannot run: the level editor has no level viewport of the type 'Storyboard' (the tests never switch the type of a viewport)" );
            return false;
        }

        ResetTestTransactions();

        CursorPointBeforeOpen = FSlateApplication::Get().GetCursorPos();
        FocusedWidgetBeforeOpen = FSlateApplication::Get().GetKeyboardFocusedWidget();

        // The Sequencer of the editor writes the columns of its outliner once drawn, under the name the editor gives to its settings
        SequencerSettingsGuard = MakeUnique<FDrivenTestUserConfigSectionGuard>( TEXT( "EposSequencerEditor SequencerSettings" ) );

        Editor = MakeUnique<FTestSequenceEditorToolkit>( RootSequence );
        if( !Editor->IsOpened() )
        {
            OutFailure = TEXT( "The test cannot run: the editor of the Epos sequences is not opened" );
            return false;
        }

        // A time typed in a box of the viewport is read in the time format of the settings of the Sequencer of the user: a frame number here
        if( !Editor->SetSequencerSetting( TEXT( "FrameNumberDisplayFormat" ), TEXT( "Frames" ) ) )
        {
            OutFailure = TEXT( "The test cannot run: the Sequencer of the editor of the Epos sequences does not take the frames as its time format" );
            return false;
        }

        // Read once the editor is opened: the editor may have rebuilt the layout of the viewports
        const TArray<TSharedRef<SStoryboardLevelViewport>> Viewports = SStoryboardLevelViewport::GetOpenViewports();
        if( Viewports.IsEmpty() )
        {
            OutFailure = TEXT( "The test cannot run: the storyboard viewport is gone once the editor of the Epos sequences is opened" );
            return false;
        }
        Viewport = Viewports[0];

        return true;
    }

    /** Close the menus and the editor, give the cursor and the keyboard back, and forget the transactions of the gestures of the test. */
    void Close()
    {
        if( FSlateApplication::IsInitialized() )
        {
            FSlateApplication::Get().DismissAllMenus();
            FSlateApplication::Get().CloseToolTip();
        }

        if( CursorPointBeforeOpen.IsSet() )
        {
            // Before the editor is closed: a box of the viewport which loses the keyboard commits its text, which needs the Sequencer
            FSlateApplication::Get().ClearKeyboardFocus( EFocusCause::SetDirectly );
        }

        Viewport.Reset();
        Editor.Reset();
        SequencerSettingsGuard.Reset();

        if( CursorPointBeforeOpen.IsSet() )
        {
            FSlateApplication::Get().SetCursorPos( CursorPointBeforeOpen.GetValue() );
            CursorPointBeforeOpen.Reset();

            const TSharedPtr<SWidget> FocusedWidget = FocusedWidgetBeforeOpen.Pin();
            if( FocusedWidget.IsValid() )
            {
                FSlateApplication::Get().SetKeyboardFocus( FocusedWidget, EFocusCause::SetDirectly );
            }
            FocusedWidgetBeforeOpen.Reset();
        }

        ResetTestTransactions();
    }

    /** Return the Sequencer of the editor, or null once closed. */
    TSharedPtr<ISequencer> GetSequencer() const
    {
        return Editor.IsValid() ? Editor->GetSequencer() : nullptr;
    }

    /** Sequences of the test: destroyed after the editor is closed. */
    FTestSequences Sequences;

    /** Known settings of the Epos sequence editor: everything is shown under the viewport. The ones of the user are restored at the end. */
    FTestSequenceEditorSettings SequenceEditorSettings;

    /** The editor, null until Open() and once closed. */
    TUniquePtr<FTestSequenceEditorToolkit> Editor;

    /** The storyboard viewport of the level editor, null until Open() and once closed. */
    TSharedPtr<SStoryboardLevelViewport> Viewport;

    /** Gives back the section of the settings file of the user the Sequencer of the editor writes: set from Open() to Close(). */
    TUniquePtr<FDrivenTestUserConfigSectionGuard> SequencerSettingsGuard;

    /** Where the cursor was when Open() was called: set from Open() to Close(), which puts the cursor back there. */
    TOptional<FVector2D> CursorPointBeforeOpen;

    /** The widget which had the keyboard when Open() was called, if any: Close() gives the keyboard back to it. */
    TWeakPtr<SWidget> FocusedWidgetBeforeOpen;
};

/**
 * What the steps of a driven test tell each other: a step which did
 * not do its gesture stops the next ones, which must not send keys
 * or clicks to another widget.
 */
struct FDrivenTestSteps
{
    /** True once the gesture of the previous step is done: its widget was found, and shown. */
    bool bIsGestureDone = false;

    /** Point of the screen a step gives to the next ones: where a drag starts, then where the mouse is during the drag (see AddDragSteps()). */
    FVector2D MousePoint = FVector2D::ZeroVector;

    /** Distance of a drag, on the screen, a step gives to the steps of the drag (see AddDragSteps()). */
    FVector2D DragOffset = FVector2D::ZeroVector;
};

// FindWidget(), FindWidgetOfType(), HasWidgetId(), FindWidgetById(), FindWidgetWithText() and GetShownTexts() are in
// Tests/EposSequenceEditorTestUtils.h: the tests which do not drive the interface use them too.

/** Return the first widget with an id in the window of a driven Sequencer (see FindWidgetById()), or null. */
inline TSharedPtr<SWidget>
FindSequencerWidgetById( const FDrivenTestSequencer& Driven, FName Id )
{
    return Driven.TestWindow.Window.IsValid() ? FindWidgetById( Driven.TestWindow.Window.ToSharedRef(), Id ) : nullptr;
}

/** Return the first check box of a widget tree holding a text block with a text (a tab of a dialog, a check box with a label), or null. */
inline TSharedPtr<SCheckBox>
FindCheckBoxWithText( const TSharedRef<SWidget>& Root, const FString& Text )
{
    return StaticCastSharedPtr<SCheckBox>( FindWidgetWithText( Root, Text, []( const TSharedRef<SWidget>& Widget ) { return Widget->GetType() == FName( TEXT( "SCheckBox" ) ); } ) );
}

/**
 * Return true if a widget has a tag of the engine ending with a name.
 *
 * The tool bars and the menus of the engine tag the widget of each of
 * their entries: "<container>.<name of the command>" for an entry
 * made from a command.
 */
inline bool
HasWidgetTagEndingWith( const TSharedRef<SWidget>& Widget, const FString& Name )
{
    const TArray<TSharedRef<FTagMetaData>> WidgetTags = Widget->GetAllMetaData<FTagMetaData>();

    return WidgetTags.ContainsByPredicate( [&Name]( const TSharedRef<FTagMetaData>& WidgetTag )
    {
        const FString Tag = WidgetTag->Tag.ToString();

        return Tag == Name || Tag.EndsWith( TEXT( "." ) + Name );
    } );
}

/**
 * Return the button of a command in the tool bars of a widget tree
 * (the tool bar of a Sequencer, with the buttons added by the
 * customizations of the boards and of the shots), or null.
 *
 * @param CommandName   The name of the command: FEposSequenceEditorCommands::Get().<Command>->GetCommandName().
 */
inline TSharedPtr<SWidget>
FindToolBarButtonOfCommand( const TSharedRef<SWidget>& Root, FName CommandName )
{
    const FString Name = CommandName.ToString();

    return FindWidget( Root, [&Name]( const TSharedRef<SWidget>& Widget ) { return Widget->GetType() == FName( TEXT( "SToolBarButtonBlock" ) ) && HasWidgetTagEndingWith( Widget, Name ); } );
}

/**
 * Return the combo button of the tool bars of a widget tree with a
 * label (the 'Settings' button of the tool bar of a Sequencer), or
 * null. The label of a tool bar button exists even when the tool bar
 * does not show it.
 */
inline TSharedPtr<SWidget>
FindToolBarComboButtonWithLabel( const TSharedRef<SWidget>& Root, const FString& Label )
{
    return FindWidgetWithText( Root, Label, []( const TSharedRef<SWidget>& Widget ) { return Widget->GetType() == FName( TEXT( "SToolBarComboButtonBlock" ) ); } );
}

/**
 * Return the row of a track of the focused sequence in the outliner
 * of a Sequencer, or null if the track has no row yet, or a row
 * scrolled out of the outliner.
 *
 * The rows are created by the engine: the row of a track is the row
 * of the model the Sequencer gave to the track.
 */
inline TSharedPtr<SWidget>
FindOutlinerRowOfTrack( const ISequencer& Sequencer, const UMovieSceneTrack& Track )
{
    using namespace UE::Sequencer;

    const TSharedPtr<SOutlinerView> OutlinerView = Sequencer.GetOutlinerViewWidget();
    const TSharedPtr<FSequencerEditorViewModel> EditorViewModel = Sequencer.GetViewModel();
    const FViewModelPtr RootModel = EditorViewModel.IsValid() ? EditorViewModel->GetRootModel() : FViewModelPtr();
    if( !OutlinerView.IsValid() || !RootModel )
        return nullptr;

    for( const TViewModelPtr<FTrackModel>& TrackModel : RootModel->GetDescendantsOfType<FTrackModel>() )
    {
        if( TrackModel->GetTrack() != &Track )
            continue;

        const TViewModelPtr<IOutlinerExtension> OutlinerItem = TrackModel.ImplicitCast();
        const TSharedPtr<ITableRow> Row = OutlinerView->WidgetFromItem( TWeakViewModelPtr<IOutlinerExtension>( OutlinerItem ) );

        return Row.IsValid() ? TSharedPtr<SWidget>( Row->AsWidget() ) : nullptr;
    }

    return nullptr;
}

/**
 * Return the row of an object binding of the focused sequence in the
 * outliner of a Sequencer, or null if the binding has no row yet, or
 * a row scrolled out of the outliner.
 *
 * The rows are created by the engine: the row of a binding is the row
 * of the model the Sequencer gave to the binding.
 */
inline TSharedPtr<SWidget>
FindOutlinerRowOfObjectBinding( const ISequencer& Sequencer, const FGuid& ObjectBinding )
{
    using namespace UE::Sequencer;

    const TSharedPtr<SOutlinerView> OutlinerView = Sequencer.GetOutlinerViewWidget();
    const TSharedPtr<FSequencerEditorViewModel> EditorViewModel = Sequencer.GetViewModel();
    const FViewModelPtr RootModel = EditorViewModel.IsValid() ? EditorViewModel->GetRootModel() : FViewModelPtr();
    if( !OutlinerView.IsValid() || !RootModel )
        return nullptr;

    for( const TViewModelPtr<FObjectBindingModel>& ObjectBindingModel : RootModel->GetDescendantsOfType<FObjectBindingModel>() )
    {
        if( ObjectBindingModel->GetObjectGuid() != ObjectBinding )
            continue;

        const TViewModelPtr<IOutlinerExtension> OutlinerItem = ObjectBindingModel.ImplicitCast();
        const TSharedPtr<ITableRow> Row = OutlinerView->WidgetFromItem( TWeakViewModelPtr<IOutlinerExtension>( OutlinerItem ) );

        return Row.IsValid() ? TSharedPtr<SWidget>( Row->AsWidget() ) : nullptr;
    }

    return nullptr;
}

/**
 * Give a point of a widget, on the screen.
 *
 * @param Coordinates   Point in the widget: (0,0) is its top left corner, (1,1) its bottom right corner.
 * @param OutPoint      Point on the screen, with whole coordinates.
 * @return              False if the widget is not shown: not in a window, hidden, not laid out yet, or with this point outside a widget holding it (scrolled or clipped out of view).
 */
inline bool
GetWidgetPointOnScreen( const TSharedRef<SWidget>& Widget, const FVector2f& Coordinates, FVector2D& OutPoint )
{
    // A widget which lets the mouse through, like the text of a button, is shown too
    FWidgetPath WidgetPath;
    if( !FSlateApplication::Get().FindPathToWidget( Widget, WidgetPath, EVisibility::All ) )
        return false;

    const FGeometry& Geometry = WidgetPath.Widgets.Last().Geometry;
    if( Geometry.GetLocalSize().X < 1.f || Geometry.GetLocalSize().Y < 1.f )
        return false;

    const FVector2f Point = Geometry.GetAbsolutePositionAtCoordinates( Coordinates );
    OutPoint = FVector2D( FMath::RoundToInt32( Point.X ), FMath::RoundToInt32( Point.Y ) );

    // A section out of the shown range of the track area, or a row scrolled out of the outliner, cannot be clicked
    for( int32 WidgetIndex = 0; WidgetIndex < WidgetPath.Widgets.Num() - 1; ++WidgetIndex )
    {
        if( !WidgetPath.Widgets[WidgetIndex].Geometry.IsUnderLocation( FVector2f( OutPoint ) ) )
            return false;
    }

    return true;
}

/** Give the center of a widget, on the screen (see GetWidgetPointOnScreen()). */
inline bool
GetWidgetCenterOnScreen( const TSharedRef<SWidget>& Widget, FVector2D& OutPoint )
{
    return GetWidgetPointOnScreen( Widget, FVector2f( 0.5f, 0.5f ), OutPoint );
}

/**
 * Give the widgets the editor finds under the center of a widget,
 * from its window to the deepest one: what a click there reaches.
 *
 * @param Widget            Widget whose center is looked at, or null if it was not found.
 * @param OutWidgetsUnder   The widgets under the center of the widget, the deepest last.
 * @return                  False if the widget is null, not shown (see GetWidgetCenterOnScreen()), or if its window was not drawn since: the widgets under a point are only known once the window is drawn.
 */
inline bool
GetWidgetsUnderWidgetCenter( const TSharedPtr<SWidget>& Widget, TArray<FWidgetAndPointer>& OutWidgetsUnder )
{
    FVector2D WidgetCenter;
    if( !Widget.IsValid() || !GetWidgetCenterOnScreen( Widget.ToSharedRef(), WidgetCenter ) )
        return false;

    const TSharedPtr<SWindow> Window = FSlateApplication::Get().FindWidgetWindow( Widget.ToSharedRef() );
    if( !Window.IsValid() )
        return false;

    // The path goes from the window to the widget under the point
    OutWidgetsUnder = Window->GetHittestGrid().GetBubblePath( WidgetCenter, /* CursorRadius */ 0.f, /* bIgnoreEnabledStatus */ true );

    return !OutWidgetsUnder.IsEmpty();
}

/**
 * Return true if a widget takes the mouse on its center: it is shown
 * (see GetWidgetCenterOnScreen()), and its window was drawn since
 * with it, so that the editor finds the widget itself under the mouse
 * there.
 *
 * For a widget which takes the mouse (a button, a check box, a number
 * box) and which may have been hidden until then: a hidden widget
 * keeps its place, and is under the mouse only once its window is
 * drawn again. For a widget which lets the mouse through, see
 * CanClickOnWidget().
 *
 * @param Widget    Widget to click, or null if it was not found: it then does not take the mouse.
 */
inline bool
IsWidgetUnderMouseAtItsCenter( const TSharedPtr<SWidget>& Widget )
{
    TArray<FWidgetAndPointer> WidgetsUnderCenter;

    return GetWidgetsUnderWidgetCenter( Widget, WidgetsUnderCenter )
        && WidgetsUnderCenter.ContainsByPredicate( [&Widget]( const FWidgetAndPointer& WidgetUnderCenter ) { return WidgetUnderCenter.Widget == Widget; } );
}

/**
 * Return true if a widget can be clicked on its center: it is shown
 * (see GetWidgetCenterOnScreen()), and its window was drawn since, so
 * that the editor finds it under the mouse there.
 *
 * A widget which lets the mouse through, like the text of an entry
 * of a menu, can be clicked when the widget under the mouse at its
 * center holds it.
 *
 * @param Widget    Widget to click, or null if it was not found: it then cannot be clicked.
 */
inline bool
CanClickOnWidget( const TSharedPtr<SWidget>& Widget )
{
    TArray<FWidgetAndPointer> WidgetsUnderCenter;
    if( !GetWidgetsUnderWidgetCenter( Widget, WidgetsUnderCenter ) )
        return false;

    if( WidgetsUnderCenter.ContainsByPredicate( [&Widget]( const FWidgetAndPointer& WidgetUnderCenter ) { return WidgetUnderCenter.Widget == Widget; } ) )
        return true;

    const TSharedRef<SWidget> DeepestWidgetUnderCenter = WidgetsUnderCenter.Last().Widget;
    for( TSharedPtr<SWidget> Parent = Widget->GetParentWidget(); Parent.IsValid(); Parent = Parent->GetParentWidget() )
    {
        if( Parent == DeepestWidgetUnderCenter )
            return true;
    }

    return false;
}

/**
 * Latent step of a driven test waiting until a condition is true,
 * instead of a fixed time: it ends on the tick the condition becomes
 * true, and the next step then runs on the same tick.
 *
 * When the condition is still false after the timeout, the test fails
 * with the name of the awaited condition, and the next steps are told
 * not to do their gestures (FDrivenTestSteps::bIsGestureDone false).
 *
 * See AddDrawWaitStep() and AddGestureWaitStep().
 */
class FDrivenTestWaitLatentCommand : public IAutomationLatentCommand
{
public:
    /**
     * @param InTest            Test waiting: it fails if the condition is still false after the timeout.
     * @param InSteps           State shared by the steps of the test.
     * @param bInIsFirstStep    True for the wait before the first gesture of the test: no gesture was done yet. Otherwise, the step waits for nothing if the step before it did not do its gesture.
     * @param InConditionName   What is awaited, for the message of the test: "the 'Settings' button of the tool bar can be clicked".
     * @param InCondition       Return true once what is awaited happened. Called on each tick: it must change nothing.
     * @param InTimeout         Longest wait, in seconds.
     */
    FDrivenTestWaitLatentCommand( FAutomationTestBase& InTest, const TSharedRef<FDrivenTestSteps>& InSteps, bool bInIsFirstStep, const TCHAR* InConditionName, TFunction<bool()> InCondition, float InTimeout )
        : Test( InTest )
        , Steps( InSteps )
        , bIsFirstStep( bInIsFirstStep )
        , ConditionName( InConditionName )
        , Condition( MoveTemp( InCondition ) )
        , Timeout( InTimeout )
    {
    }

    virtual bool Update() override
    {
        if( !bIsFirstStep && !Steps->bIsGestureDone )
            return true;

        if( Condition() )
        {
            Steps->bIsGestureDone = true;
            return true;
        }

        if( FPlatformTime::Seconds() - StartTime < Timeout )
            return false;

        Test.AddError( FString::Printf( TEXT( "Still false after %d seconds: %s" ), FMath::RoundToInt32( Timeout ), *ConditionName ) );
        Steps->bIsGestureDone = false;

        return true;
    }

private:
    FAutomationTestBase& Test;
    TSharedRef<FDrivenTestSteps> Steps;
    bool bIsFirstStep;
    FString ConditionName;
    TFunction<bool()> Condition;
    float Timeout;
};

/**
 * Add to a test the latent step waiting until the editor drew the
 * widgets of the test, before its first gesture: a widget is only
 * found under the mouse once it is drawn.
 *
 * The next step starts with if( !Steps->bIsGestureDone ) return; (or
 * only closes its fixture): the test already failed, with the name of
 * the condition, if it is still false after DrawTimeout.
 *
 * @param Test          Test waiting.
 * @param Steps         State shared by the steps of the test: bIsGestureDone is set to whether the condition became true.
 * @param ConditionName What is awaited, for the message of the test: "the 'Settings' button of the tool bar can be clicked".
 * @param Condition     Return true once the widgets are drawn (see CanClickOnWidget()). Called on each tick: it must change nothing.
 */
inline void
AddDrawWaitStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, const TCHAR* ConditionName, TFunction<bool()> Condition )
{
    Test.AddCommand( new FDrivenTestWaitLatentCommand( Test, Steps, /* bInIsFirstStep */ true, ConditionName, MoveTemp( Condition ), DrawTimeout ) );
}

/**
 * Add to a test the latent step waiting until the effect of the
 * gesture of the step before it is there, when this effect comes on
 * a next tick: an opened menu, a text which follows a value.
 *
 * The step waits for nothing if the step before it did not do its
 * gesture. The test fails, with the name of the condition, if it is
 * still false after GestureTimeout, and the next steps then do not
 * do their gestures.
 *
 * @param Test          Test waiting.
 * @param Steps         State shared by the steps of the test: bIsGestureDone is set to false if the condition did not become true.
 * @param ConditionName What is awaited, for the message of the test: "the menu of the 'Settings' button is opened".
 * @param Condition     Return true once the effect is there. Called on each tick: it must change nothing.
 */
inline void
AddGestureWaitStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, const TCHAR* ConditionName, TFunction<bool()> Condition )
{
    Test.AddCommand( new FDrivenTestWaitLatentCommand( Test, Steps, /* bInIsFirstStep */ false, ConditionName, MoveTemp( Condition ), GestureTimeout ) );
}

/** Return the state of the keyboard with the given modifier keys down: the left ones. */
inline FModifierKeysState
MakeModifierKeys( bool bIsControlDown, bool bIsShiftDown, bool bIsAltDown )
{
    return FModifierKeysState( /* Shift */ bIsShiftDown, false, /* Control */ bIsControlDown, false, /* Alt */ bIsAltDown, false, /* Command */ false, false, /* CapsLock */ false );
}

/** Return the state of the keyboard with no modifier key down. */
inline FModifierKeysState
MakeNoModifierKeys()
{
    return MakeModifierKeys( /* bIsControlDown */ false, /* bIsShiftDown */ false, /* bIsAltDown */ false );
}

/**
 * Create the event of the mouse at a point of the screen.
 *
 * @param PressedButton     Button down during the event, or an invalid key for no button.
 * @param ChangedButton     Button pressed or released by the event, or an invalid key for a move.
 */
inline FPointerEvent
MakeMouseEventWith( const FVector2D& Point, const FVector2D& PreviousPoint, const FKey& PressedButton, const FKey& ChangedButton, const FModifierKeysState& ModifierKeys )
{
    TSet<FKey> PressedButtons;
    if( PressedButton.IsValid() )
    {
        PressedButtons.Add( PressedButton );
    }

    return FPointerEvent( FSlateApplication::Get().GetUserIndexForMouse(), FSlateApplicationBase::CursorPointerIndex, Point, PreviousPoint, PressedButtons, ChangedButton, 0.f, ModifierKeys );
}

/** Create the event of the mouse at a point of the screen, without modifier key, the left button being the only button used. */
inline FPointerEvent
MakeMouseEvent( const FVector2D& Point, const FVector2D& PreviousPoint, bool bIsLeftButtonDown, const FKey& ChangedButton )
{
    return MakeMouseEventWith( Point, PreviousPoint, bIsLeftButtonDown ? EKeys::LeftMouseButton : EKeys::Invalid, ChangedButton, MakeNoModifierKeys() );
}

/**
 * Get the editor ready for a gesture of the mouse.
 *
 * Until the window of the test is closed, the cursor of a previous
 * gesture stays where it was left, and the editor may have opened a
 * tool tip there since. In an editor without screen, this tool tip
 * takes the clicks done over it: a user would have moved the mouse
 * away, which closes it.
 */
inline void
PrepareMouseGesture()
{
    FSlateApplication::Get().CloseToolTip();
}

/**
 * Move the mouse to a point of the screen, like the user does.
 *
 * The cursor is moved too: the editor reads its position between two
 * events, to know the widget under the mouse.
 */
inline void
SimulateMouseMove( const FVector2D& Point, const FVector2D& PreviousPoint, bool bIsLeftButtonDown )
{
    FSlateApplication::Get().SetCursorPos( Point );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEvent( Point, PreviousPoint, bIsLeftButtonDown, EKeys::Invalid ) );
}

/**
 * Bring the mouse to a point of the screen, without any button down,
 * modifier keys being down or not, like the user does before a
 * click: the mouse comes from the left of the point.
 *
 * The track area of the Sequencer only looks for what is under the
 * mouse (a section, one of its edges, a key) when the mouse really
 * moved: a move event without distance leaves a click or a drag
 * without target.
 */
inline void
SimulateMouseArrivalWith( const FVector2D& Point, const FModifierKeysState& ModifierKeys )
{
    const FVector2D PreviousPoint = Point - FVector2D( 2., 0. );

    FSlateApplication::Get().SetCursorPos( PreviousPoint );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEventWith( PreviousPoint, PreviousPoint, EKeys::Invalid, EKeys::Invalid, ModifierKeys ) );
    FSlateApplication::Get().SetCursorPos( Point );
    FSlateApplication::Get().ProcessMouseMoveEvent( MakeMouseEventWith( Point, PreviousPoint, EKeys::Invalid, EKeys::Invalid, ModifierKeys ) );
}

/** Bring the mouse to a point of the screen, without any button down nor modifier key (see SimulateMouseArrivalWith()). */
inline void
SimulateMouseArrival( const FVector2D& Point )
{
    SimulateMouseArrivalWith( Point, MakeNoModifierKeys() );
}

/**
 * Move the mouse over a point of the screen, without any button
 * down, like the user does before a click: the widgets shown only
 * under the mouse, like the tool bar of a section, are shown on the
 * next tick.
 */
inline void
SimulateHover( const FVector2D& Point )
{
    PrepareMouseGesture();

    SimulateMouseArrival( Point );
}

/** Click with the left button of the mouse at a point of the screen, like the user does: move there, press, release. */
inline void
SimulateClick( const FVector2D& Point )
{
    PrepareMouseGesture();

    // A button only accepts the click of a mouse it saw coming over it
    SimulateMouseArrival( Point );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ true, EKeys::LeftMouseButton ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEvent( Point, Point, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
}

/**
 * Click with a button of the mouse at a point of the screen, like the
 * user does, modifier keys being down or not: move there, press,
 * release.
 */
inline void
SimulateClickWith( const FVector2D& Point, const FKey& Button, const FModifierKeysState& ModifierKeys )
{
    PrepareMouseGesture();

    SimulateMouseArrivalWith( Point, ModifierKeys );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEventWith( Point, Point, Button, Button, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, Button, ModifierKeys ) );
}

/**
 * Double click with the left button of the mouse at a point of the
 * screen, like the user does, modifier keys being down or not: move
 * there, press, release, press again, release.
 */
inline void
SimulateDoubleClickWith( const FVector2D& Point, const FModifierKeysState& ModifierKeys )
{
    PrepareMouseGesture();

    SimulateMouseArrivalWith( Point, ModifierKeys );
    FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEventWith( Point, Point, EKeys::LeftMouseButton, EKeys::LeftMouseButton, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, EKeys::LeftMouseButton, ModifierKeys ) );
    // The second press of a double click is told to the editor as a double click
    FSlateApplication::Get().ProcessMouseButtonDoubleClickEvent( nullptr, MakeMouseEventWith( Point, Point, EKeys::LeftMouseButton, EKeys::LeftMouseButton, ModifierKeys ) );
    FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEventWith( Point, Point, EKeys::Invalid, EKeys::LeftMouseButton, ModifierKeys ) );
}

/** Double click with the left button of the mouse at a point of the screen, without modifier key (see SimulateDoubleClickWith()). */
inline void
SimulateDoubleClick( const FVector2D& Point )
{
    SimulateDoubleClickWith( Point, MakeNoModifierKeys() );
}

/**
 * Add to a test the latent steps starting a drag with the left button
 * of the mouse, like the user does: come to the start point, press,
 * move in several steps. The button stays down: the test then adds
 * the step of AddDragReleaseStep(), after the steps looking at the
 * drag while it is going on, if any.
 *
 * The track area of the Sequencer only follows a drag whose moves
 * come on different ticks: each move is a latent step. The steps do
 * nothing if the step before them did not do its gesture.
 *
 * The widgets are only found once drawn: the start point and the
 * distance of the drag are given by a previous step of the test.
 *
 * @param Test      Test doing the drag.
 * @param Steps     State shared by the steps of the test: a previous step sets MousePoint to the start point of the drag, DragOffset to its distance, and bIsGestureDone to true. After the moves, MousePoint is the point where the mouse is.
 * @param MoveCount Number of moves of the drag.
 */
inline void
AddDragStartSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, int32 MoveCount = 8 )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        PrepareMouseGesture();

        SimulateMouseArrival( Steps->MousePoint );
        FSlateApplication::Get().ProcessMouseButtonDownEvent( nullptr, MakeMouseEvent( Steps->MousePoint, Steps->MousePoint, /* bIsLeftButtonDown */ true, EKeys::LeftMouseButton ) );
    }, GestureDelay ) );

    for( int32 MoveIndex = 0; MoveIndex < MoveCount; ++MoveIndex )
    {
        Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps, MoveCount]()
        {
            if( !Steps->bIsGestureDone )
                return;

            // Each move tells where the mouse comes from: the widgets measure the distance of the drag from it
            const FVector2D Point = Steps->MousePoint + Steps->DragOffset / MoveCount;
            SimulateMouseMove( Point, Steps->MousePoint, /* bIsLeftButtonDown */ true );
            Steps->MousePoint = Point;
        }, DragMoveDelay ) );
    }
}

/**
 * Add to a test the latent step ending a drag started by the steps of
 * AddDragStartSteps(): the left button of the mouse is released where
 * the mouse is. The step does nothing if the step before it did not
 * do its gesture.
 */
inline void
AddDragReleaseStep( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps]()
    {
        if( !Steps->bIsGestureDone )
            return;

        FSlateApplication::Get().ProcessMouseButtonUpEvent( MakeMouseEvent( Steps->MousePoint, Steps->MousePoint, /* bIsLeftButtonDown */ false, EKeys::LeftMouseButton ) );
    }, DragMoveDelay ) );
}

/**
 * Add to a test the latent steps of a drag with the left button of
 * the mouse, like the user does: come to the start point, press,
 * move in several steps, release (see AddDragStartSteps() and
 * AddDragReleaseStep()).
 *
 * @param Test      Test doing the drag.
 * @param Steps     State shared by the steps of the test: a previous step sets MousePoint to the start point of the drag, DragOffset to its distance, and bIsGestureDone to true. After the drag, MousePoint is the point where the button was released.
 * @param MoveCount Number of moves of the drag.
 */
inline void
AddDragSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, int32 MoveCount = 8 )
{
    AddDragStartSteps( Test, Steps, MoveCount );
    AddDragReleaseStep( Test, Steps );
}

/**
 * Press then release a key of the keyboard, modifier keys being down
 * or not, like the user does: the key goes to the widget with the
 * keyboard focus.
 */
inline void
SimulateKeyWith( const FKey& Key, const FModifierKeysState& ModifierKeys )
{
    const FKeyEvent KeyEvent( Key, ModifierKeys, FSlateApplication::Get().GetUserIndexForKeyboard(), /* bIsRepeat */ false, 0, 0 );
    FSlateApplication::Get().ProcessKeyDownEvent( KeyEvent );
    FSlateApplication::Get().ProcessKeyUpEvent( KeyEvent );
}

/** Press then release a key of the keyboard, like the user does: the key goes to the widget with the keyboard focus. */
inline void
SimulateKey( const FKey& Key )
{
    SimulateKeyWith( Key, MakeNoModifierKeys() );
}

/** Type a text on the keyboard, character by character, like the user does: the characters go to the widget with the keyboard focus. */
inline void
SimulateTyping( const FString& Text )
{
    for( const TCHAR Character : Text )
    {
        FSlateApplication::Get().ProcessKeyCharEvent( FCharacterEvent( Character, MakeNoModifierKeys(), FSlateApplication::Get().GetUserIndexForKeyboard(), /* bIsRepeat */ false ) );
    }
}

/**
 * Add to a test the latent steps typing a text in a number box whose
 * edition was started by a click of the step before them, then
 * validating it: the text, then the Enter key, each on its own tick.
 *
 * The steps do nothing if the step before them did not do its gesture.
 *
 * @param Test  Test typing the text.
 * @param Steps State shared by the steps of the test: the step clicking the box sets bIsGestureDone.
 * @param Text  Typed text: a whole number, the decimal separator being the one of the language of the editor.
 */
inline void
AddTypingThenEnterSteps( FAutomationTestBase& Test, const TSharedRef<FDrivenTestSteps>& Steps, const FString& Text )
{
    Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps, Text]()
    {
        if( Steps->bIsGestureDone )
        {
            // The edition starts with the whole text selected: the typed text replaces it
            SimulateTyping( Text );
        }
    }, GestureDelay ) );

    Test.AddCommand( new FDelayedFunctionLatentCommand( [Steps]()
    {
        if( Steps->bIsGestureDone )
        {
            SimulateKey( EKeys::Enter );
        }
    }, GestureDelay ) );
}

/**
 * Click with the left button of the mouse on the center of a widget.
 *
 * @param Test          Test doing the click: it fails if the widget is not found, or not shown.
 * @param Widget        Widget to click, or null if it was not found.
 * @param WidgetName    What the widget is, for the messages of the test: "The time box of the storyboard viewport".
 * @return              True if the click is done.
 */
inline bool
ClickOnWidget( FAutomationTestBase& Test, const TSharedPtr<SWidget>& Widget, const TCHAR* WidgetName )
{
    FVector2D WidgetCenter;
    if( !Test.TestTrue( FString::Printf( TEXT( "%s is found" ), WidgetName ), Widget.IsValid() ) || !Test.TestTrue( FString::Printf( TEXT( "%s is shown" ), WidgetName ), GetWidgetCenterOnScreen( Widget.ToSharedRef(), WidgetCenter ) ) )
        return false;

    SimulateClick( WidgetCenter );

    return true;
}

/**
 * Double click with the left button of the mouse on the center of a widget.
 *
 * @param Test          Test doing the double click: it fails if the widget is not found, or not shown.
 * @param Widget        Widget to double click, or null if it was not found.
 * @param WidgetName    What the widget is, for the messages of the test: "The title of the section".
 * @return              True if the double click is done.
 */
inline bool
DoubleClickOnWidget( FAutomationTestBase& Test, const TSharedPtr<SWidget>& Widget, const TCHAR* WidgetName )
{
    FVector2D WidgetCenter;
    if( !Test.TestTrue( FString::Printf( TEXT( "%s is found" ), WidgetName ), Widget.IsValid() ) || !Test.TestTrue( FString::Printf( TEXT( "%s is shown" ), WidgetName ), GetWidgetCenterOnScreen( Widget.ToSharedRef(), WidgetCenter ) ) )
        return false;

    SimulateDoubleClick( WidgetCenter );

    return true;
}

/** Return the windows of the opened menus, a context menu and the menu of a button included, the first opened first. */
inline TArray<TSharedRef<SWindow>>
GetMenuWindows()
{
    TArray<TSharedRef<SWindow>> Windows;
    FSlateApplication::Get().GetAllVisibleWindowsOrdered( Windows );

    // The type of a window, not the name of its class
    return Windows.FilterByPredicate( []( const TSharedRef<SWindow>& Window ) { return Window->GetType() == EWindowType::Menu; } );
}

/**
 * Return the first widget accepted by a predicate in the opened
 * menus, or null.
 *
 * Only the windows of the menus are searched: the label of an entry
 * may be shown elsewhere in the editor.
 */
inline TSharedPtr<SWidget>
FindWidgetInMenus( TFunctionRef<bool( const TSharedRef<SWidget>& )> Predicate )
{
    const TArray<TSharedRef<SWindow>> MenuWindows = GetMenuWindows();
    for( const TSharedRef<SWindow>& MenuWindow : MenuWindows )
    {
        const TSharedPtr<SWidget> Found = FindWidget( MenuWindow, Predicate );
        if( Found.IsValid() )
            return Found;
    }

    return nullptr;
}

/** Return the first widget with an id in the opened menus (see FindWidgetById()), or null. */
inline TSharedPtr<SWidget>
FindWidgetInMenusById( FName Id )
{
    return FindWidgetInMenus( [Id]( const TSharedRef<SWidget>& Widget ) { return HasWidgetId( Widget, Id ); } );
}

/**
 * Return the texts shown by the opened menus, from the top of the
 * first opened menu: the labels of their entries and the titles of
 * their sections.
 *
 * A menu holds texts which are not drawn, with the label of its
 * entries: only the shown texts are returned. The empty texts are
 * left out. The texts are in the language of the code (the source of
 * a LOCTEXT), whatever the language of the editor.
 */
inline TArray<FString>
GetMenuTexts()
{
    TArray<FString> Texts;
    FindWidgetInMenus( [&Texts]( const TSharedRef<SWidget>& Widget )
    {
        if( Widget->GetType() != FName( TEXT( "STextBlock" ) ) )
            return false;

        const FString Text = StaticCastSharedRef<STextBlock>( Widget )->GetText().BuildSourceString();
        FVector2D TextCenter;
        if( !Text.IsEmpty() && GetWidgetCenterOnScreen( Widget, TextCenter ) )
        {
            Texts.Add( Text );
        }

        // Every text is visited
        return false;
    } );

    return Texts;
}

/**
 * Return the shown text of an entry of the opened menus, or null.
 *
 * @param EntryText  The label of the entry in the language of the code (the source of a LOCTEXT).
 */
inline TSharedPtr<SWidget>
FindMenuEntry( const FString& EntryText )
{
    return FindWidgetInMenus( [&EntryText]( const TSharedRef<SWidget>& Widget )
    {
        FVector2D TextCenter;

        return Widget->GetType() == FName( TEXT( "STextBlock" ) ) && StaticCastSharedRef<STextBlock>( Widget )->GetText().BuildSourceString() == EntryText && GetWidgetCenterOnScreen( Widget, TextCenter );
    } );
}

/**
 * Click on an entry of the opened menus, found by its label.
 *
 * @param Test  Test doing the click: it fails if no opened menu shows the entry.
 * @return      True if the click is done.
 */
inline bool
ClickOnMenuEntry( FAutomationTestBase& Test, const FString& EntryText )
{
    const TSharedPtr<SWidget> Entry = FindMenuEntry( EntryText );
    FVector2D EntryCenter;
    if( !Test.TestTrue( FString::Printf( TEXT( "An opened menu shows the entry '%s'" ), *EntryText ), Entry.IsValid() && GetWidgetCenterOnScreen( Entry.ToSharedRef(), EntryCenter ) ) )
        return false;

    SimulateClick( EntryCenter );

    return true;
}

/**
 * Return the entry of a command in the opened menus, or null.
 *
 * @param CommandName   The name of the command: FEposSequenceEditorCommands::Get().<Command>->GetCommandName().
 */
inline TSharedPtr<SWidget>
FindMenuEntryOfCommand( FName CommandName )
{
    const FString Name = CommandName.ToString();

    return FindWidgetInMenus( [&Name]( const TSharedRef<SWidget>& Widget ) { return Widget->GetType() == FName( TEXT( "SMenuEntryBlock" ) ) && HasWidgetTagEndingWith( Widget, Name ); } );
}

/**
 * Return the check box of the entry of the opened menus which can be
 * checked (toggle button) and has a label, or null (see
 * FindMenuEntryCheckBox() of a widget tree).
 *
 * @param EntryText  The label of the entry in the language of the code (the source of a LOCTEXT).
 */
inline TSharedPtr<SCheckBox>
FindMenuEntryCheckBox( const FString& EntryText )
{
    const TArray<TSharedRef<SWindow>> MenuWindows = GetMenuWindows();
    for( const TSharedRef<SWindow>& MenuWindow : MenuWindows )
    {
        const TSharedPtr<SCheckBox> CheckBox = FindMenuEntryCheckBox( MenuWindow, EntryText );
        if( CheckBox.IsValid() )
            return CheckBox;
    }

    return nullptr;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

#endif // WITH_DEV_AUTOMATION_TESTS
