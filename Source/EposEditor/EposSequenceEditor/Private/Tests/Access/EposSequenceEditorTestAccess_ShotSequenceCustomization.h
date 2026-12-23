// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "ISequencer.h"
#include "SequencerCustomizationManager.h"
#include "TransformData.h"
#include "UObject/WeakObjectPtr.h"

#include "Shot/ShotSequenceCustomization.h"

class AActor;
class FActorDragDropOp;
class FAssetDragDropOp;
class FClassDragDropOp;
class FEditPropertyChain;
struct FPropertyChangedEvent;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FShotSequenceCustomization.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 * A customization which was not registered by a Sequencer has no Sequencer: give it one through GetWeakSequencer.
 */
class FShotSequenceCustomization::FTest
{
public:
    /** Call the private FShotSequenceCustomization::OnObjectSelectedMulti of the given customization. */
    static void
    OnObjectSelectedMulti( FShotSequenceCustomization& Customization, const TArray<UObject*>& Objects, bool bForceRefresh )
    {
        Customization.OnObjectSelectedMulti( Objects, bForceRefresh );
    }

    /** Call the private FShotSequenceCustomization::OnGlobalTimeChanged of the given customization. */
    static void
    OnGlobalTimeChanged( FShotSequenceCustomization& Customization )
    {
        Customization.OnGlobalTimeChanged();
    }

    /** Call the private FShotSequenceCustomization::OnPreTransformChanged of the given customization. */
    static void
    OnPreTransformChanged( FShotSequenceCustomization& Customization, UObject& Object )
    {
        Customization.OnPreTransformChanged( Object );
    }

    /** Call the private FShotSequenceCustomization::OnTransformChanged of the given customization. */
    static void
    OnTransformChanged( FShotSequenceCustomization& Customization, UObject& Object )
    {
        Customization.OnTransformChanged( Object );
    }

    /** Call the private FShotSequenceCustomization::OnPrePropertyChanged of the given customization. */
    static void
    OnPrePropertyChanged( FShotSequenceCustomization& Customization, UObject* Object, const FEditPropertyChain& PropertyChain )
    {
        Customization.OnPrePropertyChanged( Object, PropertyChain );
    }

    /** Call the private FShotSequenceCustomization::OnPostPropertyChanged of the given customization. */
    static void
    OnPostPropertyChanged( FShotSequenceCustomization& Customization, UObject* Object, FPropertyChangedEvent& PropertyChangedEvent )
    {
        Customization.OnPostPropertyChanged( Object, PropertyChangedEvent );
    }

    /** Call the private FShotSequenceCustomization::OnSequencerAssetsDrop of the given customization. */
    static ESequencerDropResult
    OnSequencerAssetsDrop( FShotSequenceCustomization& Customization, const TArray<UObject*>& Assets, const FAssetDragDropOp& DragDropOp )
    {
        return Customization.OnSequencerAssetsDrop( Assets, DragDropOp );
    }

    /** Call the private FShotSequenceCustomization::OnSequencerClassesDrop of the given customization. */
    static ESequencerDropResult
    OnSequencerClassesDrop( FShotSequenceCustomization& Customization, const TArray<TWeakObjectPtr<UClass>>& Classes, const FClassDragDropOp& DragDropOp )
    {
        return Customization.OnSequencerClassesDrop( Classes, DragDropOp );
    }

    /** Call the private FShotSequenceCustomization::OnSequencerActorsDrop of the given customization. */
    static ESequencerDropResult
    OnSequencerActorsDrop( FShotSequenceCustomization& Customization, const TArray<TWeakObjectPtr<AActor>>& Actors, const FActorDragDropOp& DragDropOp )
    {
        return Customization.OnSequencerActorsDrop( Actors, DragDropOp );
    }

    /** The private FShotSequenceCustomization::mWeakSequencer of the given customization. */
    static TWeakPtr<ISequencer>&
    GetWeakSequencer( FShotSequenceCustomization& Customization )
    {
        return Customization.mWeakSequencer;
    }

    /** The private FShotSequenceCustomization::mObjectToExistingTransform of the given customization. */
    static const TMap<TWeakObjectPtr<UObject>, FTransformData>&
    GetObjectToExistingTransform( const FShotSequenceCustomization& Customization )
    {
        return Customization.mObjectToExistingTransform;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
