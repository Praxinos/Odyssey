// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPaintEngine.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "ScopedTransaction.h"
#include "TextureCompiler.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationRenderContext.h"
#include "Editing/OdysseyRasterBlockEdit.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRenderContext.h"
#include "Editing/OdysseyStrokeEdit.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTileId.h"
#include "OdysseyTileManagerDiagnostics.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::PaintEngineTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
const FIntPoint DefaultSize(90, 70);
const FLinearColor Background(0.25f, 0.5f, 0.75f, 1.0f);
const FLinearColor Red(1.0f, 0.0f, 0.0f, 1.0f);
const FIntRect StrokeRect(10, 12, 30, 25);
const FIntPoint Inside(15, 15);
const FIntPoint Outside(60, 50);
/** Half a step of an 8-bit channel. */
const float Tolerance = 0.5f / 255.0f + 0.0001f;
/** A step of an 8-bit channel, for a blend rounded once more. */
const float BlendTolerance = 1.0f / 255.0f + 0.0001f;
/** Encoded bytes differ by at most one step. */
constexpr int32 ByteTolerance = 1;
const FLinearColor Invalid(-1.0f, -1.0f, -1.0f, -1.0f);

using Odyssey::PainterEditorTests::EEncoding;

/** Which edit the paint engine paints into. */
enum class EBackend : uint8
{
    /**
     * A block edit, composed on the CPU, as Transform and Bucket begin.
     * Transitional: remove with FOdysseyRasterBlockEdit, once Transform and Bucket begin stroke or GPU edits.
     */
    Block,
    /** A stroke edit, composed on the GPU, as Drawing, Eraser and Primitive begin. */
    Stroke,
};

/** A raster layer of a new BGRA8 texture filled with the background color, and its texture. */
struct FTestLayer
{
    /** Keeps the texture alive for the test. */
    TStrongObjectPtr<UTexture2D> Texture;
    /** The current layer of the layer stack of the texture, painted into. */
    UOdysseyTextureLayerImageRaster* Layer = nullptr;
    /** The size of the canvas, in pixels. */
    FIntPoint Size;
};

/** Creates a raster layer of a new BGRA8 texture of a size and an encoding, filled with the background color. */
FTestLayer MakeLayer(FIntPoint Size, EEncoding Encoding)
{
    const FColor BackgroundBytes = Background.QuantizeRound();
    Odyssey::PainterEditorTests::FTestTexture Texture = Odyssey::PainterEditorTests::MakeFilledTestTexture(Size, BackgroundBytes, Encoding, TC_VectorDisplacementmap);
    FTestLayer Test;
    Test.Size = Size;
    Test.Texture = MoveTemp(Texture.Texture);
    Test.Layer = Texture.Layer;
    return Test;
}

/** Begins an edit of a content with a backend and paints into it; returns false when no edit began. */
bool BeginEdit(FOdysseyPaintEngine& Engine, FOdysseyRasterContent& Content, EBackend Backend)
{
    if (Backend == EBackend::Block)
    {
        const TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
        if (!Edit)
        {
            return false;
        }

        Engine.BeginEdit(Edit.ToSharedRef());
        return true;
    }

    const TSharedPtr<FOdysseyStrokeEdit> Edit = FOdysseyStrokeEdit::Begin(Content);
    if (!Edit)
    {
        return false;
    }

    Engine.BeginEdit(Edit.ToSharedRef());
    return true;
}

/** Begins another edit of a content, as another tool would, with a backend; returns how to end it. */
TFunction<void()> BeginOtherEdit(FOdysseyRasterContent& Content, EBackend Backend)
{
    if (Backend == EBackend::Block)
    {
        const TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
        return [Edit]() -> void
        {
            if (Edit)
            {
                Edit->End();
            }
        };
    }

    const TSharedPtr<FOdysseyStrokeEdit> Edit = FOdysseyStrokeEdit::Begin(Content);
    return [Edit]() -> void
    {
        if (Edit)
        {
            Edit->End();
        }
    };
}

/** Draws an opaque color into a rect of the BGRA8 paint block, as a brush does; nothing without paint block. */
void PaintRect(FOdysseyPaintEngine& Engine, FIntRect Rect, FColor Color)
{
    const TSharedPtr<::ULIS::FBlock> PaintBlock = Engine.GetPaintBlock();
    if (!PaintBlock)
    {
        UE_LOGF(LogTemp, Error, "Cannot paint: the paint engine has no paint block.");
        return;
    }

    for (int32 PixelY = Rect.Min.Y; PixelY < Rect.Max.Y; ++PixelY)
    {
        for (int32 PixelX = Rect.Min.X; PixelX < Rect.Max.X; ++PixelX)
        {
            uint8* Pixel = PaintBlock->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            Pixel[0] = Color.B;
            Pixel[1] = Color.G;
            Pixel[2] = Color.R;
            Pixel[3] = Color.A;
        }
    }
    const ::ULIS::FRectI Dirty = ::ULIS::FRectI::FromMinMax(Rect.Min.X, Rect.Min.Y, Rect.Max.X, Rect.Max.Y);
    PaintBlock->Dirty(Dirty);
}

/** Draws the opaque red stroke. */
void PaintStroke(FOdysseyPaintEngine& Engine)
{
    PaintRect(Engine, StrokeRect, FColor::Red);
}

