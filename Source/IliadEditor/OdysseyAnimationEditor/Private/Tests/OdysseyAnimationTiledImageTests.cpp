// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "EditorValidatorSubsystem.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/NotNull.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "RenderingThread.h"
#include "ScopedTransaction.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLighttable.h"
#include "Editing/OdysseyRasterBlockEdit.h"
#include "OdysseyRasterContent.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyPixelFormat.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "OdysseyTiledImage.h"
#include "OdysseyAnimationLayerStackUserData.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyRasterContentBlocks.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationTiledTests
{
using namespace Odyssey::AnimationEditorTests;

/** The animation formats, each holding its cells in tiles of its own format. */
const EOdysseyAnimationFormat Formats[] = { EOdysseyAnimationFormat::BGRA8, EOdysseyAnimationFormat::RGBAF };

/** Returns the name of an animation format, to label the assertions of each format. */
const TCHAR* FormatName(EOdysseyAnimationFormat Format)
{
    if (Format == EOdysseyAnimationFormat::BGRA8)
    {
        return TEXT("BGRA8");
    }
    return TEXT("RGBAF");
}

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

/**
 * Returns the tile ids of an image, read through its private property: no accessor tells which tiles a commit replaced.
 * Reports an error and returns no tile when the property is renamed.
 */
TMap<FIntPoint, FOdysseyTileId> TileIds(FAutomationTestBase& Test, TNotNull<const UOdysseyTiledImage*> Image)
{
    const UClass* const ImageClass = UOdysseyTiledImage::StaticClass();
    const FMapProperty* Property = FindFProperty<FMapProperty>(ImageClass, TEXT("Tiles"));
    if (!Test.TestNotNull(TEXT("Tiles property of the tiled image"), Property))
    {
        return {};
    }
    return *Property->ContainerPtrToValuePtr<TMap<FIntPoint, FOdysseyTileId>>(Image);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledFormatTest, "Odyssey.Animation.TiledImage.TileFormat", Odyssey::AnimationTiledTests::Flags)
/** Raster cells hold their pixels in tiles of linear colors, precise enough for the decoded 8-bit colors and for float animations. */
bool FOdysseyAnimationTiledFormatTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledSessionRenderTest, "Odyssey.Animation.TiledImage.SessionRender.Plain", Odyssey::AnimationTiledTests::Flags)
/** Every frame renders the same through the edit sessions of its cells as through their tiles, once committed. */
bool FOdysseyAnimationTiledSessionRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledSessionRenderOutOfPegsTest, "Odyssey.Animation.TiledImage.SessionRender.OutOfPegsLighttable", Odyssey::AnimationTiledTests::Flags)
/** A cell moved out of pegs, shown with the lighttable, renders the same through its edit session as through its tiles, once committed. */
bool FOdysseyAnimationTiledSessionRenderOutOfPegsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledClearTest, "Odyssey.Animation.TiledImage.Clear.EmptiesOnlyTheCell", Odyssey::AnimationTiledTests::Flags)
/** Clearing a cell empties its frames and leaves the frames of the other cells unchanged. */
bool FOdysseyAnimationTiledClearTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        const TArray<FLinearColor> OtherCellBefore = Render(Animation.Get(), 2, EOdysseyRenderingType::Render);
        UOdysseyAnimationCellImageRaster* FirstCell = Cell(Animation.Get(), 0);
        FirstCell->Clear();
        const TArray<FLinearColor> ClearedCellAfter = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the cleared cell renders nothing"), ClearedCellAfter, FLinearColor::Transparent, 0.0001f);
        const TArray<FLinearColor> OtherCellAfter = Render(Animation.Get(), 2, EOdysseyRenderingType::Render);
        ComparePixels(*this, Name + TEXT(": the other cell stays unchanged"), OtherCellBefore, OtherCellAfter, 0.0001f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledClearUndoTest, "Odyssey.Animation.TiledImage.Clear.Undo", Odyssey::AnimationTiledTests::Flags)
