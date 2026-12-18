// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Editing/OdysseyStrokeEdit.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Count.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"

#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"
#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::StrokeEditTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** The sRGB encoded bytes, and the alpha in steps of 1/255, differ by at most one step; the margin absorbs the float rounding of the alpha. */
constexpr double StepTolerance = 1.0 + 1e-3;

/** How a test fills the base or the stroke. */
enum class EPattern : uint8
{
    /** Every pixel has a color and an alpha of the pattern. */
    Base,
    /** Opaque pixels in stripes, transparent pixels elsewhere, as a stroke leaves most pixels untouched. */
    Stroke,
};

/** Whether the alpha of the content of a test is locked. */
enum class EContentAlpha : uint8
{
    /** A stroke changes the alpha of the content. */
    Unlocked,
    /** A stroke keeps the alpha of the content. */
    Locked,
};

/** The pixels a test selects. */
enum class ESelection : uint8
{
    /** Every pixel, as without a selection mask. */
    Everywhere,
    /** The pixels from the column SelectionMinX to the right edge. */
    RightColumns,
};

/** The first column ESelection::RightColumns selects: the middle of the 100 pixels wide canvas of the tests. */
constexpr int32 SelectionMinX = 50;

/** The number of tile columns of the large canvas. */
constexpr int32 LargeNumTilesX = 33;

/** The number of tile rows of the large canvas. */
constexpr int32 LargeNumTilesY = 32;

using Odyssey::ImagingTests::EStepSpace;
using Odyssey::ImagingTests::FTestRasterContent;
using Odyssey::ImagingTests::IsPatternStrokePainted;
using Odyssey::ImagingTests::PatternByte;
using Odyssey::ImagingTests::PixelDifference;

/** Returns true when a selection selects the pixels of a column. */
bool IsSelectedColumn(ESelection Selection, int32 PixelX)
{
    if (Selection == ESelection::Everywhere)
    {
        return true;
    }
    return PixelX >= SelectionMinX;
}

/** Returns the size of a canvas of LargeNumTilesX by LargeNumTilesY tiles of the size a content gives its image. */
FIntPoint GetLargeCanvasSize()
{
    return FIntPoint(LargeNumTilesX * UOdysseyTiledImage::DefaultTileSize, LargeNumTilesY * UOdysseyTiledImage::DefaultTileSize);
}

/** Creates the grey float mask of a selection: 1 on the selected pixels, 0 elsewhere. */
[[nodiscard]] TSharedRef<::ULIS::FBlock> CreateSelectionMask(FIntPoint Size, ESelection Selection)
{
    TSharedRef<::ULIS::FBlock> Mask = MakeShared<::ULIS::FBlock>(Size.X, Size.Y, ::ULIS::Format_GF);
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            float* Value = reinterpret_cast<float*>(Mask->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY)));
            const bool bSelected = IsSelectedColumn(Selection, PixelX);
            *Value = static_cast<float>(bSelected);
        }
    }
    return Mask;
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
                const bool bPainted = IsPatternStrokePainted(PixelX, PixelY, Seed);
                Pixel[3] = static_cast<uint8>(bPainted) * 255;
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
    int32 StrokeSeed, ESelection Selection, EOdysseyRasterComposeAlpha Alpha)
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
        const bool bPainted = IsPatternStrokePainted(PixelX, PixelY, StrokeSeed);
        const bool bSelected = IsSelectedColumn(Selection, PixelX);
        if (bPainted && bSelected)
        {
            Expected = StrokeColor(Stroke, PixelX, PixelY);
            if (Alpha == EOdysseyRasterComposeAlpha::KeepBase)
            {
                Expected.A = Base[Index].A;
            }
        }
        const double Difference = PixelDifference(Expected, Target[Index], EStepSpace::SRGBEncoded);
        NumWrong += Difference > StepTolerance;
    }
    return NumWrong;
}

