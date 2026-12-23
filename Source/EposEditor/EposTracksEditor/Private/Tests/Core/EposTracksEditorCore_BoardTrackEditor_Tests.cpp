// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

// Tests of the editor of the board track (FCinematicBoardTrackEditor) and of the interface it gives to each section
// of the board track in the Sequencer (FCinematicBoardSection).
//
// The track editor and the section interface of a test are created like the Sequencer creates them:
// FCinematicBoardTrackEditor::CreateTrackEditor(), then MakeSectionInterface(). The commands are run through
// the command list of the Sequencer, so on the track editor the Sequencer created itself.
//
// The members of both classes which are not public are called through their nested class FTest
// (Tests/Access/EposTracksEditorTestAccess_CinematicBoardSection.h and ..._CinematicBoardTrackEditor.h).

#include "Camera/CameraComponent.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/UnrealString.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Commands/UICommandInfo.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/MultiBox/MultiBox.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/MultiBox/MultiBoxDefs.h"
#include "IMovieScenePlayer.h"
#include "ISequencer.h"
#include "ISequencerSection.h"
#include "ISequencerTrackEditor.h"
#include "Input/DragAndDrop.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Internationalization/Text.h"
#include "Layout/Children.h"
#include "Layout/Geometry.h"
#include "LevelSequence.h"
#include "MVVM/ViewModels/ViewDensity.h"
#include "Math/Range.h"
#include "Math/Vector2D.h"
#include "Misc/Attribute.h"
#include "Misc/AutomationTest.h"
#include "Misc/FrameNumber.h"
#include "Misc/FrameRate.h"
#include "Misc/Guid.h"
#include "Misc/Optional.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSequenceID.h"
#include "MovieSceneToolsUserSettings.h"
#include "MovieSceneTrack.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Sections/MovieScene3DTransformSection.h"
#include "Sections/MovieSceneSubSection.h"
#include "Styling/SlateTypes.h"
#include "Templates/Casts.h"
#include "Templates/SharedPointer.h"
#include "Templates/UniquePtr.h"
#include "Tracks/MovieScene3DTransformTrack.h"
#include "Tracks/MovieSceneSubTrack.h"
#include "Types/SlateEnums.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Variants/MovieSceneTimeWarpVariant.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "ArrangeSectionsType.h"
#include "Board/BoardSequence.h"
#include "CinematicBoardTrack/CinematicBoardSection.h"
#include "CinematicBoardTrack/CinematicBoardTrackEditor.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardSection.h"
#include "CinematicBoardTrack/MovieSceneCinematicBoardTrack.h"
#include "EposSequenceHelpers.h"
#include "EposTracksEditorCommands.h"
#include "OdysseyAnimation.h"
#include "SequenceNameElements.h"
#include "Shot/ShotSequence.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutSection.h"
#include "SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h"
#include "Tests/Access/EposTracksEditorTestAccess_CinematicBoardSection.h"
#include "Tests/Access/EposTracksEditorTestAccess_CinematicBoardTrackEditor.h"
#include "Tests/EposTracksEditorTestUtils.h"
#include "Tools/EposSequenceTools.h"

#if WITH_DEV_AUTOMATION_TESTS

// Not tested until decided (Documentation/Tests/EposSuspectedBugs.md):
// - EPOS-BUG-026: the end of a section after its leading edge is dragged (only its start is asserted);
// - EPOS-BUG-159, EPOS-BUG-160, EPOS-BUG-193: the thumbnails of the timeline of the animations (no shot of a board holds a timeline section here,
//   but the one of the view camera test, whose animation has no cell);
// - EPOS-BUG-161: the height attribute and the delegate an interface leaves on its section once destroyed (the fixture removes them);
// - EPOS-BUG-162: the row height of the track written by GetSectionHeight (only the returned height is asserted);
// - EPOS-BUG-163: the background color shown and set by the context menu of a section;
// - EPOS-BUG-164: the display name asked for a section which is not a board section;
// - EPOS-BUG-165: SupportsSequence without focused sequence, and with a subclass of the board or shot sequence;
// - EPOS-BUG-248: where the section is saved in the transaction of its rename (the undo of the rename is in the Undo tests).
//
// Not tested either:
// - a Sequencer opened on a level sequence (the [Add Track] case of SupportsSequence for a level sequence): the test Sequencers are only proven on boards and shots;
// - the drop of an asset on the track (the asset drag and drop operation builds an asset thumbnail and a window), and what is painted: see the report of this file;
// - a name committed with Enter which is the current name: nothing observable changes, but the transaction which is not opened;
// - the lowest height of a section: it is an unnamed value of GetSectionHeight, to name in FCinematicBoardSection first;
// - the camera cut chosen among several ones by its row then by its overlap priority (FindCameraCutComponentRecursive):
//   the camera cut track of a shot holds one section only, so the rule cannot be reached with the sequences of the plugin;
// - the view range and the geometry a view state reads from a Sequencer: the documentation of the view range (padded by the width of a key)
//   and the code (the view range itself) differ, and the time slider of a Sequencer without window has no geometry;
// - the entries of the takes menu while an animation of the shot is opened in an editor: see the tests of the takes (ToolsTake);
// - a takes menu built for a section which plays no sequence: see the report of this file.

// Every range below is given in displayed frames: 1 displayed frame = 1000 ticks, and 24 displayed frames last 1 second.

namespace Odyssey
{
namespace Epos
{
namespace TracksEditorTests
{

/** Create a track editor of the board track for a Sequencer, like the Sequencer does, or return null without Sequencer. */
static TSharedPtr<ISequencerTrackEditor>
CreateBoardTrackEditorTestTrackEditor( const TSharedPtr<ISequencer>& Sequencer )
{
    if( !Sequencer.IsValid() )
    {
        return nullptr;
    }

    return FCinematicBoardTrackEditor::CreateTrackEditor( Sequencer.ToSharedRef() );
}

/**
 * Remove from a board section what its interface gave it: the attribute reading the height of the widget of the interface,
 * and the delegate telling the interface that the section plays another sequence.
 *
 * Both call the interface, which does not remove them when it is destroyed.
 */
static void
UnbindBoardTrackEditorTestSection( UMovieSceneCinematicBoardSection* Section )
{
    if( IsValid( Section ) )
    {
        Section->SetWidgetHeight( TAttribute<float>( 0.f ) );
        Section->OnSequenceChanged().Unbind();
    }
}

/**
 * A transient test board, arranged on one row whatever the settings of the user, then a Sequencer opened on it and a track editor of its board track.
 *
 * How to use it: create it with a number of consecutive sections of 24 frames, each one playing its own shot of 24 frames
 * (with 3 shots: [0,24), [24,48) and [48,72)), add the other sections with AddSequence(), then call Open().
 *
 * The world of the editor and its transactions are restored on destruction: the track editor opens transactions.
 */
struct FBoardTrackEditorTestBoard
{
    explicit FBoardTrackEditorTestBoard( int32 ShotCount = 0 )
        : ArrangeSectionsSetting( EArrangeSections::OnOneRow )
    {
        Board = Sequences.CreateBoard();
        Track = FTestSequences::GetBoardTrack( Board );

        for( int32 ShotIndex = 0; ShotIndex < ShotCount; ShotIndex++ )
        {
            UShotSequence* Shot = Sequences.CreateShot();
            Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 24 ) );
            AddSequence( Shot, ShotIndex * 24, 24 );
        }
    }

    FBoardTrackEditorTestBoard( const FBoardTrackEditorTestBoard& ) = delete;
    FBoardTrackEditorTestBoard& operator=( const FBoardTrackEditorTestBoard& ) = delete;

    /** Message of the tests whose board is not built or whose Sequencer is not opened. */
    static const TCHAR* GetNotOpenedMessage()
    {
        return TEXT( "The sections of the test board are created, and a Sequencer and a track editor are opened on the board" );
    }

    /**
     * Add to the board track a section playing a sequence, and return it, or null if it is not created.
     *
     * To call before Open().
     */
    UMovieSceneCinematicBoardSection* AddSequence( UMovieSceneSequence* Sequence, int32 StartFrame, int32 DurationInFrames )
    {
        UMovieSceneCinematicBoardSection* Section = Cast<UMovieSceneCinematicBoardSection>( FTestSequences::AddSection( Board, Sequence, StartFrame, DurationInFrames ) );
        Sections.Add( Section );

        return Section;
    }

    /** Remove the board track of the board: to call before Open(), on a board without section. */
    void RemoveBoardTrack()
    {
        if( Track )
        {
            Board->GetMovieScene()->RemoveTrack( *Track );
            Track = nullptr;
        }
    }

    /**
     * Open a Sequencer on the board, make it compile the played sequences, and create a track editor of the board track.
     *
     * @return  Whether every section asked is created, and the Sequencer and the track editor exist.
     */
    bool Open()
    {
        BareSequencer = MakeUnique<FTestBareSequencer>( Board );
        if( !BareSequencer->Sequencer.IsValid() )
        {
            return false;
        }

        BareSequencer->Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        BareSequencer->Sequencer->ForceEvaluate();

        TrackEditor = CreateBoardTrackEditorTestTrackEditor( BareSequencer->Sequencer );

        return TrackEditor.IsValid() && !Sections.Contains( nullptr );
    }

    /** Return the Sequencer, null before Open(). */
    TSharedPtr<ISequencer> GetSequencer() const
    {
        if( !BareSequencer.IsValid() )
        {
            return nullptr;
        }

        return BareSequencer->Sequencer;
    }

    /** Return the number of board tracks of the board. */
    int32 CountBoardTracks() const
    {
        const TArray<UMovieSceneTrack*>& BoardTracks = Board->GetMovieScene()->GetTracks();

        int32 BoardTrackCount = 0;
        for( const UMovieSceneTrack* BoardOrOtherTrack : BoardTracks )
        {
            if( BoardOrOtherTrack && BoardOrOtherTrack->IsA<UMovieSceneCinematicBoardTrack>() )
            {
                ++BoardTrackCount;
            }
        }

        return BoardTrackCount;
    }

    /** Return the board track of the board as it is now, or null if the board has none. */
    UMovieSceneCinematicBoardTrack* FindBoardTrack() const
    {
        return FTestSequences::GetBoardTrack( Board );
    }

    /** The way to arrange the sections during the test. */
    FTestArrangeSectionsSetting ArrangeSectionsSetting;

    /** The owner of the board and of its shots. */
    FTestSequences Sequences;

    /** Restores the world of the editor and forgets its transactions, once the Sequencer is closed. */
    FTestEditorWorldScope WorldScope;

    /** The board the Sequencer is opened on. */
    UBoardSequence* Board = nullptr;

    /** The board track the board is created with, null once removed. */
    UMovieSceneCinematicBoardTrack* Track = nullptr;

    /** The sections of the board, in the order they are added. */
    TArray<UMovieSceneCinematicBoardSection*> Sections;

    /** The Sequencer, closed before the world is restored and the sequences are destroyed. */
    TUniquePtr<FTestBareSequencer> BareSequencer;

    /** A track editor of the board track, created like the Sequencer creates its own. */
    TSharedPtr<ISequencerTrackEditor> TrackEditor;
};

/**
 * The interface of a board section in the Sequencer, created by a track editor of the board track like the Sequencer does.
 *
 * On destruction, what the interface gave to the section is removed from it (see UnbindBoardTrackEditorTestSection()).
 *
 * Declare it after the Sequencer of the test: it is then destroyed first.
 */
struct FBoardTrackEditorTestSection
{
    FBoardTrackEditorTestSection( const TSharedPtr<ISequencerTrackEditor>& InTrackEditor, UMovieSceneSubSection* InSection )
        : TrackEditor( InTrackEditor )
        , Section( Cast<UMovieSceneCinematicBoardSection>( InSection ) )
    {
        UMovieSceneTrack* Track = Section ? Section->GetTypedOuter<UMovieSceneTrack>() : nullptr;
        if( TrackEditor.IsValid() && Track )
        {
            const TSharedRef<ISequencerSection> SectionInterface = TrackEditor->MakeSectionInterface( *Section, *Track, FGuid() );
            Interface = StaticCastSharedRef<FCinematicBoardSection>( SectionInterface );
        }
    }

    ~FBoardTrackEditorTestSection()
    {
        UnbindBoardTrackEditorTestSection( Section );
    }

    FBoardTrackEditorTestSection( const FBoardTrackEditorTestSection& ) = delete;
    FBoardTrackEditorTestSection& operator=( const FBoardTrackEditorTestSection& ) = delete;