TArray<FLinearColor> ReadTarget(UTextureRenderTarget2D* Target)
{
    FlushRenderingCommands();
    TArray<FLinearColor> Pixels;
    FReadSurfaceDataFlags Flags(RCM_MinMax);
    Flags.SetLinearToGamma(false);
    FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
    Resource->ReadLinearColorPixels(Pixels, Flags);
    return Pixels;
}

/** Creates a float render target of a size. */
[[nodiscard]] TStrongObjectPtr<UTextureRenderTarget2D> CreateTarget(FIntPoint Size)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>());
    Target->InitCustomFormat(Size.X, Size.Y, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

/** Returns a pixel of a canvas, or the invalid color. */
FLinearColor PixelAt(TConstArrayView<FLinearColor> Pixels, FIntPoint Size, FIntPoint Position)
{
    const int32 Index = Position.Y * Size.X + Position.X;
    if (!Pixels.IsValidIndex(Index))
    {
        return Invalid;
    }
    return Pixels[Index];
}

/** Renders the pixels shown by the views, i.e. through the active edit sessions. */
TArray<FLinearColor> RenderShown(const FTestLayer& Test)
{
    FOdysseyRenderContext Context;
    FOdysseyRasterEditSession::AddOverrides(Context);
    IOdysseyTextureRenderingAbility::FRenderFunction Draw;
    if (!Test.Layer->BuildRenderFunction(Context, Draw))
    {
        UE_LOGF(LogTemp, Error, "Cannot build the render function of %ls.", *GetNameSafe(Test.Layer));
        return {};
    }

    const TStrongObjectPtr<UTextureRenderTarget2D> Target = CreateTarget(Test.Size);
    const FIntRect Canvas(FIntPoint::ZeroValue, Test.Size);
    ENQUEUE_RENDER_COMMAND(OdysseyPaintEngineTestRender)(
        [Target = Target.Get(), Draw = MoveTemp(Draw), Canvas](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder Graph(RHICmdList);
            FRDGTextureRef Destination = Target->GetRenderTargetResource()->GetRenderTargetTexture(Graph);
            AddClearRenderTargetPass(Graph, Destination, FLinearColor::Transparent);
            Draw(Graph, GMaxRHIShaderPlatform, Destination, Canvas, Canvas, FMatrix::Identity);
            Graph.Execute();
        });
    return ReadTarget(Target.Get());
}

/** Reads a pixel shown by the views. */
FLinearColor ReadShown(const FTestLayer& Test, FIntPoint Position)
{
    const TArray<FLinearColor> Pixels = RenderShown(Test);
    return PixelAt(Pixels, Test.Size, Position);
}

/** Renders the tiles of the layer, i.e. its committed content. */
TArray<FLinearColor> RenderCommitted(const FTestLayer& Test)
{
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = CreateTarget(Test.Size);
    const FIntRect Canvas(FIntPoint::ZeroValue, Test.Size);
    const UOdysseyTiledImage* const Image = Test.Layer->GetTiledImage();
    Image->Render(Target.Get(), Canvas, FIntPoint::ZeroValue);
    return ReadTarget(Target.Get());
}

/** Reads a pixel of the tiles of the layer. */
FLinearColor ReadCommitted(const FTestLayer& Test, FIntPoint Position)
{
    const TArray<FLinearColor> Pixels = RenderCommitted(Test);
    return PixelAt(Pixels, Test.Size, Position);
}

/** Returns the largest difference between the sRGB encoded bytes of a color and expected bytes, alpha in linear steps. */
int32 ByteDifference(FLinearColor Actual, FColor Expected)
{
    const FColor ActualBytes = Actual.ToFColorSRGB();
    const int32 RedSteps = FMath::Abs(int32(ActualBytes.R) - int32(Expected.R));
    const int32 GreenSteps = FMath::Abs(int32(ActualBytes.G) - int32(Expected.G));
    const int32 BlueSteps = FMath::Abs(int32(ActualBytes.B) - int32(Expected.B));
    const float AlphaDifference = FMath::Abs(Actual.A * 255.f - float(Expected.A));
    const int32 AlphaSteps = FMath::RoundToInt32(AlphaDifference);
    const int32 ColorSteps = FMath::Max3(RedSteps, GreenSteps, BlueSteps);
    return FMath::Max(ColorSteps, AlphaSteps);
}

/** Returns what a Normal blend of an opaque color with a coverage gives over an opaque base. */
FLinearColor Mix(FLinearColor Base, FLinearColor Color, float Coverage)
{
    FLinearColor Mixed = Base + (Color - Base) * Coverage;
    Mixed.A = 1.0f;
    return Mixed;
}

/** Fills a grey float mask with a coverage per pixel. */
void FillMask(::ULIS::FBlock& OutMask, TFunctionRef<float(int32, int32)> Coverage)
{
    for (int32 PixelY = 0; PixelY < OutMask.Height(); ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < OutMask.Width(); ++PixelX)
        {
            float* Value = reinterpret_cast<float*>(OutMask.PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY)));
            *Value = Coverage(PixelX, PixelY);
        }
    }
}

