// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the settings of the Epos sequence editor (Private/Settings), of the registrations of the module (Private/EposSequenceEditorModule.cpp),
// of the asset definitions of the boards and of the shots (Private/Board, Private/Shot), of the factory of the notes (Private/Note)
// and of the names the other files look up in the style of the module (Private/Styles).

#include "AssetDefinition.h"
#include "AssetDefinitionRegistry.h"
#include "AssetRegistry/AssetData.h"
#include "Containers/ArrayView.h"
#include "Editor.h"
#include "Engine/DeveloperSettings.h"
#include "Factories/Factory.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "IDetailTreeNode.h"
#include "ILevelEditor.h"
#include "IMovieRendererInterface.h"
#include "IPropertyRowGenerator.h"
#include "IPropertyTypeCustomization.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "ISettingsCategory.h"
#include "ISettingsContainer.h"
#include "ISettingsModule.h"
#include "ISettingsSection.h"
#include "LevelEditor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FeedbackContext.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "MovieSceneSequence.h"
#include "PropertyEditorDelegates.h"
#include "PropertyEditorModule.h"
#include "PropertyHandle.h"
#include "Sections/MovieSceneSubSection.h"
#include "Sequencer/EditModeAnimationUtil.h"
#include "SequencerSettings.h"
#include "Styling/ISlateStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateIconFinder.h"
#include "Styling/SlateStyleRegistry.h"
#include "Styling/SlateTypes.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Textures/SlateIcon.h"
#include "Toolkits/IToolkit.h"
#include "Toolkits/ToolkitManager.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "ViewportTypeDefinition.h"

#include "Board/AssetDefinition_BoardSequence.h"
#include "Board/BoardSequence.h"
#include "EposMovieSceneSequence.h"
#include "EposSequenceEditorCommands.h"
#include "EposSequenceEditorModule.h"
#include "EposSequenceEditorToolkit.h"
#include "Export/ExportSequencerRenderer.h"
#include "Export/ImageSequence/ExportImageSequenceSettings.h"
#include "Import/ImportImageSequenceSettings.h"
#include "Note/StoryNoteFactoryNew.h"
#include "PatternKeywordList.h"
#include "Render/EposSequencePipelineRenderer.h"
#include "Settings/EposSequenceEditorSettings.h"
#include "Settings/EposSequenceEditorSettingsCustomization.h"
#include "Shot/AssetDefinition_ShotSequence.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Styles/EposSequenceEditorStyle.h"
#include "Tests/Access/EposSequenceEditorTestAccess_EposSequenceEditorModule.h"
#include "Tests/Access/EposSequenceEditorTestAccess_InfoBarCustomization.h"
#include "Tests/EposSequenceEditorTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of the parents of the opened sequence;
// - EPOS-BUG-052: a keyword used twice, an unbalanced brace and the case of the keywords in a pattern;
// - EPOS-BUG-055: two Sequencers on Epos sequences at once (a second editor opened while one is opened on another root);
// - EPOS-BUG-076, EPOS-BUG-078: an editor destroyed without being closed, the viewport toolbar extension removed by the closing;
// - EPOS-BUG-079: the editor found for the root asset taken as an Epos editor without check, when another kind of editor has the asset opened;
// - EPOS-BUG-082: the customization of the info bar settings on a handle which maps to no object or to several ones
//   (FInfoBarCustomization::GetEditStruct is only tested on a handle which maps to one object);
// - EPOS-BUG-320: the dead setting of the section of the Sequencer settings read from Config/BaseOdyssey.ini.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/**
 * Opens board and shot assets through their asset definition, like the content browser does on a double click,
 * and gives back to the level editor what the opened editors changed.
 *
 * The asset definition creates the real editor of the Epos sequences (FEposSequenceEditorToolkit), hosted by the first level editor.
 * On destruction, like FTestSequenceEditorToolkit: the editors of the given sequences are closed through the asset editor subsystem,
 * then the type of the level viewports, the settings of the Sequencer of the Epos sequence editor (in memory), its movie renderer,
 * the actors of the world of the editor, the selection and the transactions are restored.
 *
 * How to use it: declare it after FTestSequences, whose sequences are created as ETestSequenceKind::InMemoryAsset
 * (the asset definitions look for the parents of the opened sequence).
 *
 * Limits: those of FTestSequenceEditorToolkit. Never together with another fixture opening a Sequencer (EPOS-BUG-055).
 */
struct FTestSettingsModuleAssetOpening
{
    FTestSettingsModuleAssetOpening()
        : SequencerSettings( USequencerSettingsContainer::GetOrCreate<USequencerSettings>( TEXT( "EposSequencerEditor" ) ) )
        , SequencerSettingsGuard( SequencerSettings )
        , PreviousMovieRendererName( SequencerSettings->GetMovieRendererName() )
    {
    }

    ~FTestSettingsModuleAssetOpening()
    {
        UAssetEditorSubsystem* AssetEditorSubsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
        for( UEposMovieSceneSequence* Sequence : SequencesToClose )
        {
            AssetEditorSubsystem->CloseAllEditorsForAsset( Sequence );
        }

        // Saves the section of the settings, like the editor did when it forced its renderer
        if( SequencerSettings->GetMovieRendererName() != PreviousMovieRendererName )
        {
            SequencerSettings->SetMovieRendererName( PreviousMovieRendererName );
        }
    }

    FTestSettingsModuleAssetOpening( const FTestSettingsModuleAssetOpening& ) = delete;
    FTestSettingsModuleAssetOpening& operator=( const FTestSettingsModuleAssetOpening& ) = delete;

    /**
     * Ask an asset definition to open a sequence for edition inside the first level editor.
     *
     * @param Definition    The asset definition of the class of the sequence.
     * @param Sequence      The board or shot to open.
     * @param RootSequence  The sequence expected to be the root of the opened editor: its editors, and the ones of Sequence, are closed on destruction.
     * @return              Whether the definition was asked: false without level editor.
     */
    bool Open( const UAssetDefinition& Definition, UEposMovieSceneSequence* Sequence, UEposMovieSceneSequence* RootSequence )
    {
        const TSharedPtr<ILevelEditor> LevelEditor = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) ).GetFirstLevelEditor();
        if( !LevelEditor.IsValid() || !Sequence || !RootSequence )
        {
            return false;
        }

        SequencesToClose.AddUnique( Sequence );
        SequencesToClose.AddUnique( RootSequence );

        const FAssetData AssetData( Sequence );
        FAssetOpenArgs OpenArgs;
        OpenArgs.Assets = TConstArrayView<FAssetData>( &AssetData, 1 );
        OpenArgs.OpenMethod = EAssetOpenMethod::Edit;
        OpenArgs.ToolkitHost = LevelEditor;
        Definition.OpenAssets( OpenArgs );

        return true;
    }

    /** Return the name of the kind of the editor opened on a sequence as its edited asset, or none when no editor is opened on it. */
    static FName GetEditorNameOf( const UEposMovieSceneSequence* Sequence )
    {
        const TSharedPtr<IToolkit> Toolkit = FToolkitManager::Get().FindEditorForAsset( Sequence );

        return Toolkit.IsValid() ? Toolkit->GetToolkitFName() : FName();
    }

    /** Return the number of editors opened on a sequence as their edited asset. */
    static int32 GetEditorCountOf( UEposMovieSceneSequence* Sequence )
    {
        return GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->FindEditorsForAsset( Sequence ).Num();
    }

    /** Return the sequence focused in the Sequencer of the Epos editor opened on a root sequence, or null without such an editor. */
    static UMovieSceneSequence* GetFocusedSequenceOfTheEditorOf( const UEposMovieSceneSequence* RootSequence )
    {
        const TSharedPtr<IToolkit> Toolkit = FToolkitManager::Get().FindEditorForAsset( RootSequence );
        if( !Toolkit.IsValid() || Toolkit->GetToolkitFName() != FName( TEXT( "EposSequenceEditor" ) ) )
        {
            return nullptr;
        }

        const TSharedPtr<ISequencer> Sequencer = StaticCastSharedPtr<FEposSequenceEditorToolkit>( Toolkit )->GetSequencer();

        return Sequencer.IsValid() ? Sequencer->GetFocusedMovieSceneSequence() : nullptr;
    }

