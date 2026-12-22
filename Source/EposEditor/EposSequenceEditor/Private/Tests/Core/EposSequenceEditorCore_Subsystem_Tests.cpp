// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "Editor.h"
#include "GameFramework/Actor.h"
#include "GenericPlatform/GenericPlatformApplicationMisc.h"
#include "HAL/IConsoleManager.h"
#include "ISequencer.h"
#include "Internationalization/Text.h"
#include "LevelSequence.h"
#include "Logging/LogVerbosity.h"
#include "Misc/AutomationTest.h"
#include "Misc/CoreMisc.h"
#include "Misc/Guid.h"
#include "MovieScene.h"
#include "MovieSceneBindingProxy.h"
#include "MovieSceneFolder.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneTrack.h"
#include "Sections/MovieSceneSubSection.h"
#include "SequencerUtilities.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Templates/UnrealTemplate.h"
#include "UObject/NameTypes.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Notifications/SNotificationList.h"

#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposSequenceEditorBlueprintLibrary.h"
#include "EposSequenceEditorScriptingAccess.h"
#include "EposSequenceEditorSubsystem.h"
#include "Shot/ShotSequence.h"
#include "Tests/Access/EposSequenceEditorTestAccess_CppOnly.h"
#include "Tests/Access/EposSequenceEditorTestAccess_EposSequenceEditorSubsystem.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-055: two Sequencers opened on boards (or on shots) at the same time, so the choice of the active Sequencer among several ones;
// - EPOS-BUG-080: the list of the created Sequencers kept by the subsystem, which is never pruned.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Return the subsystem of the Epos sequence editor, which the editor creates with the module. */
static UEposSequenceEditorSubsystem&
GetSubsystemTestSubsystem()
{
    UEposSequenceEditorSubsystem* Subsystem = GEditor->GetEditorSubsystem<UEposSequenceEditorSubsystem>();
    check( Subsystem );

    return *Subsystem;
}

/**
 * Keeps the errors raised to the scripts (FFrame::KismetExecutionMessage) while it exists, instead of the log.
 *
 * The subsystem reports a refused call that way when no script is running, which is the case of a test.
 */
struct FTestSubsystemScriptErrors
{
    FTestSubsystemScriptErrors()
        : Handler( [this]( ELogVerbosity::Type Verbosity, const TCHAR* Message, const TCHAR* StackMessage )
                   {
                       if( Verbosity == ELogVerbosity::Error )
                       {
                           Errors.Add( Message );
                       }
                   } )
    {
    }

    FTestSubsystemScriptErrors( const FTestSubsystemScriptErrors& ) = delete;
    FTestSubsystemScriptErrors& operator=( const FTestSubsystemScriptErrors& ) = delete;

    /** The message of each error raised since the fixture was created. */
    TArray<FString> Errors;

private:
    /** Takes the errors of the scripts of this thread, and gives them back to the previous handler on destruction. */
    FScopedScriptExceptionHandler Handler;
};

/**
 * Check that the code under test raised a scripting error, once, with the given message.
 *
 * @param Test          The running test.
 * @param ScriptErrors  The errors kept since before the call under test.
 * @param Message       The whole message expected.
 */
static void
TestSubsystemTestScriptError( FAutomationTestBase& Test, const FTestSubsystemScriptErrors& ScriptErrors, const TCHAR* Message )
{
    if( Test.TestEqual( TEXT( "One scripting error is raised by the refused call" ), ScriptErrors.Errors.Num(), 1 ) )
    {
        Test.TestEqual( TEXT( "The scripting error raised by the refused call tells why it is refused" ), ScriptErrors.Errors[0], FString( Message ) );
    }
}

/**
 * Add a folder to the root folders of a test sequence.
 *
 * @param Sequence      The sequence receiving the folder.
 * @param FolderName    The name of the folder.
 */
static UMovieSceneFolder*
AddSubsystemTestRootFolder( UMovieSceneSequence* Sequence, FName FolderName )
{
    UMovieScene* MovieScene = Sequence->GetMovieScene();
    UMovieSceneFolder* Folder = NewObject<UMovieSceneFolder>( MovieScene, NAME_None, RF_Transactional );
    Folder->SetFolderName( FolderName );
    MovieScene->AddRootFolder( Folder );

    return Folder;
}

/**
 * Makes the clipboard functions of the engine work on the clipboard kept inside the process (console variable Platform.UseInProcessClipboard)
 * while it exists, and empties that clipboard: the clipboard of the system is neither read nor written by the copy and paste functions of the subsystem.
 *
 * The console variable and the text of the in-process clipboard are given back on destruction.
 * Limits: a test which really copies must check IsIsolated() first.
 */
struct FTestSubsystemClipboard
{
    FTestSubsystemClipboard()
    {
        bWasInProcess = FGenericPlatformApplicationMisc::IsUsingInProcessClipboard();
        ConsoleVariable = IConsoleManager::Get().FindConsoleVariable( TEXT( "Platform.UseInProcessClipboard" ) );
        if( !bWasInProcess && ConsoleVariable )
        {
            ConsoleVariable->Set( true, ECVF_SetByCode );
        }

        FGenericPlatformApplicationMisc::InProcessClipboardPaste( PreviousText );
        FGenericPlatformApplicationMisc::InProcessClipboardCopy( TEXT( "" ) );
    }

    ~FTestSubsystemClipboard()
    {
        FGenericPlatformApplicationMisc::InProcessClipboardCopy( *PreviousText );

        if( !bWasInProcess && ConsoleVariable )
        {
            ConsoleVariable->Set( false, ECVF_SetByCode );
        }
    }

    FTestSubsystemClipboard( const FTestSubsystemClipboard& ) = delete;
    FTestSubsystemClipboard& operator=( const FTestSubsystemClipboard& ) = delete;

    /** Return whether the clipboard functions of the engine work on the in-process clipboard, so not on the one of the system. */
    bool IsIsolated() const
    {
        return FGenericPlatformApplicationMisc::IsUsingInProcessClipboard();
    }

private:
    /** The console variable choosing the in-process clipboard; null when the engine has none. */
    IConsoleVariable* ConsoleVariable = nullptr;

    /** Whether the in-process clipboard was already used when the fixture was created. */
    bool bWasInProcess = false;

