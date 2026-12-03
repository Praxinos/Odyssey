// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

#include "CoreMinimal.h"
#include "ISequencerTrackEditor.h"
#include "ArianeDrawingMovieSceneTrack.h"
#include "MovieSceneTrackEditor.h"
#include "ISequencer.h"

class UArianeLayerVector;

class FArianeEditorDrawingMovieSceneTrack : public FMovieSceneTrackEditor
{
public:
    FArianeEditorDrawingMovieSceneTrack(TSharedRef<ISequencer> InSequencer);
    static TSharedRef<ISequencerTrackEditor> CreateTrackEditor(TSharedRef<ISequencer> InSequencer);
    virtual bool SupportsType(TSubclassOf<UMovieSceneTrack> TrackClass) const override;
    virtual void BuildObjectBindingTrackMenu(FMenuBuilder& MenuBuilder, const TArray<FGuid>& ObjectBindings, const UClass* ObjectClass) override;
    virtual void OnInitialize() override;
    virtual void OnRelease() override;

private:
    void AddArianeTrack(TArray<FGuid> ObjectBindings);
    // Adds the drawing track to one binding, if it has none yet. True if a track was added
    bool AddArianeTrackToBinding( UMovieScene* InMovieScene, const FGuid& InBinding );
    // Binding of the vector layer, created if needed and named after the layer display name
    FGuid GetOrCreateLayerBinding( UMovieScene* InMovieScene, UArianeLayerVector* InVectorLayer );
    // Adds a drawing track to each vector layer of the Ariane actors added to the Sequencer
    void OnActorAddedToSequencer( AActor* InActor, const FGuid InActorBinding );

    FDelegateHandle ActorAddedHandle;
};