/** Undoing the clear of a cell shows its pixels again, and redoing it empties the cell again. */
bool FOdysseyAnimationTiledClearUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : Formats)
    {
        const FString Name = FormatName(Format);
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        const TArray<FLinearColor> BeforeClear = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        UOdysseyAnimationCellImageRaster* FirstCell = Cell(Animation.Get(), 0);
        const UOdysseyTiledImage* ImageBeforeClear = FirstCell->GetTiledImage();
        if (!TestNotNull(Name + TEXT(": the cell has an image before the clear"), ImageBeforeClear))
        {
            continue;
        }
        const TMap<FIntPoint, FOdysseyTileId> TilesBeforeClear = TileIds(*this, ImageBeforeClear);
        // Clear() opens its own transaction.
        FirstCell->Clear();
        const bool bUndone = GEditor->UndoTransaction();
        if (!TestTrue(Name + TEXT(": undo the clear"), bUndone))
        {
            continue;
        }

        UOdysseyAnimationCellImageRaster* UndoneCell = Cell(Animation.Get(), 0);
        const UOdysseyTiledImage* UndoneImage = UndoneCell->GetTiledImage();
        if (!TestNotNull(Name + TEXT(": the undone cell has an image"), UndoneImage))
        {
            continue;
        }
        const TMap<FIntPoint, FOdysseyTileId> UndoneTiles = TileIds(*this, UndoneImage);
        TestTrue(Name + TEXT(": undo restores the same tiles"), UndoneTiles.OrderIndependentCompareEqual(TilesBeforeClear));
        const TArray<FLinearColor> AfterUndo = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        ComparePixels(*this, Name + TEXT(": the undone clear shows the cell pixels"), BeforeClear, AfterUndo, 0.0001f);
        const bool bRedone = GEditor->RedoTransaction();
        if (!TestTrue(Name + TEXT(": redo the clear"), bRedone))
        {
            continue;
        }

        const TArray<FLinearColor> AfterRedo = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the redone clear renders nothing"), AfterRedo, FLinearColor::Transparent, 0.0001f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledDuplicateTest, "Odyssey.Animation.TiledImage.Duplicate", Odyssey::AnimationTiledTests::Flags)
/** A duplicated cell owns its tiled image, from which it reads back exactly the pixels of the original. */
bool FOdysseyAnimationTiledDuplicateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledPartialTest, "Odyssey.Animation.TiledImage.PartialUpdates", Odyssey::AnimationTiledTests::Flags)
/** Uncommitted edits are rendered without touching the tiles; a commit replaces only the touched tiles. */
bool FOdysseyAnimationTiledPartialTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageRaster* First = Cell(Animation.Get(), 0);
    const UOdysseyTiledImage* ImageBefore = First->GetTiledImage();
    if (!TestNotNull(TEXT("The cell has an image before the edit"), ImageBefore))
    {
        return false;
    }
    const TMap<FIntPoint, FOdysseyTileId> Before = TileIds(*this, ImageBefore);
    const TArray<FLinearColor> BeforePixels = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(First->GetRasterContent());
    if (!TestTrue(TEXT("Begin an edit"), Edit.IsValid()))
    {
        return false;
    }
    for (int32 Y = 3; Y < 8; ++Y) { FMemory::Memzero(Edit->GetBlock()->Bits() + (Y * Width + 2) * 4, 16); }
    Edit->Update({ FIntRect(2, 3, 6, 8) });
    const UOdysseyTiledImage* ImageDuringEdit = First->GetTiledImage();
    if (!TestNotNull(TEXT("The cell has an image during the edit"), ImageDuringEdit))
    {
        return false;
    }
    const TMap<FIntPoint, FOdysseyTileId> DuringEdit = TileIds(*this, ImageDuringEdit);
    TestTrue(TEXT("Uncommitted edits leave the tiles unchanged"), DuringEdit.OrderIndependentCompareEqual(Before));
    const TArray<FLinearColor> Interactive = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
    if (TestEqual(TEXT("Interactive pixel count"), Interactive.Num(), Width * Height)
        && TestEqual(TEXT("Reference pixel count"), BeforePixels.Num(), Width * Height))
    {
        TestTrue(TEXT("Uncommitted edits are rendered"), Interactive[4 * Width + 3].Equals(FLinearColor::Transparent));
        TestTrue(TEXT("Pixels outside the edit are kept"), Interactive[40 * Width + 40].Equals(BeforePixels[40 * Width + 40], 0.0001f));
    }
    Edit->Commit();
    const UOdysseyTiledImage* ImageAfter = First->GetTiledImage();
    if (!TestNotNull(TEXT("The cell has an image after the commit"), ImageAfter))
    {
        return false;
    }
    const TMap<FIntPoint, FOdysseyTileId> After = TileIds(*this, ImageAfter);
    int32 Changed = 0;
    for (const TPair<FIntPoint, FOdysseyTileId>& Pair : Before) { Changed += !(After.FindChecked(Pair.Key) == Pair.Value); }
    TestEqual(TEXT("Commit replaces only the touched tile"), Changed, 1);
    // The edit is rendered from the edit session before the commit, and from the tiles after.
    ComparePixels(*this, TEXT("Committed tiles render the edit"), Interactive, Render(Animation.Get(), 0, EOdysseyRenderingType::Render), 0.0001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLegacyMigrationTest, "Odyssey.Animation.TiledImage.LegacyMigration", Odyssey::AnimationTiledTests::Flags)