    /** The text of the in-process clipboard when the fixture was created. */
    FString PreviousText;
};

/**
 * Two empty test shots: FocusedShot is opened in a Sequencer, which makes it the focused sequence of the active Sequencer of the subsystem;
 * OtherShot is opened nowhere.
 *
 * The clipboard of the system is not touched (FTestSubsystemClipboard); the transactions and the world of the editor are given back on destruction.
 */
struct FTestSubsystemOpenedShot
{
    FTestSubsystemOpenedShot()
    {
        FocusedShot = Sequences.CreateShot();
        OtherShot = Sequences.CreateShot();
        TestSequencer = MakeUnique<FTestSpawningSequencer>( FocusedShot );
    }

    FTestSubsystemOpenedShot( const FTestSubsystemOpenedShot& ) = delete;
    FTestSubsystemOpenedShot& operator=( const FTestSubsystemOpenedShot& ) = delete;

    /** Return whether the Sequencer is opened with FocusedShot as its focused sequence. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == FocusedShot;
    }

    FTestSubsystemClipboard Clipboard;
    FTestSequences Sequences;
    FTestEditorWorldScope WorldScope;

    /** The shot opened in the Sequencer. */
    UShotSequence* FocusedShot = nullptr;

    /** A shot which is not opened. */
    UShotSequence* OtherShot = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestSpawningSequencer> TestSequencer;
};

/**
 * A level sequence of the engine, so a sequence which is not an Epos one, opened in a Sequencer without any asset editor.
 *
 * The Epos customizations of the boards and of the shots are not active on this Sequencer: it is not given to the Epos Blueprint libraries.
 * The Sequencer is closed on destruction, and the world of the editor is given back.
 * Limits: the engine writes a section "EposSequenceEditorTests SequencerSettings" in the EditorPerProjectUserSettings.ini of the user
 * when the Sequencer is created (settings name of FTestBareSequencer), as it does for FTestSpawningSequencer.
 */
struct FTestSubsystemLevelSequencer
{
    FTestSubsystemLevelSequencer()
    {
        LevelSequence = NewObject<ULevelSequence>( GetTransientPackage(), NAME_None, RF_Transient );
        LevelSequence->Initialize();
        TestSequencer = MakeUnique<FTestBareSequencer>( LevelSequence );
    }

    FTestSubsystemLevelSequencer( const FTestSubsystemLevelSequencer& ) = delete;
    FTestSubsystemLevelSequencer& operator=( const FTestSubsystemLevelSequencer& ) = delete;

    /** Return whether the Sequencer is opened with the level sequence as its focused sequence. */
    bool IsBuilt() const
    {
        return TestSequencer.IsValid() && TestSequencer->Sequencer.IsValid() && TestSequencer->Sequencer->GetFocusedMovieSceneSequence() == LevelSequence;
    }

    FTestEditorWorldScope WorldScope;

    /** The level sequence opened in the Sequencer. */
    ULevelSequence* LevelSequence = nullptr;

    /** Declared last: the Sequencer is closed before the other fixtures are destroyed. */
    TUniquePtr<FTestBareSequencer> TestSequencer;
};

/**
 * Create a folder which belongs to no movie scene: its outer is the transient package.
 *
 * @param FolderName    The name of the folder.
 */