    /** Message of the tests whose section interface is not created. */
    static const TCHAR* GetNotCreatedMessage()
    {
        return TEXT( "The track editor creates the interface of the board section" );
    }

    /** The track editor which created the interface: the interface does not keep it alive. */
    TSharedPtr<ISequencerTrackEditor> TrackEditor;

    /** The section the interface shows. */
    UMovieSceneCinematicBoardSection* Section = nullptr;

    /** The interface, null if it is not created. */
    TSharedPtr<FCinematicBoardSection> Interface;
};

/** A test shot with a camera, and the transform section of this camera. */
struct FBoardTrackEditorTestCameraShot
{
    /** The shot. */
    UShotSequence* Shot = nullptr;

    /** The section of the transform track of the camera, null if it is not created. */
    UMovieScene3DTransformSection* TransformSection = nullptr;
};

/**
 * Create a test shot of 24 frames whose camera cut lasts the whole shot, and whose camera has a transform section without key.
 *
 * The camera is a binding of the shot only: no actor is spawned.
 */
static FBoardTrackEditorTestCameraShot
CreateBoardTrackEditorTestCameraShot( FTestSequences& Sequences )
{
    FBoardTrackEditorTestCameraShot CameraShot;
    CameraShot.Shot = Sequences.CreateShot();
    UMovieScene* MovieScene = CameraShot.Shot->GetMovieScene();

    const FGuid CameraBinding = MovieScene->AddPossessable( TEXT( "Camera" ), ACineCameraActor::StaticClass() );

    UMovieSceneTrack* CutTrack = MovieScene->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() );
    UMovieSceneSingleCameraCutSection* CutSection = CutTrack ? Cast<UMovieSceneSingleCameraCutSection>( CutTrack->CreateNewSection() ) : nullptr;
    if( CutSection )
    {
        CutSection->SetCameraGuid( CameraBinding );
        CutTrack->AddSection( *CutSection );
    }

    // Gives the range [0, 24) to the playback of the shot and to the section of its camera cut
    CameraShot.Shot->Resize( FramesToTicks( 24 ) );

    UMovieSceneTrack* TransformTrack = MovieScene->AddTrack( UMovieScene3DTransformTrack::StaticClass(), CameraBinding );
    UMovieScene3DTransformSection* TransformSection = TransformTrack ? Cast<UMovieScene3DTransformSection>( TransformTrack->CreateNewSection() ) : nullptr;
    if( TransformSection )
    {
        TransformSection->SetRange( TRange<FFrameNumber>::All() );
        TransformTrack->AddSection( *TransformSection );
        CameraShot.TransformSection = TransformSection;
    }

    return CameraShot;
}

/**
 * Add a key to a channel of the transform of the camera of a test shot.
 *
 * @param CameraShot    The shot and the transform section of its camera.
 * @param ChannelIndex  The channel: 0 is the location X, 1 the location Y.
 * @param Frame         The displayed frame of the shot receiving the key.
 * @return              Whether the key is added.
 */
static bool
AddBoardTrackEditorTestCameraKey( const FBoardTrackEditorTestCameraShot& CameraShot, int32 ChannelIndex, int32 Frame )
{
    if( !CameraShot.TransformSection )
    {
        return false;
    }

    const TArrayView<FMovieSceneDoubleChannel*> Channels = CameraShot.TransformSection->GetChannelProxy().GetChannels<FMovieSceneDoubleChannel>();
    if( !Channels.IsValidIndex( ChannelIndex ) )
    {
        return false;
    }

    Channels[ChannelIndex]->AddLinearKey( FrameToTick( Frame ), 0.0 );

    return true;
}

/**
 * Give to the name elements of a sequence the values the tooltip tests expect:
 * studio "TestStudio" (TS), license "TestLicense" (TL), production "TestProduction" (TP), serie, season 4, episode 6, part "TestPart", initials "TU".
 */
static void
SetBoardTrackEditorTestNameElements( FSequenceNameElements& NameElements )
{
    NameElements.StudioName = TEXT( "TestStudio" );
    NameElements.StudioAcronym = TEXT( "TS" );
    NameElements.LicenseName = TEXT( "TestLicense" );
    NameElements.LicenseAcronym = TEXT( "TL" );
    NameElements.ProductionName = TEXT( "TestProduction" );
    NameElements.ProductionAcronym = TEXT( "TP" );
    NameElements.IsSerie = true;
    NameElements.Season = 4;
    NameElements.Episode = 6;
    NameElements.Part = TEXT( "TestPart" );
    NameElements.Initials = TEXT( "TU" );
}

/** Create a transient test board of 24 frames without section, whose name elements are the ones of SetBoardTrackEditorTestNameElements() and whose index is 7. */
static UBoardSequence*
CreateBoardTrackEditorTestNamedBoard( FTestSequences& Sequences )
{
    UBoardSequence* NamedBoard = Sequences.CreateBoard();
    NamedBoard->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 24 ) );
    SetBoardTrackEditorTestNameElements( NamedBoard->NameElements );
    NamedBoard->NameElements.Index = 7;

    return NamedBoard;
}

/** Return the tooltip of a board section as written in the code, whatever the language of the editor (the texts of the tooltip are translated). */
static FString
GetBoardTrackEditorTestSourceToolTip( const FCinematicBoardSection& Interface )
{
    return Interface.GetSectionToolTip().BuildSourceString();
}

/**
 * Return a number as the texts of the editor write it: the digits depend on the locale of the editor, even in a text read as written in the code.
 *
 * The expected tooltips are built with it, so the tooltip tests pass whatever the locale of the user.
 */
static FString
GetBoardTrackEditorTestNumber( int32 Number )
{
    return FText::AsNumber( Number ).ToString();
}

/** Return a level sequence: a sequence which is neither a board nor a shot. */
static ULevelSequence*
CreateBoardTrackEditorTestLevelSequence()
{
    ULevelSequence* LevelSequence = NewObject<ULevelSequence>( GetTransientPackage(), NAME_None, RF_Transient );
    LevelSequence->Initialize();

    return LevelSequence;
}

/**
 * Return the track editor of the board track behind the interface the Sequencer knows.
 *
 * To call with a valid track editor created by CreateBoardTrackEditorTestTrackEditor(): its class is then FCinematicBoardTrackEditor.
 */
static FCinematicBoardTrackEditor&
GetBoardTrackEditorTestBoardTrackEditor( const TSharedPtr<ISequencerTrackEditor>& TrackEditor )
{
    return static_cast<FCinematicBoardTrackEditor&>( *TrackEditor );
}

/** Return the entries of a menu under construction, in the order they were added, without its other blocks (headings, separators, widgets). */
static TArray<TSharedRef<const FMultiBlock>>
GetBoardTrackEditorTestMenuEntries( FMenuBuilder& MenuBuilder )
{
    TArray<TSharedRef<const FMultiBlock>> Entries;
    const TArray<TSharedRef<const FMultiBlock>>& Blocks = MenuBuilder.GetMultiBox()->GetBlocks();
    for( const TSharedRef<const FMultiBlock>& Block : Blocks )
    {
        if( Block->GetType() == EMultiBlockType::MenuEntry )
        {
            Entries.Add( Block );
        }
    }

    return Entries;
}

/**
 * Build the context menu of a board section in a new menu, and return the texts this menu shows, from top to bottom:
 * the titles of its parts, in upper case like a menu shows them, and the labels of its entries.
 *
 * The menu is not opened: its widget is built without window. The titles are only known by the widget of the menu (their blocks are private to Slate).
 *
 * @param Interface The interface of the section. Its widget is generated first, like the Sequencer does: an entry of the menu is bound to it.
 */
static TArray<FString>
BuildBoardTrackEditorTestContextMenuTexts( FCinematicBoardSection& Interface )
{
    const TSharedRef<SWidget> SectionWidget = Interface.GenerateSectionWidget();

    FMenuBuilder MenuBuilder( /* bInShouldCloseWindowAfterMenuSelection */ true, nullptr );
    Interface.BuildSectionContextMenu( MenuBuilder, FGuid() );

    TArray<FString> MenuTexts;
    AddTestWidgetTexts( MenuBuilder.MakeWidget(), MenuTexts );

    return MenuTexts;
}

/**
 * Return a part of the texts of a menu as one text: the text above an entry (the title of its part, for the first entry of a part),
 * then this entry and the ones under it, separated by " | ".
 *
 * @param MenuTexts     The texts of the menu, from top to bottom.
 * @param FirstEntry    Label of the first entry of the part.
 * @param EntryCount    Number of entries of the part.
 * @return              The part, shorter if the menu ends before, or an empty text if the menu does not show the first entry under another text.
 */
static FString
GetBoardTrackEditorTestMenuPart( const TArray<FString>& MenuTexts, const FString& FirstEntry, int32 EntryCount )
{
    const int32 FirstEntryIndex = MenuTexts.IndexOfByKey( FirstEntry );
    if( FirstEntryIndex < 1 )
    {
        return FString();
    }

    TArray<FString> PartTexts;
    for( int32 TextIndex = FirstEntryIndex - 1; TextIndex < FirstEntryIndex + EntryCount && TextIndex < MenuTexts.Num(); ++TextIndex )
    {
        PartTexts.Add( MenuTexts[TextIndex] );
    }

    return FString::Join( PartTexts, TEXT( " | " ) );
}

/**
 * The test board of the takes (FTestTakeBoard), a Sequencer opened on it, and the interface of its first section:
 * the section over the frames 0 to 48, which plays FirstShot and whose second take is TakeShot.
 *
 * The Sequencer is the one the tests of the takes use: the entry of a take switches the take with the tool of the takes.
 * The world of the editor and its transactions are restored on destruction: switching a take opens a transaction.
 */
struct FBoardTrackEditorTestTakesMenu
{
    FBoardTrackEditorTestTakesMenu()
        : ArrangeSectionsSetting( EArrangeSections::OnOneRow )
        , TakeBoard( Sequences )
        , TestSequencer( TakeBoard.Board )
        , TestSection( CreateBoardTrackEditorTestTrackEditor( TestSequencer.Sequencer ), TakeBoard.Section )
    {
    }

    FBoardTrackEditorTestTakesMenu( const FBoardTrackEditorTestTakesMenu& ) = delete;
    FBoardTrackEditorTestTakesMenu& operator=( const FBoardTrackEditorTestTakesMenu& ) = delete;

    /** Message of the tests whose board or section interface is not created. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The two sections of the test board of the takes are created, and a track editor creates the interface of the first one" );
    }

    /** Return whether the two sections of the board and the interface of the first one are created. */
    bool IsBuilt() const
    {
        return TakeBoard.IsValid() && TestSection.Interface.IsValid();
    }

    /** Build the takes menu of the section in a new menu, and return its entries. To call on a built fixture. */
    TArray<TSharedRef<const FMultiBlock>> BuildEntries()
    {
        FMenuBuilder MenuBuilder( /* bInShouldCloseWindowAfterMenuSelection */ true, nullptr );
        FCinematicBoardSection::FTest::AddTakesMenu( *TestSection.Interface, MenuBuilder );

        return GetBoardTrackEditorTestMenuEntries( MenuBuilder );
    }

    /** The way to arrange the sections during the test. */
    FTestArrangeSectionsSetting ArrangeSectionsSetting;

    /** The owner of the board and of its shots. */
    FTestSequences Sequences;

    /** The board, its two sections and the shot of the second take. */
    FTestTakeBoard TakeBoard;

    /** Restores the world of the editor and forgets its transactions, once the Sequencer is closed. */
    FTestEditorWorldScope WorldScope;

    /** The Sequencer opened on the board. */
    FTestSpawningSequencer TestSequencer;

    /** The interface of the first section: destroyed before the Sequencer is closed. */
    FBoardTrackEditorTestSection TestSection;
};

/**
 * The hierarchy of test sequences FTestBoardHierarchy, whose two shots each show a camera of the world of the editor:
 *
 *   RootBoard:   [0, 24) NestedBoard    [24, 48) Shot
 *   NestedBoard: [0, 24) NestedShot
 *
 * Shot possesses Camera and NestedShot possesses NestedCamera. The camera cut of each shot shows its camera over the frames 0 to 24 of the shot.
 * The cameras are possessed, not spawned: the Sequencer finds them whatever its time.
 *
 * After a change of a camera cut, call Refresh().
 */
