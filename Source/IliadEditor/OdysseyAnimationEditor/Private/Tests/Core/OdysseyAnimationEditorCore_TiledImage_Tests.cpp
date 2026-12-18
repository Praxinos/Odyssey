// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "ColorManagement/TransferFunctions.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Editing/OdysseyRasterBlockEdit.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLighttable.h"
#include "OdysseyPixelFormat.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/**
 * The tiled image storage of the raster cells of an animation: its format, its renders through edit sessions and through tiles,
 * the blend of its layers in both compositing modes, and the merge of raster layers.
 */
namespace Odyssey::AnimationEditorCoreTiledImageTests
{
using namespace Odyssey::AnimationEditorTests;

/**
 * Renders a frame while every cell displays uncommitted edits changing no pixel, through its edit session,
 * then once these edits are committed into the tiles. Both renders must match, including out of pegs.
 */
// Transitional: built on FOdysseyRasterBlockEdit; rewrite once edit sessions render through render targets.
bool Compare(
    FAutomationTestBase& Test, UOdysseyAnimation* Animation, int32 Frame, EOdysseyRenderingType Type = EOdysseyRenderingType::Render,
    EOdysseyRenderingFlags RenderingFlags = EOdysseyRenderingFlags::None
)
{
    TArray<TSharedPtr<FOdysseyRasterBlockEdit>> Edits;
    for (UOdysseyAnimationCellImageRaster* RasterCell : RasterCells(Animation))
    {
        TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(RasterCell->GetRasterContent());
        if (Test.TestTrue(TEXT("Begin an edit"), Edit.IsValid()))
        {
            Edit->Update({ FIntRect(0, 0, Width, Height) });
            Edits.Add(Edit);
        }
    }
    const TArray<FLinearColor> Preview = Render(Animation, Frame, Type, RenderingFlags);
    for (const TSharedPtr<FOdysseyRasterBlockEdit>& Edit : Edits)
    {
        Edit->Commit();
    }
    const TArray<FLinearColor> Tiles = Render(Animation, Frame, Type, RenderingFlags);
    const FString What = FString::Printf(TEXT("Frame %d render type %d flags %d"), Frame, static_cast<int32>(Type), static_cast<int32>(RenderingFlags));
    return ComparePixels(Test, What, Preview, Tiles, 0.0001f);
}

/** The color of the layer AddUniformTopLayer() adds; its channels differ, so that swapped channels are detected. */
const FColor TopColor(200, 40, 120, 255);

/** The tolerance of a render of the blended layers of an 8-bit animation against the expected blend: its tiles hold half floats. */
constexpr float BlendTolerance = 0.002f;

/**
 * Adds a raster layer at half opacity above the layer of an animation of MakeAnimation():
 * its cell, exposed on the five frames of the animation, is filled with TopColor.
 */
void AddUniformTopLayer(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
    UOdysseyAnimationLayer* const TopLayer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const AddedCell = TopLayer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* const TopCell = CastChecked<UOdysseyAnimationCellImageRaster>(AddedCell);
    TopCell->SetExposure(5);
    FillUniform(TopCell, TopColor);
    TopLayer->SetOpacity(0.5f);
}

/**
 * Returns the linear colors frame 0 of the 8-bit animation of MakeAnimation() renders under the layer of AddUniformTopLayer()
 * when the layers are blended with linear colors: the mean of the decoded colors of both layers, which are opaque.
 */
TArray<FLinearColor> ExpectedLinearBlendPixels()
{
    const FLinearColor Top = FLinearColor::FromSRGBColor(TopColor);
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(Width * Height);
    for (int32 Index = 0; Index < Width * Height; ++Index)
    {
        const FColor BottomColor = FillColor(FirstSeed, Index % Width, Index / Width);
        const FLinearColor Bottom = FLinearColor::FromSRGBColor(BottomColor);
        const FLinearColor Blend = (Bottom + Top) * 0.5f;
        Pixels.Add(Blend);
    }
    return Pixels;
}

/**
 * Returns the linear colors frame 0 of the 8-bit animation of MakeAnimation() renders under the layer of AddUniformTopLayer()
 * when the layers are blended with encoded colors: the mean of the encoded colors of both layers, which are opaque, then decoded.
 */
TArray<FLinearColor> ExpectedEncodedBlendPixels()
{
    // The mean of two 8-bit channels as a normalized value: (Bottom + Top) / 2 / 255.
    constexpr float MeanDivisor = 510.0f;
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(Width * Height);
    for (int32 Index = 0; Index < Width * Height; ++Index)
    {
        const FColor BottomColor = FillColor(FirstSeed, Index % Width, Index / Width);
        const float EncodedRed = (float(BottomColor.R) + float(TopColor.R)) / MeanDivisor;
        const float EncodedGreen = (float(BottomColor.G) + float(TopColor.G)) / MeanDivisor;
        const float EncodedBlue = (float(BottomColor.B) + float(TopColor.B)) / MeanDivisor;
        // Decode each channel exactly rather than through an 8-bit color.
        const float Red = UE::Color::DecodeSRGB(EncodedRed);
        const float Green = UE::Color::DecodeSRGB(EncodedGreen);
        const float Blue = UE::Color::DecodeSRGB(EncodedBlue);
        Pixels.Emplace(Red, Green, Blue, 1.0f);
    }
    return Pixels;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledFormatTest, "Odyssey.Animation.TiledImage.TileFormat", Odyssey::AnimationEditorTests::Flags)
/** Raster cells hold their pixels in tiles of linear colors, precise enough for the decoded 8-bit colors and for float animations. */
bool FOdysseyAnimationTiledFormatTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        const UOdysseyAnimationCellImageRaster* FirstCell = Cell(Animation.Get(), 0);
        const UOdysseyTiledImage* Image = FirstCell->GetTiledImage();
        const FString Name = FormatName(Format);
        if (!TestNotNull(Name + TEXT(": cell stores its pixels in a tiled image"), Image))
        {
            return false;
        }

