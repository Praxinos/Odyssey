// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorGuideSegment.h"
#include "OdysseyPainterEditorPerspectiveGuide.generated.h"

/**
 * Geometry of a perspective guide at one instant.
 * All vanishing points are always stored, so keys with different counts still interpolate: hidden points keep their position.
 */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorPerspectiveGuideState
{
    GENERATED_BODY()

    /** Interpolates the vanishing points linearly from InA (Alpha = 0) to InB (Alpha = 1). NumVanishingPoints stays InA's. */
    static FOdysseyPainterEditorPerspectiveGuideState Interpolate(const FOdysseyPainterEditorPerspectiveGuideState& InA, const FOdysseyPainterEditorPerspectiveGuideState& InB, double InAlpha);

    /** Number of vanishing points used, clamped to the supported range. */
    int32 GetVanishingPointCount() const;
    /** Returns the vanishing point at InIndex, from 0 to MaxVanishingPointCount - 1, in texture pixels. */
    const FVector2D& GetVanishingPoint(int32 InIndex) const;
    /** Returns the vanishing point at InIndex, from 0 to MaxVanishingPointCount - 1, for editing. */
    FVector2D& GetVanishingPoint(int32 InIndex);

    /** Number of stored vanishing points, and the most a guide can use. */
    static constexpr int32 MaxVanishingPointCount = 3;

    // Delta with LinearDeltaSensitivity makes the Details spin boxes drag linearly, by Delta per pixel.
    // Without them, an unbounded spin box drags faster the larger the value.
    // Vanishing points are not clamped to the texture: in perspective they often lie outside the frame.

    /** Number of vanishing points used, from 1 to 3. It holds until the next key instead of interpolating. */
    UPROPERTY(EditAnywhere, Category="Perspective", meta=(ClampMin="1", ClampMax="3", UIMin="1", UIMax="3"))
    int32 NumVanishingPoints = 2;

    /** First vanishing point in texture pixels, from the top left corner of the texture. Placed by InitializeForTexture. */
    UPROPERTY(EditAnywhere, Category="Perspective", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D VanishingPoint1 = FVector2D::ZeroVector;

    /** Second vanishing point in texture pixels, used from two vanishing points. With the first one, it defines the horizon. */
    UPROPERTY(EditAnywhere, Category="Perspective", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D VanishingPoint2 = FVector2D::ZeroVector;

    /** Third vanishing point in texture pixels, used with three vanishing points. */
    UPROPERTY(EditAnywhere, Category="Perspective", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D VanishingPoint3 = FVector2D::ZeroVector;
};

/** Perspective geometry at a given animation frame. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorPerspectiveGuideKey
{
    GENERATED_BODY()

    /** Animation frame of the key. */
    UPROPERTY(EditAnywhere, Category="Key")
    int32 Frame = 0;

    /** How the state reaches the next key. */
    UPROPERTY(EditAnywhere, Category="Key")
    EOdysseyPainterEditorGuideKeyInterpolation Interpolation = EOdysseyPainterEditorGuideKeyInterpolation::Linear;

    /** Perspective geometry at this frame. */
    UPROPERTY(EditAnywhere, Category="Key", meta=(ShowOnlyInnerProperties))
    FOdysseyPainterEditorPerspectiveGuideState State;
};

/**
 * A linear perspective guide with one to three vanishing points, each casting evenly spaced rays.
 * Optionally, it also shows horizontal lines with fewer than two vanishing points, and vertical lines with fewer than three.
 */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGUIDES_API UOdysseyPainterEditorPerspectiveGuide : public UOdysseyPainterEditorGuide
{
    GENERATED_BODY()

public:
    /** Creates a perspective guide with its default name. */
    UOdysseyPainterEditorPerspectiveGuide();
    /** Returns the perspective guide type. */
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
    /** Appends every displayed line as an open path: the rays, and the horizon and parallel lines when they are displayed. */
    virtual void GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Appends the line from InStart to each vanishing point, then the horizontal and vertical through InStart when those lines are displayed. */
    virtual void GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Supports every snapping mode: Off, Absolute and Relative. */
    virtual bool SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const override;
    /** Places the first two vanishing points on the horizontal middle line, a quarter of the width from each side, and the third above the center. */
    virtual void InitializeForTexture(const FVector2D& InTextureSize) override;

    /** Returns the perspective geometry at InFrame. */
    FOdysseyPainterEditorPerspectiveGuideState Evaluate(int32 InFrame) const;
    /** Returns the geometry to edit at InFrame: the default state without keys, otherwise the key at InFrame, created if missing. */
    FOdysseyPainterEditorPerspectiveGuideState& FindOrAddStateAt(int32 InFrame);

    /**
     * Appends the rays, the horizontal and vertical lines, and the horizon line at InFrame, clipped to InBounds, in texture pixels:
     * the texture for snapping, the visible area for drawing. The horizontal and vertical lines keep their place on the texture.
     */
    void GetSegments(int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InBounds, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments) const;

private:
    /** Whether the horizontal lines are displayed with InVanishingPointCount vanishing points. */
    bool ShowsHorizontalLines(int32 InVanishingPointCount) const;
    /** Whether the vertical lines are displayed with InVanishingPointCount vanishing points. */
    bool ShowsVerticalLines(int32 InVanishingPointCount) const;
    /** Finds the horizon line of InState, in texture pixels. Returns false if the first two vanishing points coincide. */
    static bool FindHorizon(const FOdysseyPainterEditorPerspectiveGuideState& InState, FVector2D& OutPoint, FVector2D& OutDirection);
    /** Appends an open path through InPoint along InDirection, long enough to cross the texture from any point on it. */
    static void AddLinePath(const FVector2D& InPoint, const FVector2D& InDirection, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths);

public:
    /** Number of rays cast by each vanishing point, evenly spaced around it. Also the number of bands the parallel lines split the texture into. Not animated. */
    UPROPERTY(EditAnywhere, Category="Perspective", meta=(ClampMin="1", ClampMax="360", UIMin="1", UIMax="72"))
    int32 NumRays = 12;

    /** Whether the horizon line is drawn. It goes through the first two vanishing points, or horizontally through the only one. Not animated. */
    UPROPERTY(EditAnywhere, Category="Perspective")
    bool bDisplayHorizonLine = true;

    /** Whether to draw the horizontal lines with fewer than two vanishing points, and the vertical lines with fewer than three. Not animated. */
    UPROPERTY(EditAnywhere, Category="Perspective")
    bool bDisplayParallelLines = false;

    /** Perspective geometry used when the guide has no keys. The Guides panel customization replaces it if it has keys. */
    UPROPERTY(EditAnywhere, Category="Perspective")
    FOdysseyPainterEditorPerspectiveGuideState State;

    /** Animated perspective geometry, sorted by frame, one key per frame. When not empty, it overrides State. Edited from the timeline. */
    UPROPERTY()
    TArray<FOdysseyPainterEditorPerspectiveGuideKey> Keys;
};