struct FBoardTrackEditorTestCameraHierarchy
    : public FTestBoardHierarchy
{
    FBoardTrackEditorTestCameraHierarchy()
    {
        Camera = Actors.Spawn<ACineCameraActor>();
        NestedCamera = Actors.Spawn<ACineCameraActor>();

        ShotCut = AddCameraCut( *Shot, Camera );
        NestedShotCut = AddCameraCut( *NestedShot, NestedCamera );

        // The Sequencer is already opened on the empty shots
        Refresh();
    }

    ~FBoardTrackEditorTestCameraHierarchy()
    {
        // The Sequencer is closed before the cameras are destroyed
        BareSequencer.Reset();
    }

    /** Message of the tests whose hierarchy is not built. */
    static const TCHAR* GetNotBuiltMessage()
    {
        return TEXT( "The hierarchy of the test is built, and each of its two shots has a camera cut showing a possessed camera" );
    }

    /** Return whether the hierarchy of the sequences is built and each shot has its camera and its camera cut. */
    bool IsBuilt() const
    {
        return FTestBoardHierarchy::IsBuilt() && Camera && NestedCamera && ShotCut && NestedShotCut;
    }

    /** Return the hierarchy compiled by the Sequencer, or null if there is none. */
    const FMovieSceneSequenceHierarchy* GetCompiledHierarchy() const
    {
        return BareSequencer->Sequencer->GetEvaluationTemplate().GetHierarchy();
    }

    FTestEditorActors Actors;

    /** The camera possessed by Shot. */
    ACineCameraActor* Camera = nullptr;

    /** The camera possessed by NestedShot. */
    ACineCameraActor* NestedCamera = nullptr;

    /** The camera cut of Shot, over the frames 0 to 24 of the shot, null if it is not created. */
    UMovieSceneSingleCameraCutSection* ShotCut = nullptr;

    /** The camera cut of NestedShot, over the frames 0 to 24 of the shot, null if it is not created. */
    UMovieSceneSingleCameraCutSection* NestedShotCut = nullptr;

private:
    /** Make a shot possess a camera and show it with a camera cut over the frames 0 to 24, and return the camera cut, or null if it is not created. */
    static UMovieSceneSingleCameraCutSection* AddCameraCut( UMovieSceneSequence& Sequence, ACineCameraActor* CameraToShow )
    {
        if( !CameraToShow )
        {
            return nullptr;
        }

        const FGuid CameraBinding = Sequence.CreatePossessable( CameraToShow );
        UMovieSceneTrack* CutTrack = Sequence.GetMovieScene()->AddCameraCutTrack( UMovieSceneSingleCameraCutTrack::StaticClass() );
        UMovieSceneSingleCameraCutSection* CutSection = CutTrack ? Cast<UMovieSceneSingleCameraCutSection>( CutTrack->CreateNewSection() ) : nullptr;
        if( !CameraBinding.IsValid() || !CutSection )
        {
            return nullptr;
        }

        CutSection->SetCameraGuid( CameraBinding );
        CutSection->SetRange( FramesToRange( 0, 24 ) );
        CutTrack->AddSection( *CutSection );

        return CutSection;
    }
};

} // namespace TracksEditorTests
} // namespace Epos
} // namespace Odyssey