        EOdysseyTiledImageFormat ExpectedFormat = EOdysseyTiledImageFormat::RGBA32F;
        if (Format == EOdysseyAnimationFormat::BGRA8)
        {
            ExpectedFormat = EOdysseyTiledImageFormat::RGBA16F;
        }
        TestEqual(Name + TEXT(": tiles hold linear colors with enough precision"), Image->GetFormat(), ExpectedFormat);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledSessionRenderTest, "Odyssey.Animation.TiledImage.SessionRender.Plain", Odyssey::AnimationEditorTests::Flags)
/** Every frame renders the same through the edit sessions of its cells as through their tiles, once committed. */
bool FOdysseyAnimationTiledSessionRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        for (int32 Frame = 0; Frame < 5; ++Frame)
        {
            Compare(*this, Animation.Get(), Frame);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledSessionRenderOutOfPegsTest, "Odyssey.Animation.TiledImage.SessionRender.OutOfPegsLighttable", Odyssey::AnimationEditorTests::Flags)
/** A cell moved out of pegs, shown with the lighttable, renders the same through its edit session as through its tiles, once committed. */
bool FOdysseyAnimationTiledSessionRenderOutOfPegsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(OdysseyAnimationEditor::GetLayerStack(Animation.Get())->GetRootLayers()[0]);
        FOdysseyLighttable Lighttable;
        Lighttable.bIsActivated = true;
        Lighttable.PreviousKeys[0].bIsActivated = true;
        Lighttable.PreviousKeys[0].Opacity = 40.0f;
        Lighttable.NextKeys[0].bIsActivated = true;
        Lighttable.NextKeys[0].Opacity = 30.0f;
        Layer->SetLighttable(Lighttable);
        FOdysseyAnimationCellOutOfPegs Pegs;
        Pegs.Pan = FVector2D(3, -2);
        Pegs.Rotation = 17;
        Pegs.Scale = FVector2D(125, 125);
        UOdysseyAnimationCellImageRaster* FirstCell = Cell(Animation.Get(), 0);
        FirstCell->SetOutOfPegs(Pegs);
        Compare(*this, Animation.Get(), 0, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
        Compare(*this, Animation.Get(), 2, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledClearTest, "Odyssey.Animation.TiledImage.Clear.EmptiesOnlyTheCell", Odyssey::AnimationEditorTests::Flags)
/** Clearing a cell empties its frames and leaves the frames of the other cells unchanged. */
bool FOdysseyAnimationTiledClearTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        const TArray<FLinearColor> OtherCellBefore = Render(Animation.Get(), 2, EOdysseyRenderingType::Render);
        UOdysseyAnimationCellImageRaster* FirstCell = Cell(Animation.Get(), 0);
        FOdysseyRasterContent& FirstContent = FirstCell->GetRasterContent();
        FirstContent.Clear();
        const TArray<FLinearColor> ClearedCellAfter = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the cleared cell renders nothing"), ClearedCellAfter, FLinearColor::Transparent, 0.0001f);
        const TArray<FLinearColor> OtherCellAfter = Render(Animation.Get(), 2, EOdysseyRenderingType::Render);
        ComparePixels(*this, Name + TEXT(": the other cell stays unchanged"), OtherCellBefore, OtherCellAfter, 0.0001f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledDuplicateTest, "Odyssey.Animation.TiledImage.Duplicate", Odyssey::AnimationEditorTests::Flags)
/** A duplicated cell owns its tiled image, from which it reads back exactly the pixels of the original. */
bool FOdysseyAnimationTiledDuplicateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimation* const NewDuplicate = DuplicateObject<UOdysseyAnimation>(Animation.Get(), TransientPackage);
        TStrongObjectPtr<UOdysseyAnimation> Duplicate(NewDuplicate);
        UOdysseyAnimationCellImageRaster* Original = Cell(Animation.Get(), 1);
        UOdysseyAnimationCellImageRaster* Copy = Cell(Duplicate.Get(), 1);
        const UOdysseyTiledImage* const CopyImage = Copy->GetTiledImage();
        const UOdysseyTiledImage* const OriginalImage = Original->GetTiledImage();
        if (!TestNotNull(Name + TEXT(": the duplicated cell has an image"), CopyImage))
        {
            continue;
        }

        TestTrue(Name + TEXT(": the duplicated cell owns its image"), CopyImage != OriginalImage);

        // The duplicate has no raster block yet: it reads it from its tiles.
        FOdysseyRasterContent& OriginalContent = Original->GetRasterContent();
        TSharedPtr<ULIS::FBlock> OriginalBlock = Odyssey::RasterContentBlocks::ReadBlock(OriginalContent);
        FOdysseyRasterContent& CopyContent = Copy->GetRasterContent();
        TSharedPtr<ULIS::FBlock> ReadBlock = Odyssey::RasterContentBlocks::ReadBlock(CopyContent);
        const bool bOriginalRead = TestTrue(Name + TEXT(": read the original block"), OriginalBlock.IsValid());
        const bool bCopyRead = TestTrue(Name + TEXT(": read the block of the duplicate from its tiles"), ReadBlock.IsValid());
        if (!bOriginalRead || !bCopyRead)
        {
            continue;
        }

        if (!TestEqual(Name + TEXT(": the block read from the tiles has the size of the original"), ReadBlock->BytesTotal(), OriginalBlock->BytesTotal()))
        {
            continue;
        }
        TestTrue(Name + TEXT(": the block read from the tiles keeps every value"),
            FMemory::Memcmp(OriginalBlock->Bits(), ReadBlock->Bits(), OriginalBlock->BytesTotal()) == 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledUncommittedEditTest, "Odyssey.Animation.TiledImage.SessionRender.ShowsUncommittedEdit", Odyssey::AnimationEditorTests::Flags)
/** The render of an animation shows the uncommitted edit of a cell: the erased pixels are transparent, the others keep the fill of the cell. */
// Remove with FOdysseyRasterBlockEdit.
bool FOdysseyAnimationTiledUncommittedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageRaster* const First = Cell(NewAnimation, 0);
    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, First);
    if (!Edit.IsValid())
    {
        return false;
    }

    const TArray<FLinearColor> Expected = ExpectedErasedPixels();
    const TArray<FLinearColor> Shown = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Uncommitted edits are rendered"), Expected, Shown, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledCommittedEditTest, "Odyssey.Animation.TiledImage.SessionRender.CommitKeepsShownEdit", Odyssey::AnimationEditorTests::Flags)
