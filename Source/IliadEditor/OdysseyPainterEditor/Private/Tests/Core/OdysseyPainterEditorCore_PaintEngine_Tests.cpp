// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyPaintEngine.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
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
#include "OdysseyTileManagerDiagnostics.h"
#include "OdysseyTiledImage.h"
#include "Tests/OdysseyPainterEditorTestUtils.h"

namespace Odyssey::PaintEngineCoreTests
{
using Odyssey::PainterEditorTests::EEncoding;
using namespace Odyssey::PainterEditorTests::PaintEngine;

/** A step of an 8-bit channel, for a blend rounded once more. */
const float BlendTolerance = 1.0f / 255.0f + 0.0001f;
/** Encoded bytes differ by at most one step. */
constexpr int32 ByteTolerance = 1;

/** Returns the areas edited since an edit began, as its session holds them; none without edit. */
TArray<FIntRect> GetEditedRects(const FTestEdit& Edit)
{
    if (Edit.Block)
    {
        return Edit.Block->GetEditedRects();
    }

    if (Edit.Stroke)
    {
        const FOdysseyRasterEditSession& Session = Edit.Stroke->GetSession();
        return Session.GetEditedRects();
    }
    return {};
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

constexpr int32 AnimationWidth = 73;
constexpr int32 AnimationHeight = 67;

/** What the raster cell of a test animation holds. */
enum class ECellContent : uint8
{
    /** An opaque pattern. */
    Pattern,
    /** Nothing: every pixel is transparent. */
    Transparent,
};

/** Creates an 8-bit sRGB animation with one raster cell holding a content. */
UOdysseyAnimation* MakeAnimation(TNotNull<UObject*> Outer, ECellContent CellContent)
{
    const FIntPoint AnimationSize(AnimationWidth, AnimationHeight);
    const Odyssey::PainterEditorTests::FTestRasterAnimation Test = Odyssey::PainterEditorTests::MakeRasterAnimation(Outer, AnimationSize);
    UOdysseyAnimation* const Animation = Test.Animation;
    if (!Test.Cell)
    {
        UE_LOGF(LogTemp, Error, "Cannot create the raster cell of the test animation: the animation has no layer stack.");
        return Animation;
    }
    Test.Cell->SetExposure(2);
    if (CellContent == ECellContent::Transparent)
    {
        return Animation;
    }

    FOdysseyRasterContent& Content = Test.Cell->GetRasterContent();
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

/** Returns the raster cell of an animation created by MakeAnimation(); null, with an error, when the animation has none. */
UOdysseyAnimationCellImageRaster* GetCell(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    if (!LayerStack)
    {
        UE_LOGF(LogTemp, Error, "Cannot get the raster cell of the test animation: the animation has no layer stack.");
        return nullptr;
    }

    const TArray<UOdysseyLayer*>& RootLayers = LayerStack->GetRootLayers();
    if (RootLayers.IsEmpty())
    {
        UE_LOGF(LogTemp, Error, "Cannot get the raster cell of the test animation: its layer stack has no layer.");
        return nullptr;
    }

    UOdysseyAnimationLayer* const Layer = CastChecked<UOdysseyAnimationLayer>(RootLayers[0]);
    const TArray<UOdysseyAnimationCell*>& Cells = Layer->GetCells();
    if (Cells.IsEmpty())
    {
        UE_LOGF(LogTemp, Error, "Cannot get the raster cell of the test animation: its layer has no cell.");
        return nullptr;
    }
    return CastChecked<UOdysseyAnimationCellImageRaster>(Cells[0]);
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

/**
 * Returns the largest value a measure gives over the pixels of an image of a size; the largest float when the image does not
 * have this size or is empty.
 */
float MaxOverPixels(TConstArrayView<FLinearColor> Pixels, FIntPoint Size, TFunctionRef<float(FIntPoint, FLinearColor)> Measure)
{
    if (Pixels.Num() != Size.X * Size.Y || Pixels.IsEmpty())
    {
        return TNumericLimits<float>::Max();
    }

    float Max = 0.0f;
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            const float Value = Measure(FIntPoint(PixelX, PixelY), Pixels[PixelY * Size.X + PixelX]);
            Max = FMath::Max(Max, Value);
        }
    }
    return Max;
}

/**
 * Returns the largest ByteDifference() between the pixels of an image of a size and the expected bytes given by a function of
 * their position; the largest integer when the image does not have this size or is empty.
 */
int32 MaxByteDifference(TConstArrayView<FLinearColor> Actual, FIntPoint Size, TFunctionRef<FColor(FIntPoint)> ExpectedAt)
{
    if (Actual.Num() != Size.X * Size.Y || Actual.IsEmpty())
    {
        return TNumericLimits<int32>::Max();
    }

    int32 Max = 0;
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            const FColor Expected = ExpectedAt(FIntPoint(PixelX, PixelY));
            const int32 Steps = ByteDifference(Actual[PixelY * Size.X + PixelX], Expected);
            Max = FMath::Max(Max, Steps);
        }
    }
    return Max;
}