/** A content holding the base pattern, and the stroke edit begun on it. */
struct FStrokeEditFixture
{
    /** The content under edit; declared before the edit, which is then destroyed first. */
    TSharedPtr<FTestRasterContent> Test;
    /** The committed pixels of the content before the edit. */
    TArray<FLinearColor> Base;
    /** The stroke edit of the content. */
    TSharedPtr<FOdysseyStrokeEdit> Edit;
};

/**
 * Creates a content holding the base pattern, begins a stroke edit of it and marks its whole canvas.
 * A step that fails is added to the test as an error.
 *
 * @param Test The test receiving the errors.
 * @param Size The size of the canvas of the content.
 * @param Alpha Whether the alpha of the content is locked when the edit begins.
 * @return The content and its active edit; null when a step failed.
 */
TSharedPtr<FStrokeEditFixture> BeginMarkedStrokeEdit(FAutomationTestBase& Test, FIntPoint Size, EContentAlpha Alpha)
{
    TSharedPtr<FStrokeEditFixture> Fixture = MakeShared<FStrokeEditFixture>();
    Fixture->Test = CreateContent(Size);
    const bool bCreated = Fixture->Test.IsValid();
    if (!Test.TestTrue(TEXT("Create a content"), bCreated))
    {
        return nullptr;
    }

    Fixture->Test->bAlphaLocked = Alpha == EContentAlpha::Locked;
    const UOdysseyTiledImage* const Image = Fixture->Test->Image.Get();
    Fixture->Base = ReadImage(Image, Size);
    Fixture->Edit = FOdysseyStrokeEdit::Begin(*Fixture->Test->Content);
    const bool bBegun = Fixture->Edit.IsValid();
    if (!Test.TestTrue(TEXT("Begin a stroke edit"), bBegun))
    {
        return nullptr;
    }

    const bool bActive = Fixture->Edit->IsActive();
    if (!Test.TestTrue(TEXT("A new stroke edit is active"), bActive))
    {
        return nullptr;
    }

    const FIntRect Canvas(FIntPoint::ZeroValue, Size);
    Fixture->Edit->Invalidate({ Canvas });
    return Fixture;
}

/**
 * Reads the target of the session of a stroke edit, which holds what the edit composed, as linear colors.
 * A session without a target is added to the test as an error.
 *
 * @param Test The test receiving the error.
 * @param Edit The stroke edit whose session is read.
 * @param OutPixels The pixels of the target; empty when it cannot be read.
 * @return False when the session has no target.
 */
bool ReadComposedPixels(FAutomationTestBase& Test, const FOdysseyStrokeEdit& Edit, TArray<FLinearColor>& OutPixels)
{
    const FOdysseyRasterEditSession& Session = Edit.GetSession();
    UTextureRenderTarget2D* const Target = Session.GetTarget();
    if (!Test.TestNotNull(TEXT("The session has a target"), Target))
    {
        return false;
    }

    OutPixels = Odyssey::ImagingTests::ReadLinearPixels(Target);
    return true;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditComposeDrawsStrokeOverBaseTest, "Odyssey.Imaging.StrokeEdit.ComposeDrawsStrokeOverBase", Odyssey::StrokeEditTests::TestFlags)
/** A compose draws the stroke over the committed pixels of every marked tile, into the target of the session. */
bool FOdysseyStrokeEditComposeDrawsStrokeOverBaseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    // Not a multiple of the tile size: the tiles of the right and bottom edges are partial.
    const FIntPoint Size(100, 70);
    constexpr int32 StrokeSeed = 2;
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Unlocked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, StrokeSeed);
    const FOdysseyBlendSettings Normal;
    const bool bComposed = Fixture->Edit->Compose(*Stroke, nullptr, Normal);
    TestTrue(TEXT("Compose the stroke"), bComposed);
    const bool bPendingAfterCompose = Fixture->Edit->HasPendingTiles();
    TestFalse(TEXT("Every marked tile of a small canvas is composed at once"), bPendingAfterCompose);
    TArray<FLinearColor> Composed;
    if (!ReadComposedPixels(*this, *Fixture->Edit, Composed))
    {
        return false;
    }

    // The stroke is opaque where it paints and transparent elsewhere: a Normal blend gives its color there, the base elsewhere.
    const int32 NumWrongComposed = CountWrongPixels(Composed, Fixture->Base, *Stroke, StrokeSeed, ESelection::Everywhere, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("The target holds the stroke over the base"), NumWrongComposed, 0);
    Fixture->Edit->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditInvalidateEditedTest, "Odyssey.Imaging.StrokeEdit.InvalidateEditedMarksComposedTiles", Odyssey::StrokeEditTests::TestFlags)
