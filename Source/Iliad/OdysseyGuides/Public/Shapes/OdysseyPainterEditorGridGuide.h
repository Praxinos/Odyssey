// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorGuideSegment.h"
#include "OdysseyPainterEditorGridGuide.generated.h"

/** How a grid guide is drawn in the viewport. */
UENUM()
enum class EOdysseyPainterEditorGridGuideDisplay : uint8
{
    /** Full lines along both grid axes. */
    Grid,
    /** A small cross at each intersection of the grid lines. */
    Marks
};

/** Geometry of a grid guide at one instant. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorGridGuideState
{
    GENERATED_BODY()

    /** Linear interpolation from InA (Alpha = 0) to InB (Alpha = 1). */
    static FOdysseyPainterEditorGridGuideState Interpolate(const FOdysseyPainterEditorGridGuideState& InA, const FOdysseyPainterEditorGridGuideState& InB, double InAlpha);

    /** Unit directions of the grid's X and Y axes, rotated by Angle. */
    void GetAxes(FVector2D& OutAxisX, FVector2D& OutAxisY) const;

    // Delta with LinearDeltaSensitivity makes the Details spin boxes drag linearly, by Delta per pixel.
    // Without them, an unbounded spin box drags faster the larger the value.

    /** A grid intersection in texture pixels, from the top left corner of the texture. The grid rotates around it. Placed by InitializeForTexture. */
    UPROPERTY(EditAnywhere, Category="Grid", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D Origin = FVector2D::ZeroVector;

    /** Distance in texture pixels between two lines along the grid's X axis. */
    UPROPERTY(EditAnywhere, Category="Grid", meta=(ClampMin="1.0", UIMin="1.0", Delta="1.0", LinearDeltaSensitivity="1"))
    float Width = 50.0f;

    /** Distance in texture pixels between two lines along the grid's Y axis. */
    UPROPERTY(EditAnywhere, Category="Grid", meta=(ClampMin="1.0", UIMin="1.0", Delta="1.0", LinearDeltaSensitivity="1"))
    float Height = 50.0f;

    /** Grid rotation in degrees. */
    UPROPERTY(EditAnywhere, Category="Grid", meta=(Delta="0.5", LinearDeltaSensitivity="1"))
    float Angle = 0.0f;
};

/** Grid geometry at a given animation frame. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorGridGuideKey
{
    GENERATED_BODY()

    /** Animation frame of the key. */
    UPROPERTY(EditAnywhere, Category="Key")
    int32 Frame = 0;

    /** How the state reaches the next key. */
    UPROPERTY(EditAnywhere, Category="Key")
    EOdysseyPainterEditorGuideKeyInterpolation Interpolation = EOdysseyPainterEditorGuideKeyInterpolation::Linear;

    /** Grid geometry at this frame. */
    UPROPERTY(EditAnywhere, Category="Key", meta=(ShowOnlyInnerProperties))
    FOdysseyPainterEditorGridGuideState State;
};

/** A visual guide made of two families of evenly spaced parallel lines, perpendicular to each other, covering the texture. */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGUIDES_API UOdysseyPainterEditorGridGuide : public UOdysseyPainterEditorGuide
{
    GENERATED_BODY()

public:
    /** Creates a grid guide with its default name. */
    UOdysseyPainterEditorGridGuide();
    /** Returns the grid guide type. */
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
    /** Appends every grid line crossing the texture, whatever the display mode. */
    virtual void GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Appends the parallels through InStart to both grid axes. */
    virtual void GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Supports every snapping mode: Off, Absolute and Relative. */
    virtual bool SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const override;
    /** Places the origin at the texture center. */
    virtual void InitializeForTexture(const FVector2D& InTextureSize) override;

    /** Returns the grid geometry at InFrame. */
    FOdysseyPainterEditorGridGuideState Evaluate(int32 InFrame) const;
    /** Returns the geometry to edit at InFrame: the default state without keys, otherwise the key at InFrame, created if missing. */
    FOdysseyPainterEditorGridGuideState& FindOrAddStateAt(int32 InFrame);

    /** Appends the grid lines at InFrame clipped to InBounds, in texture pixels: the texture for snapping, the visible area for drawing. */
    void GetSegments(int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InBounds, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments) const;
    /** Appends the grid intersections at InFrame that lie in InBounds, in texture pixels. */
    void GetIntersections(int32 InFrame, const FVector2D& InTextureSize, const FBox2D& InBounds, TArray<FVector2D>& OutIntersections) const;

private:
    /**
     * Finds the inclusive range of line indices k such that the line at offset k * InSpacing along InAxis from InOrigin crosses InBounds.
     * Returns false if no line crosses them, or if there would be more than MaxLineCountPerAxis lines.
     */
    static bool FindLineIndexRange(const FVector2D& InOrigin, const FVector2D& InAxis, double InSpacing, const FBox2D& InBounds, int32& OutFirst, int32& OutLast);
    /** Appends the part of the infinite line through InPoint along InDirection that lies in InBounds. */
    static void AddClippedLine(const FVector2D& InPoint, const FVector2D& InDirection, const FBox2D& InBounds, TArray<FOdysseyPainterEditorGuideSegment>& OutSegments);

public:
    /** Whether the grid is drawn as lines or as intersection marks. Not animated. */
    UPROPERTY(EditAnywhere, Category="Grid")
    EOdysseyPainterEditorGridGuideDisplay Display = EOdysseyPainterEditorGridGuideDisplay::Grid;

    /** Grid geometry used when the guide has no keys. The Guides panel customization replaces it if it has keys. */
    UPROPERTY(EditAnywhere, Category="Grid")
    FOdysseyPainterEditorGridGuideState State;

    /** Animated grid geometry, sorted by frame, one key per frame. When not empty, it overrides State. Edited from the timeline. */
    UPROPERTY()
    TArray<FOdysseyPainterEditorGridGuideKey> Keys;

private:
    /** Upper bounds on the lines of one axis and on the intersections, so that a tiny spacing on a large texture cannot stall the editor. */
    static constexpr int32 MaxLineCountPerAxis = 2048;
    /** Above this many intersections, GetIntersections appends none. */
    static constexpr int32 MaxIntersectionCount = 65536;
};