/** Creates a grey float mask of a size with a coverage per pixel. */
TSharedRef<::ULIS::FBlock> MakeMask(FIntPoint Size, TFunctionRef<float(int32, int32)> Coverage)
{
    const TSharedRef<::ULIS::FBlock> Mask = MakeShared<::ULIS::FBlock>(Size.X, Size.Y, ::ULIS::Format_GF);
    FillMask(*Mask, Coverage);
    return Mask;
}
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineEditShowsStrokeTest, "Odyssey.PainterEditor.PaintEngine.EditShowsStrokeWithoutChangingTiles", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineEditShowsStrokeTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, an update of the paint engine shows the stroke through an edit of the layer, which holds the tile the
 * stroke touches, without loading nor changing the tiles of the layer.
 */
bool FOdysseyPaintEngineEditShowsStrokeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const UOdysseyTiledImage* const TiledImage = Test.Layer->GetTiledImage();
    const int32 TileSize = TiledImage->GetTileSize();
    if (StrokeRect.Max.X > TileSize || StrokeRect.Max.Y > TileSize)
    {
        AddError(TEXT("The stroke of the test must lie within the tile at the origin of the layer."));
        return false;
    }

    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> Edit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!Edit.IsSet())
    {
        return false;
    }

    Engine.Update(Blend);
    // The stroke lies within the tile at the origin, and an edit holds whole tiles clipped to the canvas: this tile alone.
    const FIntRect Canvas(FIntPoint::ZeroValue, Test.Size);
    FIntRect OriginTile(0, 0, TileSize, TileSize);
    OriginTile.Clip(Canvas);
    const TArray<FIntRect> EditedRects = GetEditedRects(Edit.GetValue());
    const int32 NumEditedRects = EditedRects.Num();
    TestEqual(TEXT("The edit holds a single area"), NumEditedRects, 1);
    if (NumEditedRects == 1)
    {
        TestTrue(TEXT("The edited area is the tile the stroke touches"), EditedRects[0] == OriginTile);
    }

    const TArray<FLinearColor> ExpectedShown = MakeStrokeImage(Test.Size, Red);
    const TArray<FLinearColor> Shown = RenderShown(Test);
    const float ShownDifference = MaxDifference(ExpectedShown, Shown);
    TestTrue(TEXT("The views show the stroke over the pixels of the layer"), ShownDifference <= Tolerance);
    const uint64 RequestsBeforeShown = Odyssey::TileManager::GetTileTextureRequestCount();
    RenderShown(Test);
    const uint64 RequestsAfterShown = Odyssey::TileManager::GetTileTextureRequestCount();
    TestEqual(TEXT("The views of an edited layer do not load its tiles"), RequestsAfterShown, RequestsBeforeShown);
    const TArray<FLinearColor> ExpectedCommitted = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> CommittedBefore = RenderCommitted(Test);
    const float CommittedDifference = MaxDifference(ExpectedCommitted, CommittedBefore);
    TestTrue(TEXT("The tiles are not painted before the commit"), CommittedDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineEndEditTest, "Odyssey.PainterEditor.PaintEngine.EndEditDiscardsStroke", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineEndEditTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, ending the edit of a shown stroke discards it: the paint block is freed, the tiles are unchanged and the
 * views show them again.
 */
bool FOdysseyPaintEngineEndEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> Edit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!Edit.IsSet())
    {
        return false;
    }

    Engine.Update(Blend);
    const bool bShownBeforeEnd = IsShown(Test.Layer);
    TestTrue(TEXT("The edit is shown before it ends"), bShownBeforeEnd);
    Engine.EndEdit();
    const bool bEditAfterEnd = Engine.HasEdit();
    TestFalse(TEXT("Ending the edit ends it"), bEditAfterEnd);
    const bool bShownAfterEnd = IsShown(Test.Layer);
    TestFalse(TEXT("Ending the edit stops showing it"), bShownAfterEnd);
    const TSharedPtr<::ULIS::FBlock> PaintBlockAfterEnd = Engine.GetPaintBlock();
    const bool bPaintBlockAfterEnd = PaintBlockAfterEnd.IsValid();
    TestFalse(TEXT("Ending the edit frees the paint block"), bPaintBlockAfterEnd);
    const TArray<FLinearColor> ExpectedCommitted = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> CommittedAfterEnd = RenderCommitted(Test);
    const float CommittedDifference = MaxDifference(ExpectedCommitted, CommittedAfterEnd);
    TestTrue(TEXT("An ended edit leaves the tiles"), CommittedDifference <= Tolerance);
    // Without edit, a render of the layer requests each tile of its canvas once, missing tiles included: the canvas spans
    // the tiles of index 0 to (size - 1) / tile size along each axis.
    const UOdysseyTiledImage* const TiledImage = Test.Layer->GetTiledImage();
    const int32 TileSize = TiledImage->GetTileSize();
    const int32 NumTilesX = FMath::DivideAndRoundUp(Test.Size.X, TileSize);
    const int32 NumTilesY = FMath::DivideAndRoundUp(Test.Size.Y, TileSize);
    const uint64 ExpectedRequests = static_cast<uint64>(NumTilesX * NumTilesY);
    const uint64 RequestsBeforeLayer = Odyssey::TileManager::GetTileTextureRequestCount();
    RenderShown(Test);
    const uint64 RequestsAfterLayer = Odyssey::TileManager::GetTileTextureRequestCount();
    const uint64 LayerRequests = RequestsAfterLayer - RequestsBeforeLayer;
    TestEqual(TEXT("The views of a layer without edit load each tile of its canvas once"), LayerRequests, ExpectedRequests);
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineReusedAfterEndEditTest, "Odyssey.PainterEditor.PaintEngine.EngineReusedAfterEndEditShowsStroke", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineReusedAfterEndEditTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, a paint engine whose edit was ended paints into a new edit of the layer: it gets a paint block again,
 * and the views show the stroke of the new edit alone, without the stroke of the ended edit.
 */