/** Invalidating the edited tiles marks again the tiles a compose composed. */
bool FOdysseyStrokeEditInvalidateEditedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    const FIntPoint Size(100, 70);
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Unlocked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, 2);
    const FOdysseyBlendSettings Normal;
    const bool bComposed = Fixture->Edit->Compose(*Stroke, nullptr, Normal);
    if (!bComposed)
    {
        AddError(TEXT("Cannot compose the stroke: no tile is edited."));
        return false;
    }

    const bool bPendingAfterCompose = Fixture->Edit->HasPendingTiles();
    if (bPendingAfterCompose)
    {
        AddError(TEXT("The compose left marked tiles: marking the edited ones would not show."));
        return false;
    }

    Fixture->Edit->InvalidateEdited();
    const bool bPendingAfterInvalidate = Fixture->Edit->HasPendingTiles();
    TestTrue(TEXT("Invalidating the edited tiles marks them again"), bPendingAfterInvalidate);
    Fixture->Edit->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditCommitWritesTest, "Odyssey.Imaging.StrokeEdit.CommitWritesComposedTiles", Odyssey::StrokeEditTests::TestFlags)
/** A commit writes the composed tiles into the content. */
bool FOdysseyStrokeEditCommitWritesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    // Not a multiple of the tile size: the tiles of the right and bottom edges are partial.
    const FIntPoint Size(100, 70);
    constexpr int32 StrokeSeed = 2;
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Unlocked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, StrokeSeed);
    const FOdysseyBlendSettings Normal;
    const bool bComposed = Fixture->Edit->Compose(*Stroke, nullptr, Normal);
    if (!bComposed)
    {
        AddError(TEXT("Cannot compose the stroke: there is no composed tile to commit."));
        return false;
    }

    const bool bCommitted = Fixture->Edit->Commit(*Stroke, nullptr, Normal);
    TestTrue(TEXT("Commit the stroke"), bCommitted);
    const TArray<FLinearColor> Committed = ReadImage(Fixture->Test->Image.Get(), Size);
    // The stroke is opaque where it paints and transparent elsewhere: a Normal blend gives its color there, the base elsewhere.
    const int32 NumWrongCommitted = CountWrongPixels(Committed, Fixture->Base, *Stroke, StrokeSeed, ESelection::Everywhere, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("The tiles hold the composed pixels"), NumWrongCommitted, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditCommitEndsTest, "Odyssey.Imaging.StrokeEdit.CommitEndsEdit", Odyssey::StrokeEditTests::TestFlags)
/** A stroke edit is no longer active once its commit succeeded. */
bool FOdysseyStrokeEditCommitEndsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    const FIntPoint Size(100, 70);
    // The fixture checks that the edit is active before the commit.
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Unlocked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, 2);
    const FOdysseyBlendSettings Normal;
    const bool bCommitted = Fixture->Edit->Commit(*Stroke, nullptr, Normal);
    if (!bCommitted)
    {
        // A commit that fails ends the edit as well: only a commit that succeeded is the behavior under test.
        AddError(TEXT("Cannot commit the stroke."));
        return false;
    }

    const bool bActiveAfterCommit = Fixture->Edit->IsActive();
    TestFalse(TEXT("A commit ends the edit"), bActiveAfterCommit);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditLockedAlphaTest, "Odyssey.Imaging.StrokeEdit.LockedAlphaKeepsBaseAlpha", Odyssey::StrokeEditTests::TestFlags)
