// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Algo/BinarySearch.h"
#include "UObject/StructOnScope.h"
#include "OdysseyPainterEditorGuidePath.h"
#include "OdysseyPainterEditorGuide.generated.h"

/** Identifies a guide shape that can be stored in an Odyssey guide tree. */
UENUM()
enum class EOdysseyPainterEditorGuideType : uint8
{
    /** A straight segment with independently editable start and end points. */
    Line,
    /** An ellipse with an editable center, radii, and rotation. */
    Ellipse,
    /** Two families of evenly spaced perpendicular lines, with an editable origin, spacing, and rotation. */
    Grid,
    /** A linear perspective with one to three editable vanishing points casting rays. */
    Perspective,
    /** A reference image with an editable center, scale, and rotation. Strokes never snap to it. */
    Image,
    /** A folder grouping guides and other folders, without shape of its own. */
    Folder,
    /** Default value for UOdysseyPainterEditorGuide. */
    Undefined
};

/** How a guide key's state reaches the next key's state. */
UENUM()
enum class EOdysseyPainterEditorGuideKeyInterpolation : uint8
{
    /** The state stays constant until the next key. */
    Hold,
    /** The state moves linearly towards the next key's state. */
    Linear
};

/** How drawing strokes follow a guide when snapping is enabled in the editor. */
UENUM()
enum class EOdysseyPainterEditorGuideSnapping : uint8
{
    /** Strokes ignore the guide. */
    Off,
    /** Strokes follow the exact shape of the guide. */
    Absolute,
    /** Strokes follow a shape derived from the guide, such as a parallel to a line. */
    Relative
};

/** Timing of one guide key, without its geometry. */
struct FOdysseyPainterEditorGuideKeyTime
{
    /** Frame of the key. */
    int32 Frame = 0;
    /** How the key's state reaches the next key's state. */
    EOdysseyPainterEditorGuideKeyInterpolation Interpolation = EOdysseyPainterEditorGuideKeyInterpolation::Hold;
};

/** Base data for a visual guide displayed over an Odyssey texture or animation. */
UCLASS(Abstract, BlueprintType, EditInlineNew, DefaultToInstanced)
class ODYSSEYGUIDES_API UOdysseyPainterEditorGuide : public UObject
{
    GENERATED_BODY()

public:
    /**
     * Returns the shortest turn in degrees, from -180 to 180, that brings InFrom onto the direction of InTo around InCenter.
     * Returns 0 if either point lies on InCenter, where it has no direction.
     */
    static float ComputeTurnDegrees(const FVector2D& InCenter, const FVector2D& InFrom, const FVector2D& InTo);

    /** Guides are editor-only and never cooked. */
    virtual bool IsEditorOnly() const override { return true; }

    /** Returns the shape type represented by this guide. */
    virtual EOdysseyPainterEditorGuideType GetGuideType() const;

    // Keys are identified by frame: a guide has at most one key per frame. Callers handle Modify() and transactions.

    /** Fills the frame and interpolation of every key, sorted by frame. */
    virtual void GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const;
    /** Adds a key at InFrame holding the geometry currently evaluated there. Does nothing if a key exists at InFrame. */
    virtual void AddKey(int32 InFrame);
    /** Removes the key at InFrame. Removing the last key keeps its geometry as the guide's static geometry. */
    virtual void RemoveKey(int32 InFrame);
    /** Moves the key at InFromFrame to InToFrame. Returns false if there is no key at InFromFrame or InToFrame is taken. */
    virtual bool MoveKey(int32 InFromFrame, int32 InToFrame);
    /** Sets how the key at InFrame reaches the next key. */
    virtual void SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation);

    /** Struct holding the guide's geometry, or null for a guide type without geometry. */
    virtual const UScriptStruct* GetStateStruct() const;
    /** Copies the geometry at InFrame into OutState, which must hold a GetStateStruct(). */
    virtual void CopyStateAt(int32 InFrame, FStructOnScope& OutState) const;
    /**
     * Sets the geometry at InFrame from InState, which must hold a GetStateStruct().
     * Without keys, this sets the static geometry; otherwise it sets the key at InFrame, created if missing.
     */
    virtual void SetStateAt(int32 InFrame, const FStructOnScope& InState);

    /** Appends the guide's shape at InFrame as paths in texture pixels, for strokes to follow. A guide without shape appends nothing. */
    virtual void GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const;
    /** Appends the paths in texture pixels that a stroke starting at InStart can follow in Relative snapping. The base appends nothing. */
    virtual void GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const;
    /** Places the default geometry on a texture of InTextureSize pixels. Called once, when the guide is added. The base does nothing. */
    virtual void InitializeForTexture(const FVector2D& InTextureSize);
    /** Whether the guide is drawn: visible itself and not inside a hidden folder. */
    bool IsVisibleRecursively() const;
    /** Whether the guide is protected from edits: locked itself or inside a locked folder. */
    bool IsLockedRecursively() const;

    /** Whether the guide type supports InSnapping. Off and Absolute are always supported; Relative only by the types overriding GetRelativePaths. */
    virtual bool SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const;