bool FOdysseyPaintEngineReusedAfterEndEditTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> EndedEdit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!EndedEdit.IsSet())
    {
        return false;
    }

    Engine.Update(Blend);
    Engine.EndEdit();

    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegunAgain = BeginEdit(Engine, Content, Backend);
    if (!TestTrue(TEXT("Paint into a new edit of the layer"), bBegunAgain))
    {
        return false;
    }

    const TSharedPtr<::ULIS::FBlock> NewPaintBlock = Engine.GetPaintBlock();
    const bool bNewPaintBlock = NewPaintBlock.IsValid();
    if (!TestTrue(TEXT("The new edit has a paint block"), bNewPaintBlock))
    {
        Engine.EndEdit();
        return false;
    }

    // The new stroke is opaque green in a rect apart from the red stroke of the ended edit, so that a stroke left by the ended
    // edit would show. The texture is linear: the bytes (0, 255, 0, 255) are the color (0, 1, 0, 1).
    const FIntRect NewStrokeRect(40, 30, 60, 50);
    if (NewStrokeRect.Intersect(StrokeRect) || NewStrokeRect.Max.X > Test.Size.X || NewStrokeRect.Max.Y > Test.Size.Y)
    {
        AddError(TEXT("The stroke of the new edit must lie in the canvas, apart from the stroke of the ended edit."));
        Engine.EndEdit();
        return false;
    }

    const FColor NewStrokeBytes(0, 255, 0, 255);
    PaintRect(Engine, NewStrokeRect, NewStrokeBytes);
    Engine.Update(Blend);
    const FLinearColor NewStrokeColor(0.0f, 1.0f, 0.0f, 1.0f);
    const TArray<FLinearColor> ExpectedShown = MakeImage(Test.Size, [NewStrokeRect, NewStrokeColor](FIntPoint Position) -> FLinearColor
    {
        if (NewStrokeRect.Contains(Position))
        {
            return NewStrokeColor;
        }
        return Background;
    });
    const TArray<FLinearColor> Shown = RenderShown(Test);
    const float ShownDifference = MaxDifference(ExpectedShown, Shown);
    TestTrue(TEXT("A stroke painted into a new edit after the end of the previous one is shown alone"), ShownDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineDiscardStrokeTest, "Odyssey.PainterEditor.PaintEngine.DiscardStrokeShowsOriginalPixels", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineDiscardStrokeTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, discarding a shown stroke keeps the edit, which shows the original pixels again and goes on from them:
 * a stroke painted after is shown.
 */
bool FOdysseyPaintEngineDiscardStrokeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> Edit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!Edit.IsSet())
    {
        return false;
    }

    Engine.Update(Blend);
    Engine.DiscardStroke();
    Engine.Update(Blend);
    const bool bKept = Engine.HasEdit();
    TestTrue(TEXT("Discarding the stroke keeps the edit"), bKept);
    const bool bKeptShown = IsShown(Test.Layer);
    TestTrue(TEXT("Discarding the stroke keeps showing the edit"), bKeptShown);
    const TArray<FLinearColor> ExpectedDiscarded = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> ShownDiscarded = RenderShown(Test);
    const float DiscardedDifference = MaxDifference(ExpectedDiscarded, ShownDiscarded);
    TestTrue(TEXT("Discarding the stroke shows the original pixels"), DiscardedDifference <= Tolerance);

    // The edit goes on from the original pixels.
    PaintStroke(Engine);
    Engine.Update(Blend);
    const TArray<FLinearColor> ExpectedPaintedAgain = MakeStrokeImage(Test.Size, Red);
    const TArray<FLinearColor> ShownPaintedAgain = RenderShown(Test);
    const float PaintedAgainDifference = MaxDifference(ExpectedPaintedAgain, ShownPaintedAgain);
    TestTrue(TEXT("A stroke painted after the discard is shown over the original pixels"), PaintedAgainDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineCommitTest, "Odyssey.PainterEditor.PaintEngine.CommitWritesStrokeIntoTiles", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineCommitTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, a commit without an update, as Primitive does, writes the stroke into the tiles and ends the edit,
 * keeping the paint block for the next stroke.
 */
bool FOdysseyPaintEngineCommitTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> Edit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!Edit.IsSet())
    {
        return false;
    }

    const bool bCommitted = Engine.Commit(Blend);
    TestTrue(TEXT("Commit the stroke"), bCommitted);
    const bool bEditAfterCommit = Engine.HasEdit();
    TestFalse(TEXT("A commit ends the edit"), bEditAfterCommit);
    const bool bShownAfterCommit = IsShown(Test.Layer);
    TestFalse(TEXT("A commit stops showing the edit"), bShownAfterCommit);
    const TSharedPtr<::ULIS::FBlock> PaintBlockAfterCommit = Engine.GetPaintBlock();
    const bool bPaintBlockAfterCommit = PaintBlockAfterCommit.IsValid();
    TestTrue(TEXT("A commit keeps the paint block for the next stroke"), bPaintBlockAfterCommit);
    const TArray<FLinearColor> ExpectedStroke = MakeStrokeImage(Test.Size, Red);
    const TArray<FLinearColor> CommittedStroke = RenderCommitted(Test);
    const float CommittedDifference = MaxDifference(ExpectedStroke, CommittedStroke);
    TestTrue(TEXT("The tiles hold the stroke and keep the pixels outside it"), CommittedDifference <= Tolerance);
    const TArray<FLinearColor> ShownCommitted = RenderShown(Test);
    const float ShownDifference = MaxDifference(ExpectedStroke, ShownCommitted);
    TestTrue(TEXT("The views show the committed stroke"), ShownDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineEditEndedElsewhereTest, "Odyssey.PainterEditor.PaintEngine.EditEndedElsewhereIsDropped", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineEditEndedElsewhereTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, an edit ended by another edit of the layer is dropped by the paint engine at its next update, with its
 * stroke: nothing is committed.
 */
bool FOdysseyPaintEngineEditEndedElsewhereTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const FGuid LayerId = Test.Layer->GetRenderingId();
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> Edit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!Edit.IsSet())
    {
        return false;
    }

    const TFunction<void()> EndOther = BeginOtherEdit(Content, Backend);
    const bool bEditingAfterOther = Engine.IsEditing(LayerId);
    TestFalse(TEXT("Another edit of the layer ends the edit of the paint engine"), bEditingAfterOther);
    Engine.Update(Blend);
    const bool bEditAfterOther = Engine.HasEdit();
    TestFalse(TEXT("The paint engine drops an edit ended elsewhere"), bEditAfterOther);
    const bool bCommittedAfterOther = Engine.Commit(Blend);
    TestFalse(TEXT("Nothing to commit once the edit ended"), bCommittedAfterOther);
    EndOther();
    const bool bShownAfterOther = IsShown(Test.Layer);
    TestFalse(TEXT("No edit remains"), bShownAfterOther);
    const TArray<FLinearColor> ExpectedCommitted = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> CommittedAfterOther = RenderCommitted(Test);
    const float CommittedDifference = MaxDifference(ExpectedCommitted, CommittedAfterOther);
    TestTrue(TEXT("The tiles are unchanged"), CommittedDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FOdysseyPaintEngineSwitchLayerTest, "Odyssey.PainterEditor.PaintEngine.EditOfOtherLayerDiscardsPendingStroke", Odyssey::PainterEditorTests::TestFlags)

void FOdysseyPaintEngineSwitchLayerTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    Odyssey::PainterEditorTests::PaintEngine::AddBackendTests(OutBeautifiedNames, OutTestCommands);
}

/**
 * With either backend, painting into the edit of another layer, e.g. after the current layer changed mid-shape, ends the edit
 * of the previous layer and discards its pending stroke without committing it.
 */
bool FOdysseyPaintEngineSwitchLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const EBackend Backend = ParseBackend(Parameters);
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    UOdysseyTextureLayerImageRaster* const Layer = Test.Layer;
    const FGuid LayerId = Layer->GetRenderingId();
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    UOdysseyLayerStack* const LayerStack = Layer->GetLayerStack();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(UOdysseyTextureLayerImageRaster::StaticClass());
    UOdysseyTextureLayerImageRaster* OtherLayer = CastChecked<UOdysseyTextureLayerImageRaster>(AddedLayer);
    const FGuid OtherLayerId = OtherLayer->GetRenderingId();
    FOdysseyRasterContent& OtherContent = OtherLayer->GetRasterContent();
    FOdysseyPaintEngine Engine;
    const TOptional<FTestEdit> Edit = BeginPaintedEdit(*this, Engine, Test, Backend);
    if (!Edit.IsSet())
    {
        return false;
    }

    Engine.Update(Blend);
    BeginEdit(Engine, OtherContent, Backend);
    const bool bEditingOther = Engine.IsEditing(OtherLayerId);
    TestTrue(TEXT("The paint engine paints into the edit of the other layer"), bEditingOther);
    const bool bEditingPrevious = Engine.IsEditing(LayerId);
    TestFalse(TEXT("The paint engine no longer paints into the previous layer"), bEditingPrevious);
    const bool bShownOther = IsShown(OtherLayer);
    TestTrue(TEXT("The views show the edit of the other layer"), bShownOther);
    const bool bShownPrevious = IsShown(Layer);
    TestFalse(TEXT("The edit of the previous layer ended"), bShownPrevious);
    const TArray<FLinearColor> ExpectedPrevious = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> CommittedPrevious = RenderCommitted(Test);
    const float PreviousDifference = MaxDifference(ExpectedPrevious, CommittedPrevious);
    TestTrue(TEXT("The pending stroke is not committed into the previous layer"), PreviousDifference <= Tolerance);
    Engine.EndEdit();
    const bool bShownPreviousAfterSwitch = IsShown(Layer);
    TestFalse(TEXT("No edit of the previous layer remains after switching layers"), bShownPreviousAfterSwitch);
    const bool bShownOtherAfterEnd = IsShown(OtherLayer);
    TestFalse(TEXT("No edit of the other layer remains after switching layers"), bShownOtherAfterEnd);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineSRGBTest, "Odyssey.PainterEditor.PaintEngine.SRGBTexture", Odyssey::PainterEditorTests::TestFlags)
