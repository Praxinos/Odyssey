// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorLineGuide.generated.h"

/** How much of the line through its two points a line guide shows and snaps to. */
UENUM()
enum class EOdysseyPainterEditorLineGuideDisplayMode : uint8
{
    /** Only the segment between the two points. */
    Segment,
    /** The whole line through the two points, beyond them and beyond the texture. */
    InfiniteLine UMETA(DisplayName="Infinite Line")
};

/** Geometry of a line guide at one instant, in texture pixels. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorLineGuideState
{
    GENERATED_BODY()

    /** Linear interpolation from InA (Alpha = 0) to InB (Alpha = 1). */
    static FOdysseyPainterEditorLineGuideState Interpolate(const FOdysseyPainterEditorLineGuideState& InA, const FOdysseyPainterEditorLineGuideState& InB, double InAlpha);

    // Delta with LinearDeltaSensitivity makes the Details spin boxes drag linearly, by Delta per pixel.
    // Without them, an unbounded spin box drags faster the larger the value.

    /** Line start in texture pixels, from the top left corner of the texture. Placed by InitializeForTexture. */
    UPROPERTY(EditAnywhere, Category="Line", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D Start = FVector2D::ZeroVector;

    /** Line end in texture pixels, from the top left corner of the texture. Placed by InitializeForTexture. */
    UPROPERTY(EditAnywhere, Category="Line", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D End = FVector2D::ZeroVector;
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

/** A visual guide represented by a line through two texture positions. */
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

    //UOdysseyPainterEditorGuide state overrides
    virtual const UScriptStruct* GetStateStruct() const override;
    virtual void CopyStateAt(int32 InFrame, FStructOnScope& OutState) const override;
    virtual void SetStateAt(int32 InFrame, const FStructOnScope& InState) override;
    /** Appends the line from Start to End as an open path. In InfiniteLine mode, the path runs across the whole texture. */
    virtual void GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Appends the parallel to the line through InStart. */
    virtual void GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Supports every snapping mode: Off, Absolute and Relative. */
    virtual bool SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const override;
    /** Places a horizontal line across the middle half of the texture. */
    virtual void InitializeForTexture(const FVector2D& InTextureSize) override;

    /** Returns the line geometry at InFrame. */
    FOdysseyPainterEditorLineGuideState Evaluate(int32 InFrame) const;
    /** Returns the geometry to edit at InFrame: the default state without keys, otherwise the key at InFrame, created if missing. */
    FOdysseyPainterEditorLineGuideState& FindOrAddStateAt(int32 InFrame);
    /** Moves both points at InFrame by the same offset so that their middle lies at InCenter, in texture pixels. */
    void MoveCenterTo(int32 InFrame, const FVector2D& InCenter);

    /** Whether the guide shows the segment between its points or the whole line through them. Not animated. */
    UPROPERTY(EditAnywhere, Category="Line")
    EOdysseyPainterEditorLineGuideDisplayMode DisplayMode = EOdysseyPainterEditorLineGuideDisplayMode::Segment;

    /** Line geometry used when the guide has no keys. The Guides panel customization replaces it if it has keys. */
    UPROPERTY(EditAnywhere, Category="Line")
    FOdysseyPainterEditorLineGuideState State;

    /** Animated line geometry, sorted by frame, one key per frame. When not empty, it overrides State. Edited from the timeline. */
    UPROPERTY()
    TArray<FOdysseyPainterEditorLineGuideKey> Keys;
};
