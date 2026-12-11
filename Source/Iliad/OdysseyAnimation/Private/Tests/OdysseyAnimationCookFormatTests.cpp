// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Interfaces/ITargetPlatform.h"
#include "Misc/AutomationTest.h"
#include "PixelFormat.h"

#include "OdysseyAnimationCompression.h"
#include "OdysseyAnimationCookAlpha.h"
#include "OdysseyAnimationCookFormat.h"

#include "OdysseyAnimationTestUtils.h"

namespace Odyssey::AnimationCookFormatTests
{
/** The name of the group of platforms Windows belongs to. */
const FName DesktopGroupName(TEXT("Desktop"));

/** The name Windows has in the ini files. */
const FName WindowsIniName(TEXT("Windows"));

/** Returns one entry, for the given platform or group, of the given kind of compression. */
TMap<FName, FOdysseyAnimationCompression> MakeEntry(const FName Key, const TextureCompressionSettings CompressionSettings)
{
    const FOdysseyAnimationCompression Compression = Odyssey::AnimationTests::MakeCompression(CompressionSettings);
    TMap<FName, FOdysseyAnimationCompression> Entries;
    Entries.Add(Key, Compression);
    return Entries;
}

/**
 * Checks the pixel format Windows gives an animation that keeps alpha and whose default settings are TC_Default.
 *
 * @param Test The running test
 * @param PlatformCompression The entries of the animation
 * @param ProjectPlatformCompression The entries of the project
 * @param ExpectedFormat The expected pixel format of the blocks
 * @return False when the check could not run: no Windows platform, or no format resolved
 */
bool CheckWindowsEntries(FAutomationTestBase& Test, const TMap<FName, FOdysseyAnimationCompression>& PlatformCompression, const TMap<FName, FOdysseyAnimationCompression>& ProjectPlatformCompression, const EPixelFormat ExpectedFormat)
{
    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindWindowsPlatform(Test);
    if (Platform == nullptr)
    {
        return false;
    }

    const FOdysseyAnimationCompression DefaultCompression;
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveFormat(Platform, DefaultCompression, EOdysseyAnimationCookAlpha::Kept, PlatformCompression, ProjectPlatformCompression);
    const bool bIsResolved = Format.IsSet();
    if (!Test.TestTrue(TEXT("Format resolved"), bIsResolved))
    {
        return false;
    }

    const FString FormatName = GetPixelFormatString(Format->PixelFormat);
    const FString ExpectedFormatName = GetPixelFormatString(ExpectedFormat);
    Test.TestEqual(TEXT("Pixel format"), FormatName, ExpectedFormatName);
    return true;
}

/**
 * Checks the pixel format Windows gives an animation that has no entry.
 *
 * @param Test The running test
 * @param CompressionSettings The kind of compression of the default settings of the animation
 * @param Alpha Whether the blocks keep alpha
 * @param ExpectedFormat The expected pixel format of the blocks
 * @return False when the check could not run: no Windows platform, or no format resolved
 */
bool CheckWindowsDefault(FAutomationTestBase& Test, const TextureCompressionSettings CompressionSettings, const EOdysseyAnimationCookAlpha Alpha, const EPixelFormat ExpectedFormat)
{
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(Test, CompressionSettings, Alpha);
    if (!Format.IsSet())
    {
        return false;
    }

    const FString FormatName = GetPixelFormatString(Format->PixelFormat);
    const FString ExpectedFormatName = GetPixelFormatString(ExpectedFormat);
    Test.TestEqual(TEXT("Pixel format"), FormatName, ExpectedFormatName);
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatDefaultAlphaTest, "Odyssey.Animation.Cook.Format.DefaultWithAlphaIsBC3", Odyssey::AnimationTests::EditorFlags)
/** On Windows, the default compression of an animation that keeps alpha is BC3. */
bool FOdysseyAnimationCookFormatDefaultAlphaTest::RunTest(const FString& Parameters)
{
    return Odyssey::AnimationCookFormatTests::CheckWindowsDefault(*this, TC_Default, EOdysseyAnimationCookAlpha::Kept, PF_DXT5);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatDefaultOpaqueTest, "Odyssey.Animation.Cook.Format.DefaultOpaqueIsBC1", Odyssey::AnimationTests::EditorFlags)
/** On Windows, the default compression of an animation that drops alpha is BC1. */
bool FOdysseyAnimationCookFormatDefaultOpaqueTest::RunTest(const FString& Parameters)
{
    return Odyssey::AnimationCookFormatTests::CheckWindowsDefault(*this, TC_Default, EOdysseyAnimationCookAlpha::Dropped, PF_DXT1);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatBC7Test, "Odyssey.Animation.Cook.Format.BC7", Odyssey::AnimationTests::EditorFlags)
/** On Windows, the BC7 compression gives BC7 blocks. */
bool FOdysseyAnimationCookFormatBC7Test::RunTest(const FString& Parameters)
{
    return Odyssey::AnimationCookFormatTests::CheckWindowsDefault(*this, TC_BC7, EOdysseyAnimationCookAlpha::Kept, PF_BC7);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatUncompressedTest, "Odyssey.Animation.Cook.Format.EditorIconIsUncompressed", Odyssey::AnimationTests::EditorFlags)
/** The compression kind offered as uncompressed gives BGRA8 blocks. */
bool FOdysseyAnimationCookFormatUncompressedTest::RunTest(const FString& Parameters)
{
    return Odyssey::AnimationCookFormatTests::CheckWindowsDefault(*this, TC_EditorIcon, EOdysseyAnimationCookAlpha::Kept, PF_B8G8R8A8);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatLossyAmountTest, "Odyssey.Animation.Cook.Format.LossyAmountReachesEncoderSettings", Odyssey::AnimationTests::EditorFlags)
/** The lossy compression amount of the animation is the one the encoder is given. */
bool FOdysseyAnimationCookFormatLossyAmountTest::RunTest(const FString& Parameters)
{
    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindWindowsPlatform(*this);
    if (Platform == nullptr)
    {
        return false;
    }

    FOdysseyAnimationCompression Compression;
    Compression.LossyCompressionAmount = TLCA_Highest;
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveFormat(Platform, Compression, EOdysseyAnimationCookAlpha::Kept);
    const bool bIsResolved = Format.IsSet();
    if (!TestTrue(TEXT("Format resolved"), bIsResolved))
    {
        return false;
    }

    // TLCA_Highest.
    TestEqual(TEXT("Lossy compression amount"), Format->BuildSettings.LossyCompressionAmount, 6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatPlatformEntryTest, "Odyssey.Animation.Cook.Format.PlatformEntryBeatsDefault", Odyssey::AnimationTests::EditorFlags)
/** The entry of the animation for a platform replaces the default settings of the animation on that platform. */
bool FOdysseyAnimationCookFormatPlatformEntryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookFormatTests;

    const TMap<FName, FOdysseyAnimationCompression> PlatformCompression = MakeEntry(WindowsIniName, TC_BC7);
    return CheckWindowsEntries(*this, PlatformCompression, Odyssey::AnimationTests::NoCompressionEntry, PF_BC7);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatOtherPlatformEntryTest, "Odyssey.Animation.Cook.Format.OtherPlatformEntryIsIgnored", Odyssey::AnimationTests::EditorFlags)
/** The entry of the animation for another platform leaves the default settings of the animation on Windows. */
bool FOdysseyAnimationCookFormatOtherPlatformEntryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookFormatTests;