/** A compose into a content whose alpha is locked takes the colors of the stroke and keeps the alpha of the committed pixels. */
bool FOdysseyStrokeEditLockedAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    const FIntPoint Size(100, 70);
    constexpr int32 StrokeSeed = 3;
    // The alpha of the base pattern is partial: a blend of the opaque stroke would make it opaque.
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Locked);
    if (!Fixture)
    {
        return false;
    }

    // Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal (TODO(GPU-tools)); the pixel check below proves the behavior.
    const FOdysseyRasterEditSession& Session = Fixture->Edit->GetSession();
    const bool bLockedKeepsOriginal = Session.PreservesAlpha();
    TestFalse(TEXT("A locked alpha is kept by the compose, not by the session"), bLockedKeepsOriginal);
    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, StrokeSeed);
    const FOdysseyBlendSettings Normal;
    const bool bComposed = Fixture->Edit->Compose(*Stroke, nullptr, Normal);
    TestTrue(TEXT("Compose the stroke into the locked content"), bComposed);
    TArray<FLinearColor> Composed;
    if (!ReadComposedPixels(*this, *Fixture->Edit, Composed))
    {
        return false;
    }

    // Where the opaque stroke paints: its color with the alpha of the base. Elsewhere: the base.
    const int32 NumWrongLocked = CountWrongPixels(Composed, Fixture->Base, *Stroke, StrokeSeed, ESelection::Everywhere, EOdysseyRasterComposeAlpha::KeepBase);
    TestEqual(TEXT("The compose keeps the locked alpha"), NumWrongLocked, 0);
    Fixture->Edit->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditMaskTest, "Odyssey.Imaging.StrokeEdit.MaskKeepsUnselectedPixels", Odyssey::StrokeEditTests::TestFlags)
/** A compose with a selection mask draws the stroke on the selected pixels and keeps the committed pixels elsewhere. */
bool FOdysseyStrokeEditMaskTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    const FIntPoint Size(100, 70);
    constexpr int32 StrokeSeed = 3;
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Unlocked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, StrokeSeed);
    const TSharedRef<::ULIS::FBlock> Mask = CreateSelectionMask(Size, ESelection::RightColumns);
    const FOdysseyBlendSettings Normal;
    const bool bComposed = Fixture->Edit->Compose(*Stroke, &Mask.Get(), Normal);
    TestTrue(TEXT("Compose the stroke with the mask"), bComposed);
    TArray<FLinearColor> Composed;
    if (!ReadComposedPixels(*this, *Fixture->Edit, Composed))
    {
        return false;
    }

    // The mask is 1 or 0 and scales the alpha of the stroke: the opaque stroke replaces the base where it paints a selected
    // pixel, and is transparent on the unselected pixels, which keep the base.
    const int32 NumWrongMasked = CountWrongPixels(Composed, Fixture->Base, *Stroke, StrokeSeed, ESelection::RightColumns, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("The compose keeps the unselected pixels"), NumWrongMasked, 0);
    Fixture->Edit->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditLockedAlphaMaskTest, "Odyssey.Imaging.StrokeEdit.LockedAlphaWithMaskKeepsUnselectedPixels", Odyssey::StrokeEditTests::TestFlags)
/** A compose with a selection mask into a content whose alpha is locked keeps the committed pixels outside the selection, and their alpha inside. */
bool FOdysseyStrokeEditLockedAlphaMaskTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    const FIntPoint Size(100, 70);
    constexpr int32 StrokeSeed = 3;
    // The alpha of the base pattern is partial: a blend of the opaque stroke would make it opaque.
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Locked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, StrokeSeed);
    const TSharedRef<::ULIS::FBlock> Mask = CreateSelectionMask(Size, ESelection::RightColumns);
    const FOdysseyBlendSettings Normal;
    const bool bComposed = Fixture->Edit->Compose(*Stroke, &Mask.Get(), Normal);
    TestTrue(TEXT("Compose the stroke with the mask into the locked content"), bComposed);
    TArray<FLinearColor> Composed;
    if (!ReadComposedPixels(*this, *Fixture->Edit, Composed))
    {
        return false;
    }

    // The mask is 1 or 0 and scales the alpha of the stroke. Where the opaque stroke paints a selected pixel: its color
    // with the alpha of the base. On the unselected pixels the stroke is transparent, and elsewhere it paints nothing: the base.
    const int32 NumWrongLockedMasked = CountWrongPixels(Composed, Fixture->Base, *Stroke, StrokeSeed, ESelection::RightColumns, EOdysseyRasterComposeAlpha::KeepBase);
    TestEqual(TEXT("The compose keeps the locked alpha and the unselected pixels"), NumWrongLockedMasked, 0);
    Fixture->Edit->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditBatchesTest, "Odyssey.Imaging.StrokeEdit.LargeChangeSpreadsOverComposes", Odyssey::StrokeEditTests::TestFlags)