/** Once the edit of a cell is committed, the render of the animation shows the same pixels, read from the tiles of the cell. */
// Remove with FOdysseyRasterBlockEdit.
bool FOdysseyAnimationTiledCommittedEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageRaster* const First = Cell(NewAnimation, 0);
    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, First);
    if (!Edit.IsValid())
    {
        return false;
    }

    const bool bCommitted = Edit->Commit();
    if (!TestTrue(TEXT("Commit the edit"), bCommitted))
    {
        return false;
    }

    const TArray<FLinearColor> Expected = ExpectedErasedPixels();
    const TArray<FLinearColor> Committed = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Committed tiles render the edit"), Expected, Committed, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledEditedTileTest, "Odyssey.Animation.TiledImage.BlockEdit.UpdateRemembersTouchedTile", Odyssey::AnimationEditorTests::Flags)
/** A block edit updated inside one tile remembers that tile only, the one its commit writes. */
// Remove with FOdysseyRasterBlockEdit.
bool FOdysseyAnimationTiledEditedTileTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageRaster* const First = Cell(NewAnimation, 0);
    const UOdysseyTiledImage* const Image = First->GetTiledImage();
    if (!TestNotNull(TEXT("The cell has an image before the edit"), Image))
    {
        return false;
    }

    const TSharedPtr<FOdysseyRasterBlockEdit> Edit = BeginErasingEdit(*this, First);
    if (!Edit.IsValid())
    {
        return false;
    }

    // ErasedRect lies inside the first tile, which starts at the origin and is clipped to the image.
    const int32 TileSize = Image->GetTileSize();
    const int32 TileWidth = FMath::Min(TileSize, Width);
    const int32 TileHeight = FMath::Min(TileSize, Height);
    const FIntRect FirstTile(0, 0, TileWidth, TileHeight);
    const TArray<FIntRect> EditedRects = Edit->GetEditedRects();
    if (!TestEqual(TEXT("The edit remembers one tile"), EditedRects.Num(), 1))
    {
        return false;
    }

    TestTrue(TEXT("The edit remembers the whole touched tile"), EditedRects[0] == FirstTile);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLegacyMigrationTest, "Odyssey.Animation.TiledImage.LegacyMigration", Odyssey::AnimationEditorTests::Flags)