    const TMap<FName, FOdysseyAnimationCompression> PlatformCompression = MakeEntry(TEXT("Android"), TC_BC7);
    return CheckWindowsEntries(*this, PlatformCompression, Odyssey::AnimationTests::NoCompressionEntry, PF_DXT5);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatGroupEntryTest, "Odyssey.Animation.Cook.Format.GroupEntryBeatsDefault", Odyssey::AnimationTests::EditorFlags)
/** The entry of the animation for a group of platforms applies to a platform of the group. */
bool FOdysseyAnimationCookFormatGroupEntryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookFormatTests;

    const TMap<FName, FOdysseyAnimationCompression> PlatformCompression = MakeEntry(DesktopGroupName, TC_BC7);
    return CheckWindowsEntries(*this, PlatformCompression, Odyssey::AnimationTests::NoCompressionEntry, PF_BC7);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatPlatformBeatsGroupTest, "Odyssey.Animation.Cook.Format.PlatformEntryBeatsGroupEntry", Odyssey::AnimationTests::EditorFlags)
/** The entry of a platform is used before the entry of its group. */
bool FOdysseyAnimationCookFormatPlatformBeatsGroupTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookFormatTests;

    const FOdysseyAnimationCompression Uncompressed = Odyssey::AnimationTests::MakeCompression(TC_EditorIcon);
    TMap<FName, FOdysseyAnimationCompression> PlatformCompression = MakeEntry(DesktopGroupName, TC_BC7);
    PlatformCompression.Add(WindowsIniName, Uncompressed);
    return CheckWindowsEntries(*this, PlatformCompression, Odyssey::AnimationTests::NoCompressionEntry, PF_B8G8R8A8);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatProjectEntryTest, "Odyssey.Animation.Cook.Format.ProjectEntryBeatsDefault", Odyssey::AnimationTests::EditorFlags)
