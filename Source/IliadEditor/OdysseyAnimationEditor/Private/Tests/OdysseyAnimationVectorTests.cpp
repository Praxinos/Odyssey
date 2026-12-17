// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Editor/Transactor.h"
#include "EditorValidatorSubsystem.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "ScopedTransaction.h"
#include "TextureCompiler.h"
#include "UObject/Linker.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationCellImageVector.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyAnimationLayerStackUserData.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyPaletteReferencer.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseyRenderingType.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorContent.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorLayer.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::AnimationVectorTests
{
using Odyssey::AnimationEditorTests::Width;
using Odyssey::AnimationEditorTests::Height;
using Odyssey::AnimationEditorTests::Flags;
using Odyssey::AnimationEditorTests::Render;
using Odyssey::AnimationEditorTests::ComparePixels;
using Odyssey::AnimationEditorTests::CheckUniform;

/** The colors the scene fills the canvas with; asymmetric, so that swapped channels are detected. */
const FColor Fill(200, 40, 120, 255);
const FColor OtherFill(30, 180, 90, 255);

/** The color a scene is drawn with when its layer shows no colors: the default monochrome color of FOdysseyVectorGroupPaint. */
const FColor Monochrome(160, 160, 160, 255);

/** Creates an animation with one layer of the given class, holding one cell of the given class exposed on two frames. */
UOdysseyAnimation* MakeAnimation(UObject* Outer, EOdysseyAnimationFormat Format, UClass* LayerClass, UClass* CellClass)
{
    UOdysseyAnimation* Animation = NewObject<UOdysseyAnimation>(Outer, NAME_None, RF_Public | RF_Transactional);
    Animation->Init(Width, Height, Format, 24.0f);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(LayerStack->AddLayer(LayerClass));
    LayerStack->SetCurrentLayer(Layer);
    Layer->AddCell(CellClass)->SetExposure(2);
    return Animation;
}

UOdysseyAnimationCell* FirstCell(const UOdysseyAnimation* Animation)
{
    return CastChecked<UOdysseyAnimationLayer>(OdysseyAnimationEditor::GetLayerStack(Animation)->GetRootLayers()[0])->GetCells()[0];
}

UOdysseyAnimationCellImageVector* FirstVectorCell(const UOdysseyAnimation* Animation)
{
    return CastChecked<UOdysseyAnimationCellImageVector>(FirstCell(Animation));
}

/** Sets the color of the background of the scene of a cell, which fills the canvas, and redraws the cell. */
void SetSceneColor(UOdysseyAnimationCellImageVector* Cell, const FColor& Color)
{
    FOdysseyVectorCell* VectorCell = Cell->GetVectorCell();
    VectorCell->GetScene()->GetBackgroundBucket().SetSolidColor(Color.R, Color.G, Color.B, Color.A);
    VectorCell->InvalidateRect();
    VectorCell->GetLayer()->RequestRedraw(VectorCell, 0);
}

/** Returns the linear color an animation renders for an 8-bit color of the render: decoded in 8-bit animations, as it is in float ones. */
FLinearColor Linear(const FColor& Color, EOdysseyAnimationFormat Format)
{
    return Format == EOdysseyAnimationFormat::BGRA8 ? FLinearColor::FromSRGBColor(Color) : Color.ReinterpretAsLinear();
}

/** The precision of the tiles: half floats for decoded colors, bytes otherwise. */
float Tolerance(EOdysseyAnimationFormat Format)
{
    return Format == EOdysseyAnimationFormat::BGRA8 ? 0.002f : 0.5f / 255.0f + 0.0001f;
}

const TCHAR* FormatName(EOdysseyAnimationFormat Format)
{
    return Format == EOdysseyAnimationFormat::BGRA8 ? TEXT("8-bit animation") : TEXT("float animation");
}

/** Creates an animation of a vector layer, holding one cell exposed on two frames, whose scene fills the canvas with SceneColor. */
UOdysseyAnimation* MakeVectorAnimation(UObject* Outer, EOdysseyAnimationFormat Format, FColor SceneColor)
{
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* Animation = MakeAnimation(Outer, Format, LayerClass, CellClass);
    UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation);
    SetSceneColor(Cell, SceneColor);
    return Animation;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorRenderTest, "Odyssey.Animation.Vector.Render", Odyssey::AnimationVectorTests::Flags)

