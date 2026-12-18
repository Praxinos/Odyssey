// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Misc/AutomationTest.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "Editing/OdysseyRasterBlockEdit.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::TextureUndoTiledImageTests
{
using TextureTests::ClearLayer;
using TextureTests::ComparePixels;
using TextureTests::ComparePreviewAndTiles;
using TextureTests::ExpectedPattern;
using TextureTests::FScopedTestTransactionBuffer;
using TextureTests::Formats;
using TextureTests::MakePatternLayer;
using TextureTests::MakePatternTexture;
using TextureTests::ReadPipeline;
using TextureTests::ReadTiledImage;
using TextureTests::WriteEncodedGray;
constexpr int32 Width = TextureTests::PatternWidth;
constexpr int32 Height = TextureTests::PatternHeight;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerClearUndoTest, "Odyssey.Texture.TiledImage.LayerClearUndo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The native undo restores the tiles of a layer cleared inside a transaction, the redo clears them again,
 * and an undo after the redo restores them again.
 */
bool FOdysseyTextureLayerClearUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoTiledImageTests;
    const FScopedTestTransactionBuffer TransactionBuffer;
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
        TArray<FLinearColor> Transparent;
        Transparent.Init(FLinearColor::Transparent, Width * Height);

        {
            FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureTests", "Clear", "Clear raster test"));
            ClearLayer(Layer);
        }

        TestTrue(TEXT("Undo raster edit"), GEditor->UndoTransaction());
        ComparePixels(*this, TEXT("Undone clear"), Pattern, ReadPipeline(Layer), Tolerance);
        TestTrue(TEXT("Redo raster edit"), GEditor->RedoTransaction());
        ComparePixels(*this, TEXT("Redone clear"), Transparent, ReadPipeline(Layer), KINDA_SMALL_NUMBER);
        TestTrue(TEXT("Undo raster edit again"), GEditor->UndoTransaction());
        const TArray<FLinearColor> UndoneAgainPixels = ReadPipeline(Layer);
        ComparePixels(*this, TEXT("Clear undone again"), Pattern, UndoneAgainPixels, Tolerance);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerEditAfterUndoTest, "Odyssey.Texture.TiledImage.EditAfterUndoPreviewsRestoredTiles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** After the native undo of a clear, the pixels shown by an edit of the layer match the restored tiles. */
bool FOdysseyTextureLayerEditAfterUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoTiledImageTests;
    const FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    for (ETextureSourceFormat Format : Formats)
    {
        UTexture2D* const NewTexture = MakePatternTexture(TransientPackage, Format);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerImageRaster* Layer = MakePatternLayer(Texture.Get());
        // Only the precision of the format is used: the edit is compared with the tiles, not with the pattern.
        float Tolerance = 0.0f;
        ExpectedPattern(Format, Tolerance);

        {
            FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureTests", "ClearBeforeUndo", "Clear raster test"));
            ClearLayer(Layer);
        }

        const bool bUndone = GEditor->UndoTransaction();
        if (!TestTrue(TEXT("Undo raster edit"), bUndone))
        {
            return false;
        }

        // The pixels shown by an edit must match the tiles after an undo.
        ComparePreviewAndTiles(*this, Layer, {Layer}, Tolerance);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentWriteUndoTest, "Odyssey.Texture.TiledImage.ContentWriteUndo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The native undo restores the pixels of a content written inside a transaction. */
bool FOdysseyTextureLayerContentWriteUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoTiledImageTests;
    const FScopedTestTransactionBuffer TransactionBuffer;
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

    bool bWritten = false;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerTiledImageTests", "Write", "Write content"));
        bWritten = WriteEncodedGray(Content);
    }

    if (!bWritten)
    {
        AddError(TEXT("Cannot write a render target into the content."));
        return false;
    }

    TestTrue(TEXT("Undo the write"), GEditor->UndoTransaction());
    const UOdysseyTiledImage* UndoneImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The undone layer holds a tiled image"), UndoneImage))
    {
        return false;
    }
    const TArray<FLinearColor> UndonePixels = ReadTiledImage(UndoneImage);
    // The expected image comes from the fixture, not from a render of the tiles before the write: the pattern of
    // MakePatternTexture(), within the rounding of its 8-bit storage.
    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    ComparePixels(*this, TEXT("Undone write"), Pattern, UndonePixels, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerContentClearUndoTest, "Odyssey.Texture.TiledImage.ContentClearUndo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The native undo restores the tiles a clear removed inside a transaction. */
bool FOdysseyTextureLayerContentClearUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoTiledImageTests;
    const FScopedTestTransactionBuffer TransactionBuffer;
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

    bool bCleared = false;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerTiledImageTests", "Clear", "Clear content"));
        bCleared = Content.Clear();
    }

    if (!bCleared)
    {
        AddError(TEXT("Cannot clear the content."));
        return false;
    }

    TestTrue(TEXT("Undo the clear"), GEditor->UndoTransaction());
    const UOdysseyTiledImage* UndoneImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The undone layer holds a tiled image"), UndoneImage))
    {
        return false;
    }
    const TArray<FLinearColor> UndonePixels = ReadTiledImage(UndoneImage);
    // The expected image comes from the fixture, not from a render of the tiles before the clear: the pattern of
    // MakePatternTexture(), within the rounding of its 8-bit storage.
    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);
    ComparePixels(*this, TEXT("Undone clear"), Pattern, UndonePixels, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureLayerUndoEndsEditTest, "Odyssey.Texture.TiledImage.UndoEndsEdit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An undo during an edit, e.g. Ctrl+Z in the middle of a stroke, ends the edit: it started from pixels the undo replaced.
 * The views show the restored tiles, and the ended edit can no longer be committed.
 */
bool FOdysseyTextureLayerUndoEndsEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureUndoTiledImageTests;
    const FScopedTestTransactionBuffer TransactionBuffer;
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
    // The expected image comes from the fixture, not from a render of the tiles before the clear: the pattern of
    // MakePatternTexture(), within the rounding of its 8-bit storage.
    float Tolerance = 0.0f;
    const TArray<FLinearColor> Pattern = ExpectedPattern(TSF_BGRA8, Tolerance);

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerTiledImageTests", "ClearBeforeEdit", "Clear content"));
        TestTrue(TEXT("Clear the content"), Content.Clear());
    }

    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
    if (!TestTrue(TEXT("Begin an edit of the cleared content"), Edit.IsValid()))
    {
        return false;
    }

    if (!TestTrue(TEXT("The edit of the cleared content is active"), Edit->IsActive()))
    {
        return false;
    }
    Edit->Update({ FIntRect(0, 0, 16, 16) });
    TestTrue(TEXT("The edit is shown"), FOdysseyRasterEditSession::Find(Layer->GetRenderingId()).IsValid());

    TestTrue(TEXT("Undo the clear during the edit"), GEditor->UndoTransaction());
    TestFalse(TEXT("The undo ends the edit"), Edit->IsActive());
    TestFalse(TEXT("No edit session remains"), FOdysseyRasterEditSession::Find(Layer->GetRenderingId()).IsValid());
    const UOdysseyTiledImage* RestoredImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The restored layer holds a tiled image"), RestoredImage))
    {
        return false;
    }
    const TArray<FLinearColor> RestoredPixels = ReadTiledImage(RestoredImage);
    ComparePixels(*this, TEXT("The tiles are restored"), Pattern, RestoredPixels, Tolerance);
    const TArray<FLinearColor> RestoredViewPixels = ReadPipeline(Layer);
    ComparePixels(*this, TEXT("The views show the restored tiles"), Pattern, RestoredViewPixels, Tolerance);
    TestFalse(TEXT("An ended edit commits nothing"), Edit->Commit());
    const UOdysseyTiledImage* UnchangedImage = Layer->GetTiledImage();
    if (!TestNotNull(TEXT("The layer still holds a tiled image"), UnchangedImage))
    {
        return false;
    }
    const TArray<FLinearColor> UnchangedPixels = ReadTiledImage(UnchangedImage);
    ComparePixels(*this, TEXT("The tiles are unchanged by the ended edit"), Pattern, UnchangedPixels, Tolerance);
    return true;
}

#endif