/** Cells saved before the tiled image storage hold their pixels in a render texture, moved into the tiled image after loading. */
// Remove with the loading of cells saved before the tiled image storage (and the OdysseyTiledImageMigration module).
bool FOdysseyAnimationLegacyMigrationTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
    FObjectProperty* TextureProperty = FindFProperty<FObjectProperty>(UOdysseyAnimationCellImageRaster::StaticClass(), TEXT("Texture"));
    if (!TestNotNull(TEXT("Render texture property"), TextureProperty))
    {
        return false;
    }
    for (EOdysseyAnimationFormat Format : {EOdysseyAnimationFormat::BGRA8, EOdysseyAnimationFormat::RGBAF})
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
        First->Clear();
        TextureProperty->SetObjectPropertyValue_InContainer(First, LegacyTexture);
        First->PostLoad();

        TestNull(TEXT("Migration discards the render texture"), LegacyRenderTexture(First));
        ComparePixels(*this, TEXT("Migrated cell"), Reference, Render(Animation.Get(), 0, EOdysseyRenderingType::Render), 0.0001f);
        Compare(*this, Animation.Get(), 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationTiledPersistenceTest, "Odyssey.Animation.TiledImage.Persistence", Odyssey::AnimationTiledTests::Flags)
bool FOdysseyAnimationTiledPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
    FScopedDisableValidateOnSave DisableValidation;
    FString FixtureId;
    const bool bWriteCookFixtures = FParse::Value(FCommandLine::Get(), TEXT("OdysseyCookFixtureId="), FixtureId);
    const FString Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationTest/"));
    const FString Suffix = TEXT("CookFixture");
    const FString PackageName = MountPoint.Mount + Id + Suffix;
    UPackage* Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FString AssetName = Animation->GetName();
    const FString Filename = MountPoint.Directory / (Id + Suffix + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT
    {
        FileManager.Delete(*Filename);
    };
    FSavePackageArgs Args = MakeTestSaveArgs();
    const TArray<FLinearColor> FirstImage = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
    const TArray<FLinearColor> SecondImage = Render(Animation.Get(), 2, EOdysseyRenderingType::Render);
    if (!TestTrue(TEXT("Save animation package"), UPackage::SavePackage(Package, Animation.Get(), *Filename, Args))) { return false; }
    Package->Rename(*(PackageName + TEXT("_Original")), nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
    UPackage* LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
    if (!TestNotNull(TEXT("Reload animation package"), LoadedPackage)) { return false; }
    UOdysseyAnimation* Loaded = FindObject<UOdysseyAnimation>(LoadedPackage, *AssetName);
    if (!TestNotNull(TEXT("Reload animation"), Loaded)) { return false; }
    const UOdysseyAnimationLayerStackUserData* LoadedEditorData = Loaded->GetAssetUserData<UOdysseyAnimationLayerStackUserData>();
    if (!TestNotNull(TEXT("Editor data is saved with the animation"), LoadedEditorData)) { return false; }
    TestTrue(TEXT("Saved layer stack overrides the animation rendering"), Loaded->GetRenderingOverride() == LoadedEditorData->LayerStack.Get());
    if (!TestNotNull(TEXT("Editor animation retains its layer stack"), LoadedEditorData->LayerStack.Get())) { return false; }
    TestEqual(TEXT("Saved layer stack keeps its layers"), LoadedEditorData->LayerStack->GetRootLayers().Num(), 1);
    const int32 NumSavedTextures = Odyssey::AnimationEditorTests::CountTextures(LoadedPackage);
    TestEqual(TEXT("No frame texture is saved with the animation"), NumSavedTextures, 0);
    const TConstArrayView<FOdysseyAnimationImage> SavedImages = Loaded->GetImages();
    const FOdysseyAnimationRunTable& RunTable = Loaded->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    const bool bHasBothImages = TestEqual(TEXT("Saving stores both distinct images"), SavedImages.Num(), 2);
    const bool bHasBothRuns = TestEqual(TEXT("Saving stores a run per image"), Runs.Num(), 2);
    if (!bHasBothImages || !bHasBothRuns)
    {
        return false;
    }
    TestEqual(TEXT("First saved exposure"), Runs[0].Exposure, 2);
    TestEqual(TEXT("Second saved exposure"), Runs[1].Exposure, 3);
    // The saved pixels are the 8-bit encoding of the render: one encoding step of tolerance.
    const TArray<FLinearColor> FirstSavedPixels = Odyssey::AnimationEditorTests::DecodedPixels(SavedImages[0]);
    const TArray<FLinearColor> SecondSavedPixels = Odyssey::AnimationEditorTests::DecodedPixels(SavedImages[1]);
    ComparePixels(*this, TEXT("Reloaded first saved image"), FirstImage, FirstSavedPixels, 0.01f);
    ComparePixels(*this, TEXT("Reloaded second saved image"), SecondImage, SecondSavedPixels, 0.01f);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        TestNotNull(TEXT("Image is saved with the cell"), Cell(Loaded, Index)->GetTiledImage());
        TestNull(TEXT("No render texture is saved with the cell"), LegacyRenderTexture(Cell(Loaded, Index)));
        FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Cell(Loaded, Index)->GetClass(), TEXT("TiledImage"));
        if (TestNotNull(TEXT("Image property of the cell"), Property))
        {
            TestTrue(TEXT("Image property is stripped when cooking"), Property->HasAnyPropertyFlags(CPF_EditorOnly));
        }
    }
    ComparePixels(*this, TEXT("Reloaded first image"), FirstImage, Render(Loaded, 0, EOdysseyRenderingType::Render), 0.0001f);
    ComparePixels(*this, TEXT("Reloaded second image"), SecondImage, Render(Loaded, 2, EOdysseyRenderingType::Render), 0.0001f);
    Compare(*this, Loaded, 0);
    Compare(*this, Loaded, 2);
    if (bWriteCookFixtures)
    {
        const FString FixturePackage = TEXT("/Odyssey/Automation/Generated/") + FixtureId + TEXT("/") + Suffix;
        UPackage* CookPackage = CreatePackage(*FixturePackage);
        UOdysseyAnimation* CookAnimation = DuplicateObject<UOdysseyAnimation>(Loaded, CookPackage, *Suffix);
        const FString CookFilename = FPackageName::LongPackageNameToFilename(FixturePackage, TEXT(".uasset"));
        if (IFileManager::Get().FileExists(*CookFilename)) { AddError(TEXT("Cook fixture already exists")); return false; }
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(CookFilename), true);
        TestTrue(TEXT("Write cook fixture"), UPackage::SavePackage(CookPackage, CookAnimation, *CookFilename, Args));
        AddInfo(TEXT("Cook fixture: ") + FixturePackage + TEXT(".") + Suffix);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationColorCompositingTest, "Odyssey.Animation.Color.Compositing", Odyssey::AnimationTiledTests::Flags)