//---
// Sequences supported by the track editor

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsSequenceAcceptsTheFocusedBoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsSequenceAcceptsTheFocusedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsSequenceAcceptsTheFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    TestTrue( TEXT( "The board track is offered to the board focused by the Sequencer" ), TestBoard.TrackEditor->SupportsSequence( TestBoard.Board ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsSequenceAcceptsABoardDroppedOnABoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsSequenceAcceptsABoardDroppedOnABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsSequenceAcceptsABoardDroppedOnABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UBoardSequence* OtherBoard = TestBoard.Sequences.CreateBoard();
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    TestTrue( TEXT( "Another board is accepted by the board track of the focused board" ), TestBoard.TrackEditor->SupportsSequence( OtherBoard ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsSequenceAcceptsAShotDroppedOnABoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsSequenceAcceptsAShotDroppedOnABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsSequenceAcceptsAShotDroppedOnABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UShotSequence* Shot = TestBoard.Sequences.CreateShot();
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    TestTrue( TEXT( "A shot is accepted by the board track of the focused board" ), TestBoard.TrackEditor->SupportsSequence( Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesALevelSequenceDroppedOnABoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsSequenceRefusesALevelSequenceDroppedOnABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesALevelSequenceDroppedOnABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    ULevelSequence* LevelSequence = CreateBoardTrackEditorTestLevelSequence();
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    TestFalse( TEXT( "A level sequence is refused by the board track of the focused board" ), TestBoard.TrackEditor->SupportsSequence( LevelSequence ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesNoSequenceTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsSequenceRefusesNoSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesNoSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    TestFalse( TEXT( "No sequence is refused by the board track of the focused board" ), TestBoard.TrackEditor->SupportsSequence( nullptr ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesTheFocusedShotTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsSequenceRefusesTheFocusedShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesTheFocusedShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 24 ) );
    FTestBareSequencer BareSequencer( Shot );
    const TSharedPtr<ISequencerTrackEditor> TrackEditor = CreateBoardTrackEditorTestTrackEditor( BareSequencer.Sequencer );
    if( !TestTrue( TEXT( "A track editor of the board track is created for a Sequencer opened on a shot" ), TrackEditor.IsValid() ) )
    {
        return true;
    }

    TestFalse( TEXT( "The board track is not offered to the shot focused by the Sequencer" ), TrackEditor->SupportsSequence( Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesAShotDroppedOnAShotTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsSequenceRefusesAShotDroppedOnAShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsSequenceRefusesAShotDroppedOnAShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* FocusedShot = Sequences.CreateShot();
    FocusedShot->Resize( FramesToTicks( 24 ) );
    UShotSequence* OtherShot = Sequences.CreateShot();
    FTestBareSequencer BareSequencer( FocusedShot );
    const TSharedPtr<ISequencerTrackEditor> TrackEditor = CreateBoardTrackEditorTestTrackEditor( BareSequencer.Sequencer );
    if( !TestTrue( TEXT( "A track editor of the board track is created for a Sequencer opened on a shot" ), TrackEditor.IsValid() ) )
    {
        return true;
    }

    TestFalse( TEXT( "A shot is refused when the focused sequence is a shot, which has no board track" ), TrackEditor->SupportsSequence( OtherShot ) );

    return true;
}

//---
// Tracks supported by the track editor

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsTypeAcceptsTheBoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsTypeAcceptsTheBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsTypeAcceptsTheBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    TestTrue( TEXT( "The track editor of the board track edits the board tracks" ), TestBoard.TrackEditor->SupportsType( UMovieSceneCinematicBoardTrack::StaticClass() ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSupportsTypeRefusesTheSubTrackOfTheEngineTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SupportsTypeRefusesTheSubTrackOfTheEngine", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSupportsTypeRefusesTheSubTrackOfTheEngineTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    TestFalse( TEXT( "The track editor of the board track does not edit the subsequence tracks of the engine, the parent class of the board track" ), TestBoard.TrackEditor->SupportsType( UMovieSceneSubTrack::StaticClass() ) );

    return true;
}

//---
// Commands arranging the sections

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorArrangeOnOneRowCommandArrangesTheBoardTrackOnOneRowTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.ArrangeOnOneRowCommandArrangesTheBoardTrackOnOneRow", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorArrangeOnOneRowCommandArrangesTheBoardTrackOnOneRowTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    TestBoard.Track->SetArrangeSections( EArrangeSections::Manually );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const TSharedPtr<FUICommandList> Commands = TestBoard.GetSequencer()->GetCommandBindings();

    const bool bExecuted = Commands->ExecuteAction( FEposTracksEditorCommands::Get().ArrangeShotsOnOneRow.ToSharedRef() );

    TestTrue( TEXT( "The command arranging the shots on one row is run by the Sequencer opened on a board" ), bExecuted );
    TestTrue( TEXT( "A board track arranged manually is arranged on one row by the command" ), TestBoard.Track->GetArrangeSections() == EArrangeSections::OnOneRow );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorArrangeOnTwoRowsCommandArrangesTheBoardTrackOnTwoRowsTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.ArrangeOnTwoRowsCommandArrangesTheBoardTrackOnTwoRows", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorArrangeOnTwoRowsCommandArrangesTheBoardTrackOnTwoRowsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    TestBoard.Track->SetArrangeSections( EArrangeSections::Manually );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const TSharedPtr<FUICommandList> Commands = TestBoard.GetSequencer()->GetCommandBindings();

    const bool bExecuted = Commands->ExecuteAction( FEposTracksEditorCommands::Get().ArrangeShotsOnTwoRows.ToSharedRef() );

    TestTrue( TEXT( "The command arranging the shots on two rows is run by the Sequencer opened on a board" ), bExecuted );
    TestTrue( TEXT( "A board track arranged manually is arranged on two shifted rows by the command" ), TestBoard.Track->GetArrangeSections() == EArrangeSections::OnTwoRowsShifted );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorArrangeManuallyCommandLeavesTheBoardTrackToTheUserTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.ArrangeManuallyCommandLeavesTheBoardTrackToTheUser", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorArrangeManuallyCommandLeavesTheBoardTrackToTheUserTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    TestBoard.Track->SetArrangeSections( EArrangeSections::OnOneRow );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const TSharedPtr<FUICommandList> Commands = TestBoard.GetSequencer()->GetCommandBindings();

    const bool bExecuted = Commands->ExecuteAction( FEposTracksEditorCommands::Get().ArrangeShotsManually.ToSharedRef() );

    TestTrue( TEXT( "The command arranging the shots manually is run by the Sequencer opened on a board" ), bExecuted );
    TestTrue( TEXT( "A board track arranged on one row is arranged manually by the command" ), TestBoard.Track->GetArrangeSections() == EArrangeSections::Manually );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorArrangeCommandOfTheModeOfTheBoardTrackIsCheckedTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.ArrangeCommandOfTheModeOfTheBoardTrackIsChecked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorArrangeCommandOfTheModeOfTheBoardTrackIsCheckedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    TestBoard.Track->SetArrangeSections( EArrangeSections::OnTwoRowsShifted );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const TSharedPtr<FUICommandList> Commands = TestBoard.GetSequencer()->GetCommandBindings();

    const ECheckBoxState CheckState = Commands->GetCheckState( FEposTracksEditorCommands::Get().ArrangeShotsOnTwoRows.ToSharedRef() );

    TestTrue( TEXT( "The command arranging the shots on two rows is checked when the board track is arranged on two shifted rows" ), CheckState == ECheckBoxState::Checked );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorArrangeCommandOfAnotherModeIsNotCheckedTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.ArrangeCommandOfAnotherModeIsNotChecked", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorArrangeCommandOfAnotherModeIsNotCheckedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    TestBoard.Track->SetArrangeSections( EArrangeSections::OnTwoRowsShifted );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const TSharedPtr<FUICommandList> Commands = TestBoard.GetSequencer()->GetCommandBindings();
    if( !TestTrue( TEXT( "The command arranging the shots on one row is mapped by the Sequencer opened on a board" ), Commands->IsActionMapped( FEposTracksEditorCommands::Get().ArrangeShotsOnOneRow ) ) )
    {
        return true;
    }

    const ECheckBoxState CheckState = Commands->GetCheckState( FEposTracksEditorCommands::Get().ArrangeShotsOnOneRow.ToSharedRef() );

    TestTrue( TEXT( "The command arranging the shots on one row is not checked when the board track is arranged on two shifted rows" ), CheckState == ECheckBoxState::Unchecked );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorArrangeCommandIsNotCheckedWithoutBoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.ArrangeCommandIsNotCheckedWithoutBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorArrangeCommandIsNotCheckedWithoutBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    TestBoard.RemoveBoardTrack();
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    if( !TestNull( TEXT( "The board whose board track is removed has no board track once the Sequencer is opened" ), TestBoard.FindBoardTrack() ) )
    {
        return true;
    }
    const TSharedPtr<FUICommandList> Commands = TestBoard.GetSequencer()->GetCommandBindings();
    if( !TestTrue( TEXT( "The command arranging the shots on two rows is mapped by the Sequencer opened on a board" ), Commands->IsActionMapped( FEposTracksEditorCommands::Get().ArrangeShotsOnTwoRows ) ) )
    {
        return true;
    }

    // The new board tracks are arranged on two shifted rows: the command of this mode is the one which could be checked by mistake
    const ECheckBoxState CheckState = Commands->GetCheckState( FEposTracksEditorCommands::Get().ArrangeShotsOnTwoRows.ToSharedRef() );

    TestTrue( TEXT( "The command arranging the shots on two rows is not checked when the board has no board track" ), CheckState == ECheckBoxState::Unchecked );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorClosingTheSequencerUnmapsTheCommandsOfTheBoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.ClosingTheSequencerUnmapsTheCommandsOfTheBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorClosingTheSequencerUnmapsTheCommandsOfTheBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const FEposTracksEditorCommands& EditorCommands = FEposTracksEditorCommands::Get();
    const TSharedPtr<FUICommandList> Commands = TestBoard.GetSequencer()->GetCommandBindings();
    const bool bWereMapped = Commands->IsActionMapped( EditorCommands.NewSectionWithBoardAtCurrentFrame )
        && Commands->IsActionMapped( EditorCommands.NewSectionWithShotAtCurrentFrame )
        && Commands->IsActionMapped( EditorCommands.ArrangeShotsManually )
        && Commands->IsActionMapped( EditorCommands.ArrangeShotsOnOneRow )
        && Commands->IsActionMapped( EditorCommands.ArrangeShotsOnTwoRows );
    if( !bWereMapped )
    {
        AddError( TEXT( "The 5 commands of the board track are not all mapped by the Sequencer opened on a board: their unmapping cannot be tested" ) );
        return false;
    }

    // The track editor created by the Sequencer is released when the Sequencer is closed: the actions it mapped call it
    TestBoard.TrackEditor.Reset();
    TestBoard.BareSequencer->Close();

    TestFalse( TEXT( "The command inserting a board is not mapped anymore once the Sequencer is closed" ), Commands->IsActionMapped( EditorCommands.NewSectionWithBoardAtCurrentFrame ) );
    TestFalse( TEXT( "The command inserting a shot is not mapped anymore once the Sequencer is closed" ), Commands->IsActionMapped( EditorCommands.NewSectionWithShotAtCurrentFrame ) );
    TestFalse( TEXT( "The command arranging the shots manually is not mapped anymore once the Sequencer is closed" ), Commands->IsActionMapped( EditorCommands.ArrangeShotsManually ) );
    TestFalse( TEXT( "The command arranging the shots on one row is not mapped anymore once the Sequencer is closed" ), Commands->IsActionMapped( EditorCommands.ArrangeShotsOnOneRow ) );
    TestFalse( TEXT( "The command arranging the shots on two rows is not mapped anymore once the Sequencer is closed" ), Commands->IsActionMapped( EditorCommands.ArrangeShotsOnTwoRows ) );

    return true;
}

//---
// Asset added to the sequence

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAssetAddedToBoardWithoutBoardTrackCreatesTheBoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AssetAddedToBoardWithoutBoardTrackCreatesTheBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAssetAddedToBoardWithoutBoardTrackCreatesTheBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    TestBoard.RemoveBoardTrack();
    UShotSequence* Shot = TestBoard.Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    if( !TestNull( TEXT( "The board whose board track is removed has no board track once the Sequencer is opened" ), TestBoard.FindBoardTrack() ) )
    {
        return true;
    }

    const bool bHandled = TestBoard.TrackEditor->HandleAssetAdded( Shot, FGuid() );

    TestTrue( TEXT( "A shot added to a board without board track is handled by the track editor of the board track" ), bHandled );
    TestNotNull( TEXT( "A board without board track gets one when a shot is added to it" ), TestBoard.FindBoardTrack() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAssetAddedToBoardWithoutBoardTrackIsPlayedByASectionOfItsDurationTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AssetAddedToBoardWithoutBoardTrackIsPlayedByASectionOfItsDuration", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAssetAddedToBoardWithoutBoardTrackIsPlayedByASectionOfItsDurationTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    TestBoard.RemoveBoardTrack();
    UShotSequence* Shot = TestBoard.Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    if( !TestNull( TEXT( "The board whose board track is removed has no board track once the Sequencer is opened" ), TestBoard.FindBoardTrack() ) )
    {
        return true;
    }

    TestBoard.TrackEditor->HandleAssetAdded( Shot, FGuid() );

    const UMovieSceneTrack* NewTrack = TestBoard.FindBoardTrack();
    if( !TestNotNull( TEXT( "A board without board track gets one when a shot is added to it" ), NewTrack ) )
    {
        return true;
    }
    const TArray<UMovieSceneSection*>& NewSections = NewTrack->GetAllSections();
    if( TestEqual( TEXT( "The board track created for the added shot holds 1 section" ), NewSections.Num(), 1 ) )
    {
        const UMovieSceneSubSection* NewSection = Cast<UMovieSceneSubSection>( NewSections[0] );
        if( TestNotNull( TEXT( "The section created for the added shot is a section playing a sequence" ), NewSection ) )
        {
            TestTrue( TEXT( "The section created for the added shot plays this shot" ), NewSection->GetSequence() == Shot );
            TestEqual( TEXT( "The first section of the board track starts at frame 0" ), NewSection->GetInclusiveStartFrame().Value, FramesToTicks( 0 ) );
            TestEqual( TEXT( "The section created for an added shot of 48 frames ends at frame 48" ), NewSection->GetExclusiveEndFrame().Value, FramesToTicks( 48 ) );
        }
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAssetAddedToBoardWithBoardTrackIsNotHandledTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AssetAddedToBoardWithBoardTrackIsNotHandled", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAssetAddedToBoardWithBoardTrackIsNotHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UShotSequence* Shot = TestBoard.Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }

    // The shot must be dropped on the board track itself: added to the sequence, it would get a second board track
    const bool bHandled = TestBoard.TrackEditor->HandleAssetAdded( Shot, FGuid() );

    TestFalse( TEXT( "A shot added to a board which has a board track is not handled by the track editor of the board track" ), bHandled );
    TestEqual( TEXT( "The board track of the board still holds no section once a shot is added to the board" ), TestBoard.Track->GetAllSections().Num(), 0 );
    TestEqual( TEXT( "The board still holds 1 board track once a shot is added to it" ), TestBoard.CountBoardTracks(), 1 );

    return true;
}

//---
// Drop on the track

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorDropOfAnOperationWhichIsNotAnAssetDropIsNotHandledTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.DropOfAnOperationWhichIsNotAnAssetDropIsNotHandled", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorDropOfAnOperationWhichIsNotAnAssetDropIsNotHandledTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // A drag and drop operation of no kind: it carries no asset
    const TSharedPtr<FDragDropOperation> Operation = MakeShared<FDragDropOperation>();
    const FPointerEvent PointerEvent;
    const FDragDropEvent DragDropEvent( PointerEvent, Operation );
    const FSequencerDragDropParams DragDropParams( TestBoard.Track, 0, FGuid(), FrameToTick( 0 ), FramesToRange( 0, 24 ) );

    const FReply Reply = TestBoard.TrackEditor->OnDrop( DragDropEvent, DragDropParams );

    TestFalse( TEXT( "The drop on the board track of an operation which carries no asset is not handled" ), Reply.IsEventHandled() );
    TestEqual( TEXT( "The board track still holds no section once an operation which carries no asset is dropped on it" ), TestBoard.Track->GetAllSections().Num(), 0 );

    return true;
}

//---
// Title and tooltip of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionTitleIsEmptyTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionTitleIsEmpty", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionTitleIsEmptyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    TestBoard.Sections[1]->SetBoardDisplayName( TEXT( "Opening" ) );
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    // The name is drawn by the title widget of the section: a title given to the Sequencer would be drawn a second time
    TestTrue( TEXT( "The title given to the Sequencer for a board section named Opening is empty" ), TestSection.Interface->GetSectionTitle().IsEmpty() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionToolTipListsTheNameElementsOfABoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionToolTipListsTheNameElementsOfABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionToolTipListsTheNameElementsOfABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UBoardSequence* NamedBoard = CreateBoardTrackEditorTestNamedBoard( TestBoard.Sequences );
    TestBoard.AddSequence( NamedBoard, 0, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const FString ToolTip = GetBoardTrackEditorTestSourceToolTip( *TestSection.Interface );

    // The name elements follow the range of the section, after an empty line
    TestTrue( TEXT( "The tooltip of a section playing a board ends with every name element of the board, one per line, down to its index" ),
              ToolTip.EndsWith( FString::Printf( TEXT( "\n\nStudio: TestStudio | TS\nLicense: TestLicense | TL\nProduction: TestProduction | TP\nSeason: %s\nEpisode: %s\nPart: TestPart\nInitials: TU\nIndex: %s" ), *GetBoardTrackEditorTestNumber( 4 ), *GetBoardTrackEditorTestNumber( 6 ), *GetBoardTrackEditorTestNumber( 7 ) ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionToolTipOfAShotEndsWithItsTakeIndexTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionToolTipOfAShotEndsWithItsTakeIndex", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionToolTipOfAShotEndsWithItsTakeIndexTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UShotSequence* NamedShot = TestBoard.Sequences.CreateShot();
    NamedShot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 24 ) );
    SetBoardTrackEditorTestNameElements( NamedShot->NameElements );
    NamedShot->NameElements.Index = 8;
    NamedShot->NameElements.TakeIndex = 3;
    TestBoard.AddSequence( NamedShot, 0, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const FString ToolTip = GetBoardTrackEditorTestSourceToolTip( *TestSection.Interface );

    TestTrue( TEXT( "The tooltip of a section playing a shot ends with every name element of the shot, one per line, down to its index then its take index" ),
              ToolTip.EndsWith( FString::Printf( TEXT( "\n\nStudio: TestStudio | TS\nLicense: TestLicense | TL\nProduction: TestProduction | TP\nSeason: %s\nEpisode: %s\nPart: TestPart\nInitials: TU\nIndex: %s\nTakeIndex: %s" ), *GetBoardTrackEditorTestNumber( 4 ), *GetBoardTrackEditorTestNumber( 6 ), *GetBoardTrackEditorTestNumber( 8 ), *GetBoardTrackEditorTestNumber( 3 ) ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionToolTipSkipsAnEmptyLicenseTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionToolTipSkipsAnEmptyLicense", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionToolTipSkipsAnEmptyLicenseTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UBoardSequence* NamedBoard = CreateBoardTrackEditorTestNamedBoard( TestBoard.Sequences );
    // The acronym is kept: the line of the license depends on its name only
    NamedBoard->NameElements.LicenseName = FString();
    TestBoard.AddSequence( NamedBoard, 0, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const FString ToolTip = GetBoardTrackEditorTestSourceToolTip( *TestSection.Interface );

    TestTrue( TEXT( "The tooltip of a section playing a board without license name has no line for the license, between the studio and the production" ),
              ToolTip.EndsWith( FString::Printf( TEXT( "\n\nStudio: TestStudio | TS\nProduction: TestProduction | TP\nSeason: %s\nEpisode: %s\nPart: TestPart\nInitials: TU\nIndex: %s" ), *GetBoardTrackEditorTestNumber( 4 ), *GetBoardTrackEditorTestNumber( 6 ), *GetBoardTrackEditorTestNumber( 7 ) ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionToolTipSkipsTheSeasonOfASequenceWhichIsNotASerieTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionToolTipSkipsTheSeasonOfASequenceWhichIsNotASerie", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionToolTipSkipsTheSeasonOfASequenceWhichIsNotASerieTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UBoardSequence* NamedBoard = CreateBoardTrackEditorTestNamedBoard( TestBoard.Sequences );
    // The season 4 and the episode 6 are kept: their lines depend on the serie flag only
    NamedBoard->NameElements.IsSerie = false;
    TestBoard.AddSequence( NamedBoard, 0, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const FString ToolTip = GetBoardTrackEditorTestSourceToolTip( *TestSection.Interface );

    TestTrue( TEXT( "The tooltip of a section playing a board which is not a serie has no line for the season nor for the episode, between the production and the part" ),
              ToolTip.EndsWith( FString::Printf( TEXT( "\n\nStudio: TestStudio | TS\nLicense: TestLicense | TL\nProduction: TestProduction | TP\nPart: TestPart\nInitials: TU\nIndex: %s" ), *GetBoardTrackEditorTestNumber( 7 ) ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionToolTipSkipsAnEmptyPartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionToolTipSkipsAnEmptyPart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionToolTipSkipsAnEmptyPartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UBoardSequence* NamedBoard = CreateBoardTrackEditorTestNamedBoard( TestBoard.Sequences );
    NamedBoard->NameElements.Part = FString();
    TestBoard.AddSequence( NamedBoard, 0, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const FString ToolTip = GetBoardTrackEditorTestSourceToolTip( *TestSection.Interface );

    TestTrue( TEXT( "The tooltip of a section playing a board without part has no line for the part, between the episode and the initials" ),
              ToolTip.EndsWith( FString::Printf( TEXT( "\n\nStudio: TestStudio | TS\nLicense: TestLicense | TL\nProduction: TestProduction | TP\nSeason: %s\nEpisode: %s\nInitials: TU\nIndex: %s" ), *GetBoardTrackEditorTestNumber( 4 ), *GetBoardTrackEditorTestNumber( 6 ), *GetBoardTrackEditorTestNumber( 7 ) ), ESearchCase::CaseSensitive ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionToolTipSkipsEmptyInitialsTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionToolTipSkipsEmptyInitials", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionToolTipSkipsEmptyInitialsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UBoardSequence* NamedBoard = CreateBoardTrackEditorTestNamedBoard( TestBoard.Sequences );
    NamedBoard->NameElements.Initials = FString();
    TestBoard.AddSequence( NamedBoard, 0, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const FString ToolTip = GetBoardTrackEditorTestSourceToolTip( *TestSection.Interface );

    TestTrue( TEXT( "The tooltip of a section playing a board without initials has no line for the initials, between the part and the index" ),
              ToolTip.EndsWith( FString::Printf( TEXT( "\n\nStudio: TestStudio | TS\nLicense: TestLicense | TL\nProduction: TestProduction | TP\nSeason: %s\nEpisode: %s\nPart: TestPart\nIndex: %s" ), *GetBoardTrackEditorTestNumber( 4 ), *GetBoardTrackEditorTestNumber( 6 ), *GetBoardTrackEditorTestNumber( 7 ) ), ESearchCase::CaseSensitive ) );

    return true;
}

//---
// Height of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionHeightIsTheTallestWidgetOfTheTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionHeightIsTheTallestWidgetOfTheTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionHeightIsTheTallestWidgetOfTheTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }
    // The height of the widget of each section of the track, given after the interfaces are created: they give their own.
    // The tallest widget is the one of another section than the asked one
    TestBoard.Sections[0]->SetWidgetHeight( TAttribute<float>( 120.f ) );
    TestBoard.Sections[1]->SetWidgetHeight( TAttribute<float>( 150.f ) );
    TestBoard.Sections[2]->SetWidgetHeight( TAttribute<float>( 250.f ) );

    const float Height = TestSection.Interface->GetSectionHeight( UE::Sequencer::FViewDensityInfo() );

    TestEqual( TEXT( "The height of a section whose widget is 150 high, in a track whose tallest section widget is 250 high, is 250" ), Height, 250.f );

    return true;
}

//---
// Name of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionNameTextIsTheDisplayNameOfTheSectionTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionNameTextIsTheDisplayNameOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionNameTextIsTheDisplayNameOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    TestBoard.Sections[1]->SetBoardDisplayName( TEXT( "Opening" ) );
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    TestEqual( TEXT( "The name shown for a board section named Opening is Opening" ), TestSection.Interface->HandleThumbnailTextBlockText().ToString(), FString( TEXT( "Opening" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionNameCommittedWithEnterRenamesTheSectionTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionNameCommittedWithEnterRenamesTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionNameCommittedWithEnterRenamesTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    TestBoard.Sections[1]->SetBoardDisplayName( TEXT( "Opening" ) );
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    TestSection.Interface->HandleThumbnailTextBlockTextCommitted( FText::FromString( TEXT( "Renamed" ) ), ETextCommit::OnEnter );

    TestEqual( TEXT( "A board section named Opening is named Renamed once this name is committed with Enter" ), TestBoard.Sections[1]->GetBoardDisplayName(), FString( TEXT( "Renamed" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionNameCommittedWithoutEnterIsIgnoredTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionNameCommittedWithoutEnterIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionNameCommittedWithoutEnterIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    TestBoard.Sections[1]->SetBoardDisplayName( TEXT( "Opening" ) );
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    TestSection.Interface->HandleThumbnailTextBlockTextCommitted( FText::FromString( TEXT( "Renamed" ) ), ETextCommit::OnUserMovedFocus );

    TestEqual( TEXT( "A board section named Opening keeps its name when another name is committed by a focus change" ), TestBoard.Sections[1]->GetBoardDisplayName(), FString( TEXT( "Opening" ) ) );

    return true;
}

//---
// Resize, slip and dilation of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionResizeOfTheTrailingEdgeMovesTheEndTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionResizeOfTheTrailingEdgeMovesTheEnd", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionResizeOfTheTrailingEdgeMovesTheEndTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // The middle section: frames [24,48)
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }
    TestSection.Interface->BeginResizeSection();

    TestSection.Interface->ResizeSection( SSRM_TrailingEdge, FrameToTick( 60 ) );

    TestEqual( TEXT( "The section still starts at frame 24 once the Sequencer resizes its trailing edge" ), TestSection.Section->GetInclusiveStartFrame().Value, FramesToTicks( 24 ) );
    TestEqual( TEXT( "The section ends at frame 60, where the Sequencer resizes its trailing edge" ), TestSection.Section->GetExclusiveEndFrame().Value, FramesToTicks( 60 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionResizeOfTheLeadingEdgeMovesTheStartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionResizeOfTheLeadingEdgeMovesTheStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionResizeOfTheLeadingEdgeMovesTheStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // The middle section: frames [24,48). Its leading edge is the limit with the previous section
    // The end of the section after the resize is not asserted: EPOS-BUG-026
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }
    TestSection.Interface->BeginResizeSection();

    TestSection.Interface->ResizeSection( SSRM_LeadingEdge, FrameToTick( 36 ) );

    TestEqual( TEXT( "The section starts at frame 36, where the Sequencer resizes its leading edge" ), TestSection.Section->GetInclusiveStartFrame().Value, FramesToTicks( 36 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionResizeStartedByTheSequencerIsAResizeOfTheSectionTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionResizeStartedByTheSequencerIsAResizeOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionResizeStartedByTheSequencerIsAResizeOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    TestSection.Interface->BeginResizeSection();
    TestSection.Interface->ResizeSection( SSRM_TrailingEdge, FrameToTick( 60 ) );

    // The board track resizes the shot of the section and moves the next sections only for a section which is resizing
    TestTrue( TEXT( "A section whose resize is started then done by the Sequencer is resizing" ), TestSection.Section->IsResizing() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionSlipIsIgnoredTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionSlipIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionSlipIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // The middle section: frames [24,48), playing its shot from the frame 0 of the shot.
    // A slip to the frame 30 of the board would make it play its shot from the frame 6 of the shot
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    TestSection.Interface->BeginSlipSection();
    TestSection.Interface->SlipSection( FrameToTick( 30 ) );

    TestEqual( TEXT( "A board section slipped by the Sequencer still plays its shot from the frame 0 of the shot" ), TestSection.Section->Parameters.StartFrameOffset.Value, 0 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionDilationIsIgnoredTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionDilationIsIgnored", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionDilationIsIgnoredTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // The middle section: frames [24,48)
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    TestSection.Interface->BeginDilateSection();
    TestSection.Interface->DilateSection( FramesToRange( 12, 72 ), 2.f );

    TestEqual( TEXT( "A board section dilated by the Sequencer to the frames 12 to 72 still starts at frame 24" ), TestSection.Section->GetInclusiveStartFrame().Value, FramesToTicks( 24 ) );
    TestEqual( TEXT( "A board section dilated by the Sequencer to the frames 12 to 72 still ends at frame 48" ), TestSection.Section->GetExclusiveEndFrame().Value, FramesToTicks( 48 ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorLockedSectionIsNotReadOnlyTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.LockedSectionIsNotReadOnly", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorLockedSectionIsNotReadOnlyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    TestBoard.Sections[1]->SetIsLocked( true );
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    // A read-only section cannot be double clicked to enter its sequence
    TestFalse( TEXT( "The interface of a locked board section is not read-only" ), TestSection.Interface->IsReadOnly() );

    return true;
}

//---
// Single thumbnail of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionSingleThumbnailTimeIsStoredFromTheSectionStartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionSingleThumbnailTimeIsStoredFromTheSectionStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionSingleThumbnailTimeIsStoredFromTheSectionStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // The middle section: frames [24,48), so it starts 1 second after the start of the board
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    TestSection.Interface->SetSingleTime( 1.5 );

    TestEqual( TEXT( "The single thumbnail of a section starting at 1 second, set at 1.5 seconds of the board, is 0.5 second after the start of the section" ), TestSection.Section->GetThumbnailReferenceOffset(), 0.5f );

    return true;
}

//---
// Thumbnail keys of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailKeysAreTheCameraKeysInSecondsOfTheBoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailKeysAreTheCameraKeysInSecondsOfTheBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailKeysAreTheCameraKeysInSecondsOfTheBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    const FBoardTrackEditorTestCameraShot CameraShot = CreateBoardTrackEditorTestCameraShot( TestBoard.Sequences );
    const bool bKeysAdded = AddBoardTrackEditorTestCameraKey( CameraShot, 0, 2 ) && AddBoardTrackEditorTestCameraKey( CameraShot, 0, 5 );
    TestBoard.AddSequence( CameraShot.Shot, 24, 24 );
    if( !TestTrue( TEXT( "The camera of the shot gets its 2 keys" ), bKeysAdded ) || !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<double> ThumbnailKeys = TestSection.Interface->GetThumbnailKeys();

    // The section starts at frame 24 of the board and the shot starts at frame 0: keys 2 and 5 of the shot are frames 26 and 29 of the board
    if( TestEqual( TEXT( "A section whose shot has 2 camera keys has 2 thumbnail keys" ), ThumbnailKeys.Num(), 2 ) )
    {
        TestEqual( TEXT( "The thumbnail key of the camera key at frame 26 of the board is at 26 / 24 seconds" ), ThumbnailKeys[0], 26.0 / 24.0 );
        TestEqual( TEXT( "The thumbnail key of the camera key at frame 29 of the board is at 29 / 24 seconds" ), ThumbnailKeys[1], 29.0 / 24.0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailKeysAreSortedByTimeTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailKeysAreSortedByTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailKeysAreSortedByTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    const FBoardTrackEditorTestCameraShot CameraShot = CreateBoardTrackEditorTestCameraShot( TestBoard.Sequences );
    // The later key is on the first channel: the keys are read channel after channel
    const bool bKeysAdded = AddBoardTrackEditorTestCameraKey( CameraShot, 0, 5 ) && AddBoardTrackEditorTestCameraKey( CameraShot, 1, 2 );
    TestBoard.AddSequence( CameraShot.Shot, 24, 24 );
    if( !TestTrue( TEXT( "The camera of the shot gets its 2 keys" ), bKeysAdded ) || !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<double> ThumbnailKeys = TestSection.Interface->GetThumbnailKeys();

    if( TestEqual( TEXT( "A section whose shot has 2 camera keys on 2 channels has 2 thumbnail keys" ), ThumbnailKeys.Num(), 2 ) )
    {
        TestEqual( TEXT( "The first thumbnail key is the earliest camera key, at frame 26 of the board: 26 / 24 seconds" ), ThumbnailKeys[0], 26.0 / 24.0 );
        TestEqual( TEXT( "The second thumbnail key is the latest camera key, at frame 29 of the board: 29 / 24 seconds" ), ThumbnailKeys[1], 29.0 / 24.0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailKeyOfAShotWithoutCameraKeyIsItsStartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailKeyOfAShotWithoutCameraKeyIsItsStart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailKeyOfAShotWithoutCameraKeyIsItsStartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    const FBoardTrackEditorTestCameraShot CameraShot = CreateBoardTrackEditorTestCameraShot( TestBoard.Sequences );
    TestBoard.AddSequence( CameraShot.Shot, 24, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<double> ThumbnailKeys = TestSection.Interface->GetThumbnailKeys();

    // The camera cut of the shot starts at frame 0 of the shot, which is frame 24 of the board
    if( TestEqual( TEXT( "A section whose shot has a camera without key has 1 thumbnail key" ), ThumbnailKeys.Num(), 1 ) )
    {
        TestEqual( TEXT( "The thumbnail key of a shot without camera key, in a section starting at frame 24, is at 1 second" ), ThumbnailKeys[0], 1.0 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailKeysFollowAKeyAddedToTheCameraTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailKeysFollowAKeyAddedToTheCamera", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailKeysFollowAKeyAddedToTheCameraTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    const FBoardTrackEditorTestCameraShot CameraShot = CreateBoardTrackEditorTestCameraShot( TestBoard.Sequences );
    const bool bKeysAdded = AddBoardTrackEditorTestCameraKey( CameraShot, 0, 2 ) && AddBoardTrackEditorTestCameraKey( CameraShot, 0, 5 );
    TestBoard.AddSequence( CameraShot.Shot, 24, 24 );
    if( !TestTrue( TEXT( "The camera of the shot gets its 2 keys" ), bKeysAdded ) || !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    // The interface reads the keys again each time the Sequencer tells that the data of the sequences changed
    AddBoardTrackEditorTestCameraKey( CameraShot, 0, 8 );
    TestBoard.GetSequencer()->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );

    const TArray<double> ThumbnailKeys = TestSection.Interface->GetThumbnailKeys();
    if( TestEqual( TEXT( "A section whose shot has 2 camera keys has 3 thumbnail keys once a third camera key is added" ), ThumbnailKeys.Num(), 3 ) )
    {
        TestEqual( TEXT( "The thumbnail key of the camera key added at frame 8 of the shot, frame 32 of the board, is at 32 / 24 seconds" ), ThumbnailKeys[2], 32.0 / 24.0 );
    }

    return true;
}

//---
// Camera of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionViewCameraIsTheCameraOfTheShotUnderTheTimeTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionViewCameraIsTheCameraOfTheShotUnderTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionViewCameraIsTheCameraOfTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestTracksEditorSettings TracksEditorSettings;
    FTestNamingConventionSettings NamingSettings;
    FTestSequences Sequences;
    FTestAnimations Animations;
    UBoardSequence* Board = Sequences.CreateBoard( ETestSequenceKind::InMemoryAsset );
    UShotSequence* Shot = Sequences.CreateShot( ETestSequenceKind::InMemoryAsset );
    Shot->Resize( FramesToTicks( 48 ) );
    UMovieSceneSubSection* ShotSection = FTestSequences::AddSection( Board, Shot, 0, 48 );
    if( !TestNotNull( TEXT( "The section of the shot is created" ), ShotSection ) )
    {
        return true;
    }
    FTestEditorWorldScope WorldScope;
    FTestLevelViewportClient Viewport;
    FTestSpawningSequencer TestSequencer( Board );
    FCameraArgs CameraArgs;
    CameraArgs.mSpawnable = true;
    FAnimationArgs AnimationArgs;
    // An animation without cell: the only kind allowed under a board before the commit 2c604d41d (see FTestSpawningSequencer)
    AnimationArgs.mAnimation = Animations.CreateWithoutCell();
    AnimationArgs.mSpawnable = true;
    BoardSequenceTools::CreateCameraWithAnimation( TestSequencer.Sequencer.Get(), *ShotSection, FrameToTick( 0 ), CameraArgs, AnimationArgs );
    TestSequencer.Refresh();
    // Frame 10 is in the shot, which plays the frames 0 to 48 of the board
    TestSequencer.GoToFrame( 10 );
    const FGuid CameraBinding = BoardSequenceHelpers::GetCameraBinding( TestSequencer.GetPlayer(), *ShotSection, MovieSceneSequenceID::Root );
    const ACineCameraActor* Camera = BoardSequenceHelpers::GetCameraSpawned( TestSequencer.GetPlayer(), *ShotSection, MovieSceneSequenceID::Root, CameraBinding );
    if( !TestNotNull( TEXT( "The camera created in the shot of the board is spawned while the time is in the shot" ), Camera ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( CreateBoardTrackEditorTestTrackEditor( TestSequencer.Sequencer ), ShotSection );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const UCameraComponent* ViewCamera = TestSection.Interface->GetViewCamera();

    TestTrue( TEXT( "The camera drawing the thumbnails of a section is the camera component of the camera of its shot, while the time is in the shot" ), ViewCamera == Camera->GetCineCameraComponent() );

    return true;
}


//---
// Entry adding the board track, in the menu of the tracks of the Sequencer

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsEnabledForABoardWithoutBoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AddTrackMenuEntryIsEnabledForABoardWithoutBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsEnabledForABoardWithoutBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    TestBoard.RemoveBoardTrack();
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    if( !TestNull( TEXT( "The board whose board track is removed has no board track once the Sequencer is opened" ), TestBoard.FindBoardTrack() ) )
    {
        return true;
    }
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    TestTrue( TEXT( "The entry adding the board track can be executed when the focused board has no board track" ), FCinematicBoardTrackEditor::FTest::HandleAddSubTrackMenuEntryCanExecute( BoardTrackEditor ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsDisabledForABoardWithABoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AddTrackMenuEntryIsDisabledForABoardWithABoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsDisabledForABoardWithABoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    // A board holds one board track only
    TestFalse( TEXT( "The entry adding the board track cannot be executed when the focused board already has a board track" ), FCinematicBoardTrackEditor::FTest::HandleAddSubTrackMenuEntryCanExecute( BoardTrackEditor ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsVisibleWhenTheFocusedSequenceIsABoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AddTrackMenuEntryIsVisibleWhenTheFocusedSequenceIsABoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsVisibleWhenTheFocusedSequenceIsABoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    TestTrue( TEXT( "The entry adding the board track is visible when the Sequencer focuses a board" ), FCinematicBoardTrackEditor::FTest::HandleAddCinematicBoardTrackMenuEntryIsVisible( BoardTrackEditor ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsHiddenWhenTheFocusedSequenceIsAShotTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AddTrackMenuEntryIsHiddenWhenTheFocusedSequenceIsAShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAddTrackMenuEntryIsHiddenWhenTheFocusedSequenceIsAShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FTestSequences Sequences;
    UShotSequence* Shot = Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 24 ) );
    FTestBareSequencer BareSequencer( Shot );
    const TSharedPtr<ISequencerTrackEditor> TrackEditor = CreateBoardTrackEditorTestTrackEditor( BareSequencer.Sequencer );
    if( !TestTrue( TEXT( "A track editor of the board track is created for a Sequencer opened on a shot" ), TrackEditor.IsValid() ) )
    {
        return true;
    }
    FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TrackEditor );

    TestFalse( TEXT( "The entry adding the board track is hidden when the Sequencer focuses a shot" ), FCinematicBoardTrackEditor::FTest::HandleAddCinematicBoardTrackMenuEntryIsVisible( BoardTrackEditor ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAddTrackMenuEntryExecutedAddsABoardTrackToTheFocusedBoardTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AddTrackMenuEntryExecutedAddsABoardTrackToTheFocusedBoard", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAddTrackMenuEntryExecutedAddsABoardTrackToTheFocusedBoardTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    TestBoard.RemoveBoardTrack();
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    if( !TestEqual( TEXT( "The board whose board track is removed holds no board track once the Sequencer is opened" ), TestBoard.CountBoardTracks(), 0 ) )
    {
        return true;
    }
    FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    FCinematicBoardTrackEditor::FTest::HandleAddSubTrackMenuEntryExecute( BoardTrackEditor );

    TestEqual( TEXT( "A board without board track holds 1 board track once the entry adding the board track is executed" ), TestBoard.CountBoardTracks(), 1 );

    return true;
}

//---
// Asset added to the sequence: whether the track editor handles it

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAssetAddedCanBeHandledForABoardWithoutBoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AssetAddedCanBeHandledForABoardWithoutBoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAssetAddedCanBeHandledForABoardWithoutBoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    TestBoard.RemoveBoardTrack();
    UShotSequence* Shot = TestBoard.Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    if( !TestNull( TEXT( "The board whose board track is removed has no board track once the Sequencer is opened" ), TestBoard.FindBoardTrack() ) )
    {
        return true;
    }
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    TestTrue( TEXT( "A shot added to the focused board can be handled when the board has no board track" ), FCinematicBoardTrackEditor::FTest::CanHandleAssetAdded( BoardTrackEditor, Shot ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorAssetAddedCannotBeHandledForABoardWithABoardTrackTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.AssetAddedCannotBeHandledForABoardWithABoardTrack", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorAssetAddedCannotBeHandledForABoardWithABoardTrackTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UShotSequence* Shot = TestBoard.Sequences.CreateShot();
    Shot->Resize( FramesToTicks( 48 ) );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    // The shot must then be dropped on the board track itself
    TestFalse( TEXT( "A shot added to the focused board cannot be handled when the board already has a board track" ), FCinematicBoardTrackEditor::FTest::CanHandleAssetAdded( BoardTrackEditor, Shot ) );

    return true;
}

//---
// Lock of the viewport to the boards

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorLockBoardsCheckedMakesTheSequencerCutThePerspectiveViewportsTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.LockBoardsCheckedMakesTheSequencerCutThePerspectiveViewports", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorLockBoardsCheckedMakesTheSequencerCutThePerspectiveViewportsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const TSharedPtr<ISequencer> Sequencer = TestBoard.GetSequencer();
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    Sequencer->SetPerspectiveViewportCameraCutEnabled( false );
    FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    FCinematicBoardTrackEditor::FTest::OnLockBoardsClicked( BoardTrackEditor, ECheckBoxState::Checked );

    TestTrue( TEXT( "The Sequencer cuts the perspective viewports to its cameras once the lock button of the board track is checked" ), Sequencer->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorLockBoardsUncheckedStopsTheSequencerCuttingThePerspectiveViewportsTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.LockBoardsUncheckedStopsTheSequencerCuttingThePerspectiveViewports", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorLockBoardsUncheckedStopsTheSequencerCuttingThePerspectiveViewportsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    const TSharedPtr<ISequencer> Sequencer = TestBoard.GetSequencer();
    FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );
    FCinematicBoardTrackEditor::FTest::OnLockBoardsClicked( BoardTrackEditor, ECheckBoxState::Checked );
    if( !TestTrue( TEXT( "The Sequencer cuts the perspective viewports to its cameras once the lock button of the board track is checked" ), Sequencer->IsPerspectiveViewportCameraCutEnabled() ) )
    {
        return true;
    }

    FCinematicBoardTrackEditor::FTest::OnLockBoardsClicked( BoardTrackEditor, ECheckBoxState::Unchecked );

    TestFalse( TEXT( "The Sequencer does not cut the perspective viewports to its cameras anymore once the lock button of the board track is unchecked" ), Sequencer->IsPerspectiveViewportCameraCutEnabled() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorLockBoardsButtonIsCheckedWhileTheSequencerCutsThePerspectiveViewportsTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.LockBoardsButtonIsCheckedWhileTheSequencerCutsThePerspectiveViewports", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorLockBoardsButtonIsCheckedWhileTheSequencerCutsThePerspectiveViewportsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    TestBoard.GetSequencer()->SetPerspectiveViewportCameraCutEnabled( true );
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    const ECheckBoxState LockState = FCinematicBoardTrackEditor::FTest::AreBoardsLocked( BoardTrackEditor );

    TestTrue( TEXT( "The lock button of the board track is checked while the Sequencer cuts the perspective viewports to its cameras" ), LockState == ECheckBoxState::Checked );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorLockBoardsButtonIsUncheckedWhileTheSequencerLeavesThePerspectiveViewportsTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.LockBoardsButtonIsUncheckedWhileTheSequencerLeavesThePerspectiveViewports", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorLockBoardsButtonIsUncheckedWhileTheSequencerLeavesThePerspectiveViewportsTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    TestBoard.GetSequencer()->SetPerspectiveViewportCameraCutEnabled( false );
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    const ECheckBoxState LockState = FCinematicBoardTrackEditor::FTest::AreBoardsLocked( BoardTrackEditor );

    TestTrue( TEXT( "The lock button of the board track is unchecked while the Sequencer does not cut the perspective viewports to its cameras" ), LockState == ECheckBoxState::Unchecked );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorLockBoardsToolTipOffersToLockAnUnlockedViewportTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.LockBoardsToolTipOffersToLockAnUnlockedViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorLockBoardsToolTipOffersToLockAnUnlockedViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    TestBoard.GetSequencer()->SetPerspectiveViewportCameraCutEnabled( false );
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    // The text as written in the code, whatever the language of the editor
    const FString ToolTip = FCinematicBoardTrackEditor::FTest::GetLockBoardsToolTip( BoardTrackEditor ).BuildSourceString();

    TestEqual( TEXT( "The tooltip of the lock button offers to lock the viewport while the Sequencer does not cut the perspective viewports" ), ToolTip, FString( TEXT( "Lock Viewport to Boards" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorLockBoardsToolTipOffersToUnlockALockedViewportTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.LockBoardsToolTipOffersToUnlockALockedViewport", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorLockBoardsToolTipOffersToUnlockALockedViewportTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // A state of this Sequencer only: it is not a setting, nothing is saved to the configuration file
    TestBoard.GetSequencer()->SetPerspectiveViewportCameraCutEnabled( true );
    const FCinematicBoardTrackEditor& BoardTrackEditor = GetBoardTrackEditorTestBoardTrackEditor( TestBoard.TrackEditor );

    // The text as written in the code, whatever the language of the editor
    const FString ToolTip = FCinematicBoardTrackEditor::FTest::GetLockBoardsToolTip( BoardTrackEditor ).BuildSourceString();

    TestEqual( TEXT( "The tooltip of the lock button offers to unlock the viewport while the Sequencer cuts the perspective viewports" ), ToolTip, FString( TEXT( "Unlock Viewport from Boards" ) ) );

    return true;
}

//---
// Data of a section on which its thumbnails depend

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailCachesOfTheSameSectionAreNotDifferentTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailCachesOfTheSameSectionAreNotDifferent", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailCachesOfTheSameSectionAreNotDifferentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestNotNull( TEXT( "The middle section of the test board is created" ), TestBoard.Sections[1] ) )
    {
        return true;
    }
    TestBoard.Sections[1]->Parameters.StartFrameOffset = FrameToTick( 3 );

    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail Cache( TestBoard.Sections[1] );
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail OtherCache( TestBoard.Sections[1] );

    // A difference makes the section draw its thumbnails again
    TestFalse( TEXT( "Two thumbnail caches of the same unchanged section are not different" ), Cache != OtherCache );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheStartFrameOfTheSectionTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailCachesDifferByTheStartFrameOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheStartFrameOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // Two sections which only differ by their start: frames [0,24) and [24,48), each playing its own shot of the same tick resolution
    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestNotNull( TEXT( "The first section of the test board is created" ), TestBoard.Sections[0] ) )
    {
        return true;
    }
    if( !TestNotNull( TEXT( "The middle section of the test board is created" ), TestBoard.Sections[1] ) )
    {
        return true;
    }

    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail Cache( TestBoard.Sections[0] );
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail OtherCache( TestBoard.Sections[1] );

    // A difference makes the section draw its thumbnails again
    TestTrue( TEXT( "The thumbnail caches of two sections which only differ by their start frame, 0 and 24, are different" ), Cache != OtherCache );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheStartOffsetOfTheSectionTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailCachesDifferByTheStartOffsetOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheStartOffsetOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    if( !TestNotNull( TEXT( "The middle section of the test board is created" ), Section ) )
    {
        return true;
    }
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail Cache( Section );

    // The section now plays its shot from the frame 3 of the shot
    Section->Parameters.StartFrameOffset = FrameToTick( 3 );
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail OtherCache( Section );

    TestTrue( TEXT( "The thumbnail caches of a section before and after it plays its shot from the frame 3 instead of the frame 0 are different" ), Cache != OtherCache );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheTickResolutionOfThePlayedSequenceTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailCachesDifferByTheTickResolutionOfThePlayedSequence", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheTickResolutionOfThePlayedSequenceTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    // A shot of 24000 ticks per second, like the board
    UShotSequence* Shot = TestBoard.Sequences.CreateShot();
    Shot->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 24 ) );
    UMovieSceneCinematicBoardSection* Section = TestBoard.AddSequence( Shot, 0, 24 );
    if( !TestNotNull( TEXT( "The section playing the shot is created" ), Section ) )
    {
        return true;
    }
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail Cache( Section );

    // Only the tick resolution of the played shot changes: the section itself is left as it is
    Shot->GetMovieScene()->SetTickResolutionDirectly( FFrameRate( 48000, 1 ) );
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail OtherCache( Section );

    TestTrue( TEXT( "The thumbnail caches of a section before and after its shot goes from 24000 to 48000 ticks per second are different" ), Cache != OtherCache );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheTimeScaleOfTheSectionTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionThumbnailCachesDifferByTheTimeScaleOfTheSection", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionThumbnailCachesDifferByTheTimeScaleOfTheSectionTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 3 );
    UMovieSceneCinematicBoardSection* Section = TestBoard.Sections[1];
    if( !TestNotNull( TEXT( "The middle section of the test board is created" ), Section ) )
    {
        return true;
    }
    Section->Parameters.TimeScale.Set( 1.0 );
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail Cache( Section );

    // The section now plays its shot twice faster
    Section->Parameters.TimeScale.Set( 2.0 );
    const FCinematicBoardSection::FTest::FCinematicSectionCacheForThumbnail OtherCache( Section );

    TestTrue( TEXT( "The thumbnail caches of a section before and after its time scale goes from 1 to 2 are different" ), Cache != OtherCache );

    return true;
}

//---
// Data of the view on which the drawing of a section depends

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionViewStatesWithoutSequencerAreNotDifferentTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionViewStatesWithoutSequencerAreNotDifferent", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionViewStatesWithoutSequencerAreNotDifferentTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestNotNull( TEXT( "The section of the test board is created" ), TestBoard.Sections[0] ) )
    {
        return true;
    }

    // Like the interface of a section does when it is created: the Sequencer has no widget yet
    const FCinematicBoardSection::FTest::FViewCachedState State( *TestBoard.Sections[0], nullptr );
    const FCinematicBoardSection::FTest::FViewCachedState OtherState( *TestBoard.Sections[0], nullptr );

    // A difference makes the section merge its keys again
    TestFalse( TEXT( "Two view states created without Sequencer are not different" ), State != OtherState );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionViewStatesDifferByTheViewRangeTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionViewStatesDifferByTheViewRange", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionViewStatesDifferByTheViewRangeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestNotNull( TEXT( "The section of the test board is created" ), TestBoard.Sections[0] ) )
    {
        return true;
    }
    FCinematicBoardSection::FTest::FViewCachedState State( *TestBoard.Sections[0], nullptr );
    State.mPaddedViewRange = TRange<double>( 0.0, 10.0 );
    FCinematicBoardSection::FTest::FViewCachedState OtherState( *TestBoard.Sections[0], nullptr );
    // The same duration, scrolled by 2 seconds
    OtherState.mPaddedViewRange = TRange<double>( 2.0, 12.0 );

    TestTrue( TEXT( "Two view states which only differ by the view range, 0 to 10 seconds and 2 to 12 seconds, are different" ), State != OtherState );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionViewStatesDifferByTheGeometryOfTheTimeSliderTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionViewStatesDifferByTheGeometryOfTheTimeSlider", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionViewStatesDifferByTheGeometryOfTheTimeSliderTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestNotNull( TEXT( "The section of the test board is created" ), TestBoard.Sections[0] ) )
    {
        return true;
    }
    FCinematicBoardSection::FTest::FViewCachedState State( *TestBoard.Sections[0], nullptr );
    State.mTimeSliderGeometry = FGeometry::MakeRoot( FVector2f( 100.f, 20.f ), FSlateLayoutTransform() );
    FCinematicBoardSection::FTest::FViewCachedState OtherState( *TestBoard.Sections[0], nullptr );
    // The time slider gets wider when the Sequencer is resized
    OtherState.mTimeSliderGeometry = FGeometry::MakeRoot( FVector2f( 200.f, 20.f ), FSlateLayoutTransform() );

    TestTrue( TEXT( "Two view states which only differ by the width of the time slider, 100 and 200, are different" ), State != OtherState );

    return true;
}

//---
// Reference time of the single thumbnail of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionTickGivesItsReferenceTimeToTheSingleThumbnailTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionTickGivesItsReferenceTimeToTheSingleThumbnail", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionTickGivesItsReferenceTimeToTheSingleThumbnailTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // No thumbnail is drawn (the tests run without rendering), and each section draws a single thumbnail. Nothing is saved to the configuration file
    UMovieSceneUserThumbnailSettings* ThumbnailSettings = GetMutableDefault<UMovieSceneUserThumbnailSettings>();
    TGuardValue<bool> DrawThumbnailsGuard( ThumbnailSettings->bDrawThumbnails, false );
    TGuardValue<bool> DrawSingleThumbnailsGuard( ThumbnailSettings->bDrawSingleThumbnails, true );
    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    // The middle section: frames [24,48), so it starts 1 second after the start of the board
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }
    TestSection.Section->SetThumbnailReferenceOffset( 0.5f );

    TestSection.Interface->Tick( FGeometry(), FGeometry(), 0.0, 0.f );

    const TOptional<double> ReferenceTime = FCinematicBoardSection::FTest::GetSingleReferenceFrame( *TestSection.Interface );
    if( TestTrue( TEXT( "A ticked section drawing a single thumbnail gives a reference time to its thumbnail" ), ReferenceTime.IsSet() ) )
    {
        TestEqual( TEXT( "The reference time of the single thumbnail of a section starting at 1 second, whose thumbnail is 0.5 second after its start, is 1.5 seconds" ), ReferenceTime.GetValue(), 1.5 );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionTickRemovesTheReferenceTimeWhenAThumbnailIsDrawnForEachKeyTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionTickRemovesTheReferenceTimeWhenAThumbnailIsDrawnForEachKey", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionTickRemovesTheReferenceTimeWhenAThumbnailIsDrawnForEachKeyTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    // No thumbnail is drawn (the tests run without rendering), and each section draws a single thumbnail. Nothing is saved to the configuration file
    UMovieSceneUserThumbnailSettings* ThumbnailSettings = GetMutableDefault<UMovieSceneUserThumbnailSettings>();
    TGuardValue<bool> DrawThumbnailsGuard( ThumbnailSettings->bDrawThumbnails, false );
    TGuardValue<bool> DrawSingleThumbnailsGuard( ThumbnailSettings->bDrawSingleThumbnails, true );
    FBoardTrackEditorTestBoard TestBoard( 3 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[1] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }
    TestSection.Interface->Tick( FGeometry(), FGeometry(), 0.0, 0.f );
    if( !TestTrue( TEXT( "A ticked section drawing a single thumbnail gives a reference time to its thumbnail" ), FCinematicBoardSection::FTest::GetSingleReferenceFrame( *TestSection.Interface ).IsSet() ) )
    {
        return true;
    }

    // The user asks for a thumbnail for each key again: the guard restores the value of the user
    ThumbnailSettings->bDrawSingleThumbnails = false;
    TestSection.Interface->Tick( FGeometry(), FGeometry(), 0.0, 0.f );

    TestFalse( TEXT( "A ticked section drawing a thumbnail for each key has no reference time of a single thumbnail anymore" ), FCinematicBoardSection::FTest::GetSingleReferenceFrame( *TestSection.Interface ).IsSet() );

    return true;
}

//---
// Context menu of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionContextMenuListsThumbnailsInItsViewPartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionContextMenuListsThumbnailsInItsViewPart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionContextMenuListsThumbnailsInItsViewPartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<FString> MenuTexts = BuildBoardTrackEditorTestContextMenuTexts( *TestSection.Interface );

    TestEqual( TEXT( "The context menu of a board section lists the thumbnails in its view part" ), GetBoardTrackEditorTestMenuPart( MenuTexts, TEXT( "Thumbnails" ), 1 ), FString( TEXT( "VIEW | Thumbnails" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionContextMenuListsBackgroundColorThenRenameBoardThenAdvancedInItsSectionPartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionContextMenuListsBackgroundColorThenRenameBoardThenAdvancedInItsSectionPart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionContextMenuListsBackgroundColorThenRenameBoardThenAdvancedInItsSectionPartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<FString> MenuTexts = BuildBoardTrackEditorTestContextMenuTexts( *TestSection.Interface );

    TestEqual( TEXT( "The context menu of a board section lists the background color, the rename then the advanced options in its section part" ), GetBoardTrackEditorTestMenuPart( MenuTexts, TEXT( "Background Color" ), 3 ), FString( TEXT( "SECTION | Background Color | Rename Board | Advanced" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionContextMenuOfAShotListsTakesThenNewTakeInItsTakePartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionContextMenuOfAShotListsTakesThenNewTakeInItsTakePart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionContextMenuOfAShotListsTakesThenNewTakeInItsTakePartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<FString> MenuTexts = BuildBoardTrackEditorTestContextMenuTexts( *TestSection.Interface );

    TestEqual( TEXT( "The context menu of a section playing a shot lists the takes then the new take in its take part" ), GetBoardTrackEditorTestMenuPart( MenuTexts, TEXT( "Takes" ), 2 ), FString( TEXT( "TAKE | Takes | New Take" ) ) );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionContextMenuOfABoardHasNoTakePartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionContextMenuOfABoardHasNoTakePart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionContextMenuOfABoardHasNoTakePartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard;
    UBoardSequence* NestedBoard = TestBoard.Sequences.CreateBoard();
    NestedBoard->GetMovieScene()->SetPlaybackRange( FramesToRange( 0, 24 ) );
    TestBoard.AddSequence( NestedBoard, 0, 24 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<FString> MenuTexts = BuildBoardTrackEditorTestContextMenuTexts( *TestSection.Interface );

    // The menu is built: an empty menu would have no take part either
    if( TestTrue( TEXT( "The context menu of the section playing a board is built" ), MenuTexts.Contains( FString( TEXT( "Rename Board" ) ) ) ) )
    {
        TestFalse( TEXT( "The context menu of a section playing a board has no take part" ), MenuTexts.Contains( FString( TEXT( "TAKE" ) ) ) );
    }

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionContextMenuListsTranslationThenRotationInItsActiveChannelsPartTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionContextMenuListsTranslationThenRotationInItsActiveChannelsPart", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionContextMenuListsTranslationThenRotationInItsActiveChannelsPartTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestBoard TestBoard( 1 );
    if( !TestTrue( FBoardTrackEditorTestBoard::GetNotOpenedMessage(), TestBoard.Open() ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( TestBoard.TrackEditor, TestBoard.Sections[0] );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    const TArray<FString> MenuTexts = BuildBoardTrackEditorTestContextMenuTexts( *TestSection.Interface );

    TestEqual( TEXT( "The context menu of a board section lists the translation then the rotation in its active channels part" ), GetBoardTrackEditorTestMenuPart( MenuTexts, TEXT( "Translation" ), 2 ), FString( TEXT( "ACTIVE CHANNELS | Translation | Rotation" ) ) );

    return true;
}

//---
// Takes menu of a section

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionTakesMenuHasOneEntryForEachTakeTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionTakesMenuHasOneEntryForEachTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionTakesMenuHasOneEntryForEachTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestTakesMenu TakesMenu;
    if( !TestTrue( FBoardTrackEditorTestTakesMenu::GetNotBuiltMessage(), TakesMenu.IsBuilt() ) )
    {
        return true;
    }

    const TArray<TSharedRef<const FMultiBlock>> Entries = TakesMenu.BuildEntries();

    TestEqual( TEXT( "The takes menu of a section which has 2 takes has 2 entries" ), Entries.Num(), 2 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionTakesMenuSkipsATakeWhoseSequenceIsDestroyedTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionTakesMenuSkipsATakeWhoseSequenceIsDestroyed", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionTakesMenuSkipsATakeWhoseSequenceIsDestroyedTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestTakesMenu TakesMenu;
    if( !TestTrue( FBoardTrackEditorTestTakesMenu::GetNotBuiltMessage(), TakesMenu.IsBuilt() ) )
    {
        return true;
    }
    // The shot of the second take, which the section does not play, is destroyed: the section keeps the take
    TakesMenu.TakeBoard.TakeShot->MarkAsGarbage();

    const TArray<TSharedRef<const FMultiBlock>> Entries = TakesMenu.BuildEntries();

    TestEqual( TEXT( "The takes menu of a section which has 2 takes, the shot of one being destroyed, has 1 entry" ), Entries.Num(), 1 );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionTakesMenuEntryMakesTheSectionPlayItsTakeTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionTakesMenuEntryMakesTheSectionPlayItsTake", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionTakesMenuEntryMakesTheSectionPlayItsTakeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestTakesMenu TakesMenu;
    if( !TestTrue( FBoardTrackEditorTestTakesMenu::GetNotBuiltMessage(), TakesMenu.IsBuilt() ) )
    {
        return true;
    }
    const TArray<TSharedRef<const FMultiBlock>> Entries = TakesMenu.BuildEntries();
    if( !TestEqual( TEXT( "The takes menu of a section which has 2 takes has 2 entries" ), Entries.Num(), 2 ) )
    {
        return true;
    }

    // The entries follow the takes: the second one is the entry of the second take, which the section does not play
    const bool bExecuted = Entries[1]->GetDirectActions().Execute();

    TestTrue( TEXT( "The entry of the second take is executed" ), bExecuted );
    TestTrue( TEXT( "The section plays the shot of the second take once the entry of this take is executed" ), TakesMenu.TakeBoard.Section->GetSequence() == TakesMenu.TakeBoard.TakeShot );

    return true;
}

//---
// Camera shown by a sequence played under a time

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionCameraCutComponentIsTheCameraShownByTheShotUnderTheTimeTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionCameraCutComponentIsTheCameraShownByTheShotUnderTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionCameraCutComponentIsTheCameraShownByTheShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestCameraHierarchy Hierarchy;
    if( !TestTrue( FBoardTrackEditorTestCameraHierarchy::GetNotBuiltMessage(), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    const FMovieSceneSequenceHierarchy* CompiledHierarchy = Hierarchy.GetCompiledHierarchy();
    FBoardTrackEditorTestSection TestSection( CreateBoardTrackEditorTestTrackEditor( Hierarchy.BareSequencer->Sequencer ), Hierarchy.ShotSection );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    // Frame 30 of the root board is frame 6 of the shot, which plays over the frames 24 to 48 of the board
    const UCameraComponent* CameraComponent = FCinematicBoardSection::FTest::FindCameraCutComponentRecursive( *TestSection.Interface, FrameToTick( 30 ), Hierarchy.GetShotID(), *CompiledHierarchy, Hierarchy.GetPlayer() );

    TestTrue( TEXT( "The camera found for a shot, at a time inside its camera cut, is the camera component of the camera the cut shows" ), CameraComponent == Hierarchy.Camera->GetCineCameraComponent() );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionCameraCutComponentIsNullOutsideThePlayRangeOfTheShotTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionCameraCutComponentIsNullOutsideThePlayRangeOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionCameraCutComponentIsNullOutsideThePlayRangeOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestCameraHierarchy Hierarchy;
    if( !TestTrue( FBoardTrackEditorTestCameraHierarchy::GetNotBuiltMessage(), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    // The camera cut is longer than what the board plays of the shot: the frames 0 to 24 of the shot
    Hierarchy.ShotCut->SetRange( FramesToRange( 0, 48 ) );
    Hierarchy.Refresh();
    const FMovieSceneSequenceHierarchy* CompiledHierarchy = Hierarchy.GetCompiledHierarchy();
    if( !TestNotNull( TEXT( "The Sequencer compiles the hierarchy again once the camera cut is changed" ), CompiledHierarchy ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( CreateBoardTrackEditorTestTrackEditor( Hierarchy.BareSequencer->Sequencer ), Hierarchy.ShotSection );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }
    const UCameraComponent* PlayedCameraComponent = FCinematicBoardSection::FTest::FindCameraCutComponentRecursive( *TestSection.Interface, FrameToTick( 30 ), Hierarchy.GetShotID(), *CompiledHierarchy, Hierarchy.GetPlayer() );
    if( !TestTrue( TEXT( "The camera of the shot is found at a time the board plays" ), PlayedCameraComponent == Hierarchy.Camera->GetCineCameraComponent() ) )
    {
        return true;
    }

    // Frame 60 of the root board is frame 36 of the shot: inside its camera cut, but after what the board plays of the shot
    const UCameraComponent* CameraComponent = FCinematicBoardSection::FTest::FindCameraCutComponentRecursive( *TestSection.Interface, FrameToTick( 60 ), Hierarchy.GetShotID(), *CompiledHierarchy, Hierarchy.GetPlayer() );

    TestNull( TEXT( "No camera is found for a shot at a time the board does not play, even inside the camera cut of the shot" ), CameraComponent );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionCameraCutComponentIsNullOutsideTheCameraCutOfTheShotTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionCameraCutComponentIsNullOutsideTheCameraCutOfTheShot", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionCameraCutComponentIsNullOutsideTheCameraCutOfTheShotTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestCameraHierarchy Hierarchy;
    if( !TestTrue( FBoardTrackEditorTestCameraHierarchy::GetNotBuiltMessage(), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    // The camera cut is shorter than the shot: the frames 0 to 12 of the 24 frames of the shot
    Hierarchy.ShotCut->SetRange( FramesToRange( 0, 12 ) );
    Hierarchy.Refresh();
    const FMovieSceneSequenceHierarchy* CompiledHierarchy = Hierarchy.GetCompiledHierarchy();
    if( !TestNotNull( TEXT( "The Sequencer compiles the hierarchy again once the camera cut is changed" ), CompiledHierarchy ) )
    {
        return true;
    }
    FBoardTrackEditorTestSection TestSection( CreateBoardTrackEditorTestTrackEditor( Hierarchy.BareSequencer->Sequencer ), Hierarchy.ShotSection );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }
    const UCameraComponent* CutCameraComponent = FCinematicBoardSection::FTest::FindCameraCutComponentRecursive( *TestSection.Interface, FrameToTick( 30 ), Hierarchy.GetShotID(), *CompiledHierarchy, Hierarchy.GetPlayer() );
    if( !TestTrue( TEXT( "The camera of the shot is found at a time inside its camera cut" ), CutCameraComponent == Hierarchy.Camera->GetCineCameraComponent() ) )
    {
        return true;
    }

    // Frame 42 of the root board is frame 18 of the shot: played by the board, but after the camera cut of the shot
    const UCameraComponent* CameraComponent = FCinematicBoardSection::FTest::FindCameraCutComponentRecursive( *TestSection.Interface, FrameToTick( 42 ), Hierarchy.GetShotID(), *CompiledHierarchy, Hierarchy.GetPlayer() );

    TestNull( TEXT( "No camera is found for a shot at a time outside its camera cut" ), CameraComponent );

    return true;
}

//---

IMPLEMENT_SIMPLE_AUTOMATION_TEST( FEposTracksEditorBoardTrackEditorSectionCameraCutComponentOfABoardIsTheCameraOfItsShotUnderTheTimeTest, "Odyssey.Epos.TracksEditor.BoardTrackEditor.SectionCameraCutComponentOfABoardIsTheCameraOfItsShotUnderTheTime", Odyssey::Epos::TracksEditorTests::TestFlags )

bool
FEposTracksEditorBoardTrackEditorSectionCameraCutComponentOfABoardIsTheCameraOfItsShotUnderTheTimeTest::RunTest( const FString& Parameters )
{
    using namespace Odyssey::Epos::TracksEditorTests;

    FBoardTrackEditorTestCameraHierarchy Hierarchy;
    if( !TestTrue( FBoardTrackEditorTestCameraHierarchy::GetNotBuiltMessage(), Hierarchy.IsBuilt() ) )
    {
        return true;
    }
    const FMovieSceneSequenceHierarchy* CompiledHierarchy = Hierarchy.GetCompiledHierarchy();
    FBoardTrackEditorTestSection TestSection( CreateBoardTrackEditorTestTrackEditor( Hierarchy.BareSequencer->Sequencer ), Hierarchy.NestedBoardSection );
    if( !TestTrue( FBoardTrackEditorTestSection::GetNotCreatedMessage(), TestSection.Interface.IsValid() ) )
    {
        return true;
    }

    // Frame 6 of the root board is frame 6 of the nested board, then frame 6 of the shot the nested board plays over its frames 0 to 24.
    // The nested board has no camera cut: the camera is the one of the sequence it plays under the time
    const UCameraComponent* CameraComponent = FCinematicBoardSection::FTest::FindCameraCutComponentRecursive( *TestSection.Interface, FrameToTick( 6 ), Hierarchy.GetNestedBoardID(), *CompiledHierarchy, Hierarchy.GetPlayer() );

    TestTrue( TEXT( "The camera found for a board is the camera component of the camera shown by the shot the board plays under the time" ), CameraComponent == Hierarchy.NestedCamera->GetCineCameraComponent() );

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
