// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "EditorValidatorSubsystem.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"

#include "OdysseyAnimationEditorTestUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationBoundsTest, "Odyssey.Animation.Bounds.Editor", Odyssey::AnimationEditorTests::Flags)
/**
 * Manual bounds clamp and trim the frame range and the baked frames; automatic bounds follow the cell exposures.
 * The bound properties are editor only.
 */
bool FOdysseyAnimationBoundsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorTests;
    FScopedDisableValidateOnSave DisableValidation;
    const FGuid PackageGuid = FGuid::NewGuid();
    const FString Id = PackageGuid.ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationBoundsTest/"));
    const FString PackageName = MountPoint.Mount + Id;
    UPackage* Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    TestTrue(TEXT("Automatic bounds follow cell exposures"), Animation->GetFrameRange() == FInt32Range::Inclusive(0, 4));
    const UClass* AnimationClass = Animation->GetClass();
    const FName BoundPropertyNames[] = {FName(TEXT("LeftBoundMode")), FName(TEXT("RightBoundMode")), FName(TEXT("LeftBound")), FName(TEXT("RightBound"))};
    for (const FName PropertyName : BoundPropertyNames)
    {
        const FProperty* Property = FindFProperty<FProperty>(AnimationClass, PropertyName);
        if (TestNotNull(TEXT("Editor bounds property exists"), Property))
        {
            TestTrue(TEXT("Bounds property is stripped when cooking"), Property->HasAnyPropertyFlags(CPF_EditorOnly));
        }
    }

    Animation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Manual);
    Animation->SetRightBoundMode(EOdysseyAnimationBoundMode::Manual);
    Animation->SetLeftBoundValue(99);
    TestEqual(TEXT("Left bound is clamped to the right bound"), Animation->GetLeftBoundValue(), 4);
    Animation->SetLeftBoundValue(-1);
    TestEqual(TEXT("Left bound is clamped to zero"), Animation->GetLeftBoundValue(), 0);
    Animation->SetLeftBoundValue(1);
    Animation->SetRightBoundValue(3);
    TestTrue(TEXT("Manual bounds trim the animation"), Animation->GetFrameRange() == FInt32Range::Inclusive(1, 3));
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    FSavePackageArgs Args = MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, Animation.Get(), *Filename, Args);
    if (!TestTrue(TEXT("Save animation with editor bounds"), bSaved))
    {
        return false;
    }

    TestTrue(TEXT("An editor save keeps no runtime frame"), RuntimeFrames(Animation.Get()).IsEmpty());
    const TConstArrayView<FOdysseyAnimationBakedFrame> BakedFrames = Animation->GetBakedFrames();
    if (!TestEqual(TEXT("Trimmed animation bakes both images"), BakedFrames.Num(), 2))
    {
        return false;
    }

    TestEqual(TEXT("First exposure is trimmed by the left bound"), BakedFrames[0].GetExposure(), 1);
    TestEqual(TEXT("Second exposure is trimmed by the right bound"), BakedFrames[1].GetExposure(), 2);

    const TConstArrayView<ITargetPlatform*> Platforms = TargetPlatforms();
    if (!TestFalse(TEXT("The editor has a target platform"), Platforms.IsEmpty()))
    {
        return false;
    }

    const ITargetPlatform* Platform = Platforms[0];
    Animation->BeginCacheForCookedPlatformData(Platform);
    const TConstArrayView<FOdysseyAnimationFrame> CookedFrames = RuntimeFrames(Animation.Get());
    if (TestEqual(TEXT("A cook builds both trimmed images"), CookedFrames.Num(), 2))
    {
        TestEqual(TEXT("First cooked exposure is trimmed"), CookedFrames[0].Exposure, 1);
        TestEqual(TEXT("Second cooked exposure is trimmed"), CookedFrames[1].Exposure, 2);
    }
    Animation->ClearCachedCookedPlatformData(Platform);
    TestTrue(TEXT("Releasing the cook empties the runtime frames"), RuntimeFrames(Animation.Get()).IsEmpty());
    Animation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Automatic);
    Animation->SetRightBoundMode(EOdysseyAnimationBoundMode::Automatic);
    TestTrue(TEXT("Automatic bounds restore the complete animation"), Animation->GetFrameRange() == FInt32Range::Inclusive(0, 4));
    return true;
}

#endif
