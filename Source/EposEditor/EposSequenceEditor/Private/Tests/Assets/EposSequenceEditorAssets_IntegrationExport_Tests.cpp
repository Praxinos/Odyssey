// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Integration tests of the scenario "export a storyboard": the user builds a storyboard with the tools (boards, shots, cameras with their animation,
// notes), then exports it: the converter of the export gives the panels, the image sequence export names their files, the PDF layout reads their data.
//
// Modules crossed: EposTracksEditor (tools inserting the boards and the shots, creating the cameras, the animations and the notes),
// EposNamingConvention (indexes given to the new sequences), EposSequence (name elements, formatters, displayed names, notes of a hierarchy),
// EposTracks (board sections, single camera cut, note sections), OdysseyAnimationTracks (animation cuts of the timeline) and EposSequenceEditor
// (converter of the export, naming of the images, Blueprint library of the PDF layout).
//
// Links guarded:
// - panels: the sections and the playback ranges the tools give to the sequences reach the converter (count, order, root frames); the sequence focused
//   in the Sequencer is the one the export is limited to; the timeline of an animation created by the tools gives the panel of a default export;
// - image names: the indexes the naming convention gave to the board and the shot, the camera cut the camera tool created and the formatters
//   installed by EposSequence reach the file name of a panel;
// - PDF data: the storyboard resized by the tools gives its duration to the last panel; the naming convention names the shot of a panel;
//   the note asset created by the note tool is the note of the panel of its shot.
//
// Tests of the kind Assets: the tools create every board, shot, animation and note as an asset, through the naming convention, next to the storyboard.
// They are created in the sandbox folder of the module (Saved/Automation/Tmp/EposSequenceEditorTests), emptied at the start and deleted
// at the end of each test (see FTestIntegrationStoryboard).

#include "AssetRegistry/AssetData.h"
#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "ISequencer.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "MovieSceneSequenceID.h"
#include "Templates/SharedPointer.h"

#include "Export/ExportConverter.h"
#include "Export/ExportGlobalSettings.h"
#include "Export/ExportStruct.h"
#include "Export/ImageSequence/ExportImageSequenceNamingFormatter.h"
#include "Export/ImageSequence/ExportImageSequenceSettings.h"
#include "Export/PDF/ExportPDFBlueprintLibrary.h"
#include "Shot/ShotSequence.h"
#include "StoryNote.h"
#include "Tests/EposSequenceEditorIntegrationTestUtils.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-012: the boards of the project loaded by each search of a parent;
// - EPOS-BUG-018: the notes of the inactive sections at the frame of a panel;
// - EPOS-BUG-055: two Sequencers opened on boards at the same time;
// - EPOS-BUG-088, EPOS-BUG-089: two shots giving a panel on the same root frame, a panel outside the range of its shot (the shots of these tests
//   follow each other without overlap, and each panel is on a frame its shot shows);
// - EPOS-BUG-091, EPOS-BUG-092: the file names written by the image sequence exporter (it also renders: not run);
// - EPOS-BUG-093: two camera cuts holding the frame of a panel (each camera cut of these tests covers its own shot only);
// - EPOS-BUG-094, EPOS-BUG-095: the panels read once the Sequencer or their sequence is destroyed;
// - EPOS-BUG-096, EPOS-BUG-100, EPOS-BUG-101, EPOS-BUG-102, EPOS-BUG-104: the dialogs of the export;
// - EPOS-BUG-097, EPOS-BUG-098, EPOS-BUG-099: the writing of the PDF file;
// - EPOS-BUG-434: the board keyword of a panel whose shot is played by the root board itself (the shots of these tests are played by a board).
// Not tested either:
// - the shot keywords of the image of a panel whose shot has no camera cut (suspected, see EposSequenceEditorCore_ExportConverter_Tests.cpp):
//   the test of the image name gives a camera to the shot of its panel;
// - the number of panels an animation created by the tools gives: it depends on the cell the animation is created with; only its first panel is tested;
// - the image files, the PDF file and the texture of a panel: they are rendered, and nothing is rendered (the tests run with -nullrhi);
// - the export dialogs (ExportStoryboardDialog::OpenExportImageSequenceDialog / OpenExportPDFDialog): they are modal. The tests give to the converter
//   what the dialogs give it: the Sequencer playing the storyboard and its focused sequence.

// Every frame below is a displayed frame of the storyboard, 1000 ticks each.
// The storyboard of the tests (FTestIntegrationStoryboard::BuildHierarchy()):
//
//   Root:        [0, 48) Boards[0] "tb_007"                     [48, 96) Boards[1] "tb_012"
//   Boards[0]:   [0, 24) Shots[0] "ts_00008_003"    [24, 48) Shots[1] "ts_00014_003"
//   Boards[1]:   [0, 24) Shots[2] "ts_00020_003"    [24, 48) Shots[3] "ts_00026_003"
//
// So Shots[0], Shots[1], Shots[2] and Shots[3] start on the frames 0, 24, 48 and 72 of the storyboard.

