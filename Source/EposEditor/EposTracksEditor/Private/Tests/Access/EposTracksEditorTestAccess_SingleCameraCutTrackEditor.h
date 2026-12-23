// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/FrameNumber.h"
#include "Misc/Guid.h"
#include "MovieSceneObjectBindingID.h"
#include "Styling/SlateTypes.h"

#include "SingleCameraCutTrack/SingleCameraCutTrackEditor.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FSingleCameraCutTrackEditor.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 */
class FSingleCameraCutTrackEditor::FTest
{
public:
    /** Call the protected FSingleCameraCutTrackEditor::AddKeyInternal of the given track editor. */
    static FKeyPropertyResult
    AddKeyInternal( FSingleCameraCutTrackEditor& TrackEditor, FFrameNumber AutoKeyTime, const FGuid ObjectGuid )
    {
        return TrackEditor.AddKeyInternal( AutoKeyTime, ObjectGuid );
    }

    /** Call the protected FSingleCameraCutTrackEditor::FindOrCreateSingleCameraCutTrack of the given track editor. */
    static UMovieSceneSingleCameraCutTrack*
    FindOrCreateSingleCameraCutTrack( FSingleCameraCutTrackEditor& TrackEditor )
    {
        return TrackEditor.FindOrCreateSingleCameraCutTrack();
    }

    /** Call the private FSingleCameraCutTrackEditor::HandleAddSingleCameraCutTrackMenuEntryCanExecute of the given track editor. */
    static bool
    HandleAddSingleCameraCutTrackMenuEntryCanExecute( const FSingleCameraCutTrackEditor& TrackEditor )
    {
        return TrackEditor.HandleAddSingleCameraCutTrackMenuEntryCanExecute();
    }

    /** Call the private FSingleCameraCutTrackEditor::HandleAddSingleCameraCutTrackMenuEntryExecute of the given track editor. */
    static void
    HandleAddSingleCameraCutTrackMenuEntryExecute( FSingleCameraCutTrackEditor& TrackEditor )
    {
        TrackEditor.HandleAddSingleCameraCutTrackMenuEntryExecute();
    }

    /** Call the private FSingleCameraCutTrackEditor::HandleAddSingleCameraCutTrackMenuEntryIsVisible of the given track editor. */
    static bool
    HandleAddSingleCameraCutTrackMenuEntryIsVisible( FSingleCameraCutTrackEditor& TrackEditor )
    {
        return TrackEditor.HandleAddSingleCameraCutTrackMenuEntryIsVisible();
    }

    /** Call the private FSingleCameraCutTrackEditor::IsCameraPickable of the given track editor. */
    static bool
    IsCameraPickable( FSingleCameraCutTrackEditor& TrackEditor, const AActor* PickableActor )
    {
        return TrackEditor.IsCameraPickable( PickableActor );
    }

    /** Call the private FSingleCameraCutTrackEditor::HandleAddSingleCameraCutComboButtonMenuEntryExecute of the given track editor. */
    static void
    HandleAddSingleCameraCutComboButtonMenuEntryExecute( FSingleCameraCutTrackEditor& TrackEditor, AActor* Camera )
    {
        TrackEditor.HandleAddSingleCameraCutComboButtonMenuEntryExecute( Camera );
    }

    /** Call the private FSingleCameraCutTrackEditor::CreateNewSectionFromBinding of the given track editor. */
    static void
    CreateNewSectionFromBinding( FSingleCameraCutTrackEditor& TrackEditor, FMovieSceneObjectBindingID BindingID )
    {
        TrackEditor.CreateNewSectionFromBinding( BindingID );
    }

    /** Call the private FSingleCameraCutTrackEditor::IsCameraLocked of the given track editor. */
    static ECheckBoxState
    IsCameraLocked( const FSingleCameraCutTrackEditor& TrackEditor )
    {
        return TrackEditor.IsCameraLocked();
    }

    /** Call the private FSingleCameraCutTrackEditor::GetLockCameraToolTip of the given track editor. */
    static FText
    GetLockCameraToolTip( const FSingleCameraCutTrackEditor& TrackEditor )
    {
        return TrackEditor.GetLockCameraToolTip();
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
