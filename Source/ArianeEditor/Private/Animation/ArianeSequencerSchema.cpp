// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "ArianeSequencerSchema.h"
// Engine Headers
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "GameFramework/Actor.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "MovieScene.h"
#include "ScopedTransaction.h"
// Ariane Editor Headers
#include "ArianeEditorDrawingMovieSceneTrack.h"
// Ariane Headers
#include "ArianeLayer.h"
#include "ArianeLayerVector.h"
#include "ArianePainting3DComponent.h"

UObject*
FArianeSequencerSchema::GetParentObject( UObject* Object ) const
{
    // Like FActorSchema: a component is bound under its actor, an actor has no parent
    UActorComponent* Component = Cast<UActorComponent>( Object );

    return Component ? Component->GetOwner() : nullptr;
}

UE::Sequencer::FObjectSchemaRelevancy
FArianeSequencerSchema::GetRelevancy( const UObject* InObject ) const
{
    const AActor* Actor = Cast<const AActor>( InObject );

    if( InObject->IsA<UArianeLayer>() )
    {
        // More derived than UActorComponent: wins over FActorSchema
        return UE::Sequencer::FObjectSchemaRelevancy( UArianeLayer::StaticClass() );
    }

    if( ( Actor ) && ( Actor->FindComponentByClass<UArianePainting3DComponent>() ) )
    {
        // Same class as FActorSchema: the higher priority wins
        return UE::Sequencer::FObjectSchemaRelevancy( AActor::StaticClass(), 1 );
    }

    // Empty relevancy: loses against any schema, FActorSchema keeps the other objects
    return UE::Sequencer::FObjectSchemaRelevancy();
}

FText
FArianeSequencerSchema::GetPrettyName( const UObject* Object ) const
{
    const UArianeLayer* Layer = Cast<const UArianeLayer>( Object );
    const AActor* Actor = Cast<const AActor>( Object );

    if( Layer )
    {
        return FText::FromString( Layer->GetDisplayName() );
    }

    if( Actor )
    {
        // Like FActorSchema, which this schema replaces for the Ariane actors
        return FText::FromString( Actor->GetActorLabel() );
    }

    // Default: the Unreal name, like the engine
    return IObjectSchema::GetPrettyName( Object );
}

TSharedPtr<FExtender>
FArianeSequencerSchema::ExtendObjectBindingMenu( TSharedRef<FUICommandList> CommandList, TWeakPtr<ISequencer> WeakSequencer, TArrayView<UObject* const> ContextSensitiveObjects ) const
{
    TSharedPtr<FExtender> Extender;
    TArray<AActor*> Actors;

    // Only the objects this schema is the most relevant for: Ariane actors and layers
    for( UObject* Object : ContextSensitiveObjects )
    {
        AActor* Actor = Cast<AActor>( Object );

        if( Actor )
        {
            Actors.Add( Actor );
        }
    }

    if( Actors.Num() )
    {
        Extender = MakeShared<FExtender>();
        // Same anchor as FActorSchema: before the "Properties" section of the "+ Track" menu
        Extender->AddMenuExtension( SequencerMenuExtensionPoints::AddTrackMenu_PropertiesSection
                                  , EExtensionHook::Before
                                  , CommandList
                                  , FMenuExtensionDelegate::CreateSP( this, &FArianeSequencerSchema::BuildComponentsMenu, WeakSequencer, Actors ) );
    }

    return Extender;
}

void
FArianeSequencerSchema::BuildComponentsMenu( FMenuBuilder& MenuBuilder, TWeakPtr<ISequencer> WeakSequencer, TArray<AActor*> Actors ) const
{
    struct FComponentEntry
    {
        FText Label;
        UActorComponent* Component;
    };

    TSharedPtr<ISequencer> Sequencer = WeakSequencer.Pin();
    TArray<FComponentEntry> Entries;

    for( AActor* Actor : Actors )
    {
        for( UActorComponent* Component : Actor->GetComponents() )
        {
            // Same filter as FActorSchema: visualization components and already bound ones are left out
            if( ( Component->IsVisualizationComponent() == false ) && ( Sequencer->GetHandleToObject( Component, false ).IsValid() == false ) )
            {
                Entries.Add( { GetPrettyName( Component ), Component } );
            }
        }
    }

    Entries.Sort( [] ( const FComponentEntry& A, const FComponentEntry& B ) { return A.Label.CompareTo( B.Label ) < 0; } );

    MenuBuilder.BeginSection( "Components", NSLOCTEXT( "Ariane", "ariane-editor-components-section", "Components" ) );

    for( const FComponentEntry& Entry : Entries )
    {
        MenuBuilder.AddMenuEntry( Entry.Label
                                , FText::Format( NSLOCTEXT( "Ariane", "ariane-editor-add-component.tooltip", "Add {0}" ), Entry.Label )
                                , FSlateIcon()
                                , FUIAction( FExecuteAction::CreateSP( this, &FArianeSequencerSchema::AddComponent, Entry.Component, WeakSequencer ) ) );
    }

    MenuBuilder.EndSection();
}

void
FArianeSequencerSchema::AddComponent( UActorComponent* InComponent, TWeakPtr<ISequencer> WeakSequencer ) const
{
    TSharedPtr<ISequencer> Sequencer = WeakSequencer.Pin();
    UMovieScene* MovieScene = Sequencer->GetFocusedMovieSceneSequence()->GetMovieScene();

    FScopedTransaction AddComponentTransaction( NSLOCTEXT( "Ariane", "ariane-editor-add-component", "Add Component" ) );

    // The new binding is named by GetPrettyName(): the display name for a layer
    FGuid ComponentBinding = Sequencer->GetHandleToObject( InComponent );
    UArianeLayerVector* VectorLayer = Cast<UArianeLayerVector>( InComponent );

    // A vector layer gets its drawing track right away, like when its actor is added
    if( VectorLayer )
    {
        FArianeEditorDrawingMovieSceneTrack::AddArianeTrackToBinding( MovieScene, ComponentBinding );
        Sequencer->NotifyMovieSceneDataChanged( EMovieSceneDataChangeType::MovieSceneStructureItemsChanged );
    }

    // Like FActorSchema: the new binding is selected in the outliner
    Sequencer->EmptySelection();
    Sequencer->SelectObject( ComponentBinding );
}