private:
    /** The settings of the Sequencer of the Epos sequence editor: the editor gives no way to use another object. */
    USequencerSettings* SequencerSettings;

    /** Restores the settings of the Sequencer of the Epos sequence editor, in memory. */
    FTestObjectPropertiesGuard SequencerSettingsGuard;

    /** The movie renderer of the settings when the fixture was created. */
    FString PreviousMovieRendererName;

    /** Restores the type of the level viewports: destroyed after the editors are closed. */
    FTestLevelViewportTypes LevelViewportTypes;

    /** Restores the world of the editor and the selection: destroyed after the editors are closed. */
    FTestEditorWorldScope WorldScope;

    /** The sequences whose editors are closed on destruction: owned by the FTestSequences of the test. */
    TArray<UEposMovieSceneSequence*> SequencesToClose;
};

/**
 * Boards and shots opened through their asset definition, two boards deep, as in-memory assets
 * (the root board is found as the parent of the inner board and of the shot it plays):
 *
 *   RootBoard:   [0, 24) InnerBoard    [24, 48) Shot
 *   InnerBoard:  [0, 24) LeafShot
 *
 * Same shape and same building order as the storyboard of the tests of the editor of the Epos sequences (FTestToolkitNestedBoards),
 * whose sequences are transient: the inner board plays a shot and has its duration before a section plays it.
 */
struct FTestSettingsModuleStoryboard
{
    FTestSettingsModuleStoryboard()
    {
        LeafShot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
        InnerBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
        RootBoard = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );

        // The inner board is complete before a section plays it
        LeafShotSection = FTestSequences::AddSection( InnerBoard, LeafShot, 0, 24 );
        InnerBoard->Resize( FramesToTicks( 24 ) );

        InnerBoardSection = FTestSequences::AddSection( RootBoard, InnerBoard, 0, 24 );
        ShotSection = FTestSequences::AddSection( RootBoard, Shot, 24, 24 );
        RootBoard->Resize( FramesToTicks( 48 ) );
    }

    FTestSettingsModuleStoryboard( const FTestSettingsModuleStoryboard& ) = delete;
    FTestSettingsModuleStoryboard& operator=( const FTestSettingsModuleStoryboard& ) = delete;

    /** Return whether the three sections are created. */
    bool IsBuilt() const
    {
        return LeafShotSection && InnerBoardSection && ShotSection;
    }

    FTestSequences Sequences;

    /** The board no board plays. */
    UBoardSequence* RootBoard = nullptr;

    /** The board played by the root board over its frames [0, 24). */
    UBoardSequence* InnerBoard = nullptr;

    /** The shot played by the root board over its frames [24, 48). */
    UShotSequence* Shot = nullptr;

    /** The shot played by the inner board over its frames [0, 24). */
    UShotSequence* LeafShot = nullptr;

    /** The section of the root board playing the inner board, or null if it is not created. */
    UMovieSceneSubSection* InnerBoardSection = nullptr;

    /** The section of the root board playing the shot, or null if it is not created. */
    UMovieSceneSubSection* ShotSection = nullptr;

    /** The section of the inner board playing the leaf shot, or null if it is not created. */
    UMovieSceneSubSection* LeafShotSection = nullptr;
};

/** Return the brush of a name set by the style of the Epos sequence editor or by its parent style, or null when none has this name. */
static const FSlateBrush*
FindSettingsModuleStyleBrush( const TCHAR* BrushName )
{
    return FEposSequenceEditorStyle::Get().GetOptionalBrush( FName( BrushName ), nullptr, nullptr );
}

/** Return the module of the Epos sequence editor, or null when it is not loaded. */
static FEposSequenceEditorModule*
FindSettingsModuleEposSequenceEditorModule()
{
    return FModuleManager::GetModulePtr<FEposSequenceEditorModule>( FName( TEXT( "EposSequenceEditor" ) ) );
}

/**
 * Return the handle of the property UEposSequenceEditorSettings::InfoBarSettings from the rows a details panel builds, or null when no row leads to it.
 *
 * The customization of the struct gives no header, so the row of the struct is not shown:
 * the handle is taken as the parent of one of its inner rows (or from the row of the struct, should it be shown).
 * The categories and the groups are searched; the rows under a property are not.
 *
 * @param RowGenerator  The generator of the rows, already given the settings objects.
 */
