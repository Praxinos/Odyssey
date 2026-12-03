// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

#include "CoreMinimal.h"
#include "ISequencerTrackEditor.h"
#include "ArianeDrawingMovieSceneTrack.h"
#include "MovieSceneTrackEditor.h"
#include "ISequencer.h"

class UArianeLayer;
class UArianeLayerVector;
class FTransactionObjectEvent;

class FArianeEditorDrawingMovieSceneTrack : public FMovieSceneTrackEditor
{
public:
    FArianeEditorDrawingMovieSceneTrack(TSharedRef<ISequencer> InSequencer);
    static TSharedRef<ISequencerTrackEditor> CreateTrackEditor(TSharedRef<ISequencer> InSequencer);
    virtual bool SupportsType(TSubclassOf<UMovieSceneTrack> TrackClass) const override;
    virtual void BuildObjectBindingTrackMenu(FMenuBuilder& MenuBuilder, const TArray<FGuid>& ObjectBindings, const UClass* ObjectClass) override;
    virtual void OnInitialize() override;
    virtual void OnRelease() override;
    // Adds the drawing track to one binding, if it has none yet. True if a track was added
    static bool AddArianeTrackToBinding( UMovieScene* InMovieScene, const FGuid& InBinding );
    // Copies the display name of the layers to their bindings in the open Sequencers
    static void UpdateLayerBindingNames();

private:
    void AddArianeTrack(TArray<FGuid> ObjectBindings);
    // Binding of the vector layer, created if needed and named after the layer display name
    FGuid GetOrCreateLayerBinding( UMovieScene* InMovieScene, UArianeLayerVector* InVectorLayer );
    // Adds a drawing track to each vector layer of the Ariane actors added to the Sequencer
    void OnActorAddedToSequencer( AActor* InActor, const FGuid InActorBinding );
    // Copies the display name of the layers to their bindings in the focused sequence
    static void SyncLayerBindingNames( TSharedRef<ISequencer> InSequencer );
    // A sequence is shown: its layer bindings get the layer names
    void OnActivateSequence( FMovieSceneSequenceIDRef InSequenceID );
    // A layer binding renamed in the Sequencer, or undone: the layer follows
    void OnObjectTransacted( UObject* InObject, const FTransactionObjectEvent& InEvent );

    FDelegateHandle ActorAddedHandle;
    FDelegateHandle ActivateSequenceHandle;
    FDelegateHandle ObjectTransactedHandle;
};