/**
 * A vector cell renders its scene into a tiled image of 8-bit or half float tiles when its animation is first displayed,
 * and shows it on each of its frames.
 */
bool FOdysseyAnimationVectorRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : { EOdysseyAnimationFormat::BGRA8, EOdysseyAnimationFormat::RGBAF })
    {
        const FString Name = FormatName(Format);
        const float Precision = Tolerance(Format);
        UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, Fill);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
        TestNull(Name + TEXT(": the scene is not rendered before it is displayed"), Cell->GetVectorContent().GetTiledImage());

        const FLinearColor Expected = Linear(Fill, Format);
        const TArray<FLinearColor> Plain = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the animation shows the scene of its vector cell"), Plain, Expected, Precision);
        const TArray<FLinearColor> SecondFrame = Render(Animation.Get(), 1, EOdysseyRenderingType::Render);
        CheckUniform(*this, Name + TEXT(": the cell is shown on its second frame"), SecondFrame, Expected, Precision);
        const UOdysseyTiledImage* Image = Cell->GetVectorContent().GetTiledImage();
        if (!TestNotNull(Name + TEXT(": the render is held by a tiled image"), Image))
        {
            return false;
        }
        // A memory and precision decision the uniform colors above cannot see: float tiles would pass them at four times the memory.
        TestEqual(Name + TEXT(": the tiles hold the colors the animation renders"), Image->GetFormat(),
            Format == EOdysseyAnimationFormat::BGRA8 ? EOdysseyTiledImageFormat::RGBA16F : EOdysseyTiledImageFormat::RGBA8);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorOutOfPegsTest, "Odyssey.Animation.Vector.OutOfPegs", Odyssey::AnimationVectorTests::Flags)