/**
 * A stroke into an 8-bit sRGB texture commits its encoded bytes and keeps the others; the views show the encoded colors, during
 * the edit as once committed.
 */
bool FOdysseyPaintEngineSRGBTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::SRGB);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    // A mid-tone stroke: decoding or encoding it once too often, or not at all, changes each of its channels by many steps.
    const FColor StrokeBytes(200, 100, 50, 255);
    const FColor BackgroundBytes = Background.QuantizeRound();
    PaintRect(Engine, StrokeRect, StrokeBytes);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    Engine.Update(Blend);

    // sRGB texture layers blend encoded colors, displayed as is (UOdysseyTextureLayerStack::GetDisplayColorConversion()):
    // expect bytes / 255.
    const FLinearColor ShownStrokeColor = StrokeBytes.ReinterpretAsLinear();
    const FLinearColor ShownBackgroundColor = BackgroundBytes.ReinterpretAsLinear();
    const TArray<FLinearColor> ExpectedShown = MakeImage(Test.Size, [ShownStrokeColor, ShownBackgroundColor](FIntPoint Position) -> FLinearColor
    {
        if (StrokeRect.Contains(Position))
        {
            return ShownStrokeColor;
        }
        return ShownBackgroundColor;
    });
    const TArray<FLinearColor> ShownStroke = RenderShown(Test);
    const float ShownStrokeDifference = MaxDifference(ExpectedShown, ShownStroke);
    TestTrue(TEXT("The views show the encoded colors of the stroke and of the pixels outside it"), ShownStrokeDifference <= Tolerance);
    const bool bCommitted = Engine.Commit(Blend);
    TestTrue(TEXT("Commit the stroke"), bCommitted);
    const TArray<FLinearColor> ShownCommitted = RenderShown(Test);
    const float PreviewDifference = MaxDifference(ShownCommitted, ShownStroke);
    TestTrue(TEXT("The views show the stroke as once committed"), PreviewDifference <= Tolerance);
    const float ShownCommittedDifference = MaxDifference(ExpectedShown, ShownCommitted);
    TestTrue(TEXT("The views show the encoded colors of the committed texture"), ShownCommittedDifference <= Tolerance);
    const TArray<FLinearColor> Committed = RenderCommitted(Test);
    const int32 CommittedSteps = MaxByteDifference(Committed, Test.Size, [StrokeBytes, BackgroundBytes](FIntPoint Position) -> FColor
    {
        if (StrokeRect.Contains(Position))
        {
            return StrokeBytes;
        }
        return BackgroundBytes;
    });
    TestTrue(TEXT("The tiles hold the bytes of the stroke and keep the bytes outside it"), CommittedSteps <= ByteTolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineMaskLimitsStrokeTest, "Odyssey.PainterEditor.PaintEngine.MaskLimitsStrokeToSelection", Odyssey::PainterEditorTests::TestFlags)
