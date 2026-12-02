// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorLineGuide.generated.h"

/** Geometry of a line guide at one instant, in normalized texture coordinates. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorLineGuideState
{
    GENERATED_BODY()

    /** Line start in normalized texture coordinates, from (0, 0) to (1, 1). */
    UPROPERTY(EditAnywhere, Category="Line")
    FVector2D Start = FVector2D(0.25f, 0.5f);

    /** Line end in normalized texture coordinates, from (0, 0) to (1, 1). */
    UPROPERTY(EditAnywhere, Category="Line")
    FVector2D End = FVector2D(0.75f, 0.5f);

    /** Linear interpolation from InA (Alpha = 0) to InB (Alpha = 1). */
    static FOdysseyPainterEditorLineGuideState Interpolate(const FOdysseyPainterEditorLineGuideState& InA, const FOdysseyPainterEditorLineGuideState& InB, double InAlpha);
};

/** Line geometry at a given animation frame. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorLineGuideKey
{
    GENERATED_BODY()

    /** Animation frame of the key. */
    UPROPERTY(EditAnywhere, Category="Key")
    int32 Frame = 0;

    /** How the state reaches the next key. */
    UPROPERTY(EditAnywhere, Category="Key")
    EOdysseyPainterEditorGuideKeyInterpolation Interpolation = EOdysseyPainterEditorGuideKeyInterpolation::Linear;

    /** Line geometry at this frame. */
    UPROPERTY(EditAnywhere, Category="Key", meta=(ShowOnlyInnerProperties))
    FOdysseyPainterEditorLineGuideState State;
};

/** A visual guide represented by a line between two normalized texture positions. */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGUIDES_API UOdysseyPainterEditorLineGuide : public UOdysseyPainterEditorGuide
{
    GENERATED_BODY()

public:
    /** Creates a line guide with its default name. */
    UOdysseyPainterEditorLineGuide();
    /** Returns the line guide type. */
    virtual EOdysseyPainterEditorGuideType GetGuideType() const override;

    //UOdysseyPainterEditorGuide key overrides
    virtual void GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const override;
    virtual void AddKey(int32 InFrame) override;
    virtual void RemoveKey(int32 InFrame) override;
    virtual bool MoveKey(int32 InFromFrame, int32 InToFrame) override;
    virtual void SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation) override;

    /** Returns the line geometry at InFrame. */
    FOdysseyPainterEditorLineGuideState Evaluate(int32 InFrame) const;
    /** Returns the geometry to edit at InFrame: the default state without keys, otherwise the key at InFrame, created if missing. */
    FOdysseyPainterEditorLineGuideState& FindOrAddStateAt(int32 InFrame);

    /** Line geometry used when the guide has no keys. */
    UPROPERTY(EditAnywhere, Category="Line", meta=(ShowOnlyInnerProperties))
    FOdysseyPainterEditorLineGuideState State;

    /** Animated line geometry, sorted by frame, one key per frame. When not empty, it overrides State. Edited from the timeline. */
    UPROPERTY()
    TArray<FOdysseyPainterEditorLineGuideKey> Keys;
};