/** Returns the tile identifiers of an image, read from its private tile table. */
TMap<FIntPoint, FOdysseyTileId> ReadTileIds(const UOdysseyTiledImage& Image)
{
    const UClass* ImageClass = Image.GetClass();
    const FMapProperty* Property = FindFProperty<FMapProperty>(ImageClass, TEXT("Tiles"));
    if (!Property)
    {
        UE_LOGF(LogTemp, Error, "UOdysseyTiledImage has no Tiles map property.");
        return {};
    }
    return *Property->ContainerPtrToValuePtr<TMap<FIntPoint, FOdysseyTileId>>(&Image);
}

/** Returns the coordinates of the tiles whose identifier changed or which appeared or disappeared. */
TArray<FIntPoint> FindChangedTiles(const TMap<FIntPoint, FOdysseyTileId>& Before, const TMap<FIntPoint, FOdysseyTileId>& After)
{
    TSet<FIntPoint> Coordinates;
    const int32 MaxCoordinates = Before.Num() + After.Num();
    Coordinates.Reserve(MaxCoordinates);
    Before.GetKeys(Coordinates);
    for (const TPair<FIntPoint, FOdysseyTileId>& Tile : After)
    {
        Coordinates.Add(Tile.Key);
    }

    TArray<FIntPoint> Changed;
    const int32 NumCoordinates = Coordinates.Num();
    Changed.Reserve(NumCoordinates);
    for (const FIntPoint& Coordinate : Coordinates)
    {
        const FOdysseyTileId* BeforeId = Before.Find(Coordinate);
        const FOdysseyTileId* AfterId = After.Find(Coordinate);
        if (!BeforeId || !AfterId || !(*BeforeId == *AfterId))
        {
            Changed.Add(Coordinate);
        }
    }
    return Changed;
}

bool IsShown(const UOdysseyTextureLayerImageRaster* Layer)
{
    FOdysseyRenderContext Context;
    FOdysseyRasterEditSession::AddOverrides(Context);
    const FGuid RenderingId = Layer->GetRenderingId();
    return Context.Overrides.Contains(RenderingId);
}

constexpr int32 AnimationWidth = 73;
constexpr int32 AnimationHeight = 67;

/** Creates an 8-bit sRGB animation with one raster cell holding a pattern. */
UOdysseyAnimation* MakeAnimation(UObject* Outer)
{
    UOdysseyAnimation* Animation = NewObject<UOdysseyAnimation>(Outer, NAME_None, RF_Public | RF_Transactional);
    Animation->Init(AnimationWidth, AnimationHeight, EOdysseyAnimationFormat::BGRA8, 24.0f);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation);
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(UOdysseyAnimationLayerImageRaster::StaticClass());
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    LayerStack->SetCurrentLayer(Layer);
    UOdysseyAnimationCell* const AddedCell = Layer->AddCell(UOdysseyAnimationCellImageRaster::StaticClass());
    UOdysseyAnimationCellImageRaster* Cell = CastChecked<UOdysseyAnimationCellImageRaster>(AddedCell);
    Cell->SetExposure(2);
    FOdysseyRasterContent& Content = Cell->GetRasterContent();
    Odyssey::RasterContentBlocks::EditBlock(Content, [](::ULIS::FBlock& Block) -> void
    {
        for (int32 PixelY = 0; PixelY < AnimationHeight; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < AnimationWidth; ++PixelX)
            {
                const ::ULIS::FColor Color(::ULIS::Format_RGBA8, { uint8(47), uint8((PixelX * 3 + PixelY * 5) % 251), uint8(208), uint8(255) });
                Block.SetPixel(PixelX, PixelY, Color);
            }
        }
    });
    return Animation;
}

/** Renders a frame of an animation as a view does, showing the active edit sessions, with rendering options. */
TArray<FLinearColor> RenderAnimation(UOdysseyAnimation* Animation, EOdysseyRenderingType Type, EOdysseyRenderingFlags RenderingFlags)
{
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = CreateTarget(FIntPoint(AnimationWidth, AnimationHeight));
    FOdysseyRenderContext RenderContext;
    RenderContext.Type = Type;
    RenderContext.Flags = RenderingFlags;
    FOdysseyRasterEditSession::AddOverrides(RenderContext);
    RenderContext.FindOrAddExtension<FOdysseyAnimationRenderContext>().Frame = FFrameNumber(0);
    Animation->Render_GameThread(Target.Get(), RenderContext);
    return ReadTarget(Target.Get());
}

/** Returns the largest component difference between two images; the largest float when their sizes differ or they are empty. */
float MaxDifference(TConstArrayView<FLinearColor> Expected, TConstArrayView<FLinearColor> Actual)
{
    if (Expected.Num() != Actual.Num() || Expected.IsEmpty())
    {
        return TNumericLimits<float>::Max();
    }

    float Max = 0.0f;
    for (int32 Index = 0; Index < Actual.Num(); ++Index)
    {
        const FLinearColor Difference = Actual[Index] - Expected[Index];
        const float RedDifference = FMath::Abs(Difference.R);
        const float GreenDifference = FMath::Abs(Difference.G);
        const float BlueDifference = FMath::Abs(Difference.B);
        const float ColorDifference = FMath::Max3(RedDifference, GreenDifference, BlueDifference);
        const float AlphaDifference = FMath::Abs(Difference.A);
        Max = FMath::Max3(Max, ColorDifference, AlphaDifference);
    }
    return Max;
}
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineLifecycleTest, "Odyssey.PainterEditor.PaintEngine.Lifecycle", Odyssey::PaintEngineTests::TestFlags)

void FOdysseyPaintEngineLifecycleTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    OutBeautifiedNames.Add(TEXT("BlockEdit"));
    OutTestCommands.Add(TEXT("Block"));
    OutBeautifiedNames.Add(TEXT("StrokeEdit"));
    OutTestCommands.Add(TEXT("Stroke"));
}

/**
 * With either backend, the paint engine shows a stroke through an edit of the layer without changing its tiles, discards it
 * on abort, draws it again from the original pixels on reset, and writes it as one undoable change on commit.
 */
bool FOdysseyPaintEngineLifecycleTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    EBackend Backend = EBackend::Block;
    if (Parameters == TEXT("Stroke"))
    {
        Backend = EBackend::Stroke;
    }
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    UOdysseyTextureLayerImageRaster* const Layer = Test.Layer;
    FOdysseyRasterContent& Content = Layer->GetRasterContent();
    const FGuid LayerId = Layer->GetRenderingId();
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);

    // Abort: the views show the layer again, the tiles are unchanged.
    FOdysseyPaintEngine Engine;
    const bool bBegun = BeginEdit(Engine, Content, Backend);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    const TSharedPtr<::ULIS::FBlock> PaintBlock = Engine.GetPaintBlock();
    const bool bPaintBlock = PaintBlock.IsValid();
    if (!TestTrue(TEXT("The edit has a paint block"), bPaintBlock))
    {
        return false;
    }

    const bool bEditingLayer = Engine.IsEditing(LayerId);
    TestTrue(TEXT("The paint engine edits the layer"), bEditingLayer);
    PaintStroke(Engine);
    Engine.Update(Blend);
    const FLinearColor ShownStroke = ReadShown(Test, Inside);
    TestTrue(TEXT("The views show the stroke"), ShownStroke.Equals(Red, Tolerance));
    const FLinearColor ShownOutside = ReadShown(Test, Outside);
    TestTrue(TEXT("The views show the pixels outside the stroke"), ShownOutside.Equals(Background, Tolerance));
    const uint64 RequestsBeforeShown = Odyssey::TileManager::GetTileTextureRequestCount();
    ReadShown(Test, Inside);
    const uint64 RequestsAfterShown = Odyssey::TileManager::GetTileTextureRequestCount();
    TestEqual(TEXT("The views of an edited layer do not load its tiles"), RequestsAfterShown, RequestsBeforeShown);
    const FLinearColor CommittedBefore = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The tiles are not painted before the commit"), CommittedBefore.Equals(Background, Tolerance));
    Engine.EndEdit();
    const bool bEditAfterEnd = Engine.HasEdit();
    TestFalse(TEXT("Ending the edit ends it"), bEditAfterEnd);
    const bool bShownAfterEnd = IsShown(Layer);
    TestFalse(TEXT("Ending the edit stops showing it"), bShownAfterEnd);
    const TSharedPtr<::ULIS::FBlock> PaintBlockAfterEnd = Engine.GetPaintBlock();
    const bool bPaintBlockAfterEnd = PaintBlockAfterEnd.IsValid();
    TestFalse(TEXT("Ending the edit frees the paint block"), bPaintBlockAfterEnd);
    const FLinearColor CommittedAfterEnd = ReadCommitted(Test, Inside);
    TestTrue(TEXT("An ended edit leaves the tiles"), CommittedAfterEnd.Equals(Background, Tolerance));
    const uint64 RequestsBeforeLayer = Odyssey::TileManager::GetTileTextureRequestCount();
    ReadShown(Test, Inside);
    const uint64 RequestsAfterLayer = Odyssey::TileManager::GetTileTextureRequestCount();
    TestTrue(TEXT("The views of a layer without edit load its tiles"), RequestsAfterLayer > RequestsBeforeLayer);

    // Reset: the edit goes on from the original pixels.
    if (!TestTrue(TEXT("Paint into a new edit of the layer"), BeginEdit(Engine, Content, Backend)))
    {
        return false;
    }

    PaintStroke(Engine);
    Engine.Update(Blend);
    Engine.DiscardStroke();
    Engine.Update(Blend);
    const bool bKept = Engine.HasEdit();
    TestTrue(TEXT("Discarding the stroke keeps the edit"), bKept);
    const bool bKeptShown = IsShown(Layer);
    TestTrue(TEXT("Discarding the stroke keeps showing the edit"), bKeptShown);
    const FLinearColor ShownDiscarded = ReadShown(Test, Inside);
    TestTrue(TEXT("Discarding the stroke shows the original pixels"), ShownDiscarded.Equals(Background, Tolerance));

    // Commit without an update, as Primitive does: one undoable change of the tiles the stroke dirties.
    const UOdysseyTiledImage* TiledImage = Layer->GetTiledImage();
    const TMap<FIntPoint, FOdysseyTileId> TilesBefore = ReadTileIds(*TiledImage);
    PaintStroke(Engine);
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "Commit", "Paint stroke"));
        const bool bCommitted = Engine.Commit(Blend);
        TestTrue(TEXT("Commit the stroke"), bCommitted);
    }
    const TMap<FIntPoint, FOdysseyTileId> TilesAfter = ReadTileIds(*TiledImage);
    const TArray<FIntPoint> ChangedTiles = FindChangedTiles(TilesBefore, TilesAfter);
    TestEqual(TEXT("A single tile is committed"), ChangedTiles.Num(), 1);
    const bool bOriginTileChanged = ChangedTiles.Contains(FIntPoint::ZeroValue);
    TestTrue(TEXT("The committed tile is the tile the stroke touches"), bOriginTileChanged);
    const bool bEditAfterCommit = Engine.HasEdit();
    TestFalse(TEXT("A commit ends the edit"), bEditAfterCommit);
    const bool bShownAfterCommit = IsShown(Layer);
    TestFalse(TEXT("A commit stops showing the edit"), bShownAfterCommit);
    const TSharedPtr<::ULIS::FBlock> PaintBlockAfterCommit = Engine.GetPaintBlock();
    const bool bPaintBlockAfterCommit = PaintBlockAfterCommit.IsValid();
    TestTrue(TEXT("A commit keeps the paint block for the next stroke"), bPaintBlockAfterCommit);
    const FLinearColor CommittedStroke = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The tiles hold the stroke"), CommittedStroke.Equals(Red, Tolerance));
    const FLinearColor CommittedOutside = ReadCommitted(Test, Outside);
    TestTrue(TEXT("The tiles keep the pixels outside the stroke"), CommittedOutside.Equals(Background, Tolerance));
    const FLinearColor ShownCommitted = ReadShown(Test, Inside);
    TestTrue(TEXT("The views show the committed stroke"), ShownCommitted.Equals(Red, Tolerance));
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the stroke"), bUndone);
    const FLinearColor CommittedUndone = ReadCommitted(Test, Inside);
    TestTrue(TEXT("Undo restores the tiles"), CommittedUndone.Equals(Background, Tolerance));

    // An edit ended by another edit of the layer discards the stroke.
    const bool bBegunBeforeOther = BeginEdit(Engine, Content, Backend);
    if (!TestTrue(TEXT("Paint into an edit to end elsewhere"), bBegunBeforeOther))
    {
        return false;
    }

    PaintStroke(Engine);
    const TFunction<void()> EndOther = BeginOtherEdit(Content, Backend);
    const bool bEditingAfterOther = Engine.IsEditing(LayerId);
    TestFalse(TEXT("Another edit of the layer ends the edit of the paint engine"), bEditingAfterOther);
    Engine.Update(Blend);
    const bool bEditAfterOther = Engine.HasEdit();
    TestFalse(TEXT("The paint engine drops an edit ended elsewhere"), bEditAfterOther);
    const bool bCommittedAfterOther = Engine.Commit(Blend);
    TestFalse(TEXT("Nothing to commit once the edit ended"), bCommittedAfterOther);
    EndOther();
    const bool bShownAfterOther = IsShown(Layer);
    TestFalse(TEXT("No edit remains"), bShownAfterOther);
    const FLinearColor CommittedAfterOther = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The tiles are unchanged"), CommittedAfterOther.Equals(Background, Tolerance));

    // Painting into the edit of another layer, e.g. after the current layer changed mid-shape, discards the pending stroke.
    UOdysseyLayerStack* const LayerStack = Layer->GetLayerStack();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(UOdysseyTextureLayerImageRaster::StaticClass());
    UOdysseyTextureLayerImageRaster* OtherLayer = CastChecked<UOdysseyTextureLayerImageRaster>(AddedLayer);
    const FGuid OtherLayerId = OtherLayer->GetRenderingId();
    FOdysseyRasterContent& OtherContent = OtherLayer->GetRasterContent();
    const bool bBegunBeforeSwitch = BeginEdit(Engine, Content, Backend);
    if (!TestTrue(TEXT("Paint into an edit before switching layers"), bBegunBeforeSwitch))
    {
        return false;
    }

    PaintStroke(Engine);
    Engine.Update(Blend);
    {
        // A commit would be recorded by this transaction.
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "SwitchLayer", "Switch layer"));
        BeginEdit(Engine, OtherContent, Backend);
    }
    const bool bEditingOther = Engine.IsEditing(OtherLayerId);
    TestTrue(TEXT("The paint engine paints into the edit of the other layer"), bEditingOther);
    const bool bEditingPrevious = Engine.IsEditing(LayerId);
    TestFalse(TEXT("The paint engine no longer paints into the previous layer"), bEditingPrevious);
    const bool bShownOther = IsShown(OtherLayer);
    TestTrue(TEXT("The views show the edit of the other layer"), bShownOther);
    const bool bShownPrevious = IsShown(Layer);
    TestFalse(TEXT("The edit of the previous layer ended"), bShownPrevious);
    const FLinearColor CommittedPrevious = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The pending stroke is not committed into the previous layer"), CommittedPrevious.Equals(Background, Tolerance));
    Engine.EndEdit();
    const bool bShownPreviousAfterSwitch = IsShown(Layer);
    TestFalse(TEXT("No edit of the previous layer remains after switching layers"), bShownPreviousAfterSwitch);
    const bool bShownOtherAfterEnd = IsShown(OtherLayer);
    TestFalse(TEXT("No edit of the other layer remains after switching layers"), bShownOtherAfterEnd);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineSRGBTest, "Odyssey.PainterEditor.PaintEngine.SRGBTexture", Odyssey::PaintEngineTests::TestFlags)