static UMovieSceneFolder*
CreateSubsystemTestFolderOutsideAnyMovieScene( FName FolderName )
{
    UMovieSceneFolder* Folder = NewObject<UMovieSceneFolder>( GetTransientPackage(), NAME_None, RF_Transient );
    Folder->SetFolderName( FolderName );

    return Folder;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Scripting access: FindScriptableMovieScene

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorScriptingAccessRefusesANullSequenceTest, "Odyssey.Epos.SequenceEditor.ScriptingAccess.FindScriptableMovieSceneRefusesANullSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorScriptingAccessRefusesANullSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FString Error;
    const UMovieScene* MovieScene = UE::EposSequenceEditor::Private::FindScriptableMovieScene( nullptr, false, TEXT( "focused epos sequence" ), Error );

    TestNull( TEXT( "No movie scene is given for a null sequence" ), MovieScene );
    TestEqual( TEXT( "The error of a null sequence names the sequence as the caller describes it" ), Error, FString( TEXT( "A valid focused epos sequence is required" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorScriptingAccessRefusesASequenceWithoutMovieSceneTest, "Odyssey.Epos.SequenceEditor.ScriptingAccess.FindScriptableMovieSceneRefusesASequenceWithoutMovieScene", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorScriptingAccessRefusesASequenceWithoutMovieSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // A shot on which Initialize is not called has no movie scene
    UShotSequence* Shot = NewObject<UShotSequence>( GetTransientPackage(), NAME_None, RF_Transient );

    FString Error;
    const UMovieScene* MovieScene = UE::EposSequenceEditor::Private::FindScriptableMovieScene( Shot, false, TEXT( "focused epos sequence" ), Error );

    TestNull( TEXT( "No movie scene is given for a sequence which has none" ), MovieScene );
    TestEqual( TEXT( "The error of a sequence without movie scene asks for a valid sequence" ), Error, FString( TEXT( "A valid focused epos sequence is required" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorScriptingAccessRefusesToEditAReadOnlyMovieSceneTest, "Odyssey.Epos.SequenceEditor.ScriptingAccess.FindScriptableMovieSceneRefusesToEditAReadOnlyMovieScene", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorScriptingAccessRefusesToEditAReadOnlyMovieSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->GetMovieScene()->SetReadOnly( true );

    FString Error;
    const UMovieScene* MovieScene = UE::EposSequenceEditor::Private::FindScriptableMovieScene( Shot, true, TEXT( "focused epos sequence" ), Error );

    TestNull( TEXT( "No movie scene is given for editing when the movie scene is read-only" ), MovieScene );
    TestEqual( TEXT( "The error of an edit of a read-only movie scene says the sequence is read-only" ), Error, FString( TEXT( "The focused epos sequence is read-only" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorScriptingAccessGivesAReadOnlyMovieSceneForReadingTest, "Odyssey.Epos.SequenceEditor.ScriptingAccess.FindScriptableMovieSceneGivesAReadOnlyMovieSceneForReading", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorScriptingAccessGivesAReadOnlyMovieSceneForReadingTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* ShotMovieScene = Shot->GetMovieScene();
    ShotMovieScene->SetReadOnly( true );

    FString Error;
    const UMovieScene* MovieScene = UE::EposSequenceEditor::Private::FindScriptableMovieScene( Shot, false, TEXT( "focused epos sequence" ), Error );

    TestTrue( TEXT( "The movie scene of the shot is given for reading although it is read-only" ), MovieScene == ShotMovieScene );
    TestEqual( TEXT( "No error is given when the movie scene is given" ), Error, FString() );

    return true;
}

//---
// Subsystem: active Sequencer

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteBindingsWithoutOpenedEposSequenceIsRefusedTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteBindingsWithoutOpenedEposSequenceIsRefused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteBindingsWithoutOpenedEposSequenceIsRefusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    if( UEposSequenceEditorBlueprintLibrary::GetCurrentSequencer().IsValid() )
    {
        AddWarning( TEXT( "SKIPPED: an Epos sequence is opened in a Sequencer of the editor, the test needs none" ) );
        return true;
    }
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<FMovieSceneBindingProxy> PastedBindings;
    const bool bPasted = GetSubsystemTestSubsystem().PasteBindings( TEXT( "This text holds no binding" ), FMovieScenePasteBindingsParams(), PastedBindings );

    TestFalse( TEXT( "Pasting bindings is refused when no Epos sequence is opened in a Sequencer" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "No epos sequence is open in Sequencer" ) );

    return true;
}

//---
// Subsystem: folders

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopiedFolderIsPastedInAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopiedFolderIsPastedInAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopiedFolderIsPastedInAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    if( !Opened.Clipboard.IsIsolated() )
    {
        AddError( TEXT( "The in-process clipboard of the engine is not in use: the test, which would write the clipboard of the system, cannot run" ) );
        return true;
    }
    TArray<UMovieSceneFolder*> CopiedFolders;
    CopiedFolders.Add( AddSubsystemTestRootFolder( Opened.FocusedShot, TEXT( "Storyboard" ) ) );
    UEposSequenceEditorSubsystem& Subsystem = GetSubsystemTestSubsystem();

    FString FoldersText;
    FString ObjectsText;
    FString TracksText;
    Subsystem.CopyFolders( CopiedFolders, FoldersText, ObjectsText, TracksText );
    if( FoldersText.IsEmpty() )
    {
        AddError( TEXT( "The copy of the folder gave no text: nothing can be pasted" ) );
        return true;
    }
    TArray<UMovieSceneFolder*> PastedFolders;
    const bool bPasted = Subsystem.PasteFolders( FoldersText, FMovieScenePasteFoldersParams( Opened.OtherShot ), PastedFolders );

    TestTrue( TEXT( "The text of a copied folder is pasted in another shot" ), bPasted );
    const TArrayView<UMovieSceneFolder* const> DestinationRootFolders = Opened.OtherShot->GetMovieScene()->GetRootFolders();
    if( TestEqual( TEXT( "The destination shot, which had no folder, has 1 root folder after the paste" ), DestinationRootFolders.Num(), 1 ) )
    {
        TestEqual( TEXT( "The pasted folder has the name of the copied folder" ), DestinationRootFolders[0]->GetFolderName(), FName( TEXT( "Storyboard" ) ) );
    }
    if( TestEqual( TEXT( "The paste returns 1 folder" ), PastedFolders.Num(), 1 ) && DestinationRootFolders.Num() == 1 )
    {
        TestTrue( TEXT( "The folder returned by the paste is the root folder of the destination shot" ), PastedFolders[0] == DestinationRootFolders[0] );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyFoldersAcceptsAFolderNestedInAnotherFolderTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyFoldersAcceptsAFolderNestedInAnotherFolder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyFoldersAcceptsAFolderNestedInAnotherFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    if( !Opened.Clipboard.IsIsolated() )
    {
        AddError( TEXT( "The in-process clipboard of the engine is not in use: the test, which would write the clipboard of the system, cannot run" ) );
        return true;
    }
    UMovieSceneFolder* OuterFolder = AddSubsystemTestRootFolder( Opened.FocusedShot, TEXT( "Outer" ) );
    UMovieSceneFolder* InnerFolder = NewObject<UMovieSceneFolder>( Opened.FocusedShot->GetMovieScene(), NAME_None, RF_Transactional );
    InnerFolder->SetFolderName( TEXT( "Inner" ) );
    OuterFolder->AddChildFolder( InnerFolder );
    TArray<UMovieSceneFolder*> CopiedFolders;
    CopiedFolders.Add( InnerFolder );
    UEposSequenceEditorSubsystem& Subsystem = GetSubsystemTestSubsystem();

    FString FoldersText;
    FString ObjectsText;
    FString TracksText;
    Subsystem.CopyFolders( CopiedFolders, FoldersText, ObjectsText, TracksText );
    // A refused copy gives no text: pasting an empty text would paste the content of the clipboard instead
    if( FoldersText.IsEmpty() )
    {
        AddError( TEXT( "The copy of the folder gave no text: nothing can be pasted" ) );
        return true;
    }
    TArray<UMovieSceneFolder*> PastedFolders;
    Subsystem.PasteFolders( FoldersText, FMovieScenePasteFoldersParams( Opened.OtherShot ), PastedFolders );

    const TArrayView<UMovieSceneFolder* const> DestinationRootFolders = Opened.OtherShot->GetMovieScene()->GetRootFolders();
    if( TestEqual( TEXT( "The folder copied from inside another folder gives 1 root folder to the destination shot" ), DestinationRootFolders.Num(), 1 ) )
    {
        TestEqual( TEXT( "The pasted folder has the name of the nested folder" ), DestinationRootFolders[0]->GetFolderName(), FName( TEXT( "Inner" ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyFoldersRefusesAFolderOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyFoldersRefusesAFolderOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyFoldersRefusesAFolderOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    TArray<UMovieSceneFolder*> CopiedFolders;
    CopiedFolders.Add( AddSubsystemTestRootFolder( Opened.OtherShot, TEXT( "Storyboard" ) ) );
    FTestSubsystemScriptErrors ScriptErrors;

    FString FoldersText;
    FString ObjectsText;
    FString TracksText;
    GetSubsystemTestSubsystem().CopyFolders( CopiedFolders, FoldersText, ObjectsText, TracksText );

    TestTrue( TEXT( "No folder text is given for a folder of a shot which is not the focused one" ), FoldersText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All folders must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyFoldersRefusesAFolderOutsideTheFolderTreeTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyFoldersRefusesAFolderOutsideTheFolderTree", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyFoldersRefusesAFolderOutsideTheFolderTreeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    // Owned by the movie scene of the focused shot, but neither a root folder nor inside one
    UMovieSceneFolder* LooseFolder = NewObject<UMovieSceneFolder>( Opened.FocusedShot->GetMovieScene(), NAME_None, RF_Transactional );
    LooseFolder->SetFolderName( TEXT( "Loose" ) );
    TArray<UMovieSceneFolder*> CopiedFolders;
    CopiedFolders.Add( LooseFolder );
    FTestSubsystemScriptErrors ScriptErrors;

    FString FoldersText;
    FString ObjectsText;
    FString TracksText;
    GetSubsystemTestSubsystem().CopyFolders( CopiedFolders, FoldersText, ObjectsText, TracksText );

    TestTrue( TEXT( "No folder text is given for a folder which is not in the folders of the focused shot" ), FoldersText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All folders must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyFoldersRefusesAFolderOfTheRootWhileASubSequenceIsFocusedTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyFoldersRefusesAFolderOfTheRootWhileASubSequenceIsFocused", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyFoldersRefusesAFolderOfTheRootWhileASubSequenceIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemClipboard Clipboard;
    FTestBoardHierarchy Hierarchy( 1 );
    if( !Hierarchy.IsBuilt() )
    {
        AddError( FString::Printf( TEXT( "The hierarchy of 1 board is not built (%s): the test cannot run" ), *Hierarchy.GetBuildFailure() ) );
        return true;
    }
    if( !Hierarchy.FocusSection( 0 ) )
    {
        AddError( TEXT( "The shot played by the root board is not focused: the test cannot run" ) );
        return true;
    }
    TArray<UMovieSceneFolder*> CopiedFolders;
    CopiedFolders.Add( AddSubsystemTestRootFolder( Hierarchy.GetRootBoard(), TEXT( "Storyboard" ) ) );
    FTestSubsystemScriptErrors ScriptErrors;

    FString FoldersText;
    FString ObjectsText;
    FString TracksText;
    GetSubsystemTestSubsystem().CopyFolders( CopiedFolders, FoldersText, ObjectsText, TracksText );

    TestTrue( TEXT( "No folder text is given for a folder of the root board while its shot is the focused sequence" ), FoldersText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All folders must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteFoldersRefusesAMissingDestinationSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteFoldersRefusesAMissingDestinationSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteFoldersRefusesAMissingDestinationSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneFolder*> PastedFolders;
    const bool bPasted = GetSubsystemTestSubsystem().PasteFolders( TEXT( "This text holds no folder" ), FMovieScenePasteFoldersParams(), PastedFolders );

    TestFalse( TEXT( "Pasting folders is refused without destination sequence" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "A destination sequence is required" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteFoldersRefusesAReadOnlyDestinationTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteFoldersRefusesAReadOnlyDestination", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteFoldersRefusesAReadOnlyDestinationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->GetMovieScene()->SetReadOnly( true );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneFolder*> PastedFolders;
    const bool bPasted = GetSubsystemTestSubsystem().PasteFolders( TEXT( "This text holds no folder" ), FMovieScenePasteFoldersParams( Shot ), PastedFolders );

    TestFalse( TEXT( "Pasting folders is refused in a shot whose movie scene is read-only" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The epos sequence is read-only" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteFoldersRefusesAParentFolderOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteFoldersRefusesAParentFolderOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteFoldersRefusesAParentFolderOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* DestinationShot = Sequences.CreateShot();
    UShotSequence* OtherShot = Sequences.CreateShot();
    UMovieSceneFolder* OtherFolder = AddSubsystemTestRootFolder( OtherShot, TEXT( "Storyboard" ) );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneFolder*> PastedFolders;
    const bool bPasted = GetSubsystemTestSubsystem().PasteFolders( TEXT( "This text holds no folder" ), FMovieScenePasteFoldersParams( DestinationShot, OtherFolder ), PastedFolders );

    TestFalse( TEXT( "Pasting folders is refused under a parent folder of a shot which is not the destination" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The parent folder must belong to the destination epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteFoldersOfATextWithoutFolderRaisesAnErrorTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteFoldersOfATextWithoutFolderRaisesAnError", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteFoldersOfATextWithoutFolderRaisesAnErrorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneFolder*> PastedFolders;
    const bool bPasted = GetSubsystemTestSubsystem().PasteFolders( TEXT( "This text holds no folder" ), FMovieScenePasteFoldersParams( Shot ), PastedFolders );

    TestFalse( TEXT( "Pasting a text which holds no folder pastes nothing" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "No folders were pasted. Check the destination and clipboard text." ) );

    return true;
}

//---
// Subsystem: sections

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopySectionsRefusesASectionOutsideAnySequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopySectionsRefusesASectionOutsideAnySequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopySectionsRefusesASectionOutsideAnySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemClipboard Clipboard;
    TArray<UMovieSceneSection*> CopiedSections;
    CopiedSections.Add( NewObject<UMovieSceneSubSection>( GetTransientPackage(), NAME_None, RF_Transient ) );
    FTestSubsystemScriptErrors ScriptErrors;

    FString ExportedText;
    GetSubsystemTestSubsystem().CopySections( CopiedSections, ExportedText );

    TestTrue( TEXT( "No text is given for a section which is in no sequence" ), ExportedText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "A valid epos sequence is required" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopySectionsAcceptsASectionOfAReadOnlySequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopySectionsAcceptsASectionOfAReadOnlySequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopySectionsAcceptsASectionOfAReadOnlySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemClipboard Clipboard;
    if( !Clipboard.IsIsolated() )
    {
        AddError( TEXT( "The in-process clipboard of the engine is not in use: the test, which would write the clipboard of the system, cannot run" ) );
        return true;
    }
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneSubSection* Section = FTestSequences::AddSection( Board, Sequences.CreateShot(), 0, 24 );
    if( !TestNotNull( TEXT( "The section of the board is created" ), Section ) )
    {
        return false;
    }
    Board->GetMovieScene()->SetReadOnly( true );
    TArray<UMovieSceneSection*> CopiedSections;
    CopiedSections.Add( Section );

    FString ExportedText;
    GetSubsystemTestSubsystem().CopySections( CopiedSections, ExportedText );

    TestTrue( TEXT( "The text given for the section of a board whose movie scene is read-only names the copied section" ), ExportedText.Contains( Section->GetName() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteSectionsRefusesParamsWithoutDestinationTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteSectionsRefusesParamsWithoutDestination", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteSectionsRefusesParamsWithoutDestinationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // A null track is no destination
    UMovieSceneTrack* NullTrack = nullptr;
    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.Tracks.Add( NullTrack );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneSection*> PastedSections;
    const bool bPasted = GetSubsystemTestSubsystem().PasteSections( TEXT( "This text holds no section" ), PasteParams, PastedSections );

    TestFalse( TEXT( "Pasting sections is refused when the only destination track is null" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "A destination track or decoration is required" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteSectionsRefusesAnEmptyDecorationTargetTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteSectionsRefusesAnEmptyDecorationTarget", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteSectionsRefusesAnEmptyDecorationTargetTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.DecorationTargets.AddDefaulted();
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneSection*> PastedSections;
    const bool bPasted = GetSubsystemTestSubsystem().PasteSections( TEXT( "This text holds no section" ), PasteParams, PastedSections );

    TestFalse( TEXT( "Pasting sections is refused for a decoration target which has neither container nor decoration" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "A decoration target requires a container or a decoration" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteSectionsRefusesATrackWhichIsNotInItsSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteSectionsRefusesATrackWhichIsNotInItsSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteSectionsRefusesATrackWhichIsNotInItsSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    // Owned by the movie scene of the board, but never added to its tracks
    UMovieSceneTrack* LooseTrack = NewObject<UMovieSceneCinematicBoardTrack>( Board->GetMovieScene(), NAME_None, RF_Transactional );
    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.Tracks.Add( LooseTrack );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneSection*> PastedSections;
    const bool bPasted = GetSubsystemTestSubsystem().PasteSections( TEXT( "This text holds no section" ), PasteParams, PastedSections );

    TestFalse( TEXT( "Pasting sections is refused on a track which is not one of the tracks of its board" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The track must belong to its epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteSectionsRefusesATrackOfAReadOnlySequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteSectionsRefusesATrackOfAReadOnlySequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteSectionsRefusesATrackOfAReadOnlySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    Board->GetMovieScene()->SetReadOnly( true );
    UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );
    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.Tracks.Add( BoardTrack );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneSection*> PastedSections;
    const bool bPasted = GetSubsystemTestSubsystem().PasteSections( TEXT( "This text holds no section" ), PasteParams, PastedSections );

    TestFalse( TEXT( "Pasting sections is refused on the board track of a board whose movie scene is read-only" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The epos sequence is read-only" ) );

    return true;
}

//---
// Subsystem: tracks

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyTracksRefusesATrackWhichIsNotInItsSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyTracksRefusesATrackWhichIsNotInItsSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyTracksRefusesATrackWhichIsNotInItsSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemClipboard Clipboard;
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    // Owned by the movie scene of the board, but never added to its tracks
    TArray<UMovieSceneTrack*> CopiedTracks;
    CopiedTracks.Add( NewObject<UMovieSceneCinematicBoardTrack>( Board->GetMovieScene(), NAME_None, RF_Transactional ) );
    FTestSubsystemScriptErrors ScriptErrors;

    FString ExportedText;
    GetSubsystemTestSubsystem().CopyTracks( CopiedTracks, TArray<UMovieSceneFolder*>(), ExportedText );

    TestTrue( TEXT( "No text is given for a track which is not one of the tracks of its board" ), ExportedText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The track must belong to its epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyTracksRefusesATrackOutsideTheMovieSceneOfItsSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyTracksRefusesATrackOutsideTheMovieSceneOfItsSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyTracksRefusesATrackOutsideTheMovieSceneOfItsSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemClipboard Clipboard;
    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    // Owned by the board itself, not by its movie scene
    TArray<UMovieSceneTrack*> CopiedTracks;
    CopiedTracks.Add( NewObject<UMovieSceneCinematicBoardTrack>( Board, NAME_None, RF_Transactional ) );
    FTestSubsystemScriptErrors ScriptErrors;

    FString ExportedText;
    GetSubsystemTestSubsystem().CopyTracks( CopiedTracks, TArray<UMovieSceneFolder*>(), ExportedText );

    TestTrue( TEXT( "No text is given for a track of a board which is not in the movie scene of the board" ), ExportedText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The clipboard object must belong to its epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteTracksRefusesParamsWithoutDestinationTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteTracksRefusesParamsWithoutDestination", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteTracksRefusesParamsWithoutDestinationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneTrack*> PastedTracks;
    const bool bPasted = GetSubsystemTestSubsystem().PasteTracks( TEXT( "This text holds no track" ), FMovieScenePasteTracksParams(), PastedTracks );

    TestFalse( TEXT( "Pasting tracks is refused with neither destination sequence nor destination binding" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "A destination sequence or binding is required" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteTracksRefusesABindingUnknownToItsSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteTracksRefusesABindingUnknownToItsSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteTracksRefusesABindingUnknownToItsSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    // The shot has no binding at all
    FMovieScenePasteTracksParams PasteParams;
    PasteParams.Bindings.Add( FMovieSceneBindingProxy( FGuid( 1, 2, 3, 4 ), Shot ) );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneTrack*> PastedTracks;
    const bool bPasted = GetSubsystemTestSubsystem().PasteTracks( TEXT( "This text holds no track" ), PasteParams, PastedTracks );

    TestFalse( TEXT( "Pasting tracks is refused on a binding its shot does not hold" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The destination binding must belong to its epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteTracksRefusesADestinationFolderOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteTracksRefusesADestinationFolderOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteTracksRefusesADestinationFolderOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* DestinationShot = Sequences.CreateShot();
    UShotSequence* OtherShot = Sequences.CreateShot();
    FMovieScenePasteTracksParams PasteParams( DestinationShot );
    UMovieSceneFolder* OtherFolder = AddSubsystemTestRootFolder( OtherShot, TEXT( "Storyboard" ) );
    PasteParams.Folders.Add( OtherFolder );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<UMovieSceneTrack*> PastedTracks;
    const bool bPasted = GetSubsystemTestSubsystem().PasteTracks( TEXT( "This text holds no track" ), PasteParams, PastedTracks );

    TestFalse( TEXT( "Pasting tracks is refused with a destination folder of a shot which is not the destination" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All destination folders must belong to the destination epos sequence" ) );

    return true;
}

//---
// Subsystem: bindings

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyBindingsRefusesABindingOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyBindingsRefusesABindingOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyBindingsRefusesABindingOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    const FGuid OtherBinding = Opened.OtherShot->GetMovieScene()->AddPossessable( TEXT( "TestActor" ), AActor::StaticClass() );
    TArray<FMovieSceneBindingProxy> CopiedBindings;
    CopiedBindings.Add( FMovieSceneBindingProxy( OtherBinding, Opened.OtherShot ) );
    FTestSubsystemScriptErrors ScriptErrors;

    FString ExportedText;
    GetSubsystemTestSubsystem().CopyBindings( CopiedBindings, TArray<UMovieSceneFolder*>(), ExportedText );

    TestTrue( TEXT( "No text is given for a binding of a shot which is not the focused one" ), ExportedText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All copied bindings must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCopyBindingsRefusesABindingUnknownToTheFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CopyBindingsRefusesABindingUnknownToTheFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCopyBindingsRefusesABindingUnknownToTheFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    // The focused shot has no binding at all
    TArray<FMovieSceneBindingProxy> CopiedBindings;
    CopiedBindings.Add( FMovieSceneBindingProxy( FGuid( 1, 2, 3, 4 ), Opened.FocusedShot ) );
    FTestSubsystemScriptErrors ScriptErrors;

    FString ExportedText;
    GetSubsystemTestSubsystem().CopyBindings( CopiedBindings, TArray<UMovieSceneFolder*>(), ExportedText );

    TestTrue( TEXT( "No text is given for a binding the focused shot does not hold" ), ExportedText.IsEmpty() );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All copied bindings must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteBindingsRefusesAReadOnlyFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteBindingsRefusesAReadOnlyFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteBindingsRefusesAReadOnlyFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    Opened.FocusedShot->GetMovieScene()->SetReadOnly( true );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<FMovieSceneBindingProxy> PastedBindings;
    const bool bPasted = GetSubsystemTestSubsystem().PasteBindings( TEXT( "This text holds no binding" ), FMovieScenePasteBindingsParams(), PastedBindings );

    TestFalse( TEXT( "Pasting bindings is refused when the movie scene of the focused shot is read-only" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The epos sequence is read-only" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteBindingsRefusesADestinationBindingOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteBindingsRefusesADestinationBindingOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteBindingsRefusesADestinationBindingOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    const FGuid OtherBinding = Opened.OtherShot->GetMovieScene()->AddPossessable( TEXT( "TestActor" ), AActor::StaticClass() );
    FMovieScenePasteBindingsParams PasteParams;
    PasteParams.Bindings.Add( FMovieSceneBindingProxy( OtherBinding, Opened.OtherShot ) );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<FMovieSceneBindingProxy> PastedBindings;
    const bool bPasted = GetSubsystemTestSubsystem().PasteBindings( TEXT( "This text holds no binding" ), PasteParams, PastedBindings );

    TestFalse( TEXT( "Pasting bindings is refused on a destination binding of a shot which is not the focused one" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All destination bindings must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteBindingsRefusesAParentFolderOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteBindingsRefusesAParentFolderOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteBindingsRefusesAParentFolderOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    FMovieScenePasteBindingsParams PasteParams;
    PasteParams.ParentFolder = AddSubsystemTestRootFolder( Opened.OtherShot, TEXT( "Storyboard" ) );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<FMovieSceneBindingProxy> PastedBindings;
    const bool bPasted = GetSubsystemTestSubsystem().PasteBindings( TEXT( "This text holds no binding" ), PasteParams, PastedBindings );

    TestFalse( TEXT( "Pasting bindings is refused under a parent folder of a shot which is not the focused one" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The parent folder must belong to the focused epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemPasteBindingsRefusesADestinationFolderOfAnotherSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.PasteBindingsRefusesADestinationFolderOfAnotherSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemPasteBindingsRefusesADestinationFolderOfAnotherSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    FMovieScenePasteBindingsParams PasteParams;
    UMovieSceneFolder* OtherFolder = AddSubsystemTestRootFolder( Opened.OtherShot, TEXT( "Storyboard" ) );
    PasteParams.Folders.Add( OtherFolder );
    FTestSubsystemScriptErrors ScriptErrors;

    TArray<FMovieSceneBindingProxy> PastedBindings;
    const bool bPasted = GetSubsystemTestSubsystem().PasteBindings( TEXT( "This text holds no binding" ), PasteParams, PastedBindings );

    TestFalse( TEXT( "Pasting bindings is refused with a destination folder of a shot which is not the focused one" ), bPasted );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "All destination folders must belong to the focused epos sequence" ) );

    return true;
}

//---
// Subsystem: actor references

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemFixActorReferencesRefusesAReadOnlyFocusedSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.FixActorReferencesRefusesAReadOnlyFocusedSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemFixActorReferencesRefusesAReadOnlyFocusedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    Opened.FocusedShot->GetMovieScene()->SetReadOnly( true );

    FTestSubsystemScriptErrors ScriptErrors;

    GetSubsystemTestSubsystem().FixActorReferences();

    // The refusal has no other observable effect than its scripting error
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The focused epos sequence is read-only" ) );

    return true;
}

//---
// Subsystem: active Sequencer (private UEposSequenceEditorSubsystem::GetActiveSequencer)

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemActiveSequencerIsTheCreatedSequencerFocusedOnAnEposSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.ActiveSequencerIsTheCreatedSequencerFocusedOnAnEposSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemActiveSequencerIsTheCreatedSequencerFocusedOnAnEposSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const UEposSequenceEditorSubsystem& Subsystem = GetSubsystemTestSubsystem();
    if( UEposSequenceEditorSubsystem::FTest::GetActiveSequencer( Subsystem ).IsValid() )
    {
        AddWarning( TEXT( "SKIPPED: a Sequencer of the editor is focused on an Epos sequence, the test needs none" ) );
        return true;
    }
    FTestSubsystemOpenedShot Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the shot of the test: the test cannot run" ) );
        return true;
    }
    // Without Sequencer in the Epos library, the active Sequencer can only come from the Sequencers the subsystem saw being created
    const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>() );

    const TSharedPtr<ISequencer> ActiveSequencer = UEposSequenceEditorSubsystem::FTest::GetActiveSequencer( Subsystem );

    TestTrue( TEXT( "The Sequencer created on a shot is the active one although the Epos library has no Sequencer" ), ActiveSequencer == Opened.TestSequencer->Sequencer );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemSequencerFocusedOnANonEposSequenceIsNotActiveTest, "Odyssey.Epos.SequenceEditor.Subsystem.SequencerFocusedOnANonEposSequenceIsNotActive", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemSequencerFocusedOnANonEposSequenceIsNotActiveTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const UEposSequenceEditorSubsystem& Subsystem = GetSubsystemTestSubsystem();
    if( UEposSequenceEditorSubsystem::FTest::GetActiveSequencer( Subsystem ).IsValid() )
    {
        AddWarning( TEXT( "SKIPPED: a Sequencer of the editor is focused on an Epos sequence, the test needs none" ) );
        return true;
    }
    FTestSubsystemLevelSequencer Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the level sequence of the test: the test cannot run" ) );
        return true;
    }
    // Without this Sequencer among the ones the subsystem saw being created, the subsystem would have no Sequencer to refuse
    if( !UEposSequenceEditorSubsystem::FTest::GetSequencers( Subsystem ).Contains( TWeakPtr<ISequencer>( Opened.TestSequencer->Sequencer ) ) )
    {
        AddError( TEXT( "The subsystem did not record the Sequencer of the test: the test cannot run" ) );
        return true;
    }

    const TSharedPtr<ISequencer> ActiveSequencer = UEposSequenceEditorSubsystem::FTest::GetActiveSequencer( Subsystem );

    TestFalse( TEXT( "No Sequencer is active while the only Sequencer created is focused on a level sequence" ), ActiveSequencer.IsValid() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemSequencerOfTheEposLibraryFocusedOnANonEposSequenceIsNotActiveTest, "Odyssey.Epos.SequenceEditor.Subsystem.SequencerOfTheEposLibraryFocusedOnANonEposSequenceIsNotActive", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemSequencerOfTheEposLibraryFocusedOnANonEposSequenceIsNotActiveTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const UEposSequenceEditorSubsystem& Subsystem = GetSubsystemTestSubsystem();
    if( UEposSequenceEditorSubsystem::FTest::GetActiveSequencer( Subsystem ).IsValid() )
    {
        AddWarning( TEXT( "SKIPPED: a Sequencer of the editor is focused on an Epos sequence, the test needs none" ) );
        return true;
    }
    FTestSubsystemLevelSequencer Opened;
    if( !Opened.IsBuilt() )
    {
        AddError( TEXT( "The Sequencer is not opened on the level sequence of the test: the test cannot run" ) );
        return true;
    }
    // The Sequencer of the Epos library is the one focused on the level sequence, as when the editor of the Epos sequences focuses a sequence of another kind
    const TGuardValue<TWeakPtr<ISequencer>> CurrentSequencerGuard( GetBlueprintLibraryCurrentSequencer(), TWeakPtr<ISequencer>( Opened.TestSequencer->Sequencer ) );

    const TSharedPtr<ISequencer> ActiveSequencer = UEposSequenceEditorSubsystem::FTest::GetActiveSequencer( Subsystem );

    TestFalse( TEXT( "No Sequencer is active while the Sequencer of the Epos library is focused on a level sequence" ), ActiveSequencer.IsValid() );

    return true;
}

//---
// Subsystem: ContainsFolder (cpp only)

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemContainsFolderRefusesANullMovieSceneTest, "Odyssey.Epos.SequenceEditor.Subsystem.ContainsFolderRefusesANullMovieScene", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemContainsFolderRefusesANullMovieSceneTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Owned by no movie scene: only the check of the movie scene itself refuses the call, not the comparison with the movie scene owning the folder
    const UMovieSceneFolder* Folder = CreateSubsystemTestFolderOutsideAnyMovieScene( TEXT( "Loose" ) );

    const bool bContained = CallContainsFolder( nullptr, Folder );

    TestFalse( TEXT( "A folder owned by no movie scene is not contained by a null movie scene" ), bContained );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemContainsFolderRefusesANullFolderTest, "Odyssey.Epos.SequenceEditor.Subsystem.ContainsFolderRefusesANullFolder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemContainsFolderRefusesANullFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    AddSubsystemTestRootFolder( Shot, TEXT( "Storyboard" ) );

    const bool bContained = CallContainsFolder( Shot->GetMovieScene(), nullptr );

    TestFalse( TEXT( "A null folder is not contained by the movie scene of a shot which has 1 root folder" ), bContained );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemContainsFolderFindsARootFolderBesideANullRootFolderTest, "Odyssey.Epos.SequenceEditor.Subsystem.ContainsFolderFindsARootFolderBesideANullRootFolder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemContainsFolderFindsARootFolderBesideANullRootFolderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    const UMovieSceneFolder* Folder = AddSubsystemTestRootFolder( Shot, TEXT( "Storyboard" ) );
    // Added after the folder: the root folders are read from the last one, so the null entry is read before the folder
    MovieScene->AddRootFolder( nullptr );
    if( MovieScene->GetRootFolders().Num() != 2 )
    {
        AddError( TEXT( "The movie scene of the shot does not have the folder and the null entry as root folders: the test cannot run" ) );
        return true;
    }

    const bool bContained = CallContainsFolder( MovieScene, Folder );

    TestTrue( TEXT( "A root folder is found in a movie scene whose root folders also hold a null entry" ), bContained );

    return true;
}

//---
// Subsystem: CanPasteSectionsInto (cpp only)

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCanPasteSectionsIntoAcceptsATrackOfItsSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CanPasteSectionsIntoAcceptsATrackOfItsSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCanPasteSectionsIntoAcceptsATrackOfItsSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );
    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.Tracks.Add( BoardTrack );
    FTestSubsystemScriptErrors ScriptErrors;

    const bool bCanPaste = CallCanPasteSectionsInto( PasteParams );

    TestTrue( TEXT( "The board track of a board is accepted as the destination of pasted sections" ), bCanPaste );
    TestEqual( TEXT( "No scripting error is raised for the board track of a board" ), ScriptErrors.Errors.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCanPasteSectionsIntoIgnoresANullTrackBesideATrackOfItsSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CanPasteSectionsIntoIgnoresANullTrackBesideATrackOfItsSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCanPasteSectionsIntoIgnoresANullTrackBesideATrackOfItsSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UBoardSequence* Board = Sequences.CreateBoard();
    UMovieSceneTrack* BoardTrack = FTestSequences::GetBoardTrack( Board );
    UMovieSceneTrack* NullTrack = nullptr;
    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.Tracks.Add( NullTrack );
    PasteParams.Tracks.Add( BoardTrack );
    FTestSubsystemScriptErrors ScriptErrors;

    const bool bCanPaste = CallCanPasteSectionsInto( PasteParams );

    TestTrue( TEXT( "A null track followed by the board track of a board is accepted as the destination of pasted sections" ), bCanPaste );
    TestEqual( TEXT( "No scripting error is raised for a null track followed by the board track of a board" ), ScriptErrors.Errors.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCanPasteSectionsIntoAcceptsADecorationTargetInsideOneSequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CanPasteSectionsIntoAcceptsADecorationTargetInsideOneSequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCanPasteSectionsIntoAcceptsADecorationTargetInsideOneSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    // No destination track: the decoration target is the only destination
    FMovieScenePasteSectionsParams PasteParams;
    FMovieScenePasteDecorationTarget& Target = PasteParams.DecorationTargets.AddDefaulted_GetRef();
    Target.Container = Shot->GetMovieScene();
    Target.PreferredDecoration = Shot;
    FTestSubsystemScriptErrors ScriptErrors;

    const bool bCanPaste = CallCanPasteSectionsInto( PasteParams );

    TestTrue( TEXT( "A decoration target whose container is the movie scene of a shot and whose decoration is this shot is accepted" ), bCanPaste );
    TestEqual( TEXT( "No scripting error is raised for a decoration target inside one shot" ), ScriptErrors.Errors.Num(), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCanPasteSectionsIntoRefusesADecorationTargetOverTwoSequencesTest, "Odyssey.Epos.SequenceEditor.Subsystem.CanPasteSectionsIntoRefusesADecorationTargetOverTwoSequences", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCanPasteSectionsIntoRefusesADecorationTargetOverTwoSequencesTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* ContainerShot = Sequences.CreateShot();
    UShotSequence* DecorationShot = Sequences.CreateShot();
    FMovieScenePasteSectionsParams PasteParams;
    FMovieScenePasteDecorationTarget& Target = PasteParams.DecorationTargets.AddDefaulted_GetRef();
    Target.Container = ContainerShot->GetMovieScene();
    Target.PreferredDecoration = DecorationShot;
    FTestSubsystemScriptErrors ScriptErrors;

    const bool bCanPaste = CallCanPasteSectionsInto( PasteParams );

    TestFalse( TEXT( "A decoration target whose container is in a shot and whose decoration is another shot is refused" ), bCanPaste );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The decoration target must belong to its epos sequence" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCanPasteSectionsIntoRefusesADecorationContainerOfAReadOnlySequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CanPasteSectionsIntoRefusesADecorationContainerOfAReadOnlySequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCanPasteSectionsIntoRefusesADecorationContainerOfAReadOnlySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = Shot->GetMovieScene();
    MovieScene->SetReadOnly( true );
    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.DecorationTargets.AddDefaulted_GetRef().Container = MovieScene;
    FTestSubsystemScriptErrors ScriptErrors;

    const bool bCanPaste = CallCanPasteSectionsInto( PasteParams );

    TestFalse( TEXT( "A decoration target whose container is the read-only movie scene of a shot is refused" ), bCanPaste );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "The epos sequence is read-only" ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemCanPasteSectionsIntoRefusesADecorationOutsideAnySequenceTest, "Odyssey.Epos.SequenceEditor.Subsystem.CanPasteSectionsIntoRefusesADecorationOutsideAnySequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemCanPasteSectionsIntoRefusesADecorationOutsideAnySequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FMovieScenePasteSectionsParams PasteParams;
    PasteParams.DecorationTargets.AddDefaulted_GetRef().PreferredDecoration = CreateSubsystemTestFolderOutsideAnyMovieScene( TEXT( "Loose" ) );
    FTestSubsystemScriptErrors ScriptErrors;

    const bool bCanPaste = CallCanPasteSectionsInto( PasteParams );

    TestFalse( TEXT( "A decoration target whose decoration is an object which is in no sequence is refused" ), bCanPaste );
    TestSubsystemTestScriptError( *this, ScriptErrors, TEXT( "A valid epos sequence is required" ) );

    return true;
}

//---
// Subsystem: RaisePasteErrors (cpp only)

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSubsystemRaisePasteErrorsRaisesEachErrorOfThePasteTest, "Odyssey.Epos.SequenceEditor.Subsystem.RaisePasteErrorsRaisesEachErrorOfThePaste", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSubsystemRaisePasteErrorsRaisesEachErrorOfThePasteTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    TArray<FNotificationInfo> PasteErrors;
    PasteErrors.Add( FNotificationInfo( FText::FromString( TEXT( "The first section cannot be pasted" ) ) ) );
    PasteErrors.Add( FNotificationInfo( FText::FromString( TEXT( "The second section cannot be pasted" ) ) ) );
    FTestSubsystemScriptErrors ScriptErrors;

    CallRaisePasteErrors( PasteErrors, TEXT( "sections" ) );

    // The generic 'No sections were pasted...' error is not added to the errors of the paste
    if( TestEqual( TEXT( "2 errors of the paste raise 2 scripting errors" ), ScriptErrors.Errors.Num(), 2 ) )
    {
        TestEqual( TEXT( "The first scripting error is the text of the first error of the paste" ), ScriptErrors.Errors[0], FString( TEXT( "The first section cannot be pasted" ) ) );
        TestEqual( TEXT( "The second scripting error is the text of the second error of the paste" ), ScriptErrors.Errors[1], FString( TEXT( "The second section cannot be pasted" ) ) );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