/** A stroke edit shows the stroke on the selected pixels only, and leaves the paint block unmasked. */
bool FOdysseyPaintEngineMaskLimitsStrokeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    const TSharedRef<::ULIS::FBlock> Mask = MakeMask(Test.Size, [](int32 PixelX, int32) -> float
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
    // The selection is the columns before 20: the stroke shows in its columns 10 to 19 only.
    const TArray<FLinearColor> ExpectedShown = MakeImage(Test.Size, [](FIntPoint Position) -> FLinearColor
    {
        if (StrokeRect.Contains(Position) && Position.X < 20)
        {
            return Red;
        }
        return Background;
    });
    const TArray<FLinearColor> Shown = RenderShown(Test);
    const float ShownDifference = MaxDifference(ExpectedShown, Shown);
    TestTrue(TEXT("The selected pixels are painted, the unselected pixels are not"), ShownDifference <= Tolerance);
    const FIntPoint Unselected(25, 15);
    const TSharedPtr<::ULIS::FBlock> PaintBlock = Engine.GetPaintBlock();
    const uint8* UnselectedStroke = PaintBlock->PixelBits(static_cast<uint16>(Unselected.X), static_cast<uint16>(Unselected.Y));
    TestEqual(TEXT("The paint block keeps the unmasked red of the stroke"), int32(UnselectedStroke[2]), 255);
    TestEqual(TEXT("The paint block keeps the unmasked alpha of the stroke"), int32(UnselectedStroke[3]), 255);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineMaskChangedInPlaceTest, "Odyssey.PainterEditor.PaintEngine.MaskChangedInPlaceMasksWholeStroke", Odyssey::PainterEditorTests::TestFlags)
/** A selection that changes its block in place, then sets it again, masks the whole stroke of a stroke edit again. */
bool FOdysseyPaintEngineMaskChangedInPlaceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    const TSharedRef<::ULIS::FBlock> Mask = MakeMask(Test.Size, [](int32 PixelX, int32) -> float
    {
        return static_cast<float>(PixelX < 20);
    });
    FOdysseyPaintEngine Engine;
    Engine.SetMaskBlock(Mask);
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    // The stroke is shown with the first selection, then the selection changes its block in place and sets it again.
    PaintStroke(Engine);
    Engine.Update(Blend);
    FillMask(*Mask, [](int32 PixelX, int32) -> float
    {
        return static_cast<float>(PixelX >= 20);
    });
    Engine.SetMaskBlock(Mask);
    Engine.Update(Blend);
    // The selection is now the columns from 20: the stroke shows in its columns 20 to 29 only, the others show the layer again.
    const TArray<FLinearColor> ExpectedShown = MakeImage(Test.Size, [](FIntPoint Position) -> FLinearColor
    {
        if (StrokeRect.Contains(Position) && Position.X >= 20)
        {
            return Red;
        }
        return Background;
    });
    const TArray<FLinearColor> Shown = RenderShown(Test);
    const float ShownDifference = MaxDifference(ExpectedShown, Shown);
    TestTrue(TEXT("A changed selection masks the whole stroke again and paints the newly selected pixels"), ShownDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineFractionalMaskTest, "Odyssey.PainterEditor.PaintEngine.FractionalMaskAppliesOnce", Odyssey::PainterEditorTests::TestFlags)
