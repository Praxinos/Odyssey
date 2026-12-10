// IDDN.FR.001.060015.014.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019


#pragma once

// Unreal Headers
#include "CoreMinimal.h"
#include "MovieSceneSection.h"
#include "Channels/MovieSceneEventChannel.h"
#if WITH_EDITOR
#include "SequencerChannelTraits.h"
#endif
#include "Channels/MovieSceneChannelData.h"
// Ariane Headers
#include "ArianeDrawingKeyData.h"
#include "ArianeDrawing.h"

#include "ArianeDrawingMovieSceneChannel.generated.h"

USTRUCT()
struct ARIANE_API FArianeDrawingMovieSceneChannel : public FMovieSceneChannel
{
    GENERATED_BODY()

    using CurveValueType = FArianeDrawingKeyData;

    TMovieSceneChannelData<FArianeDrawingKeyData> GetData()
    {
        return TMovieSceneChannelData<FArianeDrawingKeyData>(&Times, &Values, this, &KeyHandles);
    }

    TMovieSceneChannelData<const FArianeDrawingKeyData> GetData() const
    {
        return TMovieSceneChannelData<const FArianeDrawingKeyData>(&Times, &Values);
    }

    // Gets the key <= time
    bool Evaluate(FFrameTime InTime, FArianeDrawingKeyData& OutValue) const;

    // Implements FMovieSceneChannel::GetKeys
    virtual void GetKeys(const TRange<FFrameNumber>& WithinRange, TArray<FFrameNumber>* OutKeyTimes, TArray<FKeyHandle>* OutKeyHandles) override;
    // Implements FMovieSceneChannel::GetKeyTimes
    virtual void GetKeyTimes(TArrayView<const FKeyHandle> InHandles, TArrayView<FFrameNumber> OutKeyTimes) override;
    // Implements FMovieSceneChannel::SetKeyTimes
    virtual void SetKeyTimes(TArrayView<const FKeyHandle> InHandles, TArrayView<const FFrameNumber> InKeyTimes) override;
    // Implements FMovieSceneChannel::DuplicateKeys
    virtual void DuplicateKeys(TArrayView<const FKeyHandle> InHandles, TArrayView<FKeyHandle> OutNewHandles) override;
    // Implements FMovieSceneChannel::DeleteKeys
    virtual void DeleteKeys(TArrayView<const FKeyHandle> InHandles) override;
    // Implements FMovieSceneChannel::DeleteKeysFrom
    virtual void DeleteKeysFrom(FFrameNumber InTime, bool bDeleteKeysBefore) override;
    // Implements FMovieSceneChannel::RemapTimes
    virtual void RemapTimes(const UE::MovieScene::IRetimingInterface& Retimer) override;
    // Implements FMovieSceneChannel::ComputeEffectiveRange
    virtual TRange<FFrameNumber> ComputeEffectiveRange() const override;
    // Implements FMovieSceneChannel::GetNumKeys
    virtual int32 GetNumKeys() const override;
    // Implements FMovieSceneChannel::Reset
    virtual void Reset() override;
    // Implements FMovieSceneChannel::Offset
    virtual void Offset(FFrameNumber DeltaPosition) override;

    void SetDefault(FArianeDrawingKeyData InDefault) { DefaultValue = MoveTemp(InDefault); }
    TOptional<FArianeDrawingKeyData> GetDefault() const { return DefaultValue; }
    void RemoveDefault() { DefaultValue.Reset(); }
    bool HasDefault() const { return DefaultValue.IsSet(); }

    void PostLoad();
    void PostEditUndo();

private:
    UPROPERTY(meta = (KeyTimes))
    TArray<FFrameNumber> Times;

    UPROPERTY(meta = (KeyValues))
    TArray<FArianeDrawingKeyData> Values;

    // UPROPERTY so that it is recorded in the editor transactions (undo restores it with Times and Values),
    // Transient so that it is not saved in the asset
    UPROPERTY(Transient)
    FMovieSceneKeyHandleMap KeyHandles;

private:
    TOptional<FArianeDrawingKeyData> DefaultValue;
};