/** A vector cell applies its out of pegs transform as a raster cell holding the same pixels does. */
bool FOdysseyAnimationVectorOutOfPegsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : { EOdysseyAnimationFormat::BGRA8, EOdysseyAnimationFormat::RGBAF })
    {
        const FString Name = FormatName(Format);
        const float Precision = Tolerance(Format);
        UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, Fill);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
        const TArray<FLinearColor> Plain = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);

        // A raster cell holding the same pixels is the reference of the out of pegs transform.
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
        UOdysseyAnimation* const NewRasterAnimation = MakeAnimation(TransientPackage, Format, RasterLayerClass, RasterCellClass);
        TStrongObjectPtr<UOdysseyAnimation> RasterAnimation(NewRasterAnimation);
        UOdysseyAnimationCell* const RasterFirstCell = FirstCell(RasterAnimation.Get());
        UOdysseyAnimationCellImageRaster* RasterCell = CastChecked<UOdysseyAnimationCellImageRaster>(RasterFirstCell);
        FOdysseyRasterContent& RasterContent = RasterCell->GetRasterContent();
        Odyssey::RasterContentBlocks::EditBlock(RasterContent, [](ULIS::FBlock& Block) -> void
        {
            for (int32 Y = 0; Y < Height; ++Y)
            {
                for (int32 X = 0; X < Width; ++X)
                {
                    Block.SetPixel(X, Y, ULIS::FColor(ULIS::Format_RGBA8, { Fill.R, Fill.G, Fill.B, Fill.A }));
                }
            }
        });
        FOdysseyAnimationCellOutOfPegs Pegs;
        Pegs.Pan = FVector2D(7, -4);
        Pegs.Rotation = 17;
        Pegs.Scale = FVector2D(80, 80);
        Cell->SetOutOfPegs(Pegs);
        RasterCell->SetOutOfPegs(Pegs);
        const TArray<FLinearColor> Moved = Render(Animation.Get(), 0, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
        const TArray<FLinearColor> RasterMoved = Render(RasterAnimation.Get(), 0, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
        ComparePixels(*this, Name + TEXT(": the vector cell is moved out of pegs as a raster cell"), RasterMoved, Moved, Precision);
        TestFalse(Name + TEXT(": the out of pegs transform changes the render"), Moved == Plain);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorDuplicateTest, "Odyssey.Animation.Vector.Duplicate", Odyssey::AnimationVectorTests::Flags)

/** A duplicated vector cell renders from its own scene into its own image: the edits of the duplicate do not change the original. */
bool FOdysseyAnimationVectorDuplicateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EOdysseyAnimationFormat Format : { EOdysseyAnimationFormat::BGRA8, EOdysseyAnimationFormat::RGBAF })
    {
        const FString Name = FormatName(Format);
        const float Precision = Tolerance(Format);
        UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, Fill);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
        const TArray<FLinearColor> Plain = Render(Animation.Get(), 0, EOdysseyRenderingType::Render);
        const FLinearColor Expected = Linear(Fill, Format);
        CheckUniform(*this, Name + TEXT(": the original shows its scene"), Plain, Expected, Precision);
        const FOdysseyVectorContent& Content = Cell->GetVectorContent();
        const UOdysseyTiledImage* Image = Content.GetTiledImage();
        if (!TestNotNull(Name + TEXT(": the original renders into a tiled image"), Image))
        {
            return false;
        }

        UOdysseyAnimation* const NewDuplicate = DuplicateObject<UOdysseyAnimation>(Animation.Get(), TransientPackage);
        TStrongObjectPtr<UOdysseyAnimation> Duplicate(NewDuplicate);
        UOdysseyAnimationCellImageVector* DuplicateCell = FirstVectorCell(Duplicate.Get());
        const FOdysseyVectorContent& DuplicateContent = DuplicateCell->GetVectorContent();
        TestNull(Name + TEXT(": the render is not duplicated"), DuplicateContent.GetTiledImage());
        TestTrue(Name + TEXT(": the duplicate has its own scene"), DuplicateCell->GetVectorCell() != Cell->GetVectorCell());
        CheckUniform(*this, Name + TEXT(": the duplicate shows the duplicated scene"), Render(Duplicate.Get(), 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);
        const UOdysseyTiledImage* DuplicateImage = DuplicateContent.GetTiledImage();
        if (TestNotNull(Name + TEXT(": the duplicate renders into a tiled image"), DuplicateImage))
        {
            TestTrue(Name + TEXT(": the duplicate renders into its own image"), DuplicateImage != Image);
        }

        SetSceneColor(DuplicateCell, OtherFill);
        CheckUniform(*this, Name + TEXT(": the duplicate shows the edits of its scene"), Render(Duplicate.Get(), 0, EOdysseyRenderingType::Render), Linear(OtherFill, Format), Precision);
        CheckUniform(*this, Name + TEXT(": the original is not changed by the edits of the duplicate"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorUndoTest, "Odyssey.Animation.Vector.UndoClear", Odyssey::AnimationVectorTests::Flags)

/**
 * Undoing the clear of a vector cell shows the previous render, whether the clear was displayed after its transaction,
 * or within it. The tiles are not recorded in the transaction: the undo redraws the scene.
 */
bool FOdysseyAnimationVectorUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = Tolerance(Format);
    UPackage* const TransientPackage = GetTransientPackage();
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format, LayerClass, CellClass);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
    SetSceneColor(Cell, Fill);
    CheckUniform(*this, TEXT("The scene is rendered"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);

    {
        // The clear is undoable within a transaction.
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "Clear", "Clear the cell"));
        Cell->Clear();
    }
    CheckUniform(*this, TEXT("The cleared cell renders nothing"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), FLinearColor::Transparent, Precision);
    TestTrue(TEXT("Undo the clear"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The undone clear shows the previous render"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);
    TestTrue(TEXT("Redo the clear"), GEditor->RedoTransaction());
    CheckUniform(*this, TEXT("The redone clear renders nothing"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), FLinearColor::Transparent, Precision);
    TestTrue(TEXT("Undo the clear again"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The clear undone again shows the previous render"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "ClearDisplayed", "Clear and display the cell"));
        Cell->Clear();
        CheckUniform(*this, TEXT("The clear displayed within its transaction renders nothing"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), FLinearColor::Transparent, Precision);
    }
    const FTransaction* Displayed = GEditor->Trans->GetTransaction(GEditor->Trans->GetQueueLength() - 1);
    const FOdysseyVectorContent& DisplayedContent = Cell->GetVectorContent();
    const UOdysseyTiledImage* DisplayedImage = DisplayedContent.GetTiledImage();
    const bool bHasTransaction = TestNotNull(TEXT("The displayed clear is recorded in a transaction"), Displayed);
    const bool bHasImage = TestNotNull(TEXT("The displayed clear renders into a tiled image"), DisplayedImage);
    if (bHasTransaction && bHasImage)
    {
        TestFalse(TEXT("The transaction does not record the tiles"), Displayed->ContainsObject(DisplayedImage));
    }
    TestTrue(TEXT("Undo the displayed clear"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The undone displayed clear shows the previous render"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorUndoCellsTest, "Odyssey.Animation.Vector.UndoCells", Odyssey::AnimationVectorTests::Flags)

/**
 * Undoing a change of the cells of a vector layer, e.g. in the timeline, gives its vector layer the restored cells,
 * from which the inbetweens of the cells are drawn.
 */
bool FOdysseyAnimationVectorUndoCellsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8, LayerClass, CellClass);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* First = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayerImageVector* Layer = CastChecked<UOdysseyAnimationLayerImageVector>(First->GetLayer());
    TSharedPtr<FOdysseyVectorLayer> VectorLayer = Layer->GetVectorLayer();

    UOdysseyAnimationCellImageVector* Added = nullptr;
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "AddCell", "Add a cell"));
        Layer->Modify();
        Added = Cast<UOdysseyAnimationCellImageVector>(Layer->AddCell(UOdysseyAnimationCellImageVector::StaticClass()));
    }
    if (!TestNotNull(TEXT("A vector cell is added"), Added))
    {
        return false;
    }
    TestTrue(TEXT("The vector layer holds the added cell"), VectorLayer->Contains(Added->GetVectorCell()));

    TestTrue(TEXT("Undo the added cell"), GEditor->UndoTransaction());
    TestEqual(TEXT("The layer holds its cell again"), Layer->GetCells().Num(), 1);
    TestFalse(TEXT("The vector layer no longer holds the removed cell"), VectorLayer->Contains(Added->GetVectorCell()));
    TestTrue(TEXT("The vector layer still holds the remaining cell"), VectorLayer->Contains(First->GetVectorCell()));

    TestTrue(TEXT("Redo the added cell"), GEditor->RedoTransaction());
    TestEqual(TEXT("The layer holds both cells"), Layer->GetCells().Num(), 2);
    TestTrue(TEXT("The vector layer holds the restored cell"), VectorLayer->Contains(Added->GetVectorCell()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorAddedCellRevisionTest, "Odyssey.Animation.Vector.AddedCellRevisesLayer", Odyssey::AnimationVectorTests::Flags)

/** A cell added to a vector layer may change the inbetweens of the other cells, which their frames do not list: the layer takes a new revision. */
bool FOdysseyAnimationVectorAddedCellRevisionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8, LayerClass, CellClass);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const First = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayer* const Layer = First->GetLayer();
    const FOdysseyRenderingCompositionEntry Before = Layer->GetRenderingCompositionEntry();

    Layer->AddCell(CellClass);

    const FOdysseyRenderingCompositionEntry After = Layer->GetRenderingCompositionEntry();
    TestFalse(TEXT("The revision of the layer is kept"), After == Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorUndoCellsRevisionTest, "Odyssey.Animation.Vector.UndoCellsRevisesLayer", Odyssey::AnimationVectorTests::Flags)

/** Undoing a cell added to a vector layer may change the inbetweens of the other cells, as adding it did: the layer takes a new revision. */
bool FOdysseyAnimationVectorUndoCellsRevisionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8, LayerClass, CellClass);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const First = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayer* const Layer = First->GetLayer();
    {
        const FScopedTransaction Transaction(NSLOCTEXT("OdysseyAnimationVectorTests", "AddCellToUndo", "Add a cell"));
        Layer->Modify();
        Layer->AddCell(CellClass);
    }
    const FOdysseyRenderingCompositionEntry Before = Layer->GetRenderingCompositionEntry();

    const bool bUndone = GEditor->UndoTransaction();

    TestTrue(TEXT("Undo the added cell"), bUndone);
    const FOdysseyRenderingCompositionEntry After = Layer->GetRenderingCompositionEntry();
    TestFalse(TEXT("The revision of the layer is kept"), After == Before);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorPersistenceTest, "Odyssey.Animation.Vector.Persistence", Odyssey::AnimationVectorTests::Flags)