static TSharedPtr<IPropertyHandle>
FindSettingsModuleInfoBarSettingsHandle( const TSharedRef<IPropertyRowGenerator>& RowGenerator )
{
    TArray<TSharedRef<IDetailTreeNode>> NodesToVisit = RowGenerator->GetRootTreeNodes();
    while( NodesToVisit.Num() > 0 )
    {
        const TSharedRef<IDetailTreeNode> Node = NodesToVisit.Pop();

        const TSharedPtr<IPropertyHandle> Handle = Node->CreatePropertyHandle();
        const FProperty* Property = Handle.IsValid() ? Handle->GetProperty() : nullptr;
        if( Property )
        {
            if( Property->GetFName() == GET_MEMBER_NAME_CHECKED( UEposSequenceEditorSettings, InfoBarSettings ) )
            {
                return Handle;
            }

            const TSharedPtr<IPropertyHandle> ParentHandle = Handle->GetParentHandle();
            const FProperty* ParentProperty = ParentHandle.IsValid() ? ParentHandle->GetProperty() : nullptr;
            if( ParentProperty && ParentProperty->GetFName() == GET_MEMBER_NAME_CHECKED( UEposSequenceEditorSettings, InfoBarSettings ) )
            {
                return ParentHandle;
            }

            continue;
        }

        TArray<TSharedRef<IDetailTreeNode>> Children;
        Node->GetChildren( Children );
        NodesToVisit.Append( Children );
    }

    return nullptr;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Settings

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleSettingsAreInTheSectionTheSettingsCommandShowsTest, "Odyssey.Epos.SequenceEditor.Settings.SettingsAreInTheSectionTheSettingsCommandShows", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleSettingsAreInTheSectionTheSettingsCommandShowsTest::RunTest( const FString& Parameters )
{
    // The command 'OpenSequenceEditorSettings' shows the section "EposSequenceEditorSettings" of the category "Plugins" of the container "Editor" (EposSequenceEditorCommands.cpp)
    const UDeveloperSettings* Settings = GetDefault<UEposSequenceEditorSettings>();

    TestEqual( TEXT( "The settings of the Epos sequence editor are in the container of the editor settings" ), Settings->GetContainerName(), FName( TEXT( "Editor" ) ) );
    TestEqual( TEXT( "The settings of the Epos sequence editor are in the category of the plugins" ), Settings->GetCategoryName(), FName( TEXT( "Plugins" ) ) );
    TestEqual( TEXT( "The section of the settings of the Epos sequence editor has the name the settings command shows" ), Settings->GetSectionName(), FName( TEXT( "EposSequenceEditorSettings" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleInfoBarDefaultPatternTest, "Odyssey.Epos.SequenceEditor.InfoBarSettings.DefaultPatternShowsTheFramesOfTheStoryboardOfTheSequenceThenOfTheSubsequence", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleInfoBarDefaultPatternTest::RunTest( const FString& Parameters )
{
    const FInfoBarSettings InfoBarSettings;

    const FString ExpectedPattern = TEXT( "{current-frame.in-storyboard}\n" )
                                    TEXT( "{sequence.name} ({current-frame.in-sequence})\n" )
                                    TEXT( "{subsequence.name} ({current-frame.in-subsequence}) [{start-frame-of-subsequence.in-sequence}-{stop-frame-of-subsequence.in-sequence}]" );
    TestEqual( TEXT( "The default pattern of the info bar has one line for the storyboard, one for the sequence and one for the subsequence" ), InfoBarSettings.Pattern, ExpectedPattern );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleInfoBarAcceptsEachOfItsKeywordsTest, "Odyssey.Epos.SequenceEditor.InfoBarSettings.PatternAcceptsEachKeywordOfTheInfoBar", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleInfoBarAcceptsEachOfItsKeywordsTest::RunTest( const FString& Parameters )
{
    // The keywords a user may have saved in the pattern of the info bar
    const TCHAR* const Keywords[] = {
        TEXT( "{current-frame.in-storyboard}" ),
        TEXT( "{current-frame.in-sequence}" ),
        TEXT( "{current-frame.in-subsequence}" ),
        TEXT( "{start-frame-of-storyboard.in-storyboard}" ),
        TEXT( "{stop-frame-of-storyboard.in-storyboard}" ),
        TEXT( "{start-frame-of-sequence.in-storyboard}" ),
        TEXT( "{start-frame-of-sequence.in-sequence}" ),
        TEXT( "{stop-frame-of-sequence.in-storyboard}" ),
        TEXT( "{stop-frame-of-sequence.in-sequence}" ),
        TEXT( "{start-frame-of-subsequence.in-storyboard}" ),
        TEXT( "{start-frame-of-subsequence.in-sequence}" ),
        TEXT( "{start-frame-of-subsequence.in-subsequence}" ),
        TEXT( "{stop-frame-of-subsequence.in-storyboard}" ),
        TEXT( "{stop-frame-of-subsequence.in-sequence}" ),
        TEXT( "{stop-frame-of-subsequence.in-subsequence}" ),
        TEXT( "{storyboard.duration}" ),
        TEXT( "{storyboard.total-of-sequences}" ),
        TEXT( "{sequence.duration}" ),
        TEXT( "{sequence.number-of-subsequence}" ),
        TEXT( "{sequence.index}" ),
        TEXT( "{sequence.name}" ),
        TEXT( "{subsequence.duration}" ),
        TEXT( "{subsequence.index}" ),
        TEXT( "{subsequence.name}" ),
    };

    FInfoBarSettings InfoBarSettings;

    for( const TCHAR* Keyword : Keywords )
    {
        TestTrue( *FString::Printf( TEXT( "A pattern of the info bar made of the keyword '%s' is valid" ), Keyword ), InfoBarSettings.mPatternKeywordLists.IsValidPattern( Keyword ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleInfoBarRefusesAKeywordOfAnotherListTest, "Odyssey.Epos.SequenceEditor.InfoBarSettings.PatternRefusesAKeywordOfTheNamingConvention", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleInfoBarRefusesAKeywordOfAnotherListTest::RunTest( const FString& Parameters )
{
    FInfoBarSettings InfoBarSettings;

    // "{board-index}" is a keyword of the names of the boards (naming convention), not of the info bar
    TestFalse( TEXT( "A pattern of the info bar using the keyword of the index of a board is not valid" ), InfoBarSettings.mPatternKeywordLists.IsValidPattern( TEXT( "{sequence.name} {board-index}" ) ) );

    return true;
}

//---
// Customization of the settings of the info bar

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleInfoBarCustomizationEditStructOfOneObjectTest, "Odyssey.Epos.SequenceEditor.InfoBarCustomization.EditStructOfAHandleOnOneObjectIsTheInfoBarSettingsOfThisObject", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleInfoBarCustomizationEditStructOfOneObjectTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // Settings of the test only: the settings of the user are not shown
    UEposSequenceEditorSettings* Settings = NewObject<UEposSequenceEditorSettings>( GetTransientPackage() );

    // Same rows as a details panel showing one settings object
    FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( TEXT( "PropertyEditor" ) );
    const TSharedRef<IPropertyRowGenerator> RowGenerator = PropertyModule.CreatePropertyRowGenerator( FPropertyRowGeneratorArgs() );
    TArray<UObject*> ShownObjects;
    ShownObjects.Add( Settings );
    RowGenerator->SetObjects( ShownObjects );

    const TSharedPtr<IPropertyHandle> InfoBarSettingsHandle = FindSettingsModuleInfoBarSettingsHandle( RowGenerator );
    if( !InfoBarSettingsHandle.IsValid() )
    {
        AddError( TEXT( "The rows of the settings object lead to no property 'InfoBarSettings': the test cannot run" ) );
        return true;
    }

    // An instance of the test, never given to a details panel
    const TSharedRef<FInfoBarCustomization> Customization = StaticCastSharedRef<FInfoBarCustomization>( FInfoBarCustomization::MakeInstance() );
    const FInfoBarSettings* EditStruct = FInfoBarCustomization::FTest::GetEditStruct( *Customization, InfoBarSettingsHandle.ToSharedRef() );

    TestTrue( TEXT( "The struct edited through a handle on one settings object is the settings of the info bar of this object" ), EditStruct == &Settings->InfoBarSettings );

    return true;
}

//---
// Module

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleStoryboardViewportTypeIsActivatedByItsCommandTest, "Odyssey.Epos.SequenceEditor.Module.StoryboardViewportTypeIsActivatedByTheToggleStoryboardViewportCommand", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleStoryboardViewportTypeIsActivatedByItsCommandTest::RunTest( const FString& Parameters )
{
    FLevelEditorModule& LevelEditorModule = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) );

    bool bIsRegistered = false;
    TSharedPtr<FUICommandInfo> ActivationCommand;
    LevelEditorModule.IterateViewportTypes(
        [&bIsRegistered, &ActivationCommand]( FName TypeName, const FViewportTypeDefinition& Definition )
        {
            if( TypeName == FName( TEXT( "Storyboard" ) ) )
            {
                bIsRegistered = true;
                ActivationCommand = Definition.ActivationCommand;
            }
        } );

    if( !TestTrue( TEXT( "The level editor knows a type of viewport named 'Storyboard'" ), bIsRegistered ) )
    {
        return true;
    }

    TestTrue( TEXT( "The storyboard type of viewport has an activation command" ), ActivationCommand.IsValid() );
    TestTrue( TEXT( "The storyboard type of viewport is activated by the command toggling the storyboard viewport" ), ActivationCommand == FEposSequenceEditorCommands::Get().ToggleStoryboardViewportCommand );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleSequencerSettingsSectionEditsTheSettingsOfTheEditorTest, "Odyssey.Epos.SequenceEditor.Module.SequencerSettingsSectionEditsTheSettingsOfTheSequencerOfTheEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleSequencerSettingsSectionEditsTheSettingsOfTheEditorTest::RunTest( const FString& Parameters )
{
    ISettingsModule* SettingsModule = FModuleManager::GetModulePtr<ISettingsModule>( TEXT( "Settings" ) );
    if( !SettingsModule )
    {
        AddError( TEXT( "The settings module is not loaded: the test cannot run" ) );
        return true;
    }

    const TSharedPtr<ISettingsContainer> Container = SettingsModule->GetContainer( FName( TEXT( "Editor" ) ) );
    const TSharedPtr<ISettingsCategory> Category = Container.IsValid() ? Container->GetCategory( FName( TEXT( "ContentEditors" ) ) ) : nullptr;
    const TSharedPtr<ISettingsSection> Section = Category.IsValid() ? Category->GetSection( FName( TEXT( "EposSequencerEditor" ) ), /* bIgnoreVisibility */ true ) : nullptr;
    if( !TestTrue( TEXT( "The content editors category of the editor settings has a section named 'EposSequencerEditor'" ), Section.IsValid() ) )
    {
        return true;
    }

    // The editor of the Epos sequences names the settings of its Sequencer "EposSequencerEditor" (FEposSequenceEditorToolkit::Initialize)
    const USequencerSettings* EditorSequencerSettings = USequencerSettingsContainer::GetOrCreate<USequencerSettings>( TEXT( "EposSequencerEditor" ) );
    TestTrue( TEXT( "The section edits the settings object the Sequencer of the Epos sequence editor uses" ), Section->GetSettingsObject().Get() == EditorSequencerSettings );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleEposSequencesSupportTheAnimationEditModeTest, "Odyssey.Epos.SequenceEditor.Module.EposSequencesAreSupportedByTheAnimationEditMode", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleEposSequencesSupportTheAnimationEditModeTest::RunTest( const FString& Parameters )
{
    const UE::AnimationEditMode::FCustomMovieSceneRegistry& Registry = UE::AnimationEditMode::FCustomMovieSceneRegistry::Get();

    TestTrue( TEXT( "The boards are sequences the animation edit mode supports" ), Registry.IsSequenceSupported( UBoardSequence::StaticClass() ) );
    TestTrue( TEXT( "The shots are sequences the animation edit mode supports" ), Registry.IsSequenceSupported( UShotSequence::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleOptionStructsAreCustomizedTest, "Odyssey.Epos.SequenceEditor.Module.OptionStructsHaveAPropertyCustomization", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleOptionStructsAreCustomizedTest::RunTest( const FString& Parameters )
{
    const FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>( TEXT( "PropertyEditor" ) );
    const FCustomPropertyTypeLayoutMap NoInstancedLayout;

    TestTrue( TEXT( "The settings of the info bar are shown by a property customization" ), PropertyModule.IsCustomizedStruct( FInfoBarSettings::StaticStruct(), NoInstancedLayout ) );
    TestTrue( TEXT( "The options of the import of an image sequence are shown by a property customization" ), PropertyModule.IsCustomizedStruct( FImportImageSequenceOptions::StaticStruct(), NoInstancedLayout ) );
    TestTrue( TEXT( "The options of the export as an image sequence are shown by a property customization" ), PropertyModule.IsCustomizedStruct( FExportImageSequenceOptions::StaticStruct(), NoInstancedLayout ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleRendererForcedByTheEditorIsRegisteredTest, "Odyssey.Epos.SequenceEditor.Module.MovieRendererForcedByTheEditorIsRegisteredToTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleRendererForcedByTheEditorIsRegisteredTest::RunTest( const FString& Parameters )
{
    ISequencerModule& SequencerModule = FModuleManager::LoadModuleChecked<ISequencerModule>( TEXT( "Sequencer" ) );

    // The name the editor writes in the settings of its Sequencer when it opens (FEposSequenceEditorToolkit::Initialize)
    const FString RendererName = FEposSequencePipelineRenderer::MoviePipelineQueueTabLabel.ToString();
    TestNotNull( TEXT( "The Sequencer finds a movie renderer under the name of the storyboard render queue" ), SequencerModule.GetMovieRenderer( RendererName ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleExportRendererIsRegisteredTest, "Odyssey.Epos.SequenceEditor.Module.ExportMovieRendererIsRegisteredToTheSequencer", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleExportRendererIsRegisteredTest::RunTest( const FString& Parameters )
{
    ISequencerModule& SequencerModule = FModuleManager::LoadModuleChecked<ISequencerModule>( TEXT( "Sequencer" ) );

    // The other name the editor accepts in the settings of its Sequencer (FEposSequenceEditorToolkit::Initialize)
    const FString RendererName = FExportSequencerRenderer::ExportTabLabel.ToString();
    TestNotNull( TEXT( "The Sequencer finds a movie renderer under the name of the storyboard export" ), SequencerModule.GetMovieRenderer( RendererName ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleCinematicsMenuExtenderIsGivenToTheLevelEditorTest, "Odyssey.Epos.SequenceEditor.Module.CinematicsMenuExtenderIsGivenToTheCinematicsMenuOfTheLevelEditorToolbar", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleCinematicsMenuExtenderIsGivenToTheLevelEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FEposSequenceEditorModule* Module = FindSettingsModuleEposSequenceEditorModule();
    if( !Module )
    {
        AddError( TEXT( "The module of the Epos sequence editor is not loaded: the test cannot run" ) );
        return true;
    }

    const TSharedPtr<FExtender> CinematicsMenuExtender = FEposSequenceEditorModule::FTest::GetCinematicsMenuExtender( *Module );
    if( !TestTrue( TEXT( "The module has an extender of the cinematics menu" ), CinematicsMenuExtender.IsValid() ) )
    {
        return true;
    }

    FLevelEditorModule& LevelEditorModule = FModuleManager::LoadModuleChecked<FLevelEditorModule>( TEXT( "LevelEditor" ) );
    TestTrue( TEXT( "The extender of the module is among the extenders of the cinematics menu of the toolbar of the level editor" ), LevelEditorModule.GetAllLevelEditorToolbarCinematicsMenuExtenders().Contains( CinematicsMenuExtender ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleNewStoryboardWithSettingsIsMappedTest, "Odyssey.Epos.SequenceEditor.Module.NewStoryboardWithSettingsCommandIsMappedInTheCommandListOfTheCinematicsMenu", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleNewStoryboardWithSettingsIsMappedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FEposSequenceEditorModule* Module = FindSettingsModuleEposSequenceEditorModule();
    if( !Module )
    {
        AddError( TEXT( "The module of the Epos sequence editor is not loaded: the test cannot run" ) );
        return true;
    }

    const TSharedPtr<FUICommandList> CommandList = FEposSequenceEditorModule::FTest::GetCommandList( *Module );
    if( !TestTrue( TEXT( "The module has a command list for its entries of the cinematics menu" ), CommandList.IsValid() ) )
    {
        return true;
    }

    // Without action, the entry of the menu is shown but does nothing
    TestTrue( TEXT( "The command creating a storyboard with settings has an action in the command list" ), CommandList->IsActionMapped( FEposSequenceEditorCommands::Get().NewStoryboardWithSettings ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleNewStoryboardImportImageSequenceIsMappedTest, "Odyssey.Epos.SequenceEditor.Module.NewStoryboardImportImageSequenceCommandIsMappedInTheCommandListOfTheCinematicsMenu", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleNewStoryboardImportImageSequenceIsMappedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const FEposSequenceEditorModule* Module = FindSettingsModuleEposSequenceEditorModule();
    if( !Module )
    {
        AddError( TEXT( "The module of the Epos sequence editor is not loaded: the test cannot run" ) );
        return true;
    }

    const TSharedPtr<FUICommandList> CommandList = FEposSequenceEditorModule::FTest::GetCommandList( *Module );
    if( !TestTrue( TEXT( "The module has a command list for its entries of the cinematics menu" ), CommandList.IsValid() ) )
    {
        return true;
    }

    // Without action, the entry of the menu is shown but does nothing
    TestTrue( TEXT( "The command creating a storyboard from an image sequence has an action in the command list" ), CommandList->IsActionMapped( FEposSequenceEditorCommands::Get().NewStoryboardImportImageSequence ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleSequencerSettingsAreReferencedTest, "Odyssey.Epos.SequenceEditor.Module.SequencerSettingsOfTheEditorAreReferencedForTheGarbageCollector", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleSequencerSettingsAreReferencedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FEposSequenceEditorModule* Module = FindSettingsModuleEposSequenceEditorModule();
    if( !Module )
    {
        AddError( TEXT( "The module of the Epos sequence editor is not loaded: the test cannot run" ) );
        return true;
    }

    // The editor of the Epos sequences names the settings of its Sequencer "EposSequencerEditor" (FEposSequenceEditorToolkit::Initialize)
    USequencerSettings* EditorSequencerSettings = USequencerSettingsContainer::GetOrCreate<USequencerSettings>( TEXT( "EposSequencerEditor" ) );

    // What the module reports when the garbage collector asks it for its references
    TArray<UObject*> ReferencedObjects;
    FReferenceFinder ReferenceFinder( ReferencedObjects );
    Module->AddReferencedObjects( ReferenceFinder );

    TestTrue( TEXT( "The module reports the settings of the Sequencer of the Epos sequence editor as referenced" ), ReferencedObjects.Contains( EditorSequencerSettings ) );

    return true;
}

//---
// Asset definitions

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleBoardAssetsHaveTheBoardDefinitionTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.BoardAssetsAreHandledByTheBoardDefinition", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleBoardAssetsHaveTheBoardDefinitionTest::RunTest( const FString& Parameters )
{
    const UAssetDefinition* Definition = UAssetDefinitionRegistry::Get()->GetAssetDefinitionForClass( UBoardSequence::StaticClass() );
    if( !TestNotNull( TEXT( "The class of the boards has an asset definition" ), Definition ) )
    {
        return true;
    }

    TestTrue( TEXT( "The asset definition of the class of the boards is the one of the Epos sequence editor" ), Definition->GetClass() == UAssetDefinition_BoardSequence::StaticClass() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleShotAssetsHaveTheShotDefinitionTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.ShotAssetsAreHandledByTheShotDefinition", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleShotAssetsHaveTheShotDefinitionTest::RunTest( const FString& Parameters )
{
    const UAssetDefinition* Definition = UAssetDefinitionRegistry::Get()->GetAssetDefinitionForClass( UShotSequence::StaticClass() );
    if( !TestNotNull( TEXT( "The class of the shots has an asset definition" ), Definition ) )
    {
        return true;
    }

    TestTrue( TEXT( "The asset definition of the class of the shots is the one of the Epos sequence editor" ), Definition->GetClass() == UAssetDefinition_ShotSequence::StaticClass() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleBoardEditionIsHostedByTheLevelEditorTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.BoardIsEditedInsideTheLevelEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleBoardEditionIsHostedByTheLevelEditorTest::RunTest( const FString& Parameters )
{
    const UAssetDefinition* Definition = GetDefault<UAssetDefinition_BoardSequence>();

    const FAssetOpenSupport OpenSupport = Definition->GetAssetOpenSupport( FAssetOpenSupportArgs( EAssetOpenMethod::Edit ) );

    TestTrue( TEXT( "A board can be opened for edition" ), OpenSupport.IsSupported );
    if( TestTrue( TEXT( "The edition of a board requires a mode of editor" ), OpenSupport.RequiredToolkitMode.IsSet() ) )
    {
        TestTrue( TEXT( "A board is edited by an editor hosted by the level editor" ), OpenSupport.RequiredToolkitMode.GetValue() == EToolkitMode::WorldCentric );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleBoardCannotBeOpenedReadOnlyTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.BoardCannotBeOpenedForViewingOnly", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleBoardCannotBeOpenedReadOnlyTest::RunTest( const FString& Parameters )
{
    const UAssetDefinition* Definition = GetDefault<UAssetDefinition_BoardSequence>();

    const FAssetOpenSupport OpenSupport = Definition->GetAssetOpenSupport( FAssetOpenSupportArgs( EAssetOpenMethod::View ) );

    TestFalse( TEXT( "A board cannot be opened for viewing only" ), OpenSupport.IsSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleShotEditionIsHostedByTheLevelEditorTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.ShotIsEditedInsideTheLevelEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleShotEditionIsHostedByTheLevelEditorTest::RunTest( const FString& Parameters )
{
    const UAssetDefinition* Definition = GetDefault<UAssetDefinition_ShotSequence>();

    const FAssetOpenSupport OpenSupport = Definition->GetAssetOpenSupport( FAssetOpenSupportArgs( EAssetOpenMethod::Edit ) );

    TestTrue( TEXT( "A shot can be opened for edition" ), OpenSupport.IsSupported );
    if( TestTrue( TEXT( "The edition of a shot requires a mode of editor" ), OpenSupport.RequiredToolkitMode.IsSet() ) )
    {
        TestTrue( TEXT( "A shot is edited by an editor hosted by the level editor" ), OpenSupport.RequiredToolkitMode.GetValue() == EToolkitMode::WorldCentric );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleShotCannotBeOpenedReadOnlyTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.ShotCannotBeOpenedForViewingOnly", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleShotCannotBeOpenedReadOnlyTest::RunTest( const FString& Parameters )
{
    const UAssetDefinition* Definition = GetDefault<UAssetDefinition_ShotSequence>();

    const FAssetOpenSupport OpenSupport = Definition->GetAssetOpenSupport( FAssetOpenSupportArgs( EAssetOpenMethod::View ) );

    TestFalse( TEXT( "A shot cannot be opened for viewing only" ), OpenSupport.IsSupported );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleOpenedRootBoardGetsTheStoryboardEditorTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.OpenedRootBoardGetsTheStoryboardEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleOpenedRootBoardGetsTheStoryboardEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSettingsModuleStoryboard Storyboard;
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !Storyboard.IsBuilt() || !AssetOpening.Open( *GetDefault<UAssetDefinition_BoardSequence>(), Storyboard.RootBoard, Storyboard.RootBoard ) )
    {
        AddError( TEXT( "The test storyboard is not built, or the level editor is missing: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The editor opened on a board no board plays is the editor of the Epos sequences" ), FTestSettingsModuleAssetOpening::GetEditorNameOf( Storyboard.RootBoard ), FName( TEXT( "EposSequenceEditor" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleOpenedInnerBoardOpensTheEditorOfItsRootBoardTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.OpenedInnerBoardOpensTheEditorOnItsRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleOpenedInnerBoardOpensTheEditorOfItsRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSettingsModuleStoryboard Storyboard;
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !Storyboard.IsBuilt() || !AssetOpening.Open( *GetDefault<UAssetDefinition_BoardSequence>(), Storyboard.InnerBoard, Storyboard.RootBoard ) )
    {
        AddError( TEXT( "The test storyboard is not built, or the level editor is missing: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The editor of the Epos sequences is opened on the root board playing the opened board" ), FTestSettingsModuleAssetOpening::GetEditorNameOf( Storyboard.RootBoard ), FName( TEXT( "EposSequenceEditor" ) ) );
    TestEqual( TEXT( "No editor is opened on the opened board itself" ), FTestSettingsModuleAssetOpening::GetEditorCountOf( Storyboard.InnerBoard ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleOpenedInnerBoardIsFocusedTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.OpenedInnerBoardIsTheFocusedSequenceOfTheEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleOpenedInnerBoardIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSettingsModuleStoryboard Storyboard;
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !Storyboard.IsBuilt() || !AssetOpening.Open( *GetDefault<UAssetDefinition_BoardSequence>(), Storyboard.InnerBoard, Storyboard.RootBoard ) )
    {
        AddError( TEXT( "The test storyboard is not built, or the level editor is missing: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The sequence focused in the editor of the root board is the opened board" ), FTestSettingsModuleAssetOpening::GetFocusedSequenceOfTheEditorOf( Storyboard.RootBoard ) == Storyboard.InnerBoard );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleInnerBoardOfAnOpenedStoryboardIsFocusedInTheOpenedEditorTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.InnerBoardOfAnOpenedStoryboardIsFocusedInTheOpenedEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleInnerBoardOfAnOpenedStoryboardIsFocusedInTheOpenedEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    const UAssetDefinition* Definition = GetDefault<UAssetDefinition_BoardSequence>();

    FTestSettingsModuleStoryboard Storyboard;
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !Storyboard.IsBuilt() || !AssetOpening.Open( *Definition, Storyboard.RootBoard, Storyboard.RootBoard ) )
    {
        AddError( TEXT( "The test storyboard is not built, or the level editor is missing: the test cannot run" ) );
        return true;
    }
    if( FTestSettingsModuleAssetOpening::GetFocusedSequenceOfTheEditorOf( Storyboard.RootBoard ) != Storyboard.RootBoard )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the root board with the root board focused: the test cannot run" ) );
        return true;
    }

    AssetOpening.Open( *Definition, Storyboard.InnerBoard, Storyboard.RootBoard );

    TestEqual( TEXT( "The root board still has one editor once a board it plays is opened" ), FTestSettingsModuleAssetOpening::GetEditorCountOf( Storyboard.RootBoard ), 1 );
    TestTrue( TEXT( "The sequence focused in the editor already opened on the root board is the opened board" ), FTestSettingsModuleAssetOpening::GetFocusedSequenceOfTheEditorOf( Storyboard.RootBoard ) == Storyboard.InnerBoard );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleOpenedRootShotGetsTheStoryboardEditorTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.OpenedShotWithoutBoardGetsTheStoryboardEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleOpenedRootShotGetsTheStoryboardEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset, 24 );
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !AssetOpening.Open( *GetDefault<UAssetDefinition_ShotSequence>(), Shot, Shot ) )
    {
        AddError( TEXT( "The level editor is missing: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The editor opened on a shot no board plays is the editor of the Epos sequences" ), FTestSettingsModuleAssetOpening::GetEditorNameOf( Shot ), FName( TEXT( "EposSequenceEditor" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleOpenedShotOpensTheEditorOfItsRootBoardTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.OpenedShotOfABoardOpensTheEditorOnItsRootBoard", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleOpenedShotOpensTheEditorOfItsRootBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSettingsModuleStoryboard Storyboard;
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !Storyboard.IsBuilt() || !AssetOpening.Open( *GetDefault<UAssetDefinition_ShotSequence>(), Storyboard.Shot, Storyboard.RootBoard ) )
    {
        AddError( TEXT( "The test storyboard is not built, or the level editor is missing: the test cannot run" ) );
        return true;
    }

    TestEqual( TEXT( "The editor of the Epos sequences is opened on the root board playing the opened shot" ), FTestSettingsModuleAssetOpening::GetEditorNameOf( Storyboard.RootBoard ), FName( TEXT( "EposSequenceEditor" ) ) );
    TestEqual( TEXT( "No editor is opened on the opened shot itself" ), FTestSettingsModuleAssetOpening::GetEditorCountOf( Storyboard.Shot ), 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleOpenedShotIsFocusedTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.OpenedShotOfABoardIsTheFocusedSequenceOfTheEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleOpenedShotIsFocusedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSettingsModuleStoryboard Storyboard;
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !Storyboard.IsBuilt() || !AssetOpening.Open( *GetDefault<UAssetDefinition_ShotSequence>(), Storyboard.Shot, Storyboard.RootBoard ) )
    {
        AddError( TEXT( "The test storyboard is not built, or the level editor is missing: the test cannot run" ) );
        return true;
    }

    TestTrue( TEXT( "The sequence focused in the editor of the root board is the opened shot" ), FTestSettingsModuleAssetOpening::GetFocusedSequenceOfTheEditorOf( Storyboard.RootBoard ) == Storyboard.Shot );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleShotOfAnOpenedStoryboardIsFocusedInTheOpenedEditorTest, "Odyssey.Epos.SequenceEditor.AssetDefinition.ShotOfAnOpenedStoryboardIsFocusedInTheOpenedEditor", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleShotOfAnOpenedStoryboardIsFocusedInTheOpenedEditorTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestSettingsModuleStoryboard Storyboard;
    FTestSettingsModuleAssetOpening AssetOpening;
    if( !Storyboard.IsBuilt() || !AssetOpening.Open( *GetDefault<UAssetDefinition_BoardSequence>(), Storyboard.RootBoard, Storyboard.RootBoard ) )
    {
        AddError( TEXT( "The test storyboard is not built, or the level editor is missing: the test cannot run" ) );
        return true;
    }
    if( FTestSettingsModuleAssetOpening::GetFocusedSequenceOfTheEditorOf( Storyboard.RootBoard ) != Storyboard.RootBoard )
    {
        AddError( TEXT( "The editor of the Epos sequences is not opened on the root board with the root board focused: the test cannot run" ) );
        return true;
    }

    AssetOpening.Open( *GetDefault<UAssetDefinition_ShotSequence>(), Storyboard.Shot, Storyboard.RootBoard );

    TestEqual( TEXT( "The root board still has one editor once a shot it plays is opened" ), FTestSettingsModuleAssetOpening::GetEditorCountOf( Storyboard.RootBoard ), 1 );
    TestTrue( TEXT( "The sequence focused in the editor already opened on the root board is the opened shot" ), FTestSettingsModuleAssetOpening::GetFocusedSequenceOfTheEditorOf( Storyboard.RootBoard ) == Storyboard.Shot );

    return true;
}

//---
// Notes

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleNewNoteInvitesToWriteTest, "Odyssey.Epos.SequenceEditor.NoteFactory.NewNoteHoldsTheTextInvitingToWrite", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleNewNoteInvitesToWriteTest::RunTest( const FString& Parameters )
{
    UStoryNoteFactoryNew* NoteFactory = NewObject<UStoryNoteFactoryNew>();

    const UStoryNote* Note = Cast<UStoryNote>( NoteFactory->FactoryCreateNew( UStoryNote::StaticClass(), GetTransientPackage(), NAME_None, RF_Transient, nullptr, GWarn ) );
    if( !TestNotNull( TEXT( "The factory of the notes creates a note" ), Note ) )
    {
        return true;
    }

    TestEqual( TEXT( "A new note holds the text inviting to write" ), Note->Text, FString( TEXT( "Write a note here" ) ) );

    return true;
}

//---
// Style

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleStyleIsRegisteredUnderItsNameTest, "Odyssey.Epos.SequenceEditor.Style.StyleIsRegisteredUnderItsName", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleStyleIsRegisteredUnderItsNameTest::RunTest( const FString& Parameters )
{
    // The icons of the commands and of the menus are found through the name of the style set
    const ISlateStyle* RegisteredStyle = FSlateStyleRegistry::FindSlateStyle( FName( TEXT( "EposSequenceEditorStyle" ) ) );

    TestTrue( TEXT( "The style registered under the name 'EposSequenceEditorStyle' is the style of the Epos sequence editor" ), RegisteredStyle == &FEposSequenceEditorStyle::Get() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleStyleGivesTheClassIconsTest, "Odyssey.Epos.SequenceEditor.Style.EposAssetClassesGetTheirIconFromTheStyle", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleStyleGivesTheClassIconsTest::RunTest( const FString& Parameters )
{
    const FSlateIcon BoardIcon = FSlateIconFinder::FindIconForClass( UBoardSequence::StaticClass() );
    const FSlateIcon ShotIcon = FSlateIconFinder::FindIconForClass( UShotSequence::StaticClass() );
    const FSlateIcon NoteIcon = FSlateIconFinder::FindIconForClass( UStoryNote::StaticClass() );

    TestEqual( TEXT( "The icon of the class of the boards is found in the style of the Epos sequence editor" ), BoardIcon.GetStyleSetName(), FName( TEXT( "EposSequenceEditorStyle" ) ) );
    TestEqual( TEXT( "The icon of the class of the boards is the one of the boards" ), BoardIcon.GetStyleName(), FName( TEXT( "ClassIcon.BoardSequence" ) ) );
    TestEqual( TEXT( "The icon of the class of the shots is found in the style of the Epos sequence editor" ), ShotIcon.GetStyleSetName(), FName( TEXT( "EposSequenceEditorStyle" ) ) );
    TestEqual( TEXT( "The icon of the class of the shots is the one of the shots" ), ShotIcon.GetStyleName(), FName( TEXT( "ClassIcon.ShotSequence" ) ) );
    TestEqual( TEXT( "The icon of the class of the notes is found in the style of the Epos sequence editor" ), NoteIcon.GetStyleSetName(), FName( TEXT( "EposSequenceEditorStyle" ) ) );
    TestEqual( TEXT( "The icon of the class of the notes is the one of the notes" ), NoteIcon.GetStyleName(), FName( TEXT( "ClassIcon.StoryNote" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleStyleGivesTheClassThumbnailsTest, "Odyssey.Epos.SequenceEditor.Style.EposAssetClassesGetTheirThumbnailFromTheStyle", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleStyleGivesTheClassThumbnailsTest::RunTest( const FString& Parameters )
{
    const FSlateIcon BoardThumbnail = FSlateIconFinder::FindCustomIconForClass( UBoardSequence::StaticClass(), TEXT( "ClassThumbnail" ) );
    const FSlateIcon ShotThumbnail = FSlateIconFinder::FindCustomIconForClass( UShotSequence::StaticClass(), TEXT( "ClassThumbnail" ) );
    const FSlateIcon NoteThumbnail = FSlateIconFinder::FindCustomIconForClass( UStoryNote::StaticClass(), TEXT( "ClassThumbnail" ) );

    TestEqual( TEXT( "The thumbnail of the class of the boards is found in the style of the Epos sequence editor" ), BoardThumbnail.GetStyleSetName(), FName( TEXT( "EposSequenceEditorStyle" ) ) );
    TestEqual( TEXT( "The thumbnail of the class of the boards is the one of the boards" ), BoardThumbnail.GetStyleName(), FName( TEXT( "ClassThumbnail.BoardSequence" ) ) );
    TestEqual( TEXT( "The thumbnail of the class of the shots is found in the style of the Epos sequence editor" ), ShotThumbnail.GetStyleSetName(), FName( TEXT( "EposSequenceEditorStyle" ) ) );
    TestEqual( TEXT( "The thumbnail of the class of the shots is the one of the shots" ), ShotThumbnail.GetStyleName(), FName( TEXT( "ClassThumbnail.ShotSequence" ) ) );
    TestEqual( TEXT( "The thumbnail of the class of the notes is found in the style of the Epos sequence editor" ), NoteThumbnail.GetStyleSetName(), FName( TEXT( "EposSequenceEditorStyle" ) ) );
    TestEqual( TEXT( "The thumbnail of the class of the notes is the one of the notes" ), NoteThumbnail.GetStyleName(), FName( TEXT( "ClassThumbnail.StoryNote" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleStyleHoldsTheBrushesTheWidgetsLookUpTest, "Odyssey.Epos.SequenceEditor.Style.StyleHoldsEachBrushTheWidgetsLookUp", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleStyleHoldsTheBrushesTheWidgetsLookUpTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The names given to FEposSequenceEditorStyle::Get().GetBrush() or to an icon of this style set by the other files of the plugin:
    // a name the style does not hold is drawn as the default brush, without error
    const TCHAR* const BrushNames[] = {
        // Film overlays of the storyboard viewport (FilmOverlays.cpp, SStoryboardLevelViewport.cpp)
        TEXT( "FilmOverlay.DefaultThumbnail" ),
        TEXT( "FilmOverlay.Disabled" ),
        TEXT( "FilmOverlay.Grid2x2" ),
        TEXT( "FilmOverlay.Grid3x3" ),
        TEXT( "FilmOverlay.Crosshair" ),
        TEXT( "FilmOverlay.Rabatment" ),
        // Storyboard viewport and its toolbar
        TEXT( "Viewport.Settings" ),
        TEXT( "Viewport.ResetTransform" ),
        TEXT( "Viewport.FitToCameraView" ),
        TEXT( "Viewport.CameraView" ),
        TEXT( "CinematicViewportPlayMarker" ),
        TEXT( "CinematicViewportRangeStart" ),
        TEXT( "CinematicViewportRangeEnd" ),
        TEXT( "CinematicViewportTransportRangeKey" ),
        // Toolbars of the Sequencer
        TEXT( "Settings" ),
        // Tiles of the panels of the export as an image sequence (SExportPanelTileView.cpp)
        TEXT( "ExportImageSequence.PanelItem.DropShadow" ),
        TEXT( "ExportImageSequence.PanelItem.ThumbnailAreaBackground" ),
        TEXT( "ExportImageSequence.PanelItem.TopAreaBackground" ),
        TEXT( "ExportImageSequence.PanelItem.TopAreaHoverBackground" ),
        TEXT( "ExportImageSequence.PanelItem.BottomAreaBackground" ),
        TEXT( "ExportImageSequence.PanelItem.BottomAreaHoverBackground" ),
        // Tiles of the panels of the import of an image sequence (SImportPanelTileView.cpp)
        TEXT( "ImportImageSequence.PanelItem.DropShadow" ),
        TEXT( "ImportImageSequence.PanelItem.BoardAreaBackground.Even" ),
        TEXT( "ImportImageSequence.PanelItem.BoardAreaBackground.Odd" ),
        TEXT( "ImportImageSequence.PanelItem.ShotAreaBackground.Even" ),
        TEXT( "ImportImageSequence.PanelItem.ShotAreaBackground.Odd" ),
        TEXT( "ImportImageSequence.PanelItem.PanelAreaBackground" ),
        TEXT( "ImportImageSequence.PanelItem.TopAreaBackground.Even" ),
        TEXT( "ImportImageSequence.PanelItem.TopAreaBackground.Odd" ),
        TEXT( "ImportImageSequence.PanelItem.TopAreaBackground.Even.Hover" ),
        TEXT( "ImportImageSequence.PanelItem.TopAreaBackground.Odd.Hover" ),
        TEXT( "ImportImageSequence.PanelItem.ThumbnailAreaBackground.Even" ),
        TEXT( "ImportImageSequence.PanelItem.ThumbnailAreaBackground.Odd" ),
        TEXT( "ImportImageSequence.PanelItem.ThumbnailAreaBackground.Even.Hover" ),
        TEXT( "ImportImageSequence.PanelItem.ThumbnailAreaBackground.Odd.Hover" ),
        TEXT( "ImportImageSequence.PanelItem.BottomAreaBackground.Even" ),
        TEXT( "ImportImageSequence.PanelItem.BottomAreaBackground.Odd" ),
        TEXT( "ImportImageSequence.PanelItem.BottomAreaBackground.Even.Hover" ),
        TEXT( "ImportImageSequence.PanelItem.BottomAreaBackground.Odd.Hover" ),
    };

    for( const TCHAR* BrushName : BrushNames )
    {
        TestNotNull( *FString::Printf( TEXT( "The style of the Epos sequence editor holds the brush '%s'" ), BrushName ), FindSettingsModuleStyleBrush( BrushName ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleStyleImagesLookedUpExistOnDiskTest, "Odyssey.Epos.SequenceEditor.Style.ImageOfEachBrushLookedUpExistsOnDisk", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleStyleImagesLookedUpExistOnDiskTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The brushes drawn from an image file, among the ones the editor and the other files of the plugin look up by name
    const TCHAR* const ImageBrushNames[] = {
        TEXT( "ClassIcon.BoardSequence" ),
        TEXT( "ClassThumbnail.BoardSequence" ),
        TEXT( "ClassIcon.ShotSequence" ),
        TEXT( "ClassThumbnail.ShotSequence" ),
        TEXT( "ClassIcon.StoryNote" ),
        TEXT( "ClassThumbnail.StoryNote" ),
        TEXT( "FilmOverlay.DefaultThumbnail" ),
        TEXT( "FilmOverlay.Disabled" ),
        TEXT( "FilmOverlay.Grid2x2" ),
        TEXT( "FilmOverlay.Grid3x3" ),
        TEXT( "FilmOverlay.Crosshair" ),
        TEXT( "FilmOverlay.Rabatment" ),
        TEXT( "Viewport.Settings" ),
        TEXT( "Viewport.ResetTransform" ),
        TEXT( "Viewport.FitToCameraView" ),
        TEXT( "Viewport.CameraView" ),
        TEXT( "CinematicViewportPlayMarker" ),
        TEXT( "CinematicViewportRangeStart" ),
        TEXT( "CinematicViewportRangeEnd" ),
        TEXT( "CinematicViewportTransportRangeKey" ),
        TEXT( "Settings" ),
        TEXT( "ExportImageSequence.PanelItem.DropShadow" ),
        TEXT( "ImportImageSequence.PanelItem.DropShadow" ),
    };

    for( const TCHAR* BrushName : ImageBrushNames )
    {
        const FSlateBrush* Brush = FindSettingsModuleStyleBrush( BrushName );
        if( !Brush )
        {
            AddError( FString::Printf( TEXT( "The style of the Epos sequence editor does not hold the brush '%s': its image cannot be checked" ), BrushName ) );
            continue;
        }

        const FString ImagePath = Brush->GetResourceName().ToString();
        TestTrue( *FString::Printf( TEXT( "The image '%s' of the brush '%s' exists on disk" ), *ImagePath, BrushName ), FPaths::FileExists( ImagePath ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposSequenceEditorSettingsModuleStyleHoldsTheWidgetStylesTheWidgetsLookUpTest, "Odyssey.Epos.SequenceEditor.Style.StyleHoldsEachWidgetStyleTheWidgetsLookUp", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposSequenceEditorSettingsModuleStyleHoldsTheWidgetStylesTheWidgetsLookUpTest::RunTest( const FString& Parameters )
{
    // The names and the types the widgets of the module give to the style: a missing one is replaced by the default style of the type, with a warning only
    const FEposSequenceEditorStyle& Style = FEposSequenceEditorStyle::Get();

    TestTrue( TEXT( "The style holds the text style of the info bar (SInfoBar)" ), Style.HasWidgetStyle<FTextBlockStyle>( FName( TEXT( "Sequencer.InfoBar" ) ) ) );
    TestTrue( TEXT( "The style holds the list style of the notes shown as overlay (SNotes)" ), Style.HasWidgetStyle<FTableViewStyle>( FName( TEXT( "Notes.Overlay.ListView" ) ) ) );
    TestTrue( TEXT( "The style holds the row style of the notes shown as overlay (SNotes)" ), Style.HasWidgetStyle<FTableRowStyle>( FName( TEXT( "Notes.Overlay.TableView.Row" ) ) ) );
    TestTrue( TEXT( "The style holds the text style of the notes shown as overlay (SNotes)" ), Style.HasWidgetStyle<FTextBlockStyle>( FName( TEXT( "Notes.Overlay.Text" ) ) ) );
    TestTrue( TEXT( "The style holds the list style of the notes shown in the viewport (SNotes)" ), Style.HasWidgetStyle<FTableViewStyle>( FName( TEXT( "Notes.Viewport.ListView" ) ) ) );
    TestTrue( TEXT( "The style holds the row style of the notes shown in the viewport (SNotes)" ), Style.HasWidgetStyle<FTableRowStyle>( FName( TEXT( "Notes.Viewport.TableView.Row" ) ) ) );
    TestTrue( TEXT( "The style holds the text style shown when the viewport has no note (SNotes)" ), Style.HasWidgetStyle<FTextBlockStyle>( FName( TEXT( "Notes.Viewport.Text.NoNotes" ) ) ) );
    TestTrue( TEXT( "The style holds the spin box style of the toolbar of the storyboard viewport" ), Style.HasWidgetStyle<FSpinBoxStyle>( FName( TEXT( "Viewport.Toolbar.SpinBox" ) ) ) );
    TestTrue( TEXT( "The style holds the combo button style of the spin boxes of the toolbar of the storyboard viewport" ), Style.HasWidgetStyle<FComboButtonStyle>( FName( TEXT( "Viewport.Toolbar.SpinBox.ComboButton" ) ) ) );
    TestTrue( TEXT( "The style holds the button style of the spin boxes of the toolbar of the storyboard viewport" ), Style.HasWidgetStyle<FButtonStyle>( FName( TEXT( "Viewport.Toolbar.SpinBox.Button" ) ) ) );
    TestTrue( TEXT( "The style holds the row style of the panels of the export as an image sequence" ), Style.HasWidgetStyle<FTableRowStyle>( FName( TEXT( "ExportImageSequence.TableRow" ) ) ) );
    TestTrue( TEXT( "The style holds the row style of the panels of the import of an image sequence" ), Style.HasWidgetStyle<FTableRowStyle>( FName( TEXT( "ImportImageSequence.TableRow" ) ) ) );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