namespace Odyssey
{
namespace Epos
{
namespace SequenceEditorTests
{

/** Return the settings asking for a panel on each animation cut, on the first frame of each shot, or both; never on the Sequencer marks. */
static FExportMarkSettings
MakeIntegrationExportMarkSettings( bool bAnimationCuts, bool bFirstFrameOfShot )
{
    FExportMarkSettings MarkSettings;
    MarkSettings.AnimationCuts = bAnimationCuts;
    MarkSettings.Marks = false;
    MarkSettings.FirstFrameOfShot = bFirstFrameOfShot;

    return MarkSettings;
}

/**
 * Convert the opened storyboard of a test to the data of an export, like the export dialogs do.
 *
 * @param Storyboard    The storyboard, opened in a Sequencer.
 * @param SequenceID    The sequence whose shots give the panels, in the hierarchy of the Sequencer: the dialogs give the focused one.
 * @param MarkSettings  The kinds of panels asked.
 * @return              The data of the export: the panels and the Sequencer.
 */
static FExportStruct
ConvertIntegrationExportStoryboard( const FTestIntegrationStoryboard& Storyboard, FMovieSceneSequenceID SequenceID, const FExportMarkSettings& MarkSettings )
{
    const TSharedRef<ISequencer> Sequencer = Storyboard.GetSequencer()->AsShared();

    FExportStruct ExportStruct;
    FExportConverter Converter( Sequencer, SequenceID, &MarkSettings, &ExportStruct );

    return ExportStruct;
}

} // namespace SequenceEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Panels
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationExportAssetsStoryboardGivesOnePanelPerShotInItsPlayingOrderTest, "Odyssey.Epos.Integration.Export.Assets.StoryboardGivesOnePanelPerShotInItsPlayingOrder", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationExportAssetsStoryboardGivesOnePanelPerShotInItsPlayingOrderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const FExportStruct ExportStruct = ConvertIntegrationExportStoryboard( Storyboard, MovieSceneSequenceID::Root, MakeIntegrationExportMarkSettings( false, true ) );
    const TArray<FExportPanel>& Panels = ExportStruct.Panels;

    if( !TestEqual( TEXT( "A storyboard of 2 boards of 2 shots built with the tools gives 4 panels when the first frame of each shot is asked" ), Panels.Num(), 4 ) )
    {
        return true;
    }

    TestTrue( TEXT( "The first panel shows the first shot of the first board" ), Panels[0].mSequence == Storyboard.Shots[0] );
    TestTrue( TEXT( "The second panel shows the second shot of the first board" ), Panels[1].mSequence == Storyboard.Shots[1] );
    TestTrue( TEXT( "The third panel shows the first shot of the second board" ), Panels[2].mSequence == Storyboard.Shots[2] );
    TestTrue( TEXT( "The fourth panel shows the second shot of the second board" ), Panels[3].mSequence == Storyboard.Shots[3] );

