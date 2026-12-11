// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "ArianeDrawingMovieSceneSection.h"
#include "ArianeDrawingMovieSceneTrack.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Channels/MovieSceneChannelData.h"
#include "ArianeDrawing.h"
#include "ArianeGroup.h"
#include "ArianeLayerVector.h"
#include "MovieScene.h"
#include "MovieSceneTrack.h"
#if WITH_EDITOR
#include "ISequencer.h"
#include "UObject/GCObject.h"

// Keeps the drawings copied with the Sequencer keys alive: the Sequencer clipboard is not seen by the garbage collector.
// Never emptied: the Sequencer keeps a history of 10 clipboards ("Paste from History") and does not say when one is dropped
class FArianeDrawingKeyClipboard : public FGCObject
{
public:
    static FArianeDrawingKeyClipboard& Get()
    {
        // Built on first use, once the garbage collector exists
        static FArianeDrawingKeyClipboard Instance;

        return Instance;
    }

    void Add( UArianeDrawing* Drawing )
    {
        Drawings.Add( Drawing );
    }

    virtual void AddReferencedObjects( FReferenceCollector& Collector ) override
    {
        Collector.AddReferencedObjects( Drawings );
    }

    virtual FString GetReferencerName() const override
    {
        return TEXT( "FArianeDrawingKeyClipboard" );
    }

private:
    TArray<TObjectPtr<UArianeDrawing>> Drawings;
};

namespace Sequencer
{
    template<>
    FKeyHandle AddOrUpdateKey(
        FArianeDrawingMovieSceneChannel* InChannel,
        UMovieSceneSection* InSectionToKey,
        FFrameNumber InTime,
        ISequencer& InSequencer,
        const FGuid& InObjectBindingID,
        FTrackInstancePropertyBindings* InPropertyBindings)
    {
        UArianeDrawingMovieSceneTrack* Track = Cast<UArianeDrawingMovieSceneTrack>(InSectionToKey->GetOuter());
        UArianeLayerVector* VectorLayer = Track->GetVectorLayer( InSequencer );
        FKeyHandle KeyHandle = FKeyHandle::Invalid();

        // Null on an unresolved binding (layer or actor deleted, sequence opened in another level...): no drawing to record
        if( VectorLayer )
        {
            // 1. Direct access to the channel's key arrays
            TMovieSceneChannelData<FArianeDrawingKeyData> ChannelData = InChannel->GetData();

            // 2. Search: does a key already exist at this exact frame?
            int32 ExistingIndex = Algo::BinarySearch(ChannelData.GetTimes(), InTime);

            // If the key already exists, we update it completely
            if ( ExistingIndex != INDEX_NONE )
            {
                FArianeDrawingKeyData* CurrentKeyData = nullptr;

                CurrentKeyData = &ChannelData.GetValues()[ExistingIndex];

                // note: VectorLayer->GetDrawing() holds the current key's image
                CurrentKeyData->Drawing = DuplicateObject(VectorLayer->GetDrawing(), InSectionToKey);
                CurrentKeyData->RecordGeometry( CurrentKeyData->Drawing );

                CurrentKeyData->Drawing->GetRootGroup()->UpdateTransform();
                // Note: will also update GUI via delegates if any is registered
                VectorLayer->Update( false );

                KeyHandle = ChannelData.GetHandle(ExistingIndex);
            }
            else // or else create a new key
            {
                int32 NewKeyIndex = ChannelData.AddKey( InTime, FArianeDrawingKeyData() );
                // we work on the pointer in order not to copy member variable, especially arrays of instanced struct
                FArianeDrawingKeyData* CurrentKeyData = &ChannelData.GetValues()[NewKeyIndex];

                // By duplicating the image, we also retrieve the same IDs for objects, vertices, segments etc...
                // this will allow any interpolated object to find its counter part in the other key by searching by Guid
                CurrentKeyData->Drawing = DuplicateObject( VectorLayer->GetDrawing(), InSectionToKey);

                CurrentKeyData->RecordGeometry( CurrentKeyData->Drawing );

                CurrentKeyData->Drawing->GetRootGroup()->UpdateTransform();
                // Note: will also update GUI via delegates if any is registered
                VectorLayer->Update( false );

                KeyHandle = ChannelData.GetHandle(NewKeyIndex);
            }
        }

        return KeyHandle;
    }

