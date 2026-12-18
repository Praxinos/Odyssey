// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageCore.h"
#include "Math/RotationMatrix.h"
#include "Math/ScaleMatrix.h"
#include "Math/TranslationMatrix.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

#include "Editing/OdysseyRasterBlockEdit.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyColorConversionPass.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseyRenderContext.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::TextureCoreTiledImageTests
{
using TextureTests::BeginDisplayOnlyEmptyCurrentLayer;
using TextureTests::ClearLayer;
using TextureTests::CompareImageBytes;
using TextureTests::ComparePixels;
using TextureTests::ComparePreviewAndTiles;
using TextureTests::CountLostOpaqueAlpha;
using TextureTests::CountRenderTextures;
using TextureTests::DimmedOpacity;
using TextureTests::DimmedTolerance;
using TextureTests::EComparedChannels;
using TextureTests::ExpectedPattern;
using TextureTests::ExpectedPatternBytes;
using TextureTests::Formats;
using TextureTests::GetLayerStack;
using TextureTests::LegacyRenderTexture;
using TextureTests::MakeFloatRenderTarget;
using TextureTests::MakePatternLayer;
using TextureTests::MakePatternTexture;
using TextureTests::NotifySRGBPreChange;
using TextureTests::PatternBytesTolerance;
using TextureTests::ReadDisplayedBytes;
using TextureTests::ReadPipeline;
using TextureTests::ReadRenderTarget;
using TextureTests::ReadSourceBytes;
using TextureTests::ReadTiledImage;
using TextureTests::WriteEncodedGray;
using TextureTests::WrittenRect;
constexpr int32 Width = TextureTests::PatternWidth;
constexpr int32 Height = TextureTests::PatternHeight;

/** The area the tests of the edits erase: inside the first tile of the layer, so that an edit touches one tile only. */
const FIntRect ErasedRect(2, 3, 6, 8);
/** The size, in bytes, of a pixel of the working block of an edit of a BGRA8 texture. */
constexpr int32 BGRA8PixelBytes = 4;

/**
 * Begins an edit of the raster layer of a BGRA8 texture made by MakePatternTexture(), erases ErasedRect in its working block and
 * updates it, without committing or ending the edit.
 * @return The active edit, or null, after reporting a test error, when the edit cannot begin.
 */
TSharedPtr<FOdysseyRasterBlockEdit> BeginErasingEdit(FAutomationTestBase& Test, TNotNull<UOdysseyTextureLayerImageRaster*> Layer)
{
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
    if (!Test.TestTrue(TEXT("Begin an edit"), Edit.IsValid()))
    {
        return nullptr;
    }

    const TSharedRef<::ULIS::FBlock>& Block = Edit->GetBlock();
    uint8* const Bits = Block->Bits();
    const int32 ErasedRowBytes = ErasedRect.Width() * BGRA8PixelBytes;
    for (int32 PixelY = ErasedRect.Min.Y; PixelY < ErasedRect.Max.Y; ++PixelY)
    {
        const int32 FirstPixel = PixelY * Width + ErasedRect.Min.X;
        FMemory::Memzero(Bits + FirstPixel * BGRA8PixelBytes, ErasedRowBytes);
    }
    Edit->Update({ ErasedRect });
    return Edit;
}

/**
 * Returns the bytes a BGRA8 pattern texture must display once ErasedRect is erased in its layer.
 * Derived from the fixture, not from a render: the bytes of the pattern of MakePatternTexture(), with the pixels of ErasedRect
 * fully transparent, as BeginErasingEdit() zeroes the four bytes of each of them.
 */
TArray<FColor> ExpectedErasedPatternBytes()
{
    TArray<FColor> Bytes = ExpectedPatternBytes();
    for (int32 PixelY = ErasedRect.Min.Y; PixelY < ErasedRect.Max.Y; ++PixelY)
    {
        for (int32 PixelX = ErasedRect.Min.X; PixelX < ErasedRect.Max.X; ++PixelX)
        {
            Bytes[PixelY * Width + PixelX] = FColor(0, 0, 0, 0);
        }
    }
    return Bytes;
}

/**
 * Returns the pixels a BGRA8 pattern layer must hold once a write replaced the pixels of an area by one color, and the precision
 * of the format.
 * Derived from the fixture, not from a render: the pattern of MakePatternTexture(), with every pixel of the area set to the color.
 * @param Area The written area, inside the canvas.
 * @param Color The linear color the write stores in each pixel of the area.
 */
TArray<FLinearColor> ExpectedPatternWithColor(FIntRect Area, FLinearColor Color, float& OutTolerance)
{
    TArray<FLinearColor> Pixels = ExpectedPattern(TSF_BGRA8, OutTolerance);
    for (int32 PixelY = Area.Min.Y; PixelY < Area.Max.Y; ++PixelY)
    {
        for (int32 PixelX = Area.Min.X; PixelX < Area.Max.X; ++PixelX)
        {
            Pixels[PixelY * Width + PixelX] = Color;
        }
    }
    return Pixels;
}

/**
 * Returns the pixels a BGRA8 pattern layer whose alpha is locked must hold once transparent pixels are written into an area, and
 * the precision of the format.
 * Derived from the fixture, not from a render: the pattern of MakePatternTexture(), whose alpha the lock keeps, with the colors of
 * the area replaced by the black of the transparent pixels. Colors are not premultiplied by alpha.
 * @param Area The written area, inside the canvas.
 */
TArray<FLinearColor> ExpectedPatternWithLockedTransparency(FIntRect Area, float& OutTolerance)
{
    TArray<FLinearColor> Pixels = ExpectedPattern(TSF_BGRA8, OutTolerance);
    for (int32 PixelY = Area.Min.Y; PixelY < Area.Max.Y; ++PixelY)
    {
        for (int32 PixelX = Area.Min.X; PixelX < Area.Max.X; ++PixelX)
        {
            FLinearColor& Pixel = Pixels[PixelY * Width + PixelX];
            Pixel = FLinearColor(0.0f, 0.0f, 0.0f, Pixel.A);
        }
    }
    return Pixels;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerLegacyMigrationTest, "Odyssey.Texture.TiledImage.LegacyMigration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Layers saved before the tiled image storage hold their pixels in a render texture, moved into the tiled image after loading.
 * Remove with the legacy "Texture" UPROPERTY of UOdysseyTextureLayerImageRaster and FOdysseyRasterContent::MigrateLegacy(),
 * once projects are converted by OdysseyTiledImageMigration.
 */
bool FOdysseyTextureLayerLegacyMigrationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    FObjectProperty* TextureProperty = FindFProperty<FObjectProperty>(UOdysseyTextureLayerImageRaster::StaticClass(), TEXT("Texture"));
    if (!TestNotNull(TEXT("Render texture property"), TextureProperty))
    {
        return false;
    }
    for (ETextureSourceFormat Format : Formats)
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, Format);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
        ClearLayer(Layer);

        // Recreate the state of a loaded legacy layer: its pixels are only in its render texture.
        UTexture2D* LegacyTexture = MakePatternTexture(Layer, Format);
        TextureProperty->SetObjectPropertyValue_InContainer(Layer, LegacyTexture);
        Layer->PostLoad();

        TestNull(TEXT("Migration discards the render texture"), LegacyRenderTexture(Layer));
        float Tolerance = 0.0f;
        const TArray<FLinearColor> Pattern = ExpectedPattern(Format, Tolerance);
        const UOdysseyTiledImage* MigratedImage = Layer->GetTiledImage();
        if (!TestNotNull(TEXT("Migration moves the pixels into a tiled image"), MigratedImage))
        {
            return false;
        }
        const TArray<FLinearColor> MigratedPixels = ReadTiledImage(MigratedImage);
        ComparePixels(*this, TEXT("Migrated image"), Pattern, MigratedPixels, Tolerance);
        ComparePixels(*this, TEXT("Migrated layer"), Pattern, ReadPipeline(Layer), Tolerance);
        ComparePreviewAndTiles(*this, Layer, {Layer}, Tolerance);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerTiledPipelineTest, "Odyssey.Texture.TiledImage.RDGPipeline",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The tiles render exactly as the uncommitted edits did, under transforms and in a blended stack. */
bool FOdysseyTextureLayerTiledPipelineTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    for (ETextureSourceFormat Format : Formats)
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, Format);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
        const float Tolerance = 0.0001f;
        ComparePreviewAndTiles(*this, Layer, {Layer}, Tolerance);
        ComparePreviewAndTiles(*this, Layer, {Layer}, Tolerance, FIntRect(1, 3, 70, 65), FIntRect(4, 1, 64, 60));
        ComparePreviewAndTiles(*this, Layer, {Layer}, Tolerance, FIntRect(0, 0, Width, Height), FIntRect(0, 0, Width, Height),
            FScaleMatrix(FVector(1.25, 0.8, 1)) * FRotationMatrix(FRotator(0, 17, 0)) * FTranslationMatrix(FVector(3, 2, 0)));

        UOdysseyLayerStack* Stack = Layer->GetLayerStack();
        UOdysseyTextureLayerImageRaster* Top = CastChecked<UOdysseyTextureLayerImageRaster>(Stack->AddLayer(
            UOdysseyTextureLayerImageRaster::StaticClass()));
        TSharedPtr<ULIS::FBlock> Pixels = Odyssey::RasterContentBlocks::ReadBlock(Layer->GetRasterContent());
        if (TestTrue(TEXT("Read the layer pixels"), Pixels.IsValid()))
        {
            Odyssey::RasterContentBlocks::WriteBlock(Top->GetRasterContent(), *Pixels, { FIntRect(0, 0, Width, Height) });
        }
        Top->SetOpacity(0.63f);
        for (EOdysseyBlendMode Mode : {EOdysseyBlendMode::Normal, EOdysseyBlendMode::Multiply, EOdysseyBlendMode::Screen})
        {
            Top->SetBlendMode(Mode);
            Top->SetInheritsAlpha(false);
            ComparePreviewAndTiles(*this, Stack->GetLayerRoot(), {Layer, Top}, Tolerance);
            Top->SetInheritsAlpha(true);
            ComparePreviewAndTiles(*this, Stack->GetLayerRoot(), {Layer, Top}, Tolerance);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerUncommittedEditTest, "Odyssey.Texture.TiledImage.UncommittedEditIsPreviewOnly",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The uncommitted pixels of an edit are rendered by the layer as a view does, whereas its tiles keep their pixels. */
bool FOdysseyTextureLayerUncommittedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    const UOdysseyTiledImage* Image = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), Image))
    {
        return false;
    }
    // The pixels of the tiles themselves, rendered without the edit sessions.
    const TArray<FLinearColor> TilePixelsBefore = ReadTiledImage(Image);

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, Layer);
    if (!Edit)
    {
        return false;
    }

    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    const TArray<FLinearColor> TilePixelsDuringEdit = ReadTiledImage(Image);
    ComparePixels(*this, TEXT("Uncommitted edits leave the tiles unchanged"), TilePixelsBefore, TilePixelsDuringEdit, 0.0f);
    ComparePixels(*this, TEXT("The tiles hold the pattern during the edit"), Pattern, TilePixelsDuringEdit, Tolerance);
    // BeginErasingEdit() zeroes the four bytes of each pixel of ErasedRect: the pattern, with that area transparent.
    const TArray<FLinearColor> ErasedPattern = ExpectedPatternWithColor(ErasedRect, FLinearColor::Transparent, Tolerance);
    const TArray<FLinearColor> Interactive = ReadPipeline(Layer);
    ComparePixels(*this, TEXT("Uncommitted edits are rendered"), ErasedPattern, Interactive, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerCommittedEditTest, "Odyssey.Texture.TiledImage.CommitWritesEditIntoTouchedTile",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Committing an edit ends it and writes its pixels into the tile it touched: the tiles and the layer hold the edited pixels. */
bool FOdysseyTextureLayerCommittedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    const UOdysseyTiledImage* Image = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), Image))
    {
        return false;
    }

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, Layer);
    if (!Edit)
    {
        return false;
    }

    // ErasedRect lies inside the first tile, which is whole: the tiles are smaller than the canvas.
    const int32 TileSize = Image->GetTileSize();
    const FIntRect FirstTile(0, 0, TileSize, TileSize);
    const TArray<FIntRect> EditedRects = Edit->GetEditedRects();
    if (TestEqual(TEXT("The edit remembers one area to commit"), EditedRects.Num(), 1))
    {
        TestTrue(TEXT("The edit commits the touched tile only"), EditedRects[0] == FirstTile);
    }
    const TArray<FLinearColor> Interactive = ReadPipeline(Layer);

    const bool bCommitted = Edit->Commit();
    TestTrue(TEXT("Commit the edit"), bCommitted);
    const bool bStillActive = Edit->IsActive();
    TestFalse(TEXT("A commit ends the edit"), bStillActive);

    float Tolerance = 0.0f;
    // BeginErasingEdit() zeroes the four bytes of each pixel of ErasedRect: the pattern, with that area transparent.
    const TArray<FLinearColor> ErasedPattern = ExpectedPatternWithColor(ErasedRect, FLinearColor::Transparent, Tolerance);
    const TArray<FLinearColor> Committed = ReadPipeline(Layer);
    ComparePixels(*this, TEXT("Committed tiles render the edit"), Interactive, Committed, 0.0001f);
    ComparePixels(*this, TEXT("The layer renders the committed edit"), ErasedPattern, Committed, Tolerance);
    const TArray<FLinearColor> TilePixelsAfterCommit = ReadTiledImage(Image);
    ComparePixels(*this, TEXT("The tiles hold the committed edit"), ErasedPattern, TilePixelsAfterCommit, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerEndedEditTest, "Odyssey.Texture.TiledImage.EndedEditIsDiscarded",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Ending an edit without committing it discards its pixels: the tiles keep their pixels and the layer renders them again. */
bool FOdysseyTextureLayerEndedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    const UOdysseyTiledImage* Image = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), Image))
    {
        return false;
    }
    const TArray<FLinearColor> TilePixelsBefore = ReadTiledImage(Image);
    const TArray<FLinearColor> RenderBefore = ReadPipeline(Layer);

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, Layer);
    if (!Edit)
    {
        return false;
    }
    Edit->End();

    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    const TArray<FLinearColor> TilePixelsAfterEnd = ReadTiledImage(Image);
    ComparePixels(*this, TEXT("Aborted edits leave the tiles unchanged"), TilePixelsBefore, TilePixelsAfterEnd, 0.0f);
    ComparePixels(*this, TEXT("The tiles hold the pattern after the ended edit"), Pattern, TilePixelsAfterEnd, Tolerance);
    // The render shows the active edit sessions, as a view does: an ended edit must not be among them.
    const TArray<FLinearColor> RenderAfterEnd = ReadPipeline(Layer);
    ComparePixels(*this, TEXT("Aborted edits are not rendered"), RenderBefore, RenderAfterEnd, 0.0001f);
    ComparePixels(*this, TEXT("The layer renders the pattern after the ended edit"), Pattern, RenderAfterEnd, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerRenderFunctionSnapshotTest, "Odyssey.Texture.TiledImage.RenderFunctionKeepsTilesAfterLaterCommit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A render function built from the tiled image of a layer renders the tiles it captured, even when an edit is committed
 * into the image before it runs, as queued rendering needs.
 * Remove once the tests of OdysseyImaging hold Odyssey.Imaging.TiledImage.RenderFunctionKeepsTilesAfterLaterCopy:
 * this logic belongs to UOdysseyTiledImage::BuildRenderFunction() and involves no layer.
 */
bool FOdysseyTextureLayerRenderFunctionSnapshotTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    const UOdysseyTiledImage* Image = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), Image))
    {
        return false;
    }
    // Keep a render snapshot alive while changing the image, as queued rendering does.
    UOdysseyTiledImage::FRenderFunction Snapshot = Image->BuildRenderFunction(FIntRect(0, 0, Width, Height));
    const TArray<FLinearColor> BeforePixels = ReadPipeline(Layer);

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, Layer);
    if (!Edit)
    {
        return false;
    }
    const bool bCommitted = Edit->Commit();
    TestTrue(TEXT("Commit the edit"), bCommitted);

    TStrongObjectPtr<UTextureRenderTarget2D> SnapshotTarget = MakeFloatRenderTarget(FIntPoint(Width, Height));
    ENQUEUE_RENDER_COMMAND(OdysseyTextureTestSnapshot)(
        [SnapshotTarget, Snapshot = MoveTemp(Snapshot)](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder Graph(RHICmdList);
            FTextureRenderTargetResource* const Resource = SnapshotTarget->GetRenderTargetResource();
            FRDGTextureRef Destination = Resource->GetRenderTargetTexture(Graph);
            AddClearRenderTargetPass(Graph, Destination, FLinearColor::Transparent);
            Snapshot(Graph, Destination, FIntPoint::ZeroValue);
            Graph.Execute();
        });
    const TArray<FLinearColor> SnapshotPixels = ReadRenderTarget(SnapshotTarget.Get());
    ComparePixels(*this, TEXT("Prepared RDG snapshot is not changed by a later commit"), BeforePixels, SnapshotPixels, 0.0001f);
    // The snapshot was built before the edit: it must render the pattern of the fixture, without the erased area.
    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    ComparePixels(*this, TEXT("Prepared RDG snapshot renders the pixels it was built with"), Pattern, SnapshotPixels, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerStackPreviewTest, "Odyssey.Texture.TiledImage.StackPreview",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * While the texture is edited, its displayed pixels show the uncommitted edits through the view preview,
 * whereas its source, which is saved, holds the committed pixels only.
 */
bool FOdysseyTextureLayerStackPreviewTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    UOdysseyTextureLayerStack* Stack = CastChecked<UOdysseyTextureLayerStack>(Layer->GetLayerStack());
    Stack->SetTextureUpdateMode(EOdysseyTexture2DUpdateMode::Instantaneous);
    Stack->ActivateTextureFastUpdate();
    FOdysseyRasterEditPreview Preview(MakeShared<FOdysseyRenderPreview>());
    Stack->SetRenderPreview(Preview.GetPreview());
    ON_SCOPE_EXIT { Stack->InactivateTextureFastUpdate(); };

    // The expected bytes come from the fixture, not from a render. The source, which holds the committed pixels only, is the
    // pattern. The displayed texture is the pattern too, then, once the edit erased ErasedRect, the pattern with that area
    // fully transparent, where the colors are not compared.
    const TArray<FColor> PatternBytes = ExpectedPatternBytes();
    const TArray<FColor> ErasedBytes = ExpectedErasedPatternBytes();
    const TArray<FColor> DisplayedBeforeEdit = ReadDisplayedBytes(Stack);
    CompareImageBytes(*this, TEXT("The displayed texture shows the pattern before the edit"), PatternBytes, DisplayedBeforeEdit,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, Layer);
    if (!Edit)
    {
        return false;
    }
    TestTrue(TEXT("An edit session shows the uncommitted edits"), Preview.GetPreview()->GetContext().Overrides.Contains(Layer->GetRenderingId()));
    const TArray<FColor> DisplayedDuringEdit = ReadDisplayedBytes(Stack);
    CompareImageBytes(*this, TEXT("The displayed texture shows the uncommitted edits"), ErasedBytes, DisplayedDuringEdit,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);

    // A property change of the texture writes its source too, which must not hold the uncommitted edits either.
    if (!NotifySRGBPreChange(*this, Texture.Get()))
    {
        return false;
    }
    const TArray<FColor> SourceAfterChange = ReadSourceBytes(Texture.Get());
    CompareImageBytes(*this, TEXT("A property change writes the committed pixels into the texture source"), PatternBytes, SourceAfterChange,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);
    const TArray<FColor> DisplayedAfterChange = ReadDisplayedBytes(Stack);
    CompareImageBytes(*this, TEXT("The displayed texture still shows the uncommitted edits"), ErasedBytes, DisplayedAfterChange,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);

    // Leaving the edition writes the texture source, which must not hold the uncommitted edits.
    Stack->InactivateTextureFastUpdate();
    const TArray<FColor> SourceAfterEdition = ReadSourceBytes(Texture.Get());
    CompareImageBytes(*this, TEXT("The texture source holds the committed pixels"), PatternBytes, SourceAfterEdition,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);
    Stack->ActivateTextureFastUpdate();
    Stack->SetRenderPreview(Preview.GetPreview());

    Edit->Commit();
    TestFalse(TEXT("The commit ends the edit session"), Preview.GetPreview()->GetContext().Overrides.Contains(Layer->GetRenderingId()));
    const TArray<FColor> DisplayedAfterCommit = ReadDisplayedBytes(Stack);
    CompareImageBytes(*this, TEXT("The displayed texture shows the committed edits"), ErasedBytes, DisplayedAfterCommit,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerEditAlphaLockTest, "Odyssey.Texture.TiledImage.EditAlphaLock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * While the alpha of a layer is locked, its edits change colors only: the views and the tiles keep the alpha of the layer.
 * Remove with FOdysseyRasterBlockEdit and RasterContentBlocks::BeginBlockEdit().
 */
bool FOdysseyTextureLayerEditAlphaLockTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());

    TSharedPtr<FOdysseyRasterBlockEdit> Unlocked = Odyssey::RasterContentBlocks::BeginBlockEdit(Layer->GetRasterContent());
    if (!TestTrue(TEXT("Begin an edit"), Unlocked.IsValid()))
    {
        return false;
    }
    TestFalse(TEXT("An edit of an unlocked layer edits alpha"), Unlocked->GetSession().PreservesAlpha());
    Unlocked->End();

    Layer->SetIsAlphaLocked(true);
    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Layer->GetRasterContent());
    if (!TestTrue(TEXT("Begin an edit of the locked layer"), Edit.IsValid()))
    {
        return false;
    }
    TestTrue(TEXT("An edit of a locked layer preserves alpha"), Edit->GetSession().PreservesAlpha());

    // The fixture is opaque at (3, 4) and half transparent at (5, 4). The block holds BGRA8 linear colors.
    const FIntPoint Erased(3, 4);
    const FIntPoint Painted(5, 4);
    uint8* Bits = Edit->GetBlock()->Bits();
    FMemory::Memzero(Bits + (Erased.Y * Width + Erased.X) * 4, 4);
    uint8* PaintedPixel = Bits + (Painted.Y * Width + Painted.X) * 4;
    PaintedPixel[0] = 0;
    PaintedPixel[1] = 0;
    PaintedPixel[2] = 255;
    PaintedPixel[3] = 255;
    Edit->Update({ FIntRect(Erased.X, Erased.Y, Painted.X + 1, Painted.Y + 1) });

    // The expected image comes from the fixture and from the bytes written above, not from a render: the pattern, whose alpha the
    // lock keeps, with the colors the edit wrote. The erased pixel, opaque in the pattern, is black; the painted pixel, half
    // transparent in the pattern, is red; no other pixel changes.
    float Tolerance = 0.0f;
    TArray<FLinearColor> LockedPattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    LockedPattern[Erased.Y * Width + Erased.X] = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
    LockedPattern[Painted.Y * Width + Painted.X] = FLinearColor(1.0f, 0.0f, 0.0f, 0.5f);
    const TArray<FLinearColor> UncommittedPixels = ReadPipeline(Layer);
    ComparePixels(*this, TEXT("Uncommitted edit: the layer keeps its alpha and only the edited colors change"), LockedPattern, UncommittedPixels,
        Tolerance);
    TestTrue(TEXT("Commit the edit"), Edit->Commit());

    const UOdysseyTiledImage* CommittedImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The committed layer holds a tiled image"), CommittedImage))
    {
        return false;
    }
    const TArray<FLinearColor> CommittedPixels = ReadTiledImage(CommittedImage);
    ComparePixels(*this, TEXT("Committed tiles: the layer keeps its alpha and only the edited colors change"), LockedPattern, CommittedPixels,
        Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerDetachedTest, "Odyssey.Texture.TiledImage.DetachedLayerHasNoPixels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A raster layer that belongs to no layer stack has no tiled image and no pixels. */
bool FOdysseyTextureLayerDetachedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    TStrongObjectPtr<UOdysseyTextureLayerImageRaster> Detached(NewObject<UOdysseyTextureLayerImageRaster>());
    TestNull(TEXT("Detached layer has no image"), Detached->GetTiledImage());
    TestFalse(TEXT("Detached layer has no pixels"), Odyssey::RasterContentBlocks::ReadBlock(Detached->GetRasterContent()).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerStackCreationTest, "Odyssey.Texture.TiledImage.StackCreationStoresTexturePixels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Creating the layer stack of a texture stores the pixels of the texture in the tiled image of its raster layer, which renders them. */
bool FOdysseyTextureLayerStackCreationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (ETextureSourceFormat Format : Formats)
    {
        UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, Format);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
        const UOdysseyTiledImage* Image = Layer->GetTiledImage();
        if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), Image))
        {
            return false;
        }
        TestNull(TEXT("Raster layer has no render texture"), LegacyRenderTexture(Layer));
        TestEqual(TEXT("Raster layer owns no texture"), CountRenderTextures(Layer), 0);

        float Tolerance = 0.0f;
        const TArray<FLinearColor> Pattern = ExpectedPattern(Format, Tolerance);
        ComparePixels(*this, TEXT("Layer renders the texture"), Pattern, ReadPipeline(Layer), Tolerance);
        const TArray<FLinearColor> ImagePixels = ReadTiledImage(Image);
        ComparePixels(*this, TEXT("Image holds the texture"), Pattern, ImagePixels, Tolerance);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerCommittedClearTest, "Odyssey.Texture.TiledImage.CommittedClearReplacesTiles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Clearing a layer by writing transparent pixels replaces its tiles: the layer renders transparent pixels. */
bool FOdysseyTextureLayerCommittedClearTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (ETextureSourceFormat Format : Formats)
    {
        UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, Format);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
        const UOdysseyTiledImage* Image = Layer->GetTiledImage();
        if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), Image))
        {
            return false;
        }

        ClearLayer(Layer);
        const TArray<FLinearColor> Cleared = ReadPipeline(Layer);
        TArray<FLinearColor> Transparent;
        Transparent.Init(FLinearColor::Transparent, Width * Height);
        ComparePixels(*this, TEXT("Committed clear"), Transparent, Cleared, KINDA_SMALL_NUMBER);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerDuplicateTest, "Odyssey.Texture.TiledImage.DuplicateOwnsSeparateImage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The raster layer of a duplicated texture owns its own tiled image, which renders the pixels of the original. */
bool FOdysseyTextureLayerDuplicateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (ETextureSourceFormat Format : Formats)
    {
        UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, Format);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
        const UOdysseyTiledImage* Image = Layer->GetTiledImage();
        if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), Image))
        {
            return false;
        }
        float Tolerance = 0.0f;
        const TArray<FLinearColor> Pattern = ExpectedPattern(Format, Tolerance);

        TStrongObjectPtr<UTexture2D> Duplicate(DuplicateObject<UTexture2D>(Texture.Get(), TransientPackage));
        UOdysseyTextureLayerStack* const DuplicateStack = GetLayerStack(Duplicate.Get());
        UOdysseyLayer* const DuplicateCurrentLayer = DuplicateStack->GetCurrentLayer();
        UOdysseyTextureLayerImageRaster* DuplicateLayer = CastChecked<UOdysseyTextureLayerImageRaster>(DuplicateCurrentLayer);
        TestTrue(TEXT("Duplicate owns a separate image"), DuplicateLayer->GetTiledImage() != Image);
        ComparePixels(*this, TEXT("Duplicate renders the same pixels"), Pattern, ReadPipeline(DuplicateLayer), Tolerance);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentReadTest, "Odyssey.Texture.TiledImage.ContentRead",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Users other than tools read the content into a render target, which receives the pixels as the tiles hold them. */
bool FOdysseyTextureLayerContentReadTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    const UOdysseyTiledImage* OriginalImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), OriginalImage))
    {
        return false;
    }

    // Read into a float render target, which keeps every value when read back as linear colors.
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeFloatRenderTarget(FIntPoint(Width, Height));
    if (!TestTrue(TEXT("Read the content"), Content.Read(*Target, FIntRect(0, 0, Width, Height), FIntPoint::ZeroValue)))
    {
        return false;
    }
    const TArray<FLinearColor> Read = ReadRenderTarget(Target.Get());
    // The expected image comes from the fixture, not from a render of the tiles: the pattern of MakePatternTexture(), within the
    // rounding of its 8-bit storage.
    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    ComparePixels(*this, TEXT("The content is read as it is held"), Pattern, Read, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentWriteTest, "Odyssey.Texture.TiledImage.ContentWriteDecodesColors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A write of encoded colors decodes them into the linear colors of the content, in the written area only. */
bool FOdysseyTextureLayerContentWriteTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    if (!TestTrue(TEXT("OpenColorIO converts between linear and sRGB encoded colors"), FOdysseyColorConversions::IsAvailable()))
    {
        return false;
    }
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    const UOdysseyTiledImage* OriginalImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), OriginalImage))
    {
        return false;
    }

    const bool bWritten = WriteEncodedGray(Content);
    TestTrue(TEXT("Write a render target"), bWritten);

    // The expected image comes from the fixture and from the written color, not from a render: the pattern, with WrittenRect
    // holding the opaque linear gray the sRGB encoded gray 0.5 decodes to. The sRGB curve of the engine gives it for the byte 128
    // (0.502 encoded, 0.2159 linear), which is within the rounding of the 8-bit storage of the decoded 0.5 (0.2140, stored 0.2157).
    const float Decoded = FLinearColor::FromSRGBColor(FColor(128, 128, 128)).R;
    float Tolerance = 0.0f;
    const TArray<FLinearColor> WrittenPattern = ExpectedPatternWithColor(WrittenRect, FLinearColor(Decoded, Decoded, Decoded, 1.0f), Tolerance);
    const UOdysseyTiledImage* WrittenImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The written layer holds a tiled image"), WrittenImage))
    {
        return false;
    }
    const TArray<FLinearColor> Tiles = ReadTiledImage(WrittenImage);
    ComparePixels(*this, TEXT("Written colors are decoded in the written area and the other pixels are kept"), WrittenPattern, Tiles, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentWriteEndsEditTest, "Odyssey.Texture.TiledImage.ContentWriteEndsActiveEdit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A write ends the active edit of the content, which started from the pixels the write replaces. */
bool FOdysseyTextureLayerContentWriteEndsEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();

    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
    if (!WriteEncodedGray(Content))
    {
        AddError(TEXT("Cannot write a render target into the content."));
        return false;
    }

    if (TestTrue(TEXT("Begin an edit before the write"), Edit.IsValid()))
    {
        TestFalse(TEXT("A write ends the active edit"), Edit->IsActive());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentWriteAlphaLockTest, "Odyssey.Texture.TiledImage.ContentWriteKeepsLockedAlpha",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** While the alpha of a layer is locked, a write keeps the alpha of the content: writing transparent pixels only changes colors. */
bool FOdysseyTextureLayerContentWriteAlphaLockTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    const UOdysseyTiledImage* OriginalImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), OriginalImage))
    {
        return false;
    }

    Layer->SetIsAlphaLocked(true);
    TStrongObjectPtr<UTextureRenderTarget2D> Transparent(Content.CreateRenderTarget());
    const bool bWritten = Content.Write(*Transparent, { WrittenRect });
    TestTrue(TEXT("Write transparent pixels"), bWritten);
    const UOdysseyTiledImage* LockedImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The locked layer holds a tiled image"), LockedImage))
    {
        return false;
    }
    const TArray<FLinearColor> Tiles = ReadTiledImage(LockedImage);
    // The pixels of WrittenRect are black with the alpha of the pattern; no other pixel changes.
    float Tolerance = 0.0f;
    const TArray<FLinearColor> LockedPattern = ExpectedPatternWithLockedTransparency(WrittenRect, Tolerance);
    ComparePixels(*this, TEXT("A locked alpha is kept and colors are written in the written area only"), LockedPattern, Tiles, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentBlockFormatTest, "Odyssey.Texture.TiledImage.ContentBlocksConvertFormats",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Blocks written into the content and read from it are converted to the format the layer expects.
 * Remove with RasterContentBlocks::WriteBlock() and RasterContentBlocks::ReadBlock().
 */
bool FOdysseyTextureLayerContentBlockFormatTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();

    ULIS::FBlock Gray(Width, Height, ULIS::Format_RGBAF);
    float* const Bits = reinterpret_cast<float*>(Gray.Bits());
    for (int32 Index = 0; Index < Width * Height; ++Index)
    {
        float* Pixel = Bits + Index * 4;
        Pixel[0] = 0.25f;
        Pixel[1] = 0.25f;
        Pixel[2] = 0.25f;
        Pixel[3] = 1.0f;
    }
    const bool bWritten = Odyssey::RasterContentBlocks::WriteBlock(Content, Gray, { WrittenRect });
    TestTrue(TEXT("Write a block of another format"), bWritten);
    // The conversion of the block to 8 bits truncates values, as the raster block did.
    const float TruncationTolerance = 1.0f / 255.0f + 0.0001f;
    const UOdysseyTiledImage* BlockImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The layer written with a block holds a tiled image"), BlockImage))
    {
        return false;
    }
    const TArray<FLinearColor> Tiles = ReadTiledImage(BlockImage);
    // The expected image comes from the fixture and from the block filled above, not from a render: the pattern, with WrittenRect
    // holding the gray of the block. The precision of the truncation, wider than the rounding of the pattern, applies to the
    // whole image.
    float PatternTolerance = 0.0f;
    const TArray<FLinearColor> BlockPattern = ExpectedPatternWithColor(WrittenRect, FLinearColor(0.25f, 0.25f, 0.25f, 1.0f), PatternTolerance);
    ComparePixels(*this, TEXT("Block colors are written in the written area and the other pixels are kept"), BlockPattern, Tiles,
        TruncationTolerance);
    TSharedPtr<ULIS::FBlock> Block = Odyssey::RasterContentBlocks::ReadBlock(Content);
    if (TestTrue(TEXT("Read a block"), Block.IsValid()))
    {
        // The layer of a BGRA8 texture holds BGRA8 pixels.
        const ULIS::eFormat BlockFormat = Block->Format();
        TestTrue(TEXT("Blocks are read in the format the layer expects"), BlockFormat == ULIS::Format_BGRA8);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentClearEndsEditTest, "Odyssey.Texture.TiledImage.ContentClearEndsActiveEdit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Without a locked alpha, a clear ends the active edit of the content. */
bool FOdysseyTextureLayerContentClearEndsEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();

    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
    if (!Content.Clear())
    {
        AddError(TEXT("Cannot clear the content."));
        return false;
    }

    if (TestTrue(TEXT("Begin an edit before the clear"), Edit.IsValid()))
    {
        TestFalse(TEXT("A clear ends the active edit"), Edit->IsActive());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentClearNoSessionTest, "Odyssey.Texture.TiledImage.ContentClearBeginsNoEditSession",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Without a locked alpha, a clear of an edited content begins no edit session, which would read the tiles first. */
bool FOdysseyTextureLayerContentClearNoSessionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
    if (!TestTrue(TEXT("Begin an edit before the clear"), Edit.IsValid()))
    {
        return false;
    }

    int32 SessionChanges = 0;
    FOdysseyRasterEditSession::FOnActiveSessionsChanged& SessionsChanged = FOdysseyRasterEditSession::OnActiveSessionsChanged();
    const FDelegateHandle SessionsHandle = SessionsChanged.AddLambda(
        [&SessionChanges]() -> void
        {
            ++SessionChanges;
        });
    ON_SCOPE_EXIT
    {
        SessionsChanged.Remove(SessionsHandle);
    };

    if (!Content.Clear())
    {
        AddError(TEXT("Cannot clear the content."));
        return false;
    }

    // The broadcasts of OnActiveSessionsChanged() are the only observable proof that the clear does not read the tiles
    // through an edit session, which it must not do: reading them back would copy the whole layer.
    TestEqual(TEXT("Ending the edit is the only session change: the clear begins none"), SessionChanges, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentClearTest, "Odyssey.Texture.TiledImage.ContentClearRemovesTiles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Without a locked alpha, a clear removes the tiles: the content holds transparent pixels. */
bool FOdysseyTextureLayerContentClearTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();

    TestTrue(TEXT("Clear the content"), Content.Clear());
    const UOdysseyTiledImage* ClearedImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The cleared layer holds a tiled image"), ClearedImage))
    {
        return false;
    }
    TestEqual(TEXT("A clear removes the tiles"), ClearedImage->GetTileBounds().Area(), 0);
    TArray<FLinearColor> Transparent;
    Transparent.Init(FLinearColor::Transparent, Width * Height);
    const TArray<FLinearColor> ClearedPixels = ReadTiledImage(ClearedImage);
    ComparePixels(*this, TEXT("Cleared content"), Transparent, ClearedPixels, 0.0001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentClearAlphaLockTest, "Odyssey.Texture.TiledImage.ContentClearKeepsLockedAlpha",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** While the alpha of a layer is locked, a clear keeps the alpha of the content: it only clears colors. */
bool FOdysseyTextureLayerContentClearAlphaLockTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    const UOdysseyTiledImage* OriginalImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("Layer stores its pixels in a tiled image"), OriginalImage))
    {
        return false;
    }

    Layer->SetIsAlphaLocked(true);
    TestTrue(TEXT("Clear the content with a locked alpha"), Content.Clear());
    const UOdysseyTiledImage* LockedImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The locked layer holds a tiled image"), LockedImage))
    {
        return false;
    }
    const TArray<FLinearColor> Tiles = ReadTiledImage(LockedImage);
    // Every pixel of the canvas is black with the alpha of the pattern.
    float Tolerance = 0.0f;
    const TArray<FLinearColor> ClearedPattern = ExpectedPatternWithLockedTransparency(FIntRect(0, 0, Width, Height), Tolerance);
    ComparePixels(*this, TEXT("A locked alpha is kept and colors are cleared"), ClearedPattern, Tiles, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerStackDisplayOnlyCurrentLayerTest, "Odyssey.Texture.TiledImage.DisplayOnlyCurrentLayerDimsDisplayedTexture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** While the texture is edited with "display only current layer" on, its displayed pixels dim the other layers. */
bool FOdysseyTextureLayerStackDisplayOnlyCurrentLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerStack* const Stack = BeginDisplayOnlyEmptyCurrentLayer(Texture.Get());
    ON_SCOPE_EXIT
    {
        Stack->InactivateTextureFastUpdate();
    };

    // Derived from the fixture, not from a render: the only visible pixels are the pattern of the other layer, whose alpha is
    // multiplied by the opacity the other layers are dimmed to. The current layer, empty, adds nothing.
    const TArray<FColor> DimmedBytes = ExpectedPatternBytes(DimmedOpacity);
    const TArray<FColor> Displayed = ReadDisplayedBytes(Stack);
    CompareImageBytes(*this, TEXT("The displayed texture dims the other layers"), DimmedBytes, Displayed, DimmedTolerance, DimmedTolerance, EComparedChannels::Alpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerStackDisplayOnlyCurrentLayerPropertyChangeTest,
    "Odyssey.Texture.TiledImage.DisplayOnlyCurrentLayerPropertyChangeWritesUndimmedSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * While the texture is edited with "display only current layer" on, a change of one of its properties writes the undimmed pixels
 * into its source, whereas its displayed pixels still dim the other layers.
 */
bool FOdysseyTextureLayerStackDisplayOnlyCurrentLayerPropertyChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerStack* const Stack = BeginDisplayOnlyEmptyCurrentLayer(Texture.Get());
    ON_SCOPE_EXIT
    {
        Stack->InactivateTextureFastUpdate();
    };

    if (!NotifySRGBPreChange(*this, Texture.Get()))
    {
        return false;
    }
    // Derived from the fixture, not from a render: the source holds the pattern of the other layer at its own opacity, whereas
    // the displayed texture multiplies its alpha by the opacity the other layers are dimmed to.
    const TArray<FColor> PatternBytes = ExpectedPatternBytes();
    const TArray<FColor> SourceAfterChange = ReadSourceBytes(Texture.Get());
    CompareImageBytes(*this, TEXT("A property change writes the undimmed pixels into the texture source"), PatternBytes, SourceAfterChange,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);
    // An undimmed opaque pixel is written as the alpha 255 exactly, which the tolerance above does not establish.
    const int32 LostOpaqueCount = CountLostOpaqueAlpha(PatternBytes, SourceAfterChange);
    TestEqual(TEXT("Opaque pixels of the pattern that a property change writes not opaque into the texture source"), LostOpaqueCount, 0);
    const TArray<FColor> DimmedBytes = ExpectedPatternBytes(DimmedOpacity);
    const TArray<FColor> DisplayedAfterChange = ReadDisplayedBytes(Stack);
    CompareImageBytes(*this, TEXT("The displayed texture still dims the other layers"), DimmedBytes, DisplayedAfterChange, DimmedTolerance,
        DimmedTolerance, EComparedChannels::Alpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerStackDisplayOnlyCurrentLayerEditionEndTest,
    "Odyssey.Texture.TiledImage.DisplayOnlyCurrentLayerEditionEndWritesUndimmedSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Leaving the edition of a texture edited with "display only current layer" on writes the undimmed pixels into its source. */
bool FOdysseyTextureLayerStackDisplayOnlyCurrentLayerEditionEndTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, TSF_BGRA8);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerStack* const Stack = BeginDisplayOnlyEmptyCurrentLayer(Texture.Get());

    Stack->InactivateTextureFastUpdate();
    // Derived from the fixture, not from a render: the source holds the pattern of the other layer at its own opacity.
    const TArray<FColor> PatternBytes = ExpectedPatternBytes();
    const TArray<FColor> SourceAfterEdition = ReadSourceBytes(Texture.Get());
    CompareImageBytes(*this, TEXT("Leaving the edition writes the undimmed pixels into the texture source"), PatternBytes, SourceAfterEdition,
        PatternBytesTolerance, PatternBytesTolerance, EComparedChannels::AlphaAndVisibleColors);
    // An undimmed opaque pixel is written as the alpha 255 exactly, which the tolerance above does not establish.
    const int32 LostOpaqueCount = CountLostOpaqueAlpha(PatternBytes, SourceAfterEdition);
    TestEqual(TEXT("Opaque pixels of the pattern that leaving the edition writes not opaque into the texture source"), LostOpaqueCount, 0);
    return true;
}

#endif
