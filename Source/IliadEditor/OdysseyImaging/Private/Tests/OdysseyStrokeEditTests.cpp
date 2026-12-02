// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyStrokeEdit.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Count.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"

#include "OdysseyRasterEditSession.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"
#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::StrokeEditTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Encoded bytes differ by at most one step. */
constexpr int32 ByteTolerance = 1;

/** How a test fills the base or the stroke. */
enum class EPattern : uint8
{
    /** Every pixel has a color and an alpha of the pattern. */
    Base,
    /** Opaque pixels in stripes, transparent pixels elsewhere, as a stroke leaves most pixels untouched. */
    Stroke,
};

using Odyssey::ImagingTests::FTestRasterContent;
using Odyssey::ImagingTests::PatternByte;

/** Returns true where the stroke pattern of a seed paints; the painted stripes move with the seed. */
bool IsPainted(int32 PixelX, int32 PixelY, int32 Seed)
{
    return (PixelX / 7 + PixelY / 5 + Seed) % 3 != 0;
}

/** Creates a BGRA8 block holding a pattern. */
TSharedRef<::ULIS::FBlock> CreateBlock(FIntPoint Size, EPattern Pattern, int32 Seed)
{
    TSharedRef<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Size.X, Size.Y, ::ULIS::Format_BGRA8);
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            uint8* Pixel = Block->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            for (int32 Channel = 0; Channel < 3; ++Channel)
            {
                Pixel[Channel] = PatternByte(PixelX, PixelY, Channel, Seed);
            }

            if (Pattern == EPattern::Stroke)
            {
                Pixel[3] = static_cast<uint8>(IsPainted(PixelX, PixelY, Seed)) * 255;
            }
            else
            {
                Pixel[3] = static_cast<uint8>(64 + PatternByte(PixelX, PixelY, 3, Seed) % 192);
            }
        }
    }
    return Block;
}

/** Creates an 8-bit sRGB content whose committed pixels are the base pattern; null, with the reason logged, when it cannot be created. */
TSharedPtr<FTestRasterContent> CreateContent(FIntPoint Size)
{
    TSharedPtr<FTestRasterContent> Test = Odyssey::ImagingTests::CreateRasterContent(Size, EOdysseyBlockEncoding::SRGB);
    if (!Test)
    {
        return nullptr;
    }

    const TSharedRef<::ULIS::FBlock> Base = CreateBlock(Size, EPattern::Base, 1);
    if (!Odyssey::TiledImage::SetFromBlock(*Test->Image, *Base, EOdysseyBlockEncoding::SRGB))
    {
        UE_LOGF(LogTemp, Error, "Cannot fill the image of a %dx%d test stroke content with the base pattern.", Size.X, Size.Y);
        return nullptr;
    }
    return Test;
}

/** Reads the committed pixels of an image over a canvas. */
TArray<FLinearColor> ReadImage(TNotNull<const UOdysseyTiledImage*> Image, FIntPoint Size)
{
    return Odyssey::ImagingTests::RenderLinearPixels(Image, Size);
}

/** Returns the largest difference between the sRGB encoded bytes of two colors, alpha in linear steps. */
int32 ByteDifference(FLinearColor Expected, FLinearColor Actual)
{
    const FColor ExpectedBytes = Expected.ToFColorSRGB();
    const FColor ActualBytes = Actual.ToFColorSRGB();
    const int32 Red = FMath::Abs(int32(ExpectedBytes.R) - int32(ActualBytes.R));
    const int32 Green = FMath::Abs(int32(ExpectedBytes.G) - int32(ActualBytes.G));
    const int32 Blue = FMath::Abs(int32(ExpectedBytes.B) - int32(ActualBytes.B));
    const float AlphaSteps = FMath::Abs(Expected.A - Actual.A) * 255.f;
    const int32 Alpha = FMath::RoundToInt32(AlphaSteps);
    const int32 Color = FMath::Max3(Red, Green, Blue);
    return FMath::Max(Color, Alpha);
}

/** Returns the color the stroke pattern paints at a pixel, decoded. */
FLinearColor StrokeColor(const ::ULIS::FBlock& Stroke, int32 PixelX, int32 PixelY)
{
    const uint8* Pixel = Stroke.PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
    return FLinearColor::FromSRGBColor(FColor(Pixel[2], Pixel[1], Pixel[0], Pixel[3]));
}