/** A fractional mask scales the stroke of a stroke edit once, however many times the mask is set and the stroke updated. */
bool FOdysseyPaintEngineFractionalMaskTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    const TSharedRef<::ULIS::FBlock> Mask = MakeMask(Test.Size, [](int32, int32) -> float
    {
        return 0.5f;
    });
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    Engine.SetMaskBlock(Mask);
    Engine.Update(Blend);
    Engine.SetMaskBlock(Mask);
    Engine.Update(Blend);
    // Half of the opaque red over the opaque background, once: (0.625, 0.25, 0.375, 1). Applied twice, it would be a quarter.
    const FLinearColor HalfColor = Mix(Background, Red, 0.5f);
    const TArray<FLinearColor> ExpectedHalf = MakeStrokeImage(Test.Size, HalfColor);
    const TArray<FLinearColor> ShownHalf = RenderShown(Test);
    const float HalfDifference = MaxDifference(ExpectedHalf, ShownHalf);
    TestTrue(TEXT("A fractional mask applies once"), HalfDifference <= BlendTolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineMaskSizeTest, "Odyssey.PainterEditor.PaintEngine.MaskOfOtherSizeReleasesEdit", Odyssey::PainterEditorTests::TestFlags)
/** A mask that does not have the size of the content cannot be composed: the stroke edit is released rather than never shown. */
bool FOdysseyPaintEngineMaskSizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Blend(EOdysseyBlendMode::Normal, 100.f);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    Engine.Update(Blend);
    const bool bShownBeforeMask = IsShown(Test.Layer);
    TestTrue(TEXT("The edit is shown before the mask is set"), bShownBeforeMask);

    // Setting a mask marks the edited tiles again: the next update composes them with the mask, and fails.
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineOpacityTest, "Odyssey.PainterEditor.PaintEngine.Opacity", Odyssey::PainterEditorTests::TestFlags)
/** Changing the blend parameters composes the whole stroke again, without a new stroke. */
bool FOdysseyPaintEngineOpacityTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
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
    const TArray<FLinearColor> ExpectedOpaque = MakeStrokeImage(Test.Size, Red);
    const TArray<FLinearColor> ShownOpaque = RenderShown(Test);
    const float OpaqueDifference = MaxDifference(ExpectedOpaque, ShownOpaque);
    TestTrue(TEXT("The views show the opaque stroke"), OpaqueDifference <= Tolerance);
    const FOdysseyBlendParameters Half(EOdysseyBlendMode::Normal, 50.f);
    Engine.Update(Half);
    // Half of the opaque red over the opaque background: (0.625, 0.25, 0.375, 1).
    const FLinearColor HalfColor = Mix(Background, Red, 0.5f);
    const TArray<FLinearColor> ExpectedHalf = MakeStrokeImage(Test.Size, HalfColor);
    const TArray<FLinearColor> ShownHalf = RenderShown(Test);
    const float HalfDifference = MaxDifference(ExpectedHalf, ShownHalf);
    TestTrue(TEXT("The views follow the opacity"), HalfDifference <= BlendTolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineLargeStrokeTest, "Odyssey.PainterEditor.PaintEngine.LargeStroke", Odyssey::PainterEditorTests::TestFlags)
/**
 * A stroke over more tiles than an update composes spreads over the next updates, which compose the tiles left without a new
 * stroke until the views show the whole stroke. A commit after a partial update is tested by Odyssey.Imaging.StrokeEdit.LargeChangeSpreadsOverComposes.
 */
bool FOdysseyPaintEngineLargeStrokeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineEraseTest, "Odyssey.PainterEditor.PaintEngine.EraseClearsAlpha", Odyssey::PainterEditorTests::TestFlags)
/** The eraser clears the alpha of the pixels of the stroke and keeps the pixels outside it. */
bool FOdysseyPaintEngineEraseTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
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
    const TArray<FLinearColor> ShownErased = RenderShown(Test);
    // The color under a cleared alpha is unspecified: only the alpha is compared inside the stroke.
    const float ErasedAlpha = MaxOverPixels(ShownErased, Test.Size, [](FIntPoint Position, FLinearColor Pixel) -> float
    {
        if (StrokeRect.Contains(Position))
        {
            return FMath::Abs(Pixel.A);
        }
        return 0.0f;
    });
    TestTrue(TEXT("The eraser clears the alpha"), ErasedAlpha <= Tolerance);
    const float OutsideDifference = MaxOverPixels(ShownErased, Test.Size, [](FIntPoint Position, FLinearColor Pixel) -> float
    {
        if (StrokeRect.Contains(Position))
        {
            return 0.0f;
        }
        return PixelDifference(Background, Pixel);
    });
    TestTrue(TEXT("The eraser keeps the pixels outside the stroke"), OutsideDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineEraseLockedAlphaTest, "Odyssey.PainterEditor.PaintEngine.EraseKeepsLockedAlpha", Odyssey::PainterEditorTests::TestFlags)