    // Same as the generic Sequencer::CopyKeys (SequencerChannelTraits.h), except that the clipboard gets a copy
    // of the drawing as it is at copy time
    template<>
    void CopyKeys(
        FArianeDrawingMovieSceneChannel* InChannel,
        const UMovieSceneSection* InSection,
        FName KeyAreaName,
        FMovieSceneClipboardBuilder& ClipboardBuilder,
        TArrayView<const FKeyHandle> InHandles)
    {
        UMovieSceneTrack* Track = InSection->GetTypedOuter<UMovieSceneTrack>();
        TMovieSceneChannelData<FArianeDrawingKeyData> ChannelData = InChannel->GetData();
        TArrayView<const FFrameNumber> Times = ChannelData.GetTimes();
        TArrayView<FArianeDrawingKeyData> Values = ChannelData.GetValues();
        FMovieSceneClipboardKeyTrack* KeyTrack = nullptr;

        for( FKeyHandle Handle : InHandles )
        {
            int32 KeyIndex = ChannelData.GetIndex( Handle );

            if( KeyIndex != INDEX_NONE )
            {
                FArianeDrawingKeyData KeyValue = Values[KeyIndex];

                KeyValue.Drawing = DuplicateObject( KeyValue.Drawing, GetTransientPackage() );
                FArianeDrawingKeyClipboard::Get().Add( KeyValue.Drawing );

                if( KeyTrack == nullptr )
                {
                    KeyTrack = &ClipboardBuilder.FindOrAddKeyTrack<FArianeDrawingKeyData>( KeyAreaName, *Track );
                }

                KeyTrack->AddKey( Times[KeyIndex], KeyValue );
            }
        }
    }

    // Same as the generic Sequencer::PasteKeys (SequencerChannelTraits.h), except that each pasted key gets
    // its own copy of the clipboard's drawing
    template<>
    void PasteKeys(
        FArianeDrawingMovieSceneChannel* InChannel,
        UMovieSceneSection* Section,
        const FMovieSceneClipboardKeyTrack& KeyTrack,
        const FMovieSceneClipboardEnvironment& SrcEnvironment,
        const FSequencerPasteEnvironment& DstEnvironment,
        TArray<FKeyHandle>& OutPastedKeys)
    {
        FFrameTime PasteAt = DstEnvironment.CardinalTime;
        TMovieSceneChannelData<FArianeDrawingKeyData> ChannelData = InChannel->GetData();
        TRange<FFrameNumber> NewRange = Section->GetRange();

        KeyTrack.IterateKeys( [ Section, PasteAt, &NewRange, &ChannelData, &OutPastedKeys, &SrcEnvironment, &DstEnvironment ]( const FMovieSceneClipboardKey& Key )
        {
            FFrameTime SrcTime = Key.GetTime() * SrcEnvironment.TimeTransform.Inverse();
            FFrameTime DstTime = FFrameRate::TransformTime( SrcTime, SrcEnvironment.TickResolution, DstEnvironment.TickResolution ) * DstEnvironment.TimeTransform;
            FFrameNumber Time = ( PasteAt + DstTime ).FloorToFrame();
            FArianeDrawingKeyData NewKey = Key.GetValue<FArianeDrawingKeyData>();

            NewRange = TRange<FFrameNumber>::Hull( NewRange, TRange<FFrameNumber>( Time ) );

            // Outer = section, as in AddOrUpdateKey. The duplicate keeps the object Guids, which the interpolation uses
            NewKey.Drawing = DuplicateObject( NewKey.Drawing, Section );

            FKeyHandle KeyHandle = ChannelData.UpdateOrAddKey( Time, NewKey );

            OutPastedKeys.Add( KeyHandle );

            return true;
        } );

        Section->SetRange( NewRange );
    }
}
#endif // WITH_EDITOR

UArianeDrawingMovieSceneSection::UArianeDrawingMovieSceneSection()
{
#if WITH_EDITOR
    // 1. Prepare the metadata used to display the key diamond in the Sequencer
    FMovieSceneChannelMetaData ChannelMetaData;
    ChannelMetaData.Name = TEXT("ArianeDrawingSpawnTrack");
    ChannelMetaData.DisplayText = NSLOCTEXT("Ariane", "ArianeDrawingSpawnTrack_Text", "Drawing Key");
#endif

    // Forces the section to restore the original state at the end of playback
    // or when the Sequencer is closed.
SetCompletionMode(EMovieSceneCompletionMode::RestoreState);

    // 2. Unreal's official mechanism: create the preparation container
    FMovieSceneChannelProxyData ProxyData;

    // 3. THE ACTUAL CALL: register the channel in the builder
#if WITH_EDITOR
    ProxyData.Add(DrawingChannel, ChannelMetaData);
#else
    ProxyData.Add(DrawingChannel);
#endif

    // 4. Override the section's default proxy by injecting our structure
    // (This line compiles and properly initializes the Sequencer's key system)
    ChannelProxy = MakeShared<FMovieSceneChannelProxy>(MoveTemp(ProxyData));
}

void
UArianeDrawingMovieSceneSection::PostLoad()
{
    Super::PostLoad();

    DrawingChannel.PostLoad();
}

#if WITH_EDITOR
void
UArianeDrawingMovieSceneSection::PostEditUndo()
{
    Super::PostEditUndo();

    DrawingChannel.PostEditUndo();
}
#endif