/**
 * Counts the pixels of the target that differ from what a Normal blend at full opacity gives: the stroke color where it paints
 * and the mask selects, the base elsewhere; with a locked alpha, the alpha of the base everywhere.
 */
int32 CountWrongPixels(TConstArrayView<FLinearColor> Target, TConstArrayView<FLinearColor> Base, const ::ULIS::FBlock& Stroke,
    int32 StrokeSeed, TFunctionRef<bool(int32, int32)> IsSelected, EOdysseyRasterComposeAlpha Alpha)
{
    const int32 Width = Stroke.Width();
    const int32 Height = Stroke.Height();
    if (Target.Num() != Base.Num() || Target.Num() != Width * Height)
    {
        return MAX_int32;
    }

    int32 NumWrong = 0;
    for (int32 Index = 0; Index < Target.Num(); ++Index)
    {
        const int32 PixelX = Index % Width;
        const int32 PixelY = Index / Width;
        FLinearColor Expected = Base[Index];
        if (IsPainted(PixelX, PixelY, StrokeSeed) && IsSelected(PixelX, PixelY))
        {
            Expected = StrokeColor(Stroke, PixelX, PixelY);
            if (Alpha == EOdysseyRasterComposeAlpha::KeepBase)
            {
                Expected.A = Base[Index].A;
            }
        }
        NumWrong += ByteDifference(Expected, Target[Index]) > ByteTolerance;
    }
    return NumWrong;
}

/** Creates a linear float block whose channels fall between the steps of the 8-bit sRGB grid, as in a merged cell. */
TSharedRef<::ULIS::FBlock> CreateFloatingBlock(FIntPoint Size, int32 Seed)
{
    TSharedRef<::ULIS::FBlock> Block = MakeShared<::ULIS::FBlock>(Size.X, Size.Y, ::ULIS::Format_RGBAF);
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            float* Pixel = reinterpret_cast<float*>(Block->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY)));
            for (int32 Channel = 0; Channel < 4; ++Channel)
            {
                Pixel[Channel] = (float(PatternByte(PixelX, PixelY, Channel, Seed)) + 0.5f) / 256.f;
            }
        }
    }
    return Block;
}

/** Returns true when a color differs from its value rounded to the 8-bit sRGB grid. */
bool IsOffGrid(FLinearColor Color)
{
    const FColor SnappedBytes = Color.ToFColorSRGB();
    const FLinearColor Snapped = FLinearColor::FromSRGBColor(SnappedBytes);
    return !Color.Equals(Snapped, 1e-3f);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditComposeTest, "Odyssey.Imaging.StrokeEdit.Compose", Odyssey::StrokeEditTests::TestFlags)