/** Cells saved before the tiled image storage hold their pixels in a render texture, moved into the tiled image after loading. */
// Remove with the loading of cells saved before the tiled image storage (and the OdysseyTiledImageMigration module).
bool FOdysseyAnimationLegacyMigrationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    FObjectProperty* TextureProperty = FindFProperty<FObjectProperty>(UOdysseyAnimationCellImageRaster::StaticClass(), TEXT("Texture"));
    if (!TestNotNull(TEXT("Render texture property"), TextureProperty))
    {
        return false;
    }

    for (const EOdysseyAnimationFormat Format : Formats)
    {
        UOdysseyAnimation* const NewAnimation = MakeAnimation(GetTransientPackage(), Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationCellImageRaster* First = Cell(Animation.Get(), 0);
        const TArray<FLinearColor> Reference = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);

        // Recreate the state of a loaded legacy cell: its pixels are only in its render texture, set up as the former one.
        TSharedPtr<ULIS::FBlock> Pixels = Odyssey::RasterContentBlocks::ReadBlock(First->GetRasterContent());
        if (!TestTrue(TEXT("Read the cell pixels"), Pixels.IsValid()))
        {
            return false;
        }
        UTexture2D* LegacyTexture = NewObject<UTexture2D>(First);
        LegacyTexture->MipGenSettings = TextureMipGenSettings::TMGS_NoMipmaps;
        LegacyTexture->CompressionSettings = TextureCompressionSettings::TC_VectorDisplacementmap;
        InitTextureWithBlockData(Pixels.Get(), LegacyTexture, TextureSourceFormatForULISFormat(Pixels->Format()));
        FOdysseyRasterContent& FirstContent = First->GetRasterContent();
        FirstContent.Clear();
        TextureProperty->SetObjectPropertyValue_InContainer(First, LegacyTexture);
        First->PostLoad();

        const UObject* const MigratedRenderTexture = LegacyRenderTexture(*this, First);
        TestNull(TEXT("Migration discards the render texture"), MigratedRenderTexture);
        ComparePixels(*this, TEXT("Migrated cell"), Reference, Render(Animation.Get(), 0, EOdysseyRenderingType::Render), 0.0001f);
        Compare(*this, Animation.Get(), 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationColorCompositingSingleLayerTest, "Odyssey.Animation.Color.Compositing.SingleLayerIsSameInBothModes", Odyssey::AnimationEditorTests::Flags)
/** An animation of a single layer renders the same colors whether its layers are blended with encoded or with linear colors. */
bool FOdysseyAnimationColorCompositingSingleLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const TArray<FLinearColor> Encoded = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    Animation->SetLinearCompositing(true);
    const TArray<FLinearColor> Linear = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("A single layer renders the same colors in both modes"), Encoded, Linear, 0.0001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationColorCompositingLinearBlendTest, "Odyssey.Animation.Color.Compositing.LinearBlendsLinearColors", Odyssey::AnimationEditorTests::Flags)