/**
 * New animations blend their layers with encoded colors, as painting applications do, and output linear colors.
 */
bool FOdysseyAnimationColorCompositingTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
    UOdysseyAnimation* const NewAnimation = MakeAnimation(GetTransientPackage(), EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    TestFalse(TEXT("New animations blend encoded colors"), Animation->UsesLinearCompositing());
    const TArray<FLinearColor> Single = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
    Animation->SetLinearCompositing(true);
    ComparePixels(*this, TEXT("A single layer renders the same colors in both modes"), Single, Render(Animation.Get(), 0, EOdysseyRenderingType::Render), 0.0001f);

    // A layer of a constant color blended at half opacity over the first cell.
    const FColor Top(200, 40, 120, 255);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation.Get());
    UOdysseyAnimationLayer* TopLayer = CastChecked<UOdysseyAnimationLayer>(LayerStack->AddLayer(UOdysseyAnimationLayerImageRaster::StaticClass()));
    UOdysseyAnimationCellImageRaster* TopCell = CastChecked<UOdysseyAnimationCellImageRaster>(TopLayer->AddCell(UOdysseyAnimationCellImageRaster::StaticClass()));
    TopCell->SetExposure(5);
    {
        Odyssey::RasterContentBlocks::EditBlock(TopCell->GetRasterContent(), [Top](ULIS::FBlock& Block)
        {
            for (int32 Y = 0; Y < Height; ++Y)
            {
                for (int32 X = 0; X < Width; ++X)
                {
                    Block.SetPixel(X, Y, ULIS::FColor(ULIS::Format_RGBA8, {Top.R, Top.G, Top.B, Top.A}));
                }
            }
        });
    }
    TopLayer->SetOpacity(0.5f);

    // The first cell is filled with the seed 47.
    TFunction<FColor(int32, int32)> Bottom = [](int32 X, int32 Y) { return FColor(47, uint8((X * 3 + Y * 5) % 251), 255 - 47, 255); };
    TFunction<void(const TCHAR*, const TArray<FLinearColor>&, bool)> CheckBlend = [this, &Bottom, &Top](const TCHAR* What, const TArray<FLinearColor>& Pixels, bool bLinear)
    {
        TArray<FLinearColor> Expected;
        for (int32 Index = 0; Index < Width * Height; ++Index)
        {
            const FColor B = Bottom(Index % Width, Index / Width);
            if (bLinear)
            {
                Expected.Add((FLinearColor::FromSRGBColor(B) + FLinearColor::FromSRGBColor(Top)) * 0.5f);
            }
            else
            {
                const FLinearColor Encoded = (FLinearColor(B.R, B.G, B.B, B.A) + FLinearColor(Top.R, Top.G, Top.B, Top.A)) / 510.0f;
                // Decode each channel exactly rather than through an 8-bit color.
                Expected.Add(FLinearColor(
                    Encoded.R <= 0.04045f ? Encoded.R / 12.92f : FMath::Pow((Encoded.R + 0.055f) / 1.055f, 2.4f),
                    Encoded.G <= 0.04045f ? Encoded.G / 12.92f : FMath::Pow((Encoded.G + 0.055f) / 1.055f, 2.4f),
                    Encoded.B <= 0.04045f ? Encoded.B / 12.92f : FMath::Pow((Encoded.B + 0.055f) / 1.055f, 2.4f),
                    1.0f));
            }
        }
        ComparePixels(*this, What, Expected, Pixels, 0.002f);
    };
    CheckBlend(TEXT("Linear compositing blends linear colors"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), true);
    Animation->SetLinearCompositing(false);
    CheckBlend(TEXT("Encoded compositing blends encoded colors and outputs linear colors"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), false);
    Compare(*this, Animation.Get(), 0);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationMergeTest, "Odyssey.Animation.Merge", Odyssey::AnimationTiledTests::Flags)