/** A stroke edit composes the marked tiles into its session, keeps a locked alpha and the unselected pixels, and commits them. */
bool FOdysseyStrokeEditComposeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    // Not a multiple of the tile size: the tiles of the right and bottom edges are partial.
    const FIntPoint Size(100, 70);
    const FIntRect Canvas(FIntPoint::ZeroValue, Size);
    const TSharedPtr<FTestRasterContent> Test = CreateContent(Size);
    if (!TestTrue(TEXT("Create a content"), Test.IsValid()))
    {
        return false;
    }

    const TArray<FLinearColor> Base = ReadImage(Test->Image.Get(), Size);
    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, 2);
    const FOdysseyBlendSettings Normal;
    const auto Everywhere = [](int32, int32) -> bool
    {
        return true;
    };

    // Unlocked alpha.
    const TSharedPtr<FOdysseyStrokeEdit> Edit = FOdysseyStrokeEdit::Begin(*Test->Content);
    if (!TestTrue(TEXT("Begin a stroke edit"), Edit.IsValid()))
    {
        return false;
    }

    const bool bActive = Edit->IsActive();
    if (!TestTrue(TEXT("A new stroke edit is active"), bActive))
    {
        return false;
    }

    // Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal (TODO(GPU-tools)); the pixel checks below prove the behavior.
    const bool bKeepsOriginal = Edit->GetSession().PreservesAlpha();
    TestFalse(TEXT("The session keeps no original pixels"), bKeepsOriginal);
    Edit->Invalidate({ Canvas });
    const bool bComposed = Edit->Compose(*Stroke, nullptr, Normal);
    TestTrue(TEXT("Compose the stroke"), bComposed);
    const bool bPendingAfterCompose = Edit->HasPendingTiles();
    TestFalse(TEXT("Every marked tile of a small canvas is composed at once"), bPendingAfterCompose);
    UTextureRenderTarget2D* const Target = Edit->GetSession().GetTarget();
    if (!TestNotNull(TEXT("The session has a target"), Target))
    {
        return false;
    }

    const TArray<FLinearColor> Composed = Odyssey::ImagingTests::ReadLinearPixels(Target);
    const int32 NumWrongComposed = CountWrongPixels(Composed, Base, *Stroke, 2, Everywhere, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("The target holds the stroke over the base"), NumWrongComposed, 0);
    Edit->InvalidateEdited();
    const bool bPendingAfterInvalidate = Edit->HasPendingTiles();
    TestTrue(TEXT("Invalidating the edited tiles marks them again"), bPendingAfterInvalidate);
    const bool bCommitted = Edit->Commit(*Stroke, nullptr, Normal);
    TestTrue(TEXT("Commit the stroke"), bCommitted);
    const bool bActiveAfterCommit = Edit->IsActive();
    TestFalse(TEXT("A commit ends the edit"), bActiveAfterCommit);
    const TArray<FLinearColor> Committed = ReadImage(Test->Image.Get(), Size);
    const int32 NumWrongCommitted = CountWrongPixels(Committed, Base, *Stroke, 2, Everywhere, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("The tiles hold the composed pixels"), NumWrongCommitted, 0);

    // Locked alpha and a selection, over a new content whose alpha is partial: a blend of the opaque stroke would make it opaque.
    const TSharedPtr<FTestRasterContent> LockedTest = CreateContent(Size);
    if (!TestTrue(TEXT("Create a content to lock"), LockedTest.IsValid()))
    {
        return false;
    }

    const TArray<FLinearColor> LockedBase = ReadImage(LockedTest->Image.Get(), Size);
    const TSharedRef<::ULIS::FBlock> SecondStroke = CreateBlock(Size, EPattern::Stroke, 3);
    const TSharedRef<::ULIS::FBlock> Mask = MakeShared<::ULIS::FBlock>(Size.X, Size.Y, ::ULIS::Format_GF);
    const auto IsSelected = [](int32 PixelX, int32) -> bool
    {
        return PixelX >= 50;
    };
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            float* Value = reinterpret_cast<float*>(Mask->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY)));
            *Value = static_cast<float>(IsSelected(PixelX, PixelY));
        }
    }

    LockedTest->bAlphaLocked = true;
    const TSharedPtr<FOdysseyStrokeEdit> Locked = FOdysseyStrokeEdit::Begin(*LockedTest->Content);
    if (!TestTrue(TEXT("Begin a stroke edit of the locked content"), Locked.IsValid()))
    {
        return false;
    }

    // Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal (TODO(GPU-tools)); the pixel check below proves the behavior.
    const bool bLockedKeepsOriginal = Locked->GetSession().PreservesAlpha();
    TestFalse(TEXT("A locked alpha is kept by the compose, not by the session"), bLockedKeepsOriginal);
    Locked->Invalidate({ Canvas });
    Locked->Compose(*SecondStroke, &Mask.Get(), Normal);
    UTextureRenderTarget2D* const LockedTarget = Locked->GetSession().GetTarget();
    if (!TestNotNull(TEXT("The locked session has a target"), LockedTarget))
    {
        return false;
    }

    const TArray<FLinearColor> LockedComposed = Odyssey::ImagingTests::ReadLinearPixels(LockedTarget);
    const int32 NumWrongLocked = CountWrongPixels(LockedComposed, LockedBase, *SecondStroke, 3, IsSelected, EOdysseyRasterComposeAlpha::KeepBase);
    TestEqual(TEXT("The compose keeps the locked alpha and the unselected pixels"), NumWrongLocked, 0);
    Locked->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditBatchesTest, "Odyssey.Imaging.StrokeEdit.LargeChangeSpreadsOverComposes", Odyssey::StrokeEditTests::TestFlags)
