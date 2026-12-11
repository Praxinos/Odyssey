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

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "CoreMinimal.h"
#include "Interfaces/ITargetPlatform.h"
#include "Interfaces/ITargetPlatformManagerModule.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"

#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookAlpha.h"
#include "OdysseyAnimationCookFormat.h"
#include "OdysseyAnimationCookFormatResolver.h"

namespace Odyssey::AnimationTests
{
/** The flags of the tests of this module that run in the editor. */
inline constexpr EAutomationTestFlags EditorFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** The platform every editor that runs these tests can cook for; its ini name is "Windows" and its group "Desktop". */
inline constexpr FStringView WindowsPlatformName = TEXTVIEW("Windows");

/** Returns the Windows target platform, or null, with a test error, when the editor does not have it. */
inline const ITargetPlatform* FindWindowsPlatform(FAutomationTestBase& Test)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(WindowsPlatformName);
    Test.TestNotNull(TEXT("Windows target platform"), Platform);
    return Platform;
}

/** Returns a target platform an editor may not have, or null, with a warning that the test is skipped, when it does not. */
inline const ITargetPlatform* FindOptionalPlatform(FAutomationTestBase& Test, const FStringView PlatformName)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(PlatformName);
    if (Platform == nullptr)
    {
        TStringBuilder<128> Message;
        Message << TEXT("SKIPPED: the target platform ") << PlatformName << TEXT(" is not installed.");
        const FString MessageString = Message.ToString();
        Test.AddWarning(MessageString);
    }
    return Platform;
}

/** Returns compression settings of the given kind, with the default quality. */
inline FOdysseyAnimationCompression MakeCompression(const TextureCompressionSettings CompressionSettings)
{
    FOdysseyAnimationCompression Compression;
    Compression.CompressionSettings = CompressionSettings;
    return Compression;
}

/** The entries of an animation, or of a project, that has none. */
inline const TMap<FName, FOdysseyAnimationCompression> NoCompressionEntry;

/**
 * Returns the format a platform gives an animation.
 *
 * @param Platform The platform the animation is cooked for
 * @param Compression The default settings of the animation
 * @param Alpha Whether the blocks keep alpha
 * @param PlatformCompression The entries of the animation
 * @param ProjectPlatformCompression The entries of the project
 * @return The format, or an unset optional when the resolver gives none
 */
inline TOptional<FOdysseyAnimationCookFormat> ResolveFormat(
    const TNotNull<const ITargetPlatform*> Platform,
    const FOdysseyAnimationCompression Compression,
    const EOdysseyAnimationCookAlpha Alpha,
    const TMap<FName, FOdysseyAnimationCompression>& PlatformCompression = NoCompressionEntry,
    const TMap<FName, FOdysseyAnimationCompression>& ProjectPlatformCompression = NoCompressionEntry)
{
    const FOdysseyAnimationCookFormatResolver Resolver(Compression, PlatformCompression, ProjectPlatformCompression);
    return Resolver.Resolve(TEXTVIEW("TestAnimation"), Platform, Alpha);
}

/**
 * Returns the format Windows gives an animation that has no entry.
 *
 * @param Test The running test
 * @param CompressionSettings The kind of compression of the default settings of the animation
 * @param Alpha Whether the blocks keep alpha
 * @return The format, or an unset optional, with a test error, when Windows is missing or gives no format
 */
inline TOptional<FOdysseyAnimationCookFormat> ResolveWindowsFormat(FAutomationTestBase& Test, const TextureCompressionSettings CompressionSettings, const EOdysseyAnimationCookAlpha Alpha)
{
    const ITargetPlatform* const Platform = FindWindowsPlatform(Test);
    if (Platform == nullptr)
    {
        return {};
    }

    const FOdysseyAnimationCompression Compression = MakeCompression(CompressionSettings);
    const TOptional<FOdysseyAnimationCookFormat> Format = ResolveFormat(Platform, Compression, Alpha);
    const bool bIsResolved = Format.IsSet();
    Test.TestTrue(TEXT("Format resolved"), bIsResolved);
    return Format;
}
}
#endif