/**
 * Merging two raster layers whose cells have different exposures gives one layer whose frames show what both layers showed,
 * in 8-bit and float animations, with encoded and linear compositing. The merge is undoable.
 */
bool FOdysseyAnimationMergeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationTiledTests;
    constexpr int32 FrameCount = 5;
    for (EOdysseyAnimationFormat Format : { EOdysseyAnimationFormat::BGRA8, EOdysseyAnimationFormat::RGBAF })
    {
        for (bool bLinearCompositing : { false, true })
        {
            const FString Name = FString::Printf(TEXT("%s, %s compositing"), Format == EOdysseyAnimationFormat::BGRA8 ? TEXT("BGRA8") : TEXT("RGBAF"),
                bLinearCompositing ? TEXT("linear") : TEXT("encoded"));
            UOdysseyAnimation* Animation = MakeAnimation(GetTransientPackage(), Format);
            Animation->SetLinearCompositing(bLinearCompositing);
            UOdysseyAnimationLayerStack* Stack = OdysseyAnimationEditor::GetLayerStack(Animation);
            UOdysseyLayer* Bottom = Stack->GetRootLayers()[0];

            // A half transparent layer of one cell exposed for 4 frames, over cells exposed for 2 and 3 frames.
            UOdysseyAnimationLayer* Top = CastChecked<UOdysseyAnimationLayer>(Stack->AddLayer(UOdysseyAnimationLayerImageRaster::StaticClass()));
            UOdysseyAnimationCellImageRaster* TopCell = CastChecked<UOdysseyAnimationCellImageRaster>(Top->AddCell(UOdysseyAnimationCellImageRaster::StaticClass()));
            TopCell->SetExposure(4);
            Fill(TopCell, 120);
            Top->SetOpacity(0.5f);

            TArray<TArray<FLinearColor>> Frames;
            for (int32 Frame = 0; Frame < FrameCount; ++Frame)
            {
                Frames.Add(Render(Animation, Frame, EOdysseyRenderingType::Render));
            }
            const int32 LayerCount = Stack->GetRootLayers().Num();
            // Half an 8-bit step: the merge blends in float and the cells keep the blended values (RGBA16F or RGBA32F tiles).
            const float MergeTolerance = 0.5f / 255.0f;

            UOdysseyLayer* Merged = nullptr;
            {
                FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationTiledImageTests", "Merge", "Merge layers"));
                Merged = Stack->MergeLayers({ Bottom, Top });
            }
            if (!TestNotNull(Name + TEXT(": merge the layers"), Merged))
            {
                continue;
            }
            TestEqual(Name + TEXT(": the merged layer replaces both layers"), Stack->GetRootLayers().Num(), LayerCount - 1);
            for (int32 Frame = 0; Frame < FrameCount; ++Frame)
            {
                ComparePixels(*this, FString::Printf(TEXT("%s: merged frame %d"), *Name, Frame), Frames[Frame], Render(Animation, Frame, EOdysseyRenderingType::Render), MergeTolerance);
            }

            TestTrue(Name + TEXT(": undo the merge"), GEditor->UndoTransaction());
            TestEqual(Name + TEXT(": undo restores the layers"), Stack->GetRootLayers().Num(), LayerCount);
            for (int32 Frame = 0; Frame < FrameCount; ++Frame)
            {
                ComparePixels(*this, FString::Printf(TEXT("%s: undone frame %d"), *Name, Frame), Frames[Frame], Render(Animation, Frame, EOdysseyRenderingType::Render), 0.0001f);
            }
        }
    }
    return true;
}

#endif