/**
 * The scene of a vector cell is saved, not its render: a loaded cell renders its scene when displayed, without dirtying its package.
 * The render texture of a cell saved before the tiled image held the render still loads, and is no longer saved.
 */
bool FOdysseyAnimationVectorPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    FScopedDisableValidateOnSave DisableValidation;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = Tolerance(Format);
    const FString Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const Odyssey::AnimationEditorTests::FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationVectorTest/"));
    const FString PackageName = MountPoint.Mount + Id;
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT { FileManager.Delete(*Filename); };
    FSavePackageArgs Args = Odyssey::AnimationEditorTests::MakeTestSaveArgs();

    UPackage* Package = CreatePackage(*PackageName);
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(Package, Format, LayerClass, CellClass);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
    SetSceneColor(Cell, Fill);
    CheckUniform(*this, TEXT("The scene is rendered before saving"), Render(Animation.Get(), 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);
    {
        // Public, so that the save writes it as the former render texture was: referenced by a property that no longer exists.
        // Remove the former render texture part with the loading of vector cells saved before the tiled image held their render.
        UTexture2D* LegacyTexture = NewObject<UTexture2D>(Cell, TEXT("Texture"), RF_Public);
        TArray<FColor> LegacyPixels;
        LegacyPixels.Init(Fill, 4 * 4);
        LegacyTexture->Source.Init(4, 4, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(LegacyPixels.GetData()));
        LegacyTexture->MipGenSettings = TMGS_NoMipmaps;
        LegacyTexture->UpdateResource();
        FTextureCompilingManager::Get().FinishCompilation({ LegacyTexture });
    }
    const FString AssetName = Animation->GetName();
    if (!TestTrue(TEXT("Save the animation"), UPackage::SavePackage(Package, Animation.Get(), *Filename, Args)))
    {
        return false;
    }
    // Keep the original alive under another name to force a real disk load.
    Package->Rename(*(PackageName + TEXT("_Original")), nullptr, REN_DontCreateRedirectors | REN_NonTransactional);

    UPackage* LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
    UOdysseyAnimation* Loaded = LoadedPackage ? FindObject<UOdysseyAnimation>(LoadedPackage, *AssetName) : nullptr;
    if (!TestNotNull(TEXT("Load the animation"), Loaded))
    {
        return false;
    }
    UOdysseyAnimationCellImageVector* LoadedCell = FirstVectorCell(Loaded);
    UTexture2D* LoadedLegacyTexture = FindObject<UTexture2D>(LoadedCell, TEXT("Texture"));
    TestNotNull(TEXT("The former render texture is loaded with the cell"), LoadedLegacyTexture);
    TestNull(TEXT("The render is not saved"), LoadedCell->GetVectorContent().GetTiledImage());
    // Loading the cell requests a redraw, which tells the layer stack: it must not dirty the package while loading.
    TestFalse(TEXT("Loading does not dirty the package"), LoadedPackage->IsDirty());
    LoadedPackage->SetDirtyFlag(false);

    CheckUniform(*this, TEXT("The loaded cell renders its saved scene"), Render(Loaded, 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);
    TestNotNull(TEXT("The loaded cell renders into a tiled image"), LoadedCell->GetVectorContent().GetTiledImage());
    TestFalse(TEXT("Displaying the loaded vector cell does not dirty its package"), LoadedPackage->IsDirty());
    // Check that this package can be dirtied, so that the check above is meaningful.
    LoadedCell->Modify();
    TestTrue(TEXT("Editing the loaded cell dirties its package"), LoadedPackage->IsDirty());
    LoadedPackage->SetDirtyFlag(false);

    // Once loaded, nothing references the former render texture: the next save drops it.
    if (LoadedLegacyTexture)
    {
        LoadedLegacyTexture->ClearFlags(RF_Public);
    }
    if (!TestTrue(TEXT("Save the loaded animation"), UPackage::SavePackage(LoadedPackage, Loaded, *Filename, Args)))
    {
        return false;
    }
    LoadedPackage->Rename(*(PackageName + TEXT("_Loaded")), nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
    UPackage* ReloadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
    // Release the file before it is deleted.
    ON_SCOPE_EXIT { if (ReloadedPackage) { ResetLoaders(ReloadedPackage); } };
    UOdysseyAnimation* Reloaded = ReloadedPackage ? FindObject<UOdysseyAnimation>(ReloadedPackage, *AssetName) : nullptr;
    if (!TestNotNull(TEXT("Reload the animation"), Reloaded))
    {
        return false;
    }
    TestNull(TEXT("The former render texture is not saved again"), FindObject<UTexture2D>(FirstVectorCell(Reloaded), TEXT("Texture")));
    CheckUniform(*this, TEXT("The resaved cell renders its scene"), Render(Reloaded, 0, EOdysseyRenderingType::Render), Linear(Fill, Format), Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorDisplayOptionsImageTest, "Odyssey.Animation.Vector.DisplayOptionsStayOutOfImages", Odyssey::AnimationVectorTests::Flags)

/**
 * The colors off and the wireframe of a vector layer are display options: the editor shows the scene drawn with them,
 * whereas the images rendered when the animation is saved, and so cooked, show the scene in its colors.
 */
bool FOdysseyAnimationVectorDisplayOptionsImageTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    FScopedDisableValidateOnSave DisableValidation;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = Tolerance(Format);
    const FString Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const Odyssey::AnimationEditorTests::FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationVectorTest/"));
    const FString PackageName = MountPoint.Mount + Id;
    const FString Filename = MountPoint.Directory / (Id + TEXT(".uasset"));
    IFileManager& FileManager = IFileManager::Get();
    FileManager.MakeDirectory(*MountPoint.Directory, true);
    ON_SCOPE_EXIT { FileManager.Delete(*Filename); };

    UPackage* Package = CreatePackage(*PackageName);
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(Package, Format, Fill);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    Layer->SetIsColored(false);
    // The scene has no path: the wireframe draws nothing over the monochrome background.
    Layer->SetIsWireframe(true);
    const FLinearColor ExpectedMonochrome = Linear(Monochrome, Format);
    const TArray<FLinearColor> EditorPixels = Render(Animation.Get(), 0, EOdysseyRenderingType::Editor);
    CheckUniform(*this, TEXT("The editor shows the scene without its colors"), EditorPixels, ExpectedMonochrome, Precision);

    // The images are rendered in UOdysseyAnimation::PreSave(), which any save calls.
    const FSavePackageArgs Args = Odyssey::AnimationEditorTests::MakeTestSaveArgs();
    const bool bSaved = UPackage::SavePackage(Package, Animation.Get(), *Filename, Args);
    if (!TestTrue(TEXT("Save the animation"), bSaved))
    {
        return false;
    }
    const TConstArrayView<FOdysseyAnimationImage> SavedImages = Animation->GetImages();
    if (!TestEqual(TEXT("The cell shown on two frames is rendered once"), SavedImages.Num(), 1))
    {
        return false;
    }
    const TArray<FLinearColor> SavedPixels = Odyssey::AnimationEditorTests::DecodedPixels(SavedImages[0]);
    const FLinearColor ExpectedFill = Linear(Fill, Format);
    CheckUniform(*this, TEXT("The saved image shows the scene in its colors"), SavedPixels, ExpectedFill, Precision);
    const TArray<FLinearColor> EditorPixelsAfterSave = Render(Animation.Get(), 0, EOdysseyRenderingType::Editor);
    CheckUniform(*this, TEXT("The editor still shows the scene without its colors"), EditorPixelsAfterSave, ExpectedMonochrome, Precision);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorColorsOffCompositionTest, "Odyssey.Animation.Vector.ColorsOffKeepFinalComposition", Odyssey::AnimationVectorTests::Flags)

/** Hiding the colors of a vector layer refreshes the views and keeps the composition of the final render, which shows the colors. */
bool FOdysseyAnimationVectorColorsOffCompositionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, Fill);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const Cell = FirstVectorCell(NewAnimation);
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* const Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    // The scene is drawn when first rendered: render it before reading the composition.
    Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    Render(NewAnimation, 0, EOdysseyRenderingType::Editor);
    const TArray<FOdysseyRenderingCompositionEntry> Before = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    const FGuid CellId = Cell->GetRenderingId();
    const Odyssey::AnimationEditorTests::FRenderingChangeCounter Changes(CellId);

    Layer->SetIsColored(false);
    // The editor render is drawn again with the display option when displayed.
    const TArray<FLinearColor> EditorPixels = Render(NewAnimation, 0, EOdysseyRenderingType::Editor);

    const FLinearColor ExpectedMonochrome = Linear(Monochrome, Format);
    const float Precision = Tolerance(Format);
    CheckUniform(*this, TEXT("The editor shows the scene without its colors"), EditorPixels, ExpectedMonochrome, Precision);
    const TArray<FOdysseyRenderingCompositionEntry> After = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the cell"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorWireframeCompositionTest, "Odyssey.Animation.Vector.WireframeKeepsFinalComposition", Odyssey::AnimationVectorTests::Flags)

/** Showing the wireframe of a vector layer refreshes the views and keeps the composition of the final render, which ignores it. */
bool FOdysseyAnimationVectorWireframeCompositionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, Fill);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* const Cell = FirstVectorCell(NewAnimation);
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* const Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    // The scene is drawn when first rendered: render it before reading the composition.
    Render(NewAnimation, 0, EOdysseyRenderingType::Render);
    Render(NewAnimation, 0, EOdysseyRenderingType::Editor);
    const TArray<FOdysseyRenderingCompositionEntry> Before = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    const FGuid CellId = Cell->GetRenderingId();
    const Odyssey::AnimationEditorTests::FRenderingChangeCounter Changes(CellId);

    Layer->SetIsWireframe(true);
    // The editor render is drawn again with the display option when displayed.
    const TArray<FLinearColor> EditorPixels = Render(NewAnimation, 0, EOdysseyRenderingType::Editor);

    // The scene has no path: the wireframe draws nothing over the background.
    const FLinearColor ExpectedFill = Linear(Fill, Format);
    const float Precision = Tolerance(Format);
    CheckUniform(*this, TEXT("The editor shows the background of the scene"), EditorPixels, ExpectedFill, Precision);
    const TArray<FOdysseyRenderingCompositionEntry> After = Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
    TestTrue(TEXT("The composition of the final render is kept"), After == Before);
    TestEqual(TEXT("Announced changes of the image of the cell"), Changes.GetNumValueChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorDisplayOptionsPlayerTest, "Odyssey.Animation.Vector.DisplayOptionsFollowPlayerRenderType", Odyssey::AnimationVectorTests::Flags)