protected:
    // Key helpers shared by the guide types. Keys are sorted by frame, one key per frame.
    // KeyType needs Frame, Interpolation and State members; StateType needs a static Interpolate(A, B, Alpha).

    /** Returns the index of the key at InFrame, or INDEX_NONE. */
    template<typename KeyType>
    static int32 FindKeyIndex(const TArray<KeyType>& InKeys, int32 InFrame)
    {
        const int32 Index = Algo::LowerBoundBy(InKeys, InFrame, &KeyType::Frame);
        if (InKeys.IsValidIndex(Index) && InKeys[Index].Frame == InFrame)
            return Index;
        return INDEX_NONE;
    }

    /**
     * Returns the state at InFrame. Without keys, returns InDefaultState.
     * Before the first key and after the last one, the nearest key's state holds.
     */
    template<typename KeyType, typename StateType>
    static StateType EvaluateKeys(const TArray<KeyType>& InKeys, const StateType& InDefaultState, int32 InFrame)
    {
        if (InKeys.IsEmpty())
            return InDefaultState;

        const int32 NextIndex = Algo::UpperBoundBy(InKeys, InFrame, &KeyType::Frame);
        if (NextIndex == 0)
            return InKeys[0].State;

        const KeyType& PreviousKey = InKeys[NextIndex - 1];
        if (NextIndex == InKeys.Num() || PreviousKey.Interpolation == EOdysseyPainterEditorGuideKeyInterpolation::Hold)
            return PreviousKey.State;

        const KeyType& NextKey = InKeys[NextIndex];
        const double Alpha = static_cast<double>(InFrame - PreviousKey.Frame) / static_cast<double>(NextKey.Frame - PreviousKey.Frame);
        return StateType::Interpolate(PreviousKey.State, NextKey.State, Alpha);
    }

    /** Inserts a key at InFrame holding the state evaluated there, unless one exists. Returns the key's index. */
    template<typename KeyType, typename StateType>
    static int32 InsertKey(TArray<KeyType>& InOutKeys, const StateType& InDefaultState, int32 InFrame)
    {
        const int32 Index = Algo::LowerBoundBy(InOutKeys, InFrame, &KeyType::Frame);
        if (InOutKeys.IsValidIndex(Index) && InOutKeys[Index].Frame == InFrame)
            return Index;

        KeyType NewKey;
        NewKey.Frame = InFrame;
        NewKey.State = EvaluateKeys(InOutKeys, InDefaultState, InFrame);
        InOutKeys.Insert(NewKey, Index);
        return Index;
    }

    /**
     * Returns the state to edit at InFrame. Without keys, this is InOutDefaultState.
     * Otherwise it is the key at InFrame, created from the evaluated state if missing.
     */
    template<typename KeyType, typename StateType>
    static StateType& FindOrAddKeyState(TArray<KeyType>& InOutKeys, StateType& InOutDefaultState, int32 InFrame)
    {
        if (InOutKeys.IsEmpty())
            return InOutDefaultState;

        const int32 Index = InsertKey(InOutKeys, InOutDefaultState, InFrame);
        return InOutKeys[Index].State;
    }

    /** Removes the key at InFrame. The last key's state becomes InOutDefaultState, so the guide does not jump. */
    template<typename KeyType, typename StateType>
    static void EraseKey(TArray<KeyType>& InOutKeys, StateType& InOutDefaultState, int32 InFrame)
    {
        const int32 Index = FindKeyIndex(InOutKeys, InFrame);
        if (Index == INDEX_NONE)
            return;

        if (InOutKeys.Num() == 1)
            InOutDefaultState = InOutKeys[Index].State;
        InOutKeys.RemoveAt(Index);
    }

    /** Moves the key at InFromFrame to InToFrame. Returns false if there is no key at InFromFrame or InToFrame is taken. */
    template<typename KeyType>
    static bool MoveKeyFrame(TArray<KeyType>& InOutKeys, int32 InFromFrame, int32 InToFrame)
    {
        const int32 FromIndex = FindKeyIndex(InOutKeys, InFromFrame);
        if (FromIndex == INDEX_NONE)
            return false;
        if (InFromFrame == InToFrame)
            return true;
        if (FindKeyIndex(InOutKeys, InToFrame) != INDEX_NONE)
            return false;

        KeyType MovedKey = InOutKeys[FromIndex];
        MovedKey.Frame = InToFrame;
        InOutKeys.RemoveAt(FromIndex);
        InOutKeys.Insert(MovedKey, Algo::LowerBoundBy(InOutKeys, InToFrame, &KeyType::Frame));
        return true;
    }

    /** Fills the frame and interpolation of every key. */
    template<typename KeyType>
    static void CollectKeyTimes(const TArray<KeyType>& InKeys, TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes)
    {
        OutKeyTimes.Reserve(OutKeyTimes.Num() + InKeys.Num());
        for (const KeyType& Key : InKeys)
        {
            FOdysseyPainterEditorGuideKeyTime KeyTime;
            KeyTime.Frame = Key.Frame;
            KeyTime.Interpolation = Key.Interpolation;
            OutKeyTimes.Add(KeyTime);
        }
    }

    /** Sets the interpolation of the key at InFrame, if any. */
    template<typename KeyType>
    static void SetKeyInterpolationAt(TArray<KeyType>& InOutKeys, int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
    {
        const int32 Index = FindKeyIndex(InOutKeys, InFrame);
        if (Index != INDEX_NONE)
            InOutKeys[Index].Interpolation = InInterpolation;
    }

    /** Writes InState into OutState, which must hold a StateType. */
    template<typename StateType>
    static void WriteState(const StateType& InState, FStructOnScope& OutState)
    {
        check(OutState.GetStruct() == StateType::StaticStruct());
        *reinterpret_cast<StateType*>(OutState.GetStructMemory()) = InState;
    }

    /** Returns the StateType held by InState. */
    template<typename StateType>
    static const StateType& ReadState(const FStructOnScope& InState)
    {
        check(InState.GetStruct() == StateType::StaticStruct());
        return *reinterpret_cast<const StateType*>(InState.GetStructMemory());
    }

public:
    /** User-editable name shown in the Guides panel. */
    UPROPERTY(EditAnywhere, Category="Guide")
    FText Name;

    /** Whether this guide is drawn in the editor viewport. Toggled from the Guides panel list only. */
    UPROPERTY()
    bool bVisible = true;

    /** Whether the guide is protected from edits: geometry, keys and Details properties. Toggled from the Guides panel list only. */
    UPROPERTY()
    bool bLocked = false;

    /** How strokes follow this guide. Locked guides still snap: the lock only protects them from edits. Toggled from the Guides panel list only. */
    UPROPERTY()
    EOdysseyPainterEditorGuideSnapping Snapping = EOdysseyPainterEditorGuideSnapping::Absolute;

    /** Guide stroke color. */
    UPROPERTY(EditAnywhere, Category="Guide")
    FLinearColor Color = FLinearColor(0.0f, 0.25f, 1.0f, 1.0f);

    /** Guide stroke opacity, from 0 (transparent) to 1 (opaque). */
    UPROPERTY(EditAnywhere, Category="Guide", meta=(ClampMin="0.0", UIMin="0.0", ClampMax="1.0", UIMax="1.0"))
    float Opacity = 0.5f;

    /** Guide stroke width in viewport units. */
    UPROPERTY(EditAnywhere, Category="Guide", meta=(ClampMin="0.5", UIMin="0.5", ClampMax="10.0", UIMax="10.0"))
    float Thickness = 1.0f;
};