/** A change of many tiles spreads over several composes, which together compose every pixel, and a commit writes them all. */
bool FOdysseyStrokeEditBatchesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    // 33 by 32 tiles: more than one compose takes.
    const FIntPoint Size(33 * 64, 32 * 64);
    const FIntRect Canvas(FIntPoint::ZeroValue, Size);
    const TSharedPtr<FTestRasterContent> Test = CreateContent(Size);
    if (!TestTrue(TEXT("Create a content"), Test.IsValid()))
    {
        return false;
    }

    const TArray<FLinearColor> Base = ReadImage(Test->Image.Get(), Size);
    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, 2);
    const FOdysseyBlendSettings Normal;
    const auto Everywhere = [](int32, int32) -> bool
    {
        return true;
    };
    const TSharedPtr<FOdysseyStrokeEdit> Edit = FOdysseyStrokeEdit::Begin(*Test->Content);
    if (!TestTrue(TEXT("Begin a stroke edit"), Edit.IsValid()))
    {
        return false;
    }

    // How many tiles one compose takes is a tuning of the stroke edit: compose until no tile is left, each call composing
    // at least one tile, so that the loop is bounded by the number of tiles.
    const int32 TileSize = static_cast<int32>(Test->Image->GetTileSize());
    const int32 TilesX = FMath::DivideAndRoundUp(Size.X, TileSize);
    const int32 TilesY = FMath::DivideAndRoundUp(Size.Y, TileSize);
    const int32 NumTiles = TilesX * TilesY;
    Edit->Invalidate({ Canvas });
    int32 NumComposes = 0;
    bool bAllComposed = true;
    while (bAllComposed && Edit->HasPendingTiles() && NumComposes < NumTiles)
    {
        bAllComposed = Edit->Compose(*Stroke, nullptr, Normal);
        ++NumComposes;
    }
    TestTrue(TEXT("Every compose succeeds"), bAllComposed);
    const bool bPendingAfterComposes = Edit->HasPendingTiles();
    TestFalse(TEXT("The composes compose every marked tile"), bPendingAfterComposes);
    TestTrue(TEXT("A compose leaves tiles of a large change for the next one"), NumComposes > 1);
    UTextureRenderTarget2D* const Target = Edit->GetSession().GetTarget();
    if (!TestNotNull(TEXT("The session has a target"), Target))
    {
        return false;
    }

    const TArray<FLinearColor> Composed = Odyssey::ImagingTests::ReadLinearPixels(Target);
    const int32 NumWrongComposed = CountWrongPixels(Composed, Base, *Stroke, 2, Everywhere, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("Every batch lands on its tiles"), NumWrongComposed, 0);

    // The marked tiles, composed again by the commit, hold the same pixels.
    Edit->InvalidateEdited();
    const bool bPendingAfterInvalidate = Edit->HasPendingTiles();
    TestTrue(TEXT("Invalidating the edited tiles marks them again"), bPendingAfterInvalidate);
    const bool bCommitted = Edit->Commit(*Stroke, nullptr, Normal);
    TestTrue(TEXT("A commit composes the marked tiles and writes them"), bCommitted);
    const TArray<FLinearColor> Committed = ReadImage(Test->Image.Get(), Size);
    const int32 NumWrongCommitted = CountWrongPixels(Committed, Base, *Stroke, 2, Everywhere, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("The commit writes every tile of the canvas"), NumWrongCommitted, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditEndedTest, "Odyssey.Imaging.StrokeEdit.EndedEditComposesNothing", Odyssey::StrokeEditTests::TestFlags)