/**
 * A player shows the display options of a vector layer while it renders for the editor, not while it renders the final frames,
 * e.g. when playing: switching back to editor renders shows them again.
 */
bool FOdysseyAnimationVectorDisplayOptionsPlayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    const EOdysseyAnimationFormat Format = EOdysseyAnimationFormat::BGRA8;
    const float Precision = Tolerance(Format);
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeVectorAnimation(TransientPackage, Format, Fill);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageVector* Cell = FirstVectorCell(Animation.Get());
    UOdysseyAnimationLayer* const CellLayer = Cell->GetLayer();
    UOdysseyAnimationLayerImageVector* Layer = CastChecked<UOdysseyAnimationLayerImageVector>(CellLayer);
    Layer->SetIsColored(false);

    UOdysseyAnimationPlayer* const NewPlayer = NewObject<UOdysseyAnimationPlayer>();
    TStrongObjectPtr<UOdysseyAnimationPlayer> Player(NewPlayer);
    Player->SetRenderType(EOdysseyRenderingType::Editor);
    Player->SetAnimation(Animation.Get());
    // The player updates its render target when it ticks, as in the editor.
    FTickableEditorObject* const Tickable = Player.Get();
    auto ReadPlayer = [&Player, Tickable]() -> TArray<FLinearColor>
    {
        UTextureRenderTarget2D* const Target = Player->GetRenderTarget();
        Tickable->Tick(0.0f);
        if (!Target)
        {
            UE_LOGF(LogTemp, Error, "The player of %ls has no render target.", *GetNameSafe(Player->GetAnimation()));
            return {};
        }
        return Odyssey::AnimationEditorTests::ReadPixels(Target);
    };

    const FLinearColor ExpectedMonochrome = Linear(Monochrome, Format);
    const FLinearColor ExpectedFill = Linear(Fill, Format);
    const TArray<FLinearColor> Editor = ReadPlayer();
    CheckUniform(*this, TEXT("Editor renders show the scene without its colors"), Editor, ExpectedMonochrome, Precision);
    Player->SetRenderType(EOdysseyRenderingType::Render);
    const TArray<FLinearColor> Final = ReadPlayer();
    CheckUniform(*this, TEXT("Final renders show the scene in its colors"), Final, ExpectedFill, Precision);
    Player->SetRenderType(EOdysseyRenderingType::Editor);
    const TArray<FLinearColor> EditorAgain = ReadPlayer();
    CheckUniform(*this, TEXT("Back to editor renders, the scene is shown without its colors again"), EditorAgain, ExpectedMonochrome, Precision);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorLoadTrustTest, "Odyssey.Animation.Vector.LoadedCellStaysTrusted", Odyssey::AnimationVectorTests::Flags)
