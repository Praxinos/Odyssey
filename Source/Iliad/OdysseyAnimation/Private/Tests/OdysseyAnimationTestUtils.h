// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationRun.h"
#include "OdysseyAnimationRunTable.h"

namespace Odyssey::AnimationTests
{
/**
 * Gives a runtime animation runs of two then three frames, starting at frame 0 and showing two images it has no texture for.
 * Returns false, with a test error, when the animation has no run table property.
 */
inline bool SetTwoRuns(FAutomationTestBase& Test, const TNotNull<UOdysseyAnimation*> Animation)
{
    // Writes the private run table: a runtime animation has no other way to get one than a cooked asset.
    const UClass* const AnimationClass = Animation->GetClass();
    const FStructProperty* const RunTableProperty = FindFProperty<FStructProperty>(AnimationClass, TEXT("RunTable"));
    if (!Test.TestNotNull(TEXT("Runtime run table property"), RunTableProperty))
    {
        return false;
    }

    TArray<FOdysseyAnimationRun> Runs;
    Runs.Emplace(0, 2);
    Runs.Emplace(1, 3);
    UOdysseyAnimation* const Container = Animation;
    FOdysseyAnimationRunTable* const RunTable = RunTableProperty->ContainerPtrToValuePtr<FOdysseyAnimationRunTable>(Container);
    *RunTable = FOdysseyAnimationRunTable(0, MoveTemp(Runs));
    return true;
}
}
#endif