/**
 * A stroke into an 8-bit sRGB texture commits its encoded bytes and keeps the others; the views show it as they show the
 * committed texture.
 */
bool FOdysseyPaintEngineSRGBTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::SRGB);
    const FLinearColor ShownBefore = ReadShown(Test, Outside);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    Engine.Update(Blend);
    const FLinearColor ShownStroke = ReadShown(Test, Inside);
    const FLinearColor ShownOutside = ReadShown(Test, Outside);
    TestTrue(TEXT("The views show the pixels outside the stroke as before"), ShownOutside.Equals(ShownBefore, Tolerance));
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "CommitSRGB", "Paint stroke"));
        const bool bCommitted = Engine.Commit(Blend);
        TestTrue(TEXT("Commit the stroke"), bCommitted);
    }
    const FLinearColor ShownCommitted = ReadShown(Test, Inside);
    TestTrue(TEXT("The views show the stroke as once committed"), ShownStroke.Equals(ShownCommitted, Tolerance));
    const FColor BackgroundBytes = Background.QuantizeRound();
    const FLinearColor CommittedStroke = ReadCommitted(Test, Inside);
    const int32 CommittedStrokeSteps = ByteDifference(CommittedStroke, FColor::Red);
    TestTrue(TEXT("The tiles hold the bytes of the stroke"), CommittedStrokeSteps <= ByteTolerance);
    const FLinearColor CommittedOutside = ReadCommitted(Test, Outside);
    const int32 CommittedOutsideSteps = ByteDifference(CommittedOutside, BackgroundBytes);
    TestTrue(TEXT("The tiles keep the bytes outside the stroke"), CommittedOutsideSteps <= ByteTolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineMaskTest, "Odyssey.PainterEditor.PaintEngine.Mask", Odyssey::PaintEngineTests::TestFlags)