/** Saving a loaded animation of a vector cell nothing edited renders no image, although loading the cell redraws it. */
bool FOdysseyAnimationVectorLoadTrustTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    using Odyssey::AnimationEditorTests::FReloadedAnimation;
    using Odyssey::AnimationEditorTests::FSavedAnimation;
    using Odyssey::AnimationEditorTests::FScopedTestMountPoint;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationVectorTest/"));
    const FSavedAnimation Animation(MountPoint, [](UPackage* Package) -> UOdysseyAnimation*
    {
        return MakeVectorAnimation(Package, EOdysseyAnimationFormat::BGRA8, Fill);
    });
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    // The save of the original renders: a save that renders nothing after the load is not one that cannot render.
    if (!TestEqual(TEXT("Images rendered by the save of the original"), SavedAnimation->GetNumRenderedImages(), 1))
    {
        return false;
    }

    const FReloadedAnimation Reloaded(SavedAnimation);
    const UOdysseyAnimation* const Loaded = Reloaded.Get();
    if (!TestNotNull(TEXT("Reload the animation"), Loaded))
    {
        return false;
    }

    const FString& Filename = Animation.GetFilename();
    const bool bSavedAgain = Reloaded.Save(Filename);
    TestTrue(TEXT("Save the loaded animation"), bSavedAgain);
    TestEqual(TEXT("Images rendered by the save of the loaded animation"), Loaded->GetNumRenderedImages(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationVectorPaletteRefreshTest, "Odyssey.Animation.Vector.PaletteRefreshSavesRedrawnImage", Odyssey::AnimationVectorTests::Flags)
/** Refreshing a palette saves the animation with the image of its redrawn vector cell rendered again, and leaves its package saved. */
bool FOdysseyAnimationVectorPaletteRefreshTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationVectorTests;
    using Odyssey::AnimationEditorTests::FSavedAnimation;
    using Odyssey::AnimationEditorTests::FScopedTestMountPoint;
    FScopedDisableValidateOnSave DisableValidation;
    const FScopedTestMountPoint MountPoint(TEXT("/OdysseyAnimationVectorTest/"));
    const FSavedAnimation Animation(MountPoint, [](UPackage* Package) -> UOdysseyAnimation*
    {
        return MakeVectorAnimation(Package, EOdysseyAnimationFormat::BGRA8, Fill);
    });
    UOdysseyAnimation* const SavedAnimation = Animation.Get();
    const bool bSaved = Animation.Save();
    if (!TestTrue(TEXT("Save"), bSaved))
    {
        return false;
    }

    // The refresh saves the animation as the asset it is in a project: standalone.
    SavedAnimation->SetFlags(RF_Standalone);
    ON_SCOPE_EXIT
    {
        SavedAnimation->ClearFlags(RF_Standalone);
    };
    const int32 NumRenderedBefore = SavedAnimation->GetNumRenderedImages();
    IOdysseyPaletteReferencer* const Referencer = Cast<IOdysseyPaletteReferencer>(SavedAnimation);
    if (!TestNotNull(TEXT("The animation references palettes"), Referencer))
    {
        return false;
    }

    // The cells redraw whichever palette is refreshed.
    Referencer->OnRefreshReferencedPalette(nullptr);
    const int32 NumRenderedByRefresh = SavedAnimation->GetNumRenderedImages() - NumRenderedBefore;
    const UPackage* const Package = SavedAnimation->GetPackage();
    TestEqual(TEXT("Images rendered by the save of the refresh"), NumRenderedByRefresh, 1);
    TestFalse(TEXT("The refresh leaves the package saved"), Package->IsDirty());
    return true;
}
#endif
