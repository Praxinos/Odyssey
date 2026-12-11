// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

// Ariane Editor Headers
#include "ArianeEditorDrawingMovieSceneTrack.h"
// Ariane Headers
#include "ArianeDrawingMovieSceneTrack.h"
#include "ArianeLayer.h"
#include "ArianeLayerVector.h"
#include "ArianeLayerStack.h"
#include "ArianeLayerFolder.h"
#include "ArianePainting3DComponent.h"
// Engine Headers
#include "LevelEditorSequencerIntegration.h"
#include "Misc/TransactionObjectEvent.h"
#include "MovieScene.h"

FArianeEditorDrawingMovieSceneTrack::FArianeEditorDrawingMovieSceneTrack(TSharedRef<ISequencer> InSequencer)
    : FMovieSceneTrackEditor(InSequencer)
{
}

TSharedRef<ISequencerTrackEditor>
FArianeEditorDrawingMovieSceneTrack::CreateTrackEditor(TSharedRef<ISequencer> InSequencer)
{
    return MakeShared<FArianeEditorDrawingMovieSceneTrack>(InSequencer);
}

bool
FArianeEditorDrawingMovieSceneTrack::SupportsType(TSubclassOf<UMovieSceneTrack> TrackClass) const
{
    return TrackClass == UArianeDrawingMovieSceneTrack::StaticClass();
}

void
FArianeEditorDrawingMovieSceneTrack::BuildObjectBindingTrackMenu( FMenuBuilder& MenuBuilder
                                                                , const TArray<FGuid>& ObjectBindings
                                                                , const UClass* ObjectClass)
{
    if ( ObjectClass->IsChildOf( UArianeLayerVector::StaticClass() ) )
    {
        MenuBuilder.AddMenuEntry(
            NSLOCTEXT("Ariane", "ariane-editor-add-image-track", "Ariane Drawing track"),
            NSLOCTEXT("Ariane", "ariane-editor-add-image-track.tooltip", "Add Drawing spawn track"),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateSP(this, &FArianeEditorDrawingMovieSceneTrack::AddArianeTrack, ObjectBindings))
        );
    }
}

void
FArianeEditorDrawingMovieSceneTrack::OnInitialize()
{
    // One track editor per Sequencer: listen to the actors added to this one
    ActorAddedHandle = GetSequencer()->OnActorAddedToSequencer().AddSP( this, &FArianeEditorDrawingMovieSceneTrack::OnActorAddedToSequencer );
    ActivateSequenceHandle = GetSequencer()->OnActivateSequence().AddSP( this, &FArianeEditorDrawingMovieSceneTrack::OnActivateSequence );
    ObjectTransactedHandle = FCoreUObjectDelegates::OnObjectTransacted.AddSP( this, &FArianeEditorDrawingMovieSceneTrack::OnObjectTransacted );
}

void
FArianeEditorDrawingMovieSceneTrack::OnRelease()
{
    // Also called from ~FSequencer after Close(): the Sequencer is already gone by then
    TSharedPtr<ISequencer> Sequencer = GetSequencer();

    if( Sequencer.IsValid() )
    {
        Sequencer->OnActorAddedToSequencer().Remove( ActorAddedHandle );
        Sequencer->OnActivateSequence().Remove( ActivateSequenceHandle );
    }

    // Not owned by the Sequencer: removed in any case
    FCoreUObjectDelegates::OnObjectTransacted.Remove( ObjectTransactedHandle );
}

void
FArianeEditorDrawingMovieSceneTrack::UpdateLayerBindingNames()
{
    for( const TWeakPtr<ISequencer>& WeakSequencer : FLevelEditorSequencerIntegration::Get().GetSequencers() )
    {
        TSharedPtr<ISequencer> Sequencer = WeakSequencer.Pin();

        if( Sequencer.IsValid() )
        {
            SyncLayerBindingNames( Sequencer.ToSharedRef() );
        }
    }
}

void
FArianeEditorDrawingMovieSceneTrack::SyncLayerBindingNames( TSharedRef<ISequencer> InSequencer )
{
    UMovieSceneSequence* FocusedSequence = InSequencer->GetFocusedMovieSceneSequence();

    // Null while the Sequencer has no resolved focus
    if( FocusedSequence )
    {
        UMovieScene* MovieScene = FocusedSequence->GetMovieScene();
        bool bRenamed = false;

        for( int32 PossessableIndex = 0; PossessableIndex < MovieScene->GetPossessableCount(); ++PossessableIndex )
        {
            FMovieScenePossessable& Possessable = MovieScene->GetPossessable( PossessableIndex );
            TArrayView<TWeakObjectPtr<>> BoundObjects = InSequencer->FindObjectsInCurrentSequence( Possessable.GetGuid() );

            // A binding to several objects has no single name to show
            if( BoundObjects.Num() == 1 )
            {
                UArianeLayer* Layer = Cast<UArianeLayer>( BoundObjects[0].Get() );

                // Only when it differs: renaming marks the sequence dirty
                if( ( Layer ) && ( Possessable.GetName() != Layer->GetDisplayName() ) )
                {
                    MovieScene->Modify();
                    Possessable.SetName( Layer->GetDisplayName() );
                    bRenamed = true;
                }
            }
        }

        if( bRenamed )
        {
            InSequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        }
    }
}

void
FArianeEditorDrawingMovieSceneTrack::OnActivateSequence( FMovieSceneSequenceIDRef InSequenceID )
{
    SyncLayerBindingNames( GetSequencer().ToSharedRef() );
}