/** Another edit of the content ends a stroke edit, which then neither composes nor commits. */
bool FOdysseyStrokeEditEndedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    const FIntPoint Size(100, 70);
    const FIntRect Canvas(FIntPoint::ZeroValue, Size);
    const TSharedPtr<FTestRasterContent> Test = CreateContent(Size);
    if (!TestTrue(TEXT("Create a content"), Test.IsValid()))
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, 2);
    const FOdysseyBlendSettings Normal;
    const TSharedPtr<FOdysseyStrokeEdit> Ended = FOdysseyStrokeEdit::Begin(*Test->Content);
    if (!TestTrue(TEXT("Begin a stroke edit"), Ended.IsValid()))
    {
        return false;
    }

    if (!TestTrue(TEXT("A new stroke edit is active"), Ended->IsActive()))
    {
        return false;
    }

    const TSharedPtr<FOdysseyRasterEditSession> Other = Test->Content->BeginEditSession();
    const bool bEndedActive = Ended->IsActive();
    TestFalse(TEXT("Another edit of the content ends the stroke edit"), bEndedActive);
    Ended->Invalidate({ Canvas });
    const bool bEndedComposed = Ended->Compose(*Stroke, nullptr, Normal);
    TestFalse(TEXT("An ended stroke edit composes nothing"), bEndedComposed);
    const bool bEndedCommitted = Ended->Commit(*Stroke, nullptr, Normal);
    TestFalse(TEXT("An ended stroke edit commits nothing"), bEndedCommitted);

    if (Other)
    {
        Other->End();
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditFloatingBaseTest, "Odyssey.Imaging.StrokeEdit.FloatingBase", Odyssey::StrokeEditTests::TestFlags)
/** The pixels a stroke leaves untouched keep their floating values, which a merge left between the steps of the 8-bit grid. */
bool FOdysseyStrokeEditFloatingBaseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    const FIntPoint Size(100, 70);
    const FIntRect Canvas(FIntPoint::ZeroValue, Size);
    const TSharedPtr<FTestRasterContent> Test = CreateContent(Size);
    if (!TestTrue(TEXT("Create a content"), Test.IsValid()))
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Floating = CreateFloatingBlock(Size, 4);
    const bool bSet = Odyssey::TiledImage::SetFromBlock(*Test->Image, *Floating, EOdysseyBlockEncoding::Linear);
    if (!TestTrue(TEXT("Fill the content with floating values"), bSet))
    {
        return false;
    }

    const TArray<FLinearColor> Base = ReadImage(Test->Image.Get(), Size);
    const int32 NumOffGrid = Algo::CountIf(Base, &IsOffGrid);
    const bool bMostlyOffGrid = NumOffGrid > Base.Num() / 2;
    TestTrue(TEXT("The base holds values off the 8-bit grid"), bMostlyOffGrid);
    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, 2);
    const TSharedPtr<FOdysseyStrokeEdit> Edit = FOdysseyStrokeEdit::Begin(*Test->Content);
    if (!TestTrue(TEXT("Begin a stroke edit"), Edit.IsValid()))
    {
        return false;
    }

    Edit->Invalidate({ Canvas });
    const bool bComposed = Edit->Compose(*Stroke, nullptr, FOdysseyBlendSettings());
    TestTrue(TEXT("Compose the stroke"), bComposed);
    const FOdysseyRasterEditSession& Session = Edit->GetSession();
    UTextureRenderTarget2D* const Target = Session.GetTarget();
    if (!TestNotNull(TEXT("The session has a target"), Target))
    {
        return false;
    }

    const TArray<FLinearColor> Composed = Odyssey::ImagingTests::ReadLinearPixels(Target);
    if (!TestEqual(TEXT("Read the target"), Composed.Num(), Base.Num()))
    {
        return false;
    }

    int32 NumChangedUntouched = 0;
    int32 NumWrongPainted = 0;
    for (int32 Index = 0; Index < Composed.Num(); ++Index)
    {
        const int32 PixelX = Index % Size.X;
        const int32 PixelY = Index / Size.X;
        if (IsPainted(PixelX, PixelY, 2))
        {
            const FLinearColor Painted = StrokeColor(*Stroke, PixelX, PixelY);
            const int32 Difference = ByteDifference(Painted, Composed[Index]);
            NumWrongPainted += Difference > ByteTolerance;
        }
        else
        {
            NumChangedUntouched += !Composed[Index].Equals(Base[Index], 1e-5f);
        }
    }
    TestEqual(TEXT("The untouched pixels keep their floating values"), NumChangedUntouched, 0);
    TestEqual(TEXT("The painted pixels hold the stroke"), NumWrongPainted, 0);
    Edit->End();
    return true;
}

#endif