/**
 * A stroke edit paints only the selected pixels and leaves the paint block unmasked; a selection changed in place masks the
 * whole stroke again, a fractional mask applies once, and a mask of another size releases the edit.
 */
bool FOdysseyPaintEngineMaskTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FIntPoint Left(15, 15);
    const FIntPoint Right(25, 15);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    const TSharedRef<::ULIS::FBlock> Mask = MakeShared<::ULIS::FBlock>(Test.Size.X, Test.Size.Y, ::ULIS::Format_GF);
    FillMask(*Mask, [](int32 PixelX, int32) -> float
    {
        return static_cast<float>(PixelX < 20);
    });

    // The tools set the mask when they load, before any edit.
    FOdysseyPaintEngine Engine;
    Engine.SetMaskBlock(Mask);
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    Engine.Update(Blend);
    const FLinearColor ShownLeft = ReadShown(Test, Left);
    TestTrue(TEXT("The selected pixels are painted"), ShownLeft.Equals(Red, Tolerance));
    const FLinearColor ShownRight = ReadShown(Test, Right);
    TestTrue(TEXT("The unselected pixels are not painted"), ShownRight.Equals(Background, Tolerance));
    const TSharedPtr<::ULIS::FBlock> PaintBlock = Engine.GetPaintBlock();
    const uint8* UnselectedStroke = PaintBlock->PixelBits(static_cast<uint16>(Right.X), static_cast<uint16>(Right.Y));
    TestEqual(TEXT("The paint block keeps the unmasked red of the stroke"), int32(UnselectedStroke[2]), 255);
    TestEqual(TEXT("The paint block keeps the unmasked alpha of the stroke"), int32(UnselectedStroke[3]), 255);

    // The selection changes its block in place, then sets it again.
    FillMask(*Mask, [](int32 PixelX, int32) -> float
    {
        return static_cast<float>(PixelX >= 20);
    });
    Engine.SetMaskBlock(Mask);
    Engine.Update(Blend);
    const FLinearColor ShownLeftAfter = ReadShown(Test, Left);
    TestTrue(TEXT("A changed selection masks the whole stroke again"), ShownLeftAfter.Equals(Background, Tolerance));
    const FLinearColor ShownRightAfter = ReadShown(Test, Right);
    TestTrue(TEXT("A changed selection paints the newly selected pixels"), ShownRightAfter.Equals(Red, Tolerance));

    // A fractional mask scales the stroke once, however many updates follow.
    FillMask(*Mask, [](int32, int32) -> float
    {
        return 0.5f;
    });
    Engine.SetMaskBlock(Mask);
    Engine.Update(Blend);
    Engine.SetMaskBlock(Mask);
    Engine.Update(Blend);
    const FLinearColor ShownHalf = ReadShown(Test, Left);
    const FLinearColor ExpectedHalf = Mix(Background, Red, 0.5f);
    TestTrue(TEXT("A fractional mask applies once"), ShownHalf.Equals(ExpectedHalf, BlendTolerance));

    // A mask that does not follow the content cannot be composed: the edit is released rather than never shown.
    AddExpectedMessage(TEXT("Cannot compose with a mask"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
    AddExpectedError(TEXT("Cannot compose the stroke"), EAutomationExpectedErrorFlags::Contains, 1);
    const TSharedRef<::ULIS::FBlock> SmallMask = MakeShared<::ULIS::FBlock>(10, 10, ::ULIS::Format_GF);
    Engine.SetMaskBlock(SmallMask);
    Engine.Update(Blend);
    const bool bEditAfterFailure = Engine.HasEdit();
    TestFalse(TEXT("A failed compose releases the edit"), bEditAfterFailure);
    const bool bShownAfterFailure = IsShown(Test.Layer);
    TestFalse(TEXT("A failed compose stops showing the edit"), bShownAfterFailure);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineOpacityTest, "Odyssey.PainterEditor.PaintEngine.Opacity", Odyssey::PaintEngineTests::TestFlags)
/** Changing the blend parameters composes the whole stroke again, without a new stroke. */
bool FOdysseyPaintEngineOpacityTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    const FOdysseyBlendParameters Opaque(EOdysseyBlendMode::Normal, 100.f);
    Engine.Update(Opaque);
    const FLinearColor ShownOpaque = ReadShown(Test, Inside);
    TestTrue(TEXT("The views show the opaque stroke"), ShownOpaque.Equals(Red, Tolerance));
    const FOdysseyBlendParameters Half(EOdysseyBlendMode::Normal, 50.f);
    Engine.Update(Half);
    const FLinearColor ShownHalf = ReadShown(Test, Inside);
    const FLinearColor ExpectedHalf = Mix(Background, Red, 0.5f);
    TestTrue(TEXT("The views follow the opacity"), ShownHalf.Equals(ExpectedHalf, BlendTolerance));
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineUndoTest, "Odyssey.PainterEditor.PaintEngine.UndoDuringStroke", Odyssey::PaintEngineTests::TestFlags)
/** An undo during a stroke releases the edit before it applies, whether it restores the edited layer or not. */
bool FOdysseyPaintEngineUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FTestLayer Unrelated = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);

    // An undo of another texture, before the stroke shows anything.
    FOdysseyPaintEngine UnrelatedEngine;
    FOdysseyRasterContent& UnrelatedContent = Unrelated.Layer->GetRasterContent();
    const bool bBegunUnrelated = BeginEdit(UnrelatedEngine, UnrelatedContent, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of another texture"), bBegunUnrelated))
    {
        return false;
    }

    PaintStroke(UnrelatedEngine);
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "Unrelated", "Paint another texture"));
        const bool bCommittedUnrelated = UnrelatedEngine.Commit(Blend);
        TestTrue(TEXT("Commit the stroke of the other texture"), bCommittedUnrelated);
    }
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    const bool bUndoneUnrelated = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the stroke of the other texture"), bUndoneUnrelated);
    const bool bEditAfterUnrelated = Engine.HasEdit();
    TestFalse(TEXT("An undo releases the edit, even of another texture"), bEditAfterUnrelated);
    const bool bShownAfterUnrelated = IsShown(Test.Layer);
    TestFalse(TEXT("An undo of another texture stops showing the edit"), bShownAfterUnrelated);
    const FLinearColor CommittedAfterUnrelated = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The released stroke is not committed"), CommittedAfterUnrelated.Equals(Background, Tolerance));

    // An undo of a stroke of the layer, while the next stroke shows.
    BeginEdit(Engine, Content, EBackend::Stroke);
    PaintStroke(Engine);
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "First", "Paint stroke"));
        const bool bCommittedFirst = Engine.Commit(Blend);
        TestTrue(TEXT("Commit the first stroke"), bCommittedFirst);
    }
    const FLinearColor CommittedFirst = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The tiles hold the first stroke"), CommittedFirst.Equals(Red, Tolerance));
    BeginEdit(Engine, Content, EBackend::Stroke);
    PaintRect(Engine, FIntRect(40, 40, 50, 50), FColor::Green);
    Engine.Update(Blend);
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the first stroke"), bUndone);
    const bool bEditAfterUndo = Engine.HasEdit();
    TestFalse(TEXT("An undo releases the edit of the next stroke"), bEditAfterUndo);
    const bool bShownAfterUndo = IsShown(Test.Layer);
    TestFalse(TEXT("An undo stops showing the edit of the next stroke"), bShownAfterUndo);
    const FLinearColor CommittedUndone = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The undo restores the tiles"), CommittedUndone.Equals(Background, Tolerance));
    const FLinearColor ShownUndone = ReadShown(Test, FIntPoint(45, 45));
    TestTrue(TEXT("The views show the content without the released stroke"), ShownUndone.Equals(Background, Tolerance));
    Engine.EndEdit();
    UnrelatedEngine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineLargeStrokeTest, "Odyssey.PainterEditor.PaintEngine.LargeStroke", Odyssey::PaintEngineTests::TestFlags)
