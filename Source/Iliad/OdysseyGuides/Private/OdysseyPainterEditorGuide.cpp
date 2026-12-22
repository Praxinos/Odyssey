// IDDN.FR.001.060015.016.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPainterEditorGuide.h"

#include "OdysseyPainterEditorGuideTree.h"
#include "OdysseyPainterEditorGuideFolder.h"

float UOdysseyPainterEditorGuide::ComputeTurnDegrees(const FVector2D& InCenter, const FVector2D& InFrom, const FVector2D& InTo)
{
    const FVector2D From = InFrom - InCenter;
    const FVector2D To = InTo - InCenter;
    if (From.IsNearlyZero() || To.IsNearlyZero())
        return 0.0f;

    const double DeltaRadians = FMath::Atan2(To.Y, To.X) - FMath::Atan2(From.Y, From.X);
    return static_cast<float>(FRotator::NormalizeAxis(FMath::RadiansToDegrees(DeltaRadians)));
}

EOdysseyPainterEditorGuideType UOdysseyPainterEditorGuide::GetGuideType() const
{
    return EOdysseyPainterEditorGuideType::Undefined;
}

bool UOdysseyPainterEditorGuide::IsVisibleRecursively() const
{
    if (!bVisible)
        return false;

    // Every guide is instanced beneath its tree, which knows the folder holding it.
    const UOdysseyPainterEditorGuideTree* Tree = GetTypedOuter<UOdysseyPainterEditorGuideTree>();
    const UOdysseyPainterEditorGuideFolder* Parent = Tree ? Tree->FindParentFolder(this) : nullptr;
    return !Parent || Parent->IsVisibleRecursively();
}

bool UOdysseyPainterEditorGuide::IsLockedRecursively() const
{
    if (bLocked)
        return true;

    const UOdysseyPainterEditorGuideTree* Tree = GetTypedOuter<UOdysseyPainterEditorGuideTree>();
    const UOdysseyPainterEditorGuideFolder* Parent = Tree ? Tree->FindParentFolder(this) : nullptr;
    return Parent && Parent->IsLockedRecursively();
}

// A guide type without keys keeps these defaults: no keys to list, and key edits do nothing.

void UOdysseyPainterEditorGuide::GetKeyTimes(TArray<FOdysseyPainterEditorGuideKeyTime>& OutKeyTimes) const
{
}

void UOdysseyPainterEditorGuide::AddKey(int32 InFrame)
{
}

void UOdysseyPainterEditorGuide::RemoveKey(int32 InFrame)
{
}

bool UOdysseyPainterEditorGuide::MoveKey(int32 InFromFrame, int32 InToFrame)
{
    return false;
}

void UOdysseyPainterEditorGuide::SetKeyInterpolation(int32 InFrame, EOdysseyPainterEditorGuideKeyInterpolation InInterpolation)
{
}

const UScriptStruct* UOdysseyPainterEditorGuide::GetStateStruct() const
{
    return nullptr;
}

void UOdysseyPainterEditorGuide::CopyStateAt(int32 InFrame, FStructOnScope& OutState) const
{
}

void UOdysseyPainterEditorGuide::SetStateAt(int32 InFrame, const FStructOnScope& InState)
{
}

void UOdysseyPainterEditorGuide::GetPaths(int32 InFrame, const FVector2D& InTextureSize, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
}

void UOdysseyPainterEditorGuide::GetRelativePaths(int32 InFrame, const FVector2D& InTextureSize, const FVector2D& InStart, TArray<FOdysseyPainterEditorGuidePath>& OutPaths) const
{
}

void UOdysseyPainterEditorGuide::InitializeForTexture(const FVector2D& InTextureSize)
{
}

bool UOdysseyPainterEditorGuide::SupportsSnapping(EOdysseyPainterEditorGuideSnapping InSnapping) const
{
    return InSnapping != EOdysseyPainterEditorGuideSnapping::Relative;
}
