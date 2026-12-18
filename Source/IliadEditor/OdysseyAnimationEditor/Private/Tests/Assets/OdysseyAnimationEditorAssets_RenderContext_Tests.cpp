// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationExport.h"
#include "OdysseyExportImage.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/** The image files written by the export of an animation as an image sequence. */
namespace Odyssey::AnimationEditorAssetsRenderContextTests
{
using namespace Odyssey::AnimationEditorTests;

/** Checks that an exported 8-bit image holds the pattern Fill() writes with a seed, within one 8-bit step. */
bool CheckExportedFill(FAutomationTestBase& Test, FStringView What, const FString& Path, uint8 Seed)
{
    const FString Label(What);
    FImage Image;
    const bool bLoaded = FImageUtils::LoadImage(*Path, Image);
    if (!Test.TestTrue(Label + TEXT(": decode the exported image"), bLoaded))
    {
        return false;
    }

    const bool bWidth = Test.TestEqual(Label + TEXT(": exported width"), static_cast<int32>(Image.SizeX), Width);
    const bool bHeight = Test.TestEqual(Label + TEXT(": exported height"), static_cast<int32>(Image.SizeY), Height);
    if (!bWidth || !bHeight)
    {
        return false;
    }

    // Read the decoded bytes directly: the exported pixel converters of ImageCore are not linked by this module.
    const bool bFormat = Test.TestTrue(Label + TEXT(": exported images decode to 8-bit BGRA"), Image.Format == ERawImageFormat::BGRA8);
    const bool bGamma = Test.TestTrue(Label + TEXT(": exported images decode as sRGB"), Image.GammaSpace == EGammaSpace::sRGB);
    if (!bFormat || !bGamma)
    {
        return false;
    }

    const TArrayView64<FColor> Pixels = Image.AsBGRA8();

    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            const FColor Expected = FillColor(Seed, PixelX, PixelY);
            const FColor Actual = Pixels[int64(PixelY) * Image.SizeX + PixelX];
            const bool bRedMatches = FMath::Abs(int32(Actual.R) - int32(Expected.R)) <= 1;
            const bool bGreenMatches = FMath::Abs(int32(Actual.G) - int32(Expected.G)) <= 1;
            const bool bBlueMatches = FMath::Abs(int32(Actual.B) - int32(Expected.B)) <= 1;
            const bool bAlphaMatches = FMath::Abs(int32(Actual.A) - int32(Expected.A)) <= 1;
            const bool bMatches = bRedMatches && bGreenMatches && bBlueMatches && bAlphaMatches;
            if (!bMatches)
            {
                Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, PixelX, PixelY, *Expected.ToString(), *Actual.ToString()));
                return false;
            }
        }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationExportImageSequenceTest, "Odyssey.Animation.Export.ImageSequence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** An image sequence export writes one image per distinct frame, holding the pixels of the cells the frame resolves, stagger cells included. */
bool FOdysseyAnimationExportImageSequenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorAssetsRenderContextTests;
    // The images are plain files, not packages: they go to a folder under the sandbox, which empties it when the test ends.
    const FTestAssetSandbox Sandbox;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    AddStagger(Animation.Get());
    const FString& SandboxDirectory = Sandbox.GetDirectory();
    const FString ExportDirectory = FPaths::Combine(SandboxDirectory, TEXT("Export"));
    const FGuid ExportGuid = FGuid::NewGuid();
    const FString ExportName = ExportGuid.ToString(EGuidFormats::Digits);
    // Frames 5 and 6 show the first cell, frame 7 the second: only frames 5 and 7 are written.
    const TArray<FString> ExportedPaths = Odyssey::ExportAsImageSequence(Animation.Get(), FInt32Range(5, 7),
        ExportName, ExportDirectory, EOdysseyExportImageFormat::PNG);
    if (!TestEqual(TEXT("Sequence export writes one image per distinct frame"), ExportedPaths.Num(), 2))
    {
        return false;
    }

    CheckExportedFill(*this, TEXT("Frame 5 shows the first cell"), ExportedPaths[0], FirstSeed);
    CheckExportedFill(*this, TEXT("Frame 7 shows the second cell"), ExportedPaths[1], SecondSeed);
    return true;
}
#endif
