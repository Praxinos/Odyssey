// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Types/SlateEnums.h"

#include "NoteTrack/NoteTrackEditor.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FNoteTrackEditor.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FNoteTrackEditor::FTest
{
public:
    /** Call the private FNoteTrackEditor::HandleAddNoteTrackMenuEntryExecute of the given track editor. */
    static void
    HandleAddNoteTrackMenuEntryExecute( FNoteTrackEditor& TrackEditor )
    {
        TrackEditor.HandleAddNoteTrackMenuEntryExecute();
    }

    /** Call the private FNoteTrackEditor::OnNoteTextCommited of the given track editor. */
    static void
    OnNoteTextCommited( FNoteTrackEditor& TrackEditor, const FText& Text, ETextCommit::Type CommitType, UMovieSceneTrack* Track )
    {
        TrackEditor.OnNoteTextCommited( Text, CommitType, Track );
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