/**
 * A stroke over more tiles than an update composes spreads over the next updates, which compose the tiles left without a new
 * stroke until the views show the whole stroke. A commit after a partial update is tested by Odyssey.Imaging.StrokeEdit.LargeChangeSpreadsOverComposes.
 */
bool FOdysseyPaintEngineLargeStrokeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    // 33 by 32 tiles: more than one update composes them. The count of updates depends on the compose budget, which is not asserted.
    constexpr int32 NumTilesX = 33;
    constexpr int32 NumTilesY = 32;
    const FIntPoint Size(NumTilesX * UOdysseyTiledImage::DefaultTileSize, NumTilesY * UOdysseyTiledImage::DefaultTileSize);
    const FIntRect Canvas(FIntPoint::ZeroValue, Size);
    const FTestLayer Test = MakeLayer(Size, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    // The edit is kept to see which tiles are left to compose.
    const TSharedPtr<FOdysseyStrokeEdit> Edit = FOdysseyStrokeEdit::Begin(Content);
    if (!TestTrue(TEXT("Begin a stroke edit of the layer"), Edit.IsValid()))
    {
        return false;
    }

    const TSharedRef<FOdysseyStrokeEdit> EditRef = Edit.ToSharedRef();
    Engine.BeginEdit(EditRef);
    PaintRect(Engine, Canvas, FColor::Red);
    Engine.Update(Blend);
    const bool bPendingAfterFirst = Edit->HasPendingTiles();
    TestTrue(TEXT("An update leaves tiles of a large stroke for the next one"), bPendingAfterFirst);

    // Each update composes at least one tile: as many updates as tiles bound the loop.
    constexpr int32 MaxUpdates = NumTilesX * NumTilesY;
    int32 NumUpdates = 1;
    while (Edit->HasPendingTiles() && NumUpdates < MaxUpdates)
    {
        Engine.Update(Blend);
        ++NumUpdates;
    }
    const bool bPendingAfterUpdates = Edit->HasPendingTiles();
    TestFalse(TEXT("The next updates compose the tiles left without a new stroke"), bPendingAfterUpdates);
    const TArray<FLinearColor> Shown = RenderShown(Test);
    TArray<FLinearColor> Expected;
    Expected.Init(Red, Size.X * Size.Y);
    const float ShownDifference = MaxDifference(Expected, Shown);
    TestTrue(TEXT("The views show the whole stroke"), ShownDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineEraseTest, "Odyssey.PainterEditor.PaintEngine.Erase", Odyssey::PaintEngineTests::TestFlags)
/** The eraser clears the alpha of the stroke, unless the alpha of the layer is locked. */
bool FOdysseyPaintEngineEraseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Erase(EOdysseyBlendMode::Erase, 100.f);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Erase in an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    Engine.Update(Erase);
    const FLinearColor ShownErased = ReadShown(Test, Inside);
    TestTrue(TEXT("The eraser clears the alpha"), FMath::IsNearlyZero(ShownErased.A, Tolerance));
    const FLinearColor ShownOutside = ReadShown(Test, Outside);
    TestTrue(TEXT("The eraser keeps the pixels outside the stroke"), ShownOutside.Equals(Background, Tolerance));
    Engine.EndEdit();

    Test.Layer->SetIsAlphaLocked(true);
    BeginEdit(Engine, Content, EBackend::Stroke);
    PaintStroke(Engine);
    Engine.Update(Erase);
    const FLinearColor ShownLocked = ReadShown(Test, Inside);
    TestTrue(TEXT("The eraser keeps a locked alpha"), ShownLocked.Equals(Background, Tolerance));
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "EraseLocked", "Erase a locked layer"));
        const bool bCommittedLocked = Engine.Commit(Erase);
        TestTrue(TEXT("Commit the erased stroke of the locked layer"), bCommittedLocked);
    }
    const FLinearColor CommittedLocked = ReadCommitted(Test, Inside);
    TestTrue(TEXT("The tiles keep a locked alpha"), CommittedLocked.Equals(Background, Tolerance));
    Test.Layer->SetIsAlphaLocked(false);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineOutOfPegsTest, "Odyssey.PainterEditor.PaintEngine.OutOfPegsCell", Odyssey::PaintEngineTests::TestFlags)