    TestEqual( TEXT( "The panel of the first shot of the first board is on the frame 0 of the storyboard" ), Panels[0].GlobalFrame.Value, 0 );
    TestEqual( TEXT( "The panel of the second shot of the first board, inserted at the frame 24 of its board, is on the frame 24 of the storyboard" ), Panels[1].GlobalFrame.Value, 24000 );
    TestEqual( TEXT( "The panel of the first shot of the second board, inserted at the frame 48 of the storyboard, is on the frame 48 of the storyboard" ), Panels[2].GlobalFrame.Value, 48000 );
    TestEqual( TEXT( "The panel of the second shot of the second board, 24 frames after the start of its board, is on the frame 72 of the storyboard" ), Panels[3].GlobalFrame.Value, 72000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationExportAssetsFocusedBoardGivesThePanelsOfItsShotsTest, "Odyssey.Epos.Integration.Export.Assets.FocusedBoardGivesThePanelsOfItsShots", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationExportAssetsFocusedBoardGivesThePanelsOfItsShotsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The export dialogs export the sequence focused in the Sequencer (ExportDialog.cpp, OpenExportImageSequenceDialog)
    if( !Storyboard.FocusBoard( 1 ) )
    {
        AddError( TEXT( "The second board of the storyboard is not focused: the test cannot run" ) );
        return true;
    }
    const FMovieSceneSequenceID FocusedSequenceID = Storyboard.GetSequencer()->GetFocusedTemplateID();

    const FExportStruct ExportStruct = ConvertIntegrationExportStoryboard( Storyboard, FocusedSequenceID, MakeIntegrationExportMarkSettings( false, true ) );
    const TArray<FExportPanel>& Panels = ExportStruct.Panels;

    if( !TestEqual( TEXT( "The second board, focused in the Sequencer, gives the 2 panels of its 2 shots, not the 4 panels of the storyboard" ), Panels.Num(), 2 ) )
    {
        return true;
    }

    TestTrue( TEXT( "The first panel of the focused board shows its first shot" ), Panels[0].mSequence == Storyboard.Shots[2] );
    TestTrue( TEXT( "The second panel of the focused board shows its second shot" ), Panels[1].mSequence == Storyboard.Shots[3] );
    TestEqual( TEXT( "The panel of the first shot of the focused board stays on its frame of the storyboard, 48, not on the frame 0 of the board" ), Panels[0].GlobalFrame.Value, 48000 );
    TestEqual( TEXT( "The panel of the second shot of the focused board stays on its frame of the storyboard, 72, not on the frame 24 of the board" ), Panels[1].GlobalFrame.Value, 72000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationExportAssetsAnimationCreatedInAShotGivesAPanelAtTheStartOfThisShotTest, "Odyssey.Epos.Integration.Export.Assets.AnimationCreatedInAShotGivesAPanelAtTheStartOfThisShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationExportAssetsAnimationCreatedInAShotGivesAPanelAtTheStartOfThisShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || !Storyboard.AddCameraWithAnimation( 1 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The time is inside the shot holding the animation: its camera and its animation actor are spawned
    Storyboard.GoToFrame( 24 );

    // The settings of a new export: a panel on each animation cut only. The 3 other shots hold no animation
    const FExportMarkSettings DefaultMarkSettings = FExportMarkSettings();
    const FExportStruct ExportStruct = ConvertIntegrationExportStoryboard( Storyboard, MovieSceneSequenceID::Root, DefaultMarkSettings );
    const TArray<FExportPanel>& Panels = ExportStruct.Panels;

    if( Panels.Num() == 0 )
    {
        AddError( TEXT( "The animation created by the tools in the second shot of the first board gives no panel to an export of the animation cuts" ) );
        return true;
    }

    // The animation starts with its shot, played from the frame 24 of the storyboard
    TestTrue( TEXT( "The first panel of an export of the animation cuts shows the only shot holding an animation" ), Panels[0].mSequence == Storyboard.Shots[1] );
    TestEqual( TEXT( "The first panel of the animation is on the frame 24 of the storyboard, where its shot starts" ), Panels[0].GlobalFrame.Value, 24000 );

    return true;
}

//---
// Image sequence: name of the image of a panel
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationExportAssetsDefaultPatternNamesTheImageOfAPanelWithTheIndexesOfTheNamingConventionTest, "Odyssey.Epos.Integration.Export.Assets.DefaultPatternNamesTheImageOfAPanelWithTheIndexesOfTheNamingConvention", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationExportAssetsDefaultPatternNamesTheImageOfAPanelWithTheIndexesOfTheNamingConventionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The naming convention settings of the fixture: boards indexed from 7 by steps of 5 on 3 digits, shots from 8 by steps of 6 on 5 digits.
    // The shot of a panel is found through its camera cut: the first and the last shot get a camera
    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || !Storyboard.AddCameraWithAnimation( 0 ) || !Storyboard.AddCameraWithAnimation( 3 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const FExportStruct ExportStruct = ConvertIntegrationExportStoryboard( Storyboard, MovieSceneSequenceID::Root, MakeIntegrationExportMarkSettings( false, true ) );
    if( ExportStruct.Panels.Num() != 4 )
    {
        AddError( FString::Printf( TEXT( "The storyboard of 4 shots gives %d panels instead of 4: the test cannot run" ), ExportStruct.Panels.Num() ) );
        return true;
    }

    // The options of a new export: the pattern of the code, and the panel index on 4 digits. The exporter names the panel N with the index N
    const FExportImageSequenceOptions Options;
    FExportImageSequenceNamingFormatter Formatter( ExportStruct.mSequencer, &ExportStruct.Panels[3], 3, &Options );

    FString Name;
    const bool bIsFormatted = Formatter.FormatName( Options.Pattern, Name );

    // Fourth panel - name of the storyboard asset - second board created (7 + 5) - fourth shot created (8 + 3 x 6) - frame 72, on the 4 digits of the Sequencer
    TestTrue( TEXT( "The name of the image of the last panel of the storyboard is formatted" ), bIsFormatted );
    TestEqual( TEXT( "The image of the last panel is named after the storyboard, and the indexes the naming convention gave to its board and to its shot" ), Name, FString( TEXT( "0004-IntegrationStoryboard-seq012-sh00026-p0072" ) ) );

    return true;
}

//---
// PDF: data of the panels
//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationExportAssetsLastPanelLastsUntilTheEndOfTheStoryboardResizedByTheToolsTest, "Odyssey.Epos.Integration.Export.Assets.LastPanelLastsUntilTheEndOfTheStoryboardResizedByTheTools", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationExportAssetsLastPanelLastsUntilTheEndOfTheStoryboardResizedByTheToolsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The storyboard is created with 48 frames: the insertion of its second board, over [48, 96), makes it end at the frame 96
    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const FExportStruct ExportStruct = ConvertIntegrationExportStoryboard( Storyboard, MovieSceneSequenceID::Root, MakeIntegrationExportMarkSettings( false, true ) );
    if( ExportStruct.Panels.Num() != 4 )
    {
        AddError( FString::Printf( TEXT( "The storyboard of 4 shots gives %d panels instead of 4: the test cannot run" ), ExportStruct.Panels.Num() ) );
        return true;
    }

    const int32 Duration = UExportPDFBlueprintLibrary::GetPanelDuration( ExportStruct, 3 );

    TestEqual( TEXT( "The last panel, on the frame 72 of a storyboard grown to 96 frames by its boards, lasts 24 frames, 24000 ticks" ), Duration, 24000 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationExportAssetsPanelShotNameIsTheNameGivenToItsShotByTheNamingConventionTest, "Odyssey.Epos.Integration.Export.Assets.PanelShotNameIsTheNameGivenToItsShotByTheNamingConvention", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationExportAssetsPanelShotNameIsTheNameGivenToItsShotByTheNamingConventionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    // The naming convention settings of the fixture: shots named "ts_{shot-index}_{take-index}", index from 8 by steps of 6 on 5 digits, take 3 on 3 digits
    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    const FExportStruct ExportStruct = ConvertIntegrationExportStoryboard( Storyboard, MovieSceneSequenceID::Root, MakeIntegrationExportMarkSettings( false, true ) );
    if( ExportStruct.Panels.Num() != 4 )
    {
        AddError( FString::Printf( TEXT( "The storyboard of 4 shots gives %d panels instead of 4: the test cannot run" ), ExportStruct.Panels.Num() ) );
        return true;
    }

    const FText ShotName = UExportPDFBlueprintLibrary::GetPanelShotName( ExportStruct, 2 );

    // Third shot created: index 8 + 2 x 6
    TestEqual( TEXT( "The shot name of the third panel is the name the naming convention gives to the third shot created in the storyboard" ), ShotName.ToString(), FString( TEXT( "ts_00020_003" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposIntegrationExportAssetsNoteCreatedInAShotIsTheNoteOfThePanelOfThisShotTest, "Odyssey.Epos.Integration.Export.Assets.NoteCreatedInAShotIsTheNoteOfThePanelOfThisShot", Odyssey::Epos::SequenceEditorTests::TestFlags )

bool
FEposIntegrationExportAssetsNoteCreatedInAShotIsTheNoteOfThePanelOfThisShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::SequenceEditorTests;

    FTestIntegrationStoryboard Storyboard;
    if( !Storyboard.CreateRoot() || !Storyboard.OpenInSequencer() || !Storyboard.BuildHierarchy() || !Storyboard.AddNote( 1 ) )
    {
        AddError( FTestIntegrationStoryboard::GetNotBuiltMessage() );
        return true;
    }

    // The note asset the tool created for the second shot, read from the asset registry
    const TArray<FAssetData> NoteAssets = Storyboard.Sandbox.FindAssets( UStoryNote::StaticClass() );
    if( NoteAssets.Num() != 1 )
    {
        AddError( FString::Printf( TEXT( "The folder of the storyboard holds %d note assets instead of the one created in the second shot: the test cannot run" ), NoteAssets.Num() ) );
        return true;
    }

    const FExportStruct ExportStruct = ConvertIntegrationExportStoryboard( Storyboard, MovieSceneSequenceID::Root, MakeIntegrationExportMarkSettings( false, true ) );
    if( ExportStruct.Panels.Num() != 4 )
    {
        AddError( FString::Printf( TEXT( "The storyboard of 4 shots gives %d panels instead of 4: the test cannot run" ), ExportStruct.Panels.Num() ) );
        return true;
    }

    const TArray<UStoryNote*> NotesOfFirstPanel = UExportPDFBlueprintLibrary::GetPanelNotes( ExportStruct, 0 );
    const TArray<UStoryNote*> NotesOfSecondPanel = UExportPDFBlueprintLibrary::GetPanelNotes( ExportStruct, 1 );

    TestEqual( TEXT( "The panel of the first shot, which holds no note, has no note" ), NotesOfFirstPanel.Num(), 0 );
    if( TestEqual( TEXT( "The panel of the second shot, where the note was created, has 1 note" ), NotesOfSecondPanel.Num(), 1 ) )
    {
        TestTrue( TEXT( "The note of the panel of the second shot is the note asset created by the tool" ), NotesOfSecondPanel[0] == NoteAssets[0].GetAsset() );
    }

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