/** An animation switched to linear compositing renders again, blending its layers with linear colors. */
bool FOdysseyAnimationColorCompositingLinearBlendTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    AddUniformTopLayer(NewAnimation);
    // Rendered once in the default mode: a change of mode that does not render the animation again shows this blend.
    Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    Animation->SetLinearCompositing(true);
    const TArray<FLinearColor> Expected = ExpectedLinearBlendPixels();
    const TArray<FLinearColor> Blended = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Linear compositing blends linear colors"), Expected, Blended, BlendTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationColorCompositingEncodedBlendTest, "Odyssey.Animation.Color.Compositing.NewAnimationBlendsEncodedColors", Odyssey::AnimationEditorTests::Flags)
/** A new animation blends its layers with encoded colors, as painting applications do, and outputs linear colors. */
bool FOdysseyAnimationColorCompositingEncodedBlendTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    // The compositing mode is never set: the blend shows the default one.
    AddUniformTopLayer(NewAnimation);
    const TArray<FLinearColor> Expected = ExpectedEncodedBlendPixels();
    const TArray<FLinearColor> Blended = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Encoded compositing blends encoded colors and outputs linear colors"), Expected, Blended, BlendTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationColorCompositingBackToEncodedTest, "Odyssey.Animation.Color.Compositing.BackToEncodedBlendsEncodedColors", Odyssey::AnimationEditorTests::Flags)
/** An animation switched back from linear to encoded compositing renders again, blending its layers with encoded colors. */
bool FOdysseyAnimationColorCompositingBackToEncodedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    AddUniformTopLayer(NewAnimation);
    Animation->SetLinearCompositing(true);
    // Rendered once in the linear mode: a return to the encoded mode that does not render the animation again shows this blend.
    const TArray<FLinearColor> ExpectedLinear = ExpectedLinearBlendPixels();
    const TArray<FLinearColor> LinearBlend = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    if (!ComparePixels(*this, TEXT("The animation first blends linear colors"), ExpectedLinear, LinearBlend, BlendTolerance))
    {
        return false;
    }

    Animation->SetLinearCompositing(false);
    const TArray<FLinearColor> Expected = ExpectedEncodedBlendPixels();
    const TArray<FLinearColor> Blended = Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Back to encoded compositing, the animation blends encoded colors"), Expected, Blended, BlendTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledSessionRenderBlendedLayersTest, "Odyssey.Animation.TiledImage.SessionRender.BlendedLayers", Odyssey::AnimationEditorTests::Flags)
/** A frame of two blended layers renders the same through the edit sessions of its cells as through their tiles, once committed. */
bool FOdysseyAnimationTiledSessionRenderBlendedLayersTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    AddUniformTopLayer(NewAnimation);
    Compare(*this, NewAnimation, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationMergeKeepsFramesTest, "Odyssey.Animation.Merge.KeepsFrames", Odyssey::AnimationEditorTests::Flags)
/**
 * Merging two raster layers whose cells have different exposures gives one layer whose frames show what both layers showed,
 * in 8-bit and float animations, with encoded and linear compositing.
 */
bool FOdysseyAnimationMergeKeepsFramesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreTiledImageTests;
    // Half an 8-bit step: the merge blends in float and the cells keep the blended values (RGBA16F or RGBA32F tiles).
    constexpr float MergeTolerance = 0.5f / 255.0f;
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        for (const EOdysseyCompositingMode Mode : MergeCompositingModes)
        {
            const FString Name = MergeCaseName(Format, Mode);
            const FMergeFixture Fixture = MakeMergeFixture(Format, Mode);
            UOdysseyAnimation* const Animation = Fixture.Animation.Get();
            const TArray<TArray<FLinearColor>> Frames = RenderMergeFrames(Animation);
            const TArray<UOdysseyLayer*>& RootLayers = Fixture.Stack->GetRootLayers();
            const int32 LayerCount = RootLayers.Num();

            const UOdysseyLayer* const Merged = Fixture.Stack->MergeLayers({ Fixture.Bottom, Fixture.Top });
            if (!TestNotNull(Name + TEXT(": merge the layers"), Merged))
            {
                continue;
            }

            const TArray<UOdysseyLayer*>& MergedRootLayers = Fixture.Stack->GetRootLayers();
            TestEqual(Name + TEXT(": the merged layer replaces both layers"), MergedRootLayers.Num(), LayerCount - 1);
            for (int32 Frame = 0; Frame < MergeFrameCount; ++Frame)
            {
                const FString What = FString::Printf(TEXT("%s: merged frame %d"), *Name, Frame);
                const TArray<FLinearColor> MergedFrame = Render(Animation, Frame, EOdysseyRenderingType::Render);
                ComparePixels(*this, What, Frames[Frame], MergedFrame, MergeTolerance);
            }
        }
    }
    return true;
}

#endif