/**
 * A stroke into an 8-bit sRGB animation cell out of pegs is shown moved with the cell, out of pegs as in the editor, exactly
 * as the cell shows it once committed.
 */
bool FOdysseyPaintEngineOutOfPegsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineTests;
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UOdysseyAnimation> Animation(MakeAnimation(TransientPackage));
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation.Get());
    const TArray<UOdysseyLayer*>& RootLayers = LayerStack->GetRootLayers();
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(RootLayers[0]);
    const TArray<UOdysseyAnimationCell*>& Cells = Layer->GetCells();
    UOdysseyAnimationCellImageRaster* Cell = CastChecked<UOdysseyAnimationCellImageRaster>(Cells[0]);
    FOdysseyAnimationCellOutOfPegs Pegs;
    Pegs.Pan = FVector2D(3, -2);
    Pegs.Rotation = 17;
    Pegs.Scale = FVector2D(125, 125);
    Cell->SetOutOfPegs(Pegs);
    const TArray<FLinearColor> Before = RenderAnimation(Animation.Get(), EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);

    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Cell->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the cell"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    Engine.Update(Blend);
    const TArray<FLinearColor> Preview = RenderAnimation(Animation.Get(), EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
    const float ChangeFromBefore = MaxDifference(Before, Preview);
    TestTrue(TEXT("The views show the stroke"), ChangeFromBefore > 0.1f);
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyPaintEngineTests", "OutOfPegs", "Paint a cell out of pegs"));
        const bool bCommitted = Engine.Commit(Blend);
        TestTrue(TEXT("Commit the stroke"), bCommitted);
    }
    const TArray<FLinearColor> Committed = RenderAnimation(Animation.Get(), EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
    const float PreviewDifference = MaxDifference(Committed, Preview);
    TestTrue(TEXT("The stroke is shown out of pegs as the committed cell"), PreviewDifference <= 0.0001f);
    Engine.EndEdit();
    return true;
}

#endif
