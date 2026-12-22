// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "ISequencer.h"
#include "SequencerCustomizationManager.h"
#include "TransformData.h"
#include "UObject/WeakObjectPtr.h"

#include "Board/BoardSequenceCustomization.h"

class AActor;
class FActorDragDropOp;
class FAssetDragDropOp;
class FClassDragDropOp;
class FEditPropertyChain;
struct FPropertyChangedEvent;

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Access of the automation tests to the non-public members of FBoardSequenceCustomization.
 *
 * Each function only forwards to the member of the same name: see that member for the behavior.
 * A customization which was not registered by a Sequencer has no Sequencer: give it one through GetWeakSequencer.
 */
class FBoardSequenceCustomization::FTest
{
public:
    /** Call the private FBoardSequenceCustomization::CreateInfoText of the given customization. */
    static FText
    CreateInfoText( const FBoardSequenceCustomization& Customization )
    {
        return Customization.CreateInfoText();
    }

    /** Call the private FBoardSequenceCustomization::OnObjectSelectedMulti of the given customization. */
    static void
    OnObjectSelectedMulti( FBoardSequenceCustomization& Customization, const TArray<UObject*>& Objects, bool bForceRefresh )
    {
        Customization.OnObjectSelectedMulti( Objects, bForceRefresh );
    }

    /** Call the private FBoardSequenceCustomization::OnGlobalTimeChanged of the given customization. */
    static void
    OnGlobalTimeChanged( FBoardSequenceCustomization& Customization )
    {
        Customization.OnGlobalTimeChanged();
    }

    /** Call the private FBoardSequenceCustomization::OnPreTransformChanged of the given customization. */
    static void
    OnPreTransformChanged( FBoardSequenceCustomization& Customization, UObject& Object )
    {
        Customization.OnPreTransformChanged( Object );
    }

    /** Call the private FBoardSequenceCustomization::OnTransformChanged of the given customization. */
    static void
    OnTransformChanged( FBoardSequenceCustomization& Customization, UObject& Object )
    {
        Customization.OnTransformChanged( Object );
    }

    /** Call the private FBoardSequenceCustomization::OnPrePropertyChanged of the given customization. */
    static void
    OnPrePropertyChanged( FBoardSequenceCustomization& Customization, UObject* Object, const FEditPropertyChain& PropertyChain )
    {
        Customization.OnPrePropertyChanged( Object, PropertyChain );
    }

    /** Call the private FBoardSequenceCustomization::OnPostPropertyChanged of the given customization. */
    static void
    OnPostPropertyChanged( FBoardSequenceCustomization& Customization, UObject* Object, FPropertyChangedEvent& PropertyChangedEvent )
    {
        Customization.OnPostPropertyChanged( Object, PropertyChangedEvent );
    }

    /** Call the private FBoardSequenceCustomization::OnSequencerAssetsDrop of the given customization. */
    static ESequencerDropResult
    OnSequencerAssetsDrop( FBoardSequenceCustomization& Customization, const TArray<UObject*>& Assets, const FAssetDragDropOp& DragDropOp )
    {
        return Customization.OnSequencerAssetsDrop( Assets, DragDropOp );
    }

    /** Call the private FBoardSequenceCustomization::OnSequencerClassesDrop of the given customization. */
    static ESequencerDropResult
    OnSequencerClassesDrop( FBoardSequenceCustomization& Customization, const TArray<TWeakObjectPtr<UClass>>& Classes, const FClassDragDropOp& DragDropOp )
    {
        return Customization.OnSequencerClassesDrop( Classes, DragDropOp );
    }

    /** Call the private FBoardSequenceCustomization::OnSequencerActorsDrop of the given customization. */
    static ESequencerDropResult
    OnSequencerActorsDrop( FBoardSequenceCustomization& Customization, const TArray<TWeakObjectPtr<AActor>>& Actors, const FActorDragDropOp& DragDropOp )
    {
        return Customization.OnSequencerActorsDrop( Actors, DragDropOp );
    }

    /** The private FBoardSequenceCustomization::mWeakSequencer of the given customization. */
    static TWeakPtr<ISequencer>&
    GetWeakSequencer( FBoardSequenceCustomization& Customization )
    {
        return Customization.mWeakSequencer;
    }

    /** The private FBoardSequenceCustomization::mObjectToExistingTransform of the given customization. */
    static const TMap<TWeakObjectPtr<UObject>, FTransformData>&
    GetObjectToExistingTransform( const FBoardSequenceCustomization& Customization )
    {
        return Customization.mObjectToExistingTransform;
    }
};

#endif // WITH_DEV_AUTOMATION_TESTS
