// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "Containers/StaticArray.h"

#include "OdysseyPainterEditorGuide.h"
#include "OdysseyPainterEditorEllipseGuide.generated.h"

/** Geometry of an ellipse guide at one instant, in texture pixels. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorEllipseGuideState
{
    GENERATED_BODY()

    /** Linear interpolation from InA (Alpha = 0) to InB (Alpha = 1). */
    static FOdysseyPainterEditorEllipseGuideState Interpolate(const FOdysseyPainterEditorEllipseGuideState& InA, const FOdysseyPainterEditorEllipseGuideState& InB, double InAlpha);

    /** Unit directions of the ellipse's X and Y radii, rotated by Angle. */
    void GetAxes(FVector2D& OutAxisX, FVector2D& OutAxisY) const;

    // Delta with LinearDeltaSensitivity makes the Details spin boxes drag linearly, by Delta per pixel.
    // Without them, an unbounded spin box drags faster the larger the value.

    /** Ellipse center in texture pixels, from the top left corner of the texture. Placed by InitializeForTexture. */
    UPROPERTY(EditAnywhere, Category="Ellipse", meta=(Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D Center = FVector2D::ZeroVector;

    /** Radii along the ellipse's own X and Y axes, in texture pixels. Placed by InitializeForTexture. */
    UPROPERTY(EditAnywhere, Category="Ellipse", meta=(ClampMin="0.0", UIMin="0.0", Delta="1.0", LinearDeltaSensitivity="1"))
    FVector2D Radius = FVector2D::ZeroVector;

    /** Ellipse rotation in degrees. */
    UPROPERTY(EditAnywhere, Category="Ellipse", meta=(Delta="0.5", LinearDeltaSensitivity="1"))
    float Angle = 0.0f;
};

/** Ellipse geometry at a given animation frame. */
USTRUCT()
struct ODYSSEYGUIDES_API FOdysseyPainterEditorEllipseGuideKey
{
    GENERATED_BODY()

    /** Animation frame of the key. */
    UPROPERTY(EditAnywhere, Category="Key")
    int32 Frame = 0;

    /** How the state reaches the next key. */
    UPROPERTY(EditAnywhere, Category="Key")
    EOdysseyPainterEditorGuideKeyInterpolation Interpolation = EOdysseyPainterEditorGuideKeyInterpolation::Linear;

    /** Ellipse geometry at this frame. */
    UPROPERTY(EditAnywhere, Category="Key", meta=(ShowOnlyInnerProperties))
    FOdysseyPainterEditorEllipseGuideState State;
};

/** A visual guide represented by a rotated ellipse on the texture. */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGUIDES_API UOdysseyPainterEditorEllipseGuide : public UOdysseyPainterEditorGuide
{
    GENERATED_BODY()

public:
    /** Creates an ellipse guide with its default name. */
    UOdysseyPainterEditorEllipseGuide();
    /** Returns the ellipse guide type. */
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
    /** Appends the ellipse as a closed path, sampled within PathTolerance. */
    virtual void GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Adds the ellipse concentric to the guide, with the same rotation and aspect ratio, that passes through InStart. Adds nothing for a flat ellipse or a start on its center. */
    virtual void GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const override;
    /** Supports every snapping mode: Off, Absolute and Relative. */
    virtual bool SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const override;
    /** Places a circle at the texture center, whose diameter is half the smaller texture dimension. */
    virtual void InitializeForTexture(const FVector2D& InTextureSize) override;

    /** Returns the ellipse geometry at InFrame. */
    FOdysseyPainterEditorEllipseGuideState Evaluate(int32 InFrame) const;
    /** Returns the geometry to edit at InFrame: the default state without keys, otherwise the key at InFrame, created if missing. */
    FOdysseyPainterEditorEllipseGuideState& FindOrAddStateAt(int32 InFrame);
    /** Returns the corners of the rotated box enclosing the ellipse at InFrame, in texture pixels, in order around it. */
    TStaticArray<FVector2D, 4> GetBoxCorners(int32 InFrame) const;

private:
    /** Adds a closed path sampling the ellipse of InCenter and InRadius along InAxisX and InAxisY, all in texture pixels. */
    static void AddEllipsePath(const FVector2D& InCenter, const FVector2D& InAxisX, const FVector2D& InAxisY, const FVector2D& InRadius, TArray<FOdysseyPainterEditorGuidePath>& OutPaths);

    /** Largest gap in pixels between the sampled path and the true ellipse. */
    static constexpr double PathTolerance = 0.1;
    /** Fewest segments of the sampled path, used for tiny ellipses. */
    static constexpr int32 MinPathSegmentCount = 16;
    /** Most segments of the sampled path, whatever the ellipse size. */
    static constexpr int32 MaxPathSegmentCount = 4096;

public:
    /** Ellipse geometry used when the guide has no keys. The Guides panel customization replaces it if it has keys. */
    UPROPERTY(EditAnywhere, Category="Ellipse")
    FOdysseyPainterEditorEllipseGuideState State;

    /** Animated ellipse geometry, sorted by frame, one key per frame. When not empty, it overrides State. Edited from the timeline. */
    UPROPERTY()
    TArray<FOdysseyPainterEditorEllipseGuideKey> Keys;
};