void
FArianeEditorDrawingMovieSceneTrack::OnObjectTransacted( UObject* InObject, const FTransactionObjectEvent& InEvent )
{
    TSharedPtr<ISequencer> Sequencer = GetSequencer();
    UMovieSceneSequence* FocusedSequence = Sequencer->GetFocusedMovieSceneSequence();
    // Null while the Sequencer has no resolved focus (transition after an undo): called for every transaction
    UMovieScene* MovieScene = FocusedSequence ? FocusedSequence->GetMovieScene() : nullptr;
    bool bEndOfChange = ( InEvent.GetEventType() == ETransactionObjectEventType::Finalized ) || ( InEvent.GetEventType() == ETransactionObjectEventType::UndoRedo );

    // A change of the focused sequence, like "Set Track Name", or its undo
    if( ( InObject == MovieScene ) && ( bEndOfChange ) )
    {
        for( int32 PossessableIndex = 0; PossessableIndex < MovieScene->GetPossessableCount(); ++PossessableIndex )
        {
            const FMovieScenePossessable& Possessable = MovieScene->GetPossessable( PossessableIndex );
            TArrayView<TWeakObjectPtr<>> BoundObjects = Sequencer->FindObjectsInCurrentSequence( Possessable.GetGuid() );

            // A binding to several objects has no single layer to rename
            if( BoundObjects.Num() == 1 )
            {
                UArianeLayer* Layer = Cast<UArianeLayer>( BoundObjects[0].Get() );

                // The binding was renamed in the Sequencer: the layer follows
                if( ( Layer ) && ( Layer->GetDisplayName() != Possessable.GetName() ) )
                {
                    Layer->SetDisplayName( Possessable.GetName() );
                }
            }
        }
    }
}

void
FArianeEditorDrawingMovieSceneTrack::OnActorAddedToSequencer( AActor* InActor, const FGuid InActorBinding )
{
    UArianePainting3DComponent* PaintingComponent = InActor->FindComponentByClass<UArianePainting3DComponent>();

    if( PaintingComponent )
    {
        TSharedPtr<ISequencer> Sequencer = GetSequencer();
        UMovieScene* MovieScene = Sequencer->GetFocusedMovieSceneSequence()->GetMovieScene();
        bool bAddedTrack = false;

        UArianeLayerFolder::Traverse( PaintingComponent->GetLayerStack()->GetRootFolder()
                              , [ MovieScene
                                , &bAddedTrack, this ] ( UArianeLayer* Layer ) -> UArianeLayer::ETraversalReturnValue
            {
                UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>( Layer );

                if( VectorLayer )
                {
                    FGuid LayerBinding = GetOrCreateLayerBinding( MovieScene, VectorLayer );

                    bAddedTrack |= AddArianeTrackToBinding( MovieScene, LayerBinding );
                }

                return UArianeLayer::ETraversalReturnValue::Continue;
            } );

        if( bAddedTrack )
        {
            Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
        }
    }
}

FGuid
FArianeEditorDrawingMovieSceneTrack::GetOrCreateLayerBinding( UMovieScene* InMovieScene, UArianeLayerVector* InVectorLayer )
{
    TSharedPtr<ISequencer> Sequencer = GetSequencer();
    FGuid LayerBinding = Sequencer->GetHandleToObject( InVectorLayer, false );

    if( LayerBinding.IsValid() == false )
    {
        // Creates the layer binding as a child of the actor binding (the layer is a component)
        LayerBinding = Sequencer->GetHandleToObject( InVectorLayer );
        // Named after the UObject name by default: show the layer name instead
        InMovieScene->FindPossessable( LayerBinding )->SetName( InVectorLayer->GetDisplayName() );
    }

    return LayerBinding;
}

bool
FArianeEditorDrawingMovieSceneTrack::AddArianeTrackToBinding( UMovieScene* InMovieScene, const FGuid& InBinding )
{
    if( InMovieScene->FindTrack( UArianeDrawingMovieSceneTrack::StaticClass(), InBinding ) == nullptr )
    {
        InMovieScene->Modify();

        UArianeDrawingMovieSceneTrack* NewTrack = Cast<UArianeDrawingMovieSceneTrack>( InMovieScene->AddTrack( UArianeDrawingMovieSceneTrack::StaticClass(), InBinding ) );

        if( NewTrack )
        {
            static const FName DrawingPropertyName( "Drawing" );
            NewTrack->SetPropertyNameAndPath( DrawingPropertyName, DrawingPropertyName.ToString() );

            UMovieSceneSection* NewSection = NewTrack->CreateNewSection();

            if( NewSection )
            {
                // Infinite section, spanning the whole timeline
                NewSection->SetRange( TRange<FFrameNumber>::All() );
                NewTrack->AddSection( *NewSection );
            }

            return true;
        }
    }

    return false;
}

void
FArianeEditorDrawingMovieSceneTrack::AddArianeTrack(TArray<FGuid> ObjectBindings)
{
    TSharedPtr<ISequencer> Sequencer = GetSequencer();
    UMovieScene* MovieScene = Sequencer->GetFocusedMovieSceneSequence()->GetMovieScene();

    FScopedTransaction AddTrackTransaction(NSLOCTEXT( "Ariane"
                                                    , "ariane-editor-add-drawing-track"
                                                    , "Add Ariane Drawing Track"));

    bool bAddedTrack = false;

    for( const FGuid& Binding : ObjectBindings )
    {
        bAddedTrack |= AddArianeTrackToBinding( MovieScene, Binding );
    }

    if( bAddedTrack )
    {
        Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
    }
}