/** The entry of the project for a platform replaces the default settings of an animation that has no entry. */
bool FOdysseyAnimationCookFormatProjectEntryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookFormatTests;

    const TMap<FName, FOdysseyAnimationCompression> ProjectPlatformCompression = MakeEntry(WindowsIniName, TC_BC7);
    return CheckWindowsEntries(*this, Odyssey::AnimationTests::NoCompressionEntry, ProjectPlatformCompression, PF_BC7);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatProjectGroupEntryTest, "Odyssey.Animation.Cook.Format.ProjectGroupEntryBeatsDefault", Odyssey::AnimationTests::EditorFlags)
/** The entry of the project for a group of platforms replaces the default settings of an animation that has no entry. */
bool FOdysseyAnimationCookFormatProjectGroupEntryTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookFormatTests;

    const TMap<FName, FOdysseyAnimationCompression> ProjectPlatformCompression = MakeEntry(DesktopGroupName, TC_BC7);
    return CheckWindowsEntries(*this, Odyssey::AnimationTests::NoCompressionEntry, ProjectPlatformCompression, PF_BC7);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatAnimationBeatsProjectTest, "Odyssey.Animation.Cook.Format.AnimationGroupEntryBeatsProjectEntry", Odyssey::AnimationTests::EditorFlags)
/** Any entry of the animation, even for the group of the platform, is used before the entry of the project for the platform. */
bool FOdysseyAnimationCookFormatAnimationBeatsProjectTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationCookFormatTests;

    const TMap<FName, FOdysseyAnimationCompression> PlatformCompression = MakeEntry(DesktopGroupName, TC_EditorIcon);
    const TMap<FName, FOdysseyAnimationCompression> ProjectPlatformCompression = MakeEntry(WindowsIniName, TC_BC7);
    return CheckWindowsEntries(*this, PlatformCompression, ProjectPlatformCompression, PF_B8G8R8A8);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatServerTest, "Odyssey.Animation.Cook.Format.ServerHasNoImage", Odyssey::AnimationTests::EditorFlags)
/** A server platform resolves, without an error, to a format that takes no image. */
bool FOdysseyAnimationCookFormatServerTest::RunTest(const FString& Parameters)
{
    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindOptionalPlatform(*this, TEXTVIEW("WindowsServer"));
    if (Platform == nullptr)
    {
        return true;
    }

    const FOdysseyAnimationCompression Compression;
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveFormat(Platform, Compression, EOdysseyAnimationCookAlpha::Kept);
    const bool bIsResolved = Format.IsSet();
    if (!TestTrue(TEXT("Format resolved"), bIsResolved))
    {
        return false;
    }

    const bool bHasImages = Format->HasImages();
    TestFalse(TEXT("Server takes images"), bHasImages);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatAstcQualityTest, "Odyssey.Animation.Cook.Format.AstcQualityPicksBlockSize", Odyssey::AnimationTests::EditorFlags)
/** On an ASTC platform, the highest compression quality gives the smallest blocks, of 4x4 pixels. */
bool FOdysseyAnimationCookFormatAstcQualityTest::RunTest(const FString& Parameters)
{
    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindOptionalPlatform(*this, TEXTVIEW("Android_ASTC"));
    if (Platform == nullptr)
    {
        return true;
    }

    FOdysseyAnimationCompression Compression;
    Compression.CompressionQuality = TCQ_Highest;
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveFormat(Platform, Compression, EOdysseyAnimationCookAlpha::Kept);
    const bool bIsResolved = Format.IsSet();
    if (!TestTrue(TEXT("Format resolved"), bIsResolved))
    {
        return false;
    }

    const FString FormatName = GetPixelFormatString(Format->PixelFormat);
    const FString ExpectedFormatName(TEXT("PF_ASTC_4x4"));
    TestEqual(TEXT("Pixel format"), FormatName, ExpectedFormatName);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCookFormatSeveralFormatsTest, "Odyssey.Animation.Cook.Format.SeveralFormatsIsAnError", Odyssey::AnimationTests::EditorFlags)
/**
 * A platform that takes several texture formats gives no format, with an error naming the reason.
 * Android_Multi takes several formats when the project enables at least two of them, as the Android settings do by default.
 */
bool FOdysseyAnimationCookFormatSeveralFormatsTest::RunTest(const FString& Parameters)
{
    const ITargetPlatform* const Platform = Odyssey::AnimationTests::FindOptionalPlatform(*this, TEXTVIEW("Android_Multi"));
    if (Platform == nullptr)
    {
        return true;
    }

    AddExpectedError(TEXT("texture formats, and an animation is cooked to one"), EAutomationExpectedErrorFlags::Contains, 1);
    const FOdysseyAnimationCompression Compression;
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveFormat(Platform, Compression, EOdysseyAnimationCookAlpha::Kept);
    const bool bIsResolved = Format.IsSet();
    TestFalse(TEXT("Format resolved"), bIsResolved);
    return true;
}
#endif
