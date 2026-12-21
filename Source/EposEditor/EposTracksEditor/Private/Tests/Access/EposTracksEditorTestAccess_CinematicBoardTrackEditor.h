// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

#include "CinematicBoardTrack/CinematicBoardTrackEditor.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FCinematicBoardTrackEditor.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FCinematicBoardTrackEditor::FTest
{
public:
    /** Call the protected FCinematicBoardTrackEditor::HandleAddSubTrackMenuEntryExecute of the given track editor. */
    static void
    HandleAddSubTrackMenuEntryExecute( FCinematicBoardTrackEditor& TrackEditor )
    {
        TrackEditor.HandleAddSubTrackMenuEntryExecute();
    }

    /** Call the protected FCinematicBoardTrackEditor::HandleAddSubTrackMenuEntryCanExecute of the given track editor. */
    static bool
    HandleAddSubTrackMenuEntryCanExecute( const FCinematicBoardTrackEditor& TrackEditor )
    {
        return TrackEditor.HandleAddSubTrackMenuEntryCanExecute();
    }

    /** Call the protected FCinematicBoardTrackEditor::HandleAddCinematicBoardTrackMenuEntryIsVisible of the given track editor. */
    static bool
    HandleAddCinematicBoardTrackMenuEntryIsVisible( FCinematicBoardTrackEditor& TrackEditor )
    {
        return TrackEditor.HandleAddCinematicBoardTrackMenuEntryIsVisible();
    }

    /** Call the protected FCinematicBoardTrackEditor::CanHandleAssetAdded of the given track editor. */
    static bool
    CanHandleAssetAdded( const FCinematicBoardTrackEditor& TrackEditor, UMovieSceneSequence* Sequence )
    {
        return TrackEditor.CanHandleAssetAdded( Sequence );
    }

    /** Call the protected FCinematicBoardTrackEditor::FindOrCreateSubTrack of the given track editor. */
    static UMovieSceneSubTrack*
    FindOrCreateSubTrack( const FCinematicBoardTrackEditor& TrackEditor, UMovieScene* MovieScene, UMovieSceneTrack* Track )
    {
        return TrackEditor.FindOrCreateSubTrack( MovieScene, Track );
    }

    /** Call the private FCinematicBoardTrackEditor::AreBoardsLocked of the given track editor. */
    static ECheckBoxState
    AreBoardsLocked( const FCinematicBoardTrackEditor& TrackEditor )
    {
        return TrackEditor.AreBoardsLocked();
    }

    /** Call the private FCinematicBoardTrackEditor::OnLockBoardsClicked of the given track editor. */
    static void
    OnLockBoardsClicked( FCinematicBoardTrackEditor& TrackEditor, ECheckBoxState CheckBoxState )
    {
        TrackEditor.OnLockBoardsClicked( CheckBoxState );
    }

    /** Call the private FCinematicBoardTrackEditor::GetLockBoardsToolTip of the given track editor. */
    static FText
    GetLockBoardsToolTip( const FCinematicBoardTrackEditor& TrackEditor )
    {
        return TrackEditor.GetLockBoardsToolTip();
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