/** The eraser changes nothing in a layer whose alpha is locked, in the views during the edit as in the tiles once committed. */
bool FOdysseyPaintEngineEraseLockedAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    const FTestLayer Test = MakeLayer(DefaultSize, EEncoding::Linear);
    const FOdysseyBlendParameters Erase(EOdysseyBlendMode::Erase, 100.f);
    // An edit reads the lock of the alpha when it begins.
    Test.Layer->SetIsAlphaLocked(true);
    FOdysseyPaintEngine Engine;
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const bool bBegun = BeginEdit(Engine, Content, EBackend::Stroke);
    if (!TestTrue(TEXT("Erase in an edit of the layer"), bBegun))
    {
        return false;
    }

    PaintStroke(Engine);
    Engine.Update(Erase);
    const TArray<FLinearColor> ExpectedLocked = MakeBackgroundImage(Test.Size);
    const TArray<FLinearColor> ShownLocked = RenderShown(Test);
    const float ShownLockedDifference = MaxDifference(ExpectedLocked, ShownLocked);
    TestTrue(TEXT("The eraser keeps a locked alpha"), ShownLockedDifference <= Tolerance);
    const bool bCommittedLocked = Engine.Commit(Erase);
    TestTrue(TEXT("Commit the erased stroke of the locked layer"), bCommittedLocked);
    const TArray<FLinearColor> CommittedLocked = RenderCommitted(Test);
    const float CommittedLockedDifference = MaxDifference(ExpectedLocked, CommittedLocked);
    TestTrue(TEXT("The tiles keep a locked alpha"), CommittedLockedDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineOutOfPegsMovedTest, "Odyssey.PainterEditor.PaintEngine.OutOfPegsCellShowsStrokeMoved", Odyssey::PainterEditorTests::TestFlags)
/** A stroke into an animation cell panned out of pegs is shown, out of pegs as in the editor, moved by the pan of the cell. */
bool FOdysseyPaintEngineOutOfPegsMovedTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, ECellContent::Transparent);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageRaster* const Cell = GetCell(NewAnimation);
    if (!Cell)
    {
        return false;
    }

    // A whole number of pixels, without rotation nor scale: each pixel of the cell is shown by one pixel of the view.
    FOdysseyAnimationCellOutOfPegs Pegs;
    Pegs.Pan = FVector2D(3, -2);
    Cell->SetOutOfPegs(Pegs);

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
    const TArray<FLinearColor> Preview = RenderAnimation(NewAnimation, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);

    // Pan (3, -2) in cell pixels, Y down: the stroke (10, 12)-(30, 25) shows at (13, 10)-(33, 23); every other pixel is
    // transparent.
    const FIntRect MovedStrokeRect(13, 10, 33, 23);
    const FIntPoint AnimationSize(AnimationWidth, AnimationHeight);
    // The color under a zero alpha is unspecified: only the alpha is compared outside the moved stroke.
    const float MovedDifference = MaxOverPixels(Preview, AnimationSize, [MovedStrokeRect](FIntPoint Position, FLinearColor Pixel) -> float
    {
        if (MovedStrokeRect.Contains(Position))
        {
            return PixelDifference(Red, Pixel);
        }
        return FMath::Abs(Pixel.A);
    });
    TestTrue(TEXT("The views show the stroke moved by the pan of the cell, and nothing elsewhere"), MovedDifference <= Tolerance);
    Engine.EndEdit();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyPaintEngineOutOfPegsTest, "Odyssey.PainterEditor.PaintEngine.OutOfPegsCell", Odyssey::PainterEditorTests::TestFlags)
/**
 * A stroke into an 8-bit sRGB animation cell out of pegs, panned, rotated and scaled, is shown out of pegs as in the editor
 * exactly as the cell shows it once committed.
 */
bool FOdysseyPaintEngineOutOfPegsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::PaintEngineCoreTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, ECellContent::Pattern);
    const TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageRaster* const Cell = GetCell(NewAnimation);
    if (!Cell)
    {
        return false;
    }

    FOdysseyAnimationCellOutOfPegs Pegs;
    Pegs.Pan = FVector2D(3, -2);
    Pegs.Rotation = 17;
    Pegs.Scale = FVector2D(125, 125);
    Cell->SetOutOfPegs(Pegs);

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
    const TArray<FLinearColor> Preview = RenderAnimation(NewAnimation, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
    const bool bCommitted = Engine.Commit(Blend);
    TestTrue(TEXT("Commit the stroke"), bCommitted);
    const TArray<FLinearColor> Committed = RenderAnimation(NewAnimation, EOdysseyRenderingType::Editor, EOdysseyRenderingFlags::OutOfPegs);
    const float PreviewDifference = MaxDifference(Committed, Preview);
    TestTrue(TEXT("The stroke is shown out of pegs as the committed cell"), PreviewDifference <= 0.0001f);
    Engine.EndEdit();
    return true;
}

#endif