/** A change of many tiles spreads over several composes, which together compose every pixel. */
bool FOdysseyStrokeEditBatchesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    // More tiles than one compose takes.
    const FIntPoint Size = GetLargeCanvasSize();
    constexpr int32 StrokeSeed = 2;
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Unlocked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, StrokeSeed);
    const FOdysseyBlendSettings Normal;
    const TSharedPtr<FOdysseyStrokeEdit> Edit = Fixture->Edit;

    // How many tiles one compose takes is a tuning of the stroke edit: compose until no tile is left, each call composing
    // at least one tile, so that the loop is bounded by the number of tiles.
    const int32 TileSize = Fixture->Test->Image->GetTileSize();
    const int32 TilesX = FMath::DivideAndRoundUp(Size.X, TileSize);
    const int32 TilesY = FMath::DivideAndRoundUp(Size.Y, TileSize);
    const int32 NumTiles = TilesX * TilesY;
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
    TArray<FLinearColor> Composed;
    if (!ReadComposedPixels(*this, *Edit, Composed))
    {
        return false;
    }

    const int32 NumWrongComposed = CountWrongPixels(Composed, Fixture->Base, *Stroke, StrokeSeed, ESelection::Everywhere, EOdysseyRasterComposeAlpha::Blend);
    TestEqual(TEXT("Every batch lands on its tiles"), NumWrongComposed, 0);
    Edit->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyStrokeEditLargeCommitTest, "Odyssey.Imaging.StrokeEdit.CommitComposesEveryPendingTileOfLargeChange", Odyssey::StrokeEditTests::TestFlags)
/** A commit composes every marked tile of a change too large for one compose, then writes every tile into the content. */
bool FOdysseyStrokeEditLargeCommitTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::StrokeEditTests;
    // More tiles than one compose takes, all still marked when the commit begins.
    const FIntPoint Size = GetLargeCanvasSize();
    constexpr int32 StrokeSeed = 2;
    const TSharedPtr<FStrokeEditFixture> Fixture = BeginMarkedStrokeEdit(*this, Size, EContentAlpha::Unlocked);
    if (!Fixture)
    {
        return false;
    }

    const TSharedRef<::ULIS::FBlock> Stroke = CreateBlock(Size, EPattern::Stroke, StrokeSeed);
    const FOdysseyBlendSettings Normal;
    const bool bCommitted = Fixture->Edit->Commit(*Stroke, nullptr, Normal);
    TestTrue(TEXT("A commit composes the marked tiles and writes them"), bCommitted);
    const TArray<FLinearColor> Committed = ReadImage(Fixture->Test->Image.Get(), Size);
    // The stroke is opaque where it paints and transparent elsewhere: a Normal blend gives its color there, the base elsewhere.
    const int32 NumWrongCommitted = CountWrongPixels(Committed, Fixture->Base, *Stroke, StrokeSeed, ESelection::Everywhere, EOdysseyRasterComposeAlpha::Blend);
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
        const bool bPainted = IsPatternStrokePainted(PixelX, PixelY, 2);
        if (bPainted)
        {
            const FLinearColor Painted = StrokeColor(*Stroke, PixelX, PixelY);
            const double Difference = PixelDifference(Painted, Composed[Index], EStepSpace::SRGBEncoded);
            NumWrongPainted += Difference > StepTolerance;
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
