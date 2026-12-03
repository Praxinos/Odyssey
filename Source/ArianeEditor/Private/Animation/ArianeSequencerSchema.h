// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "ISequencerObjectSchema.h"

class AActor;
class ISequencer;
class FMenuBuilder;
class UActorComponent;

// Sequencer schema of the Ariane actors and layers: the layers are shown with their display name
class FArianeSequencerSchema : public UE::Sequencer::IObjectSchema
{
public:
    virtual UObject* GetParentObject( UObject* Object ) const override;
    virtual UE::Sequencer::FObjectSchemaRelevancy GetRelevancy( const UObject* InObject ) const override;
    virtual TSharedPtr<FExtender> ExtendObjectBindingMenu( TSharedRef<FUICommandList> CommandList, TWeakPtr<ISequencer> WeakSequencer, TArrayView<UObject* const> ContextSensitiveObjects ) const override;
    virtual FText GetPrettyName( const UObject* Object ) const override;

private:
    // Fills the "Components" section of the "+ Track" menu, in place of FActorSchema's
    void BuildComponentsMenu( FMenuBuilder& MenuBuilder, TWeakPtr<ISequencer> WeakSequencer, TArray<AActor*> Actors ) const;
    // Binds the component, and adds the drawing track to a vector layer
    void AddComponent( UActorComponent* InComponent, TWeakPtr<ISequencer> WeakSequencer ) const;
};
