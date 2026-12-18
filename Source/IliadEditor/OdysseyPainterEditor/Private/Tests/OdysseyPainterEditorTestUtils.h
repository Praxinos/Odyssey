// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Logging/StructuredLog.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Templates/Function.h"
#include "TextureCompiler.h"
#include "TextureResource.h"
#include "UObject/ObjectPtr.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

#include "Editing/OdysseyRasterBlockEdit.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "Editing/OdysseyStrokeEdit.h"
#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyPaintEngine.h"
#include "OdysseyPainterEditorRasterSelection.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "OdysseyRenderContext.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTiledImage.h"

#include <ULIS>

/** Fixtures shared by the automation tests of the OdysseyPainterEditor module. */
namespace Odyssey::PainterEditorTests
{
/** The flags of every automation test of the module. */
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** How the 8-bit pixels of a test texture are stored. */
enum class EEncoding : uint8
{
    Linear,
    SRGB,
};

/** A new transient BGRA8 texture with a default layer stack updated manually, and the current raster layer of the stack. */
struct FTestTexture
{
    /** Keeps the texture alive for the test. */
    TStrongObjectPtr<UTexture2D> Texture;
    /** The layer stack data of the texture. */
    UOdysseyTextureLayerStackUserData* UserData = nullptr;
    /** The current layer of the layer stack. */
    UOdysseyTextureLayerImageRaster* Layer = nullptr;
};

/**
 * Creates a transient BGRA8 texture holding pixels, without mips, with a default layer stack updated manually.
 * @param Pixels The pixels of the texture, row by row: Size.X * Size.Y of them.
 * @param Compression The compression of the texture; the default of the texture when unset.
 */
[[nodiscard]] inline FTestTexture MakeTestTexture(FIntPoint Size, TConstArrayView<FColor> Pixels, EEncoding Encoding, TOptional<TextureCompressionSettings> Compression)
{
    check(Pixels.Num() == Size.X * Size.Y);
    FTestTexture Test;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const Texture = NewObject<UTexture2D>(TransientPackage, NAME_None, RF_Public | RF_Transactional);
    Test.Texture.Reset(Texture);
    const uint8* const PixelBytes = reinterpret_cast<const uint8*>(Pixels.GetData());
    Texture->Source.Init(Size.X, Size.Y, 1, 1, TSF_BGRA8, PixelBytes);
    Texture->SRGB = Encoding == EEncoding::SRGB;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    if (Compression.IsSet())
    {
        Texture->CompressionSettings = Compression.GetValue();
    }
    Texture->UpdateResource();
    FTextureCompilingManager& TextureCompiler = FTextureCompilingManager::Get();
    TextureCompiler.FinishCompilation({ Texture });

    UOdysseyTextureLayerStackUserData* const UserData = NewObject<UOdysseyTextureLayerStackUserData>(Texture);
    Texture->AddAssetUserData(UserData);
    UserData->InitWithDefaultLayerStack();
    UserData->LayerStack->SetTextureUpdateMode(EOdysseyTexture2DUpdateMode::Manually);
    Test.UserData = UserData;
    UOdysseyLayer* const CurrentLayer = UserData->LayerStack->GetCurrentLayer();
    Test.Layer = CastChecked<UOdysseyTextureLayerImageRaster>(CurrentLayer);
    return Test;
}

/** Creates a transient BGRA8 texture filled with a color, as MakeTestTexture() does. */
[[nodiscard]] inline FTestTexture MakeFilledTestTexture(FIntPoint Size, FColor Color, EEncoding Encoding, TOptional<TextureCompressionSettings> Compression)
{
    TArray<FColor> Pixels;
    Pixels.Init(Color, Size.X * Size.Y);
    return MakeTestTexture(Size, Pixels, Encoding, Compression);
}

/** The objects MakeRasterAnimation() creates. */
struct FTestRasterAnimation
{
    /** The animation; the caller keeps it alive. */
    UOdysseyAnimation* Animation = nullptr;
    /** The layer stack of the animation; null, as the layer and the cell then are, when the animation could not get one. */
    UOdysseyAnimationLayerStack* LayerStack = nullptr;
    /** The current layer of the layer stack. */
    UOdysseyAnimationLayer* Layer = nullptr;
    /** The cell of the layer, at the first frame. */
    UOdysseyAnimationCellImageRaster* Cell = nullptr;
};

/**
 * Creates a BGRA8 animation at 24 frames per second whose layer stack holds one raster layer, current, with one raster cell.
 * @param Outer The outer of the animation.
 * @param Size The size of the animation, in pixels.
 */
[[nodiscard]] inline FTestRasterAnimation MakeRasterAnimation(TNotNull<UObject*> Outer, FIntPoint Size)
{
    FTestRasterAnimation Test;
    Test.Animation = NewObject<UOdysseyAnimation>(Outer, NAME_None, RF_Public | RF_Transactional);
    Test.Animation->Init(Size.X, Size.Y, EOdysseyAnimationFormat::BGRA8, 24.0f);
    Test.LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Test.Animation);
    if (!Test.LayerStack)
    {
        return Test;
    }
    UOdysseyLayer* const AddedLayer = Test.LayerStack->AddLayer(UOdysseyAnimationLayerImageRaster::StaticClass());
    Test.Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    Test.LayerStack->SetCurrentLayer(Test.Layer);
    UOdysseyAnimationCell* const AddedCell = Test.Layer->AddCell(UOdysseyAnimationCellImageRaster::StaticClass());
    Test.Cell = CastChecked<UOdysseyAnimationCellImageRaster>(AddedCell);
    return Test;
}

/**
 * Creates a transactional raster selection in the transient package, initialized with an empty mask.
 * @param Size The size of the mask, in pixels.
 */
[[nodiscard]] inline TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeRasterSelection(FIntPoint Size)
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyPainterEditorRasterSelection* const NewSelection = NewObject<UOdysseyPainterEditorRasterSelection>(TransientPackage, NAME_None, RF_Transactional);
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection(NewSelection);
    Selection->Init(Size.X, Size.Y);
    return Selection;
}

/** Writes Color into Rect of OutBlock, a BGRA8 block; other pixels are unchanged. Rect must lie inside OutBlock. */
inline void FillBlockRect(::ULIS::FBlock& OutBlock, FIntRect Rect, FColor Color)
{
    for (int32 PixelY = Rect.Min.Y; PixelY < Rect.Max.Y; ++PixelY)
    {
        for (int32 PixelX = Rect.Min.X; PixelX < Rect.Max.X; ++PixelX)
        {
            uint8* Pixel = OutBlock.PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
            Pixel[0] = Color.B;
            Pixel[1] = Color.G;
            Pixel[2] = Color.R;
            Pixel[3] = Color.A;
        }
    }
}

/**
 * Replaces the editor transaction buffer with a private one while this object lives, so that a test has its own undo
 * history: it neither records into the undo history of the user nor depends on it. Needs GEditor.
 *
 * What binds to the transaction buffer during the test, e.g. a paint engine, must be destroyed before this object: declare
 * this object first.
 */
class FScopedPrivateTransactionBuffer
{
public:
    /** Installs a new private buffer as the editor transaction buffer. */
    FScopedPrivateTransactionBuffer()
        : TestBuffer(CreateTransBuffer())
        , OriginalBuffer(GEditor->Trans.Get())
        , Guard(GEditor->Trans, TestBuffer.Get())
    {
    }

    UE_NONCOPYABLE(FScopedPrivateTransactionBuffer);

private:
    /** Creates an initialized transaction buffer in the transient package. */
    [[nodiscard]] static UTransBuffer* CreateTransBuffer()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTransBuffer* Buffer = NewObject<UTransBuffer>(TransientPackage);
        Buffer->Initialize(1024 * 1024);
        return Buffer;
    }

private:
    /** The buffer the editor records into during the test. */
    TStrongObjectPtr<UTransBuffer> TestBuffer;
    /** Keeps the buffer of the user alive while the editor does not reference it. */
    TStrongObjectPtr<UTransactor> OriginalBuffer;
    /** Swaps GEditor->Trans for TestBuffer, and restores the buffer of the user on destruction. */
    TGuardValue<TObjectPtr<UTransactor>> Guard;
};
}

/**
 * Fixtures shared by the automation tests of the paint engine: a layer to paint into, a stroke, and what the views and the
 * tiles show.
 */
namespace Odyssey::PainterEditorTests::PaintEngine
{
/** The size of the canvas of the test layers, in pixels. */
inline const FIntPoint DefaultSize(90, 70);
/** The color the test layers are filled with. */
inline const FLinearColor Background(0.25f, 0.5f, 0.75f, 1.0f);
/** The color of the stroke, as the views show it in a linear texture. */
inline const FLinearColor Red(1.0f, 0.0f, 0.0f, 1.0f);
/** The rect of the stroke, in pixels of the canvas. */
inline const FIntRect StrokeRect(10, 12, 30, 25);
/** Half a step of an 8-bit channel. */
inline const float Tolerance = 0.5f / 255.0f + 0.0001f;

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
inline FTestLayer MakeLayer(FIntPoint Size, EEncoding Encoding)
{
    const FColor BackgroundBytes = Background.QuantizeRound();
    Odyssey::PainterEditorTests::FTestTexture Texture = Odyssey::PainterEditorTests::MakeFilledTestTexture(Size, BackgroundBytes, Encoding, TC_VectorDisplacementmap);
    FTestLayer Test;
    Test.Size = Size;
    Test.Texture = MoveTemp(Texture.Texture);
    Test.Layer = Texture.Layer;
    return Test;
}

/** The edit a paint engine paints into, kept by a test to read the areas the engine edited. */
struct FTestEdit
{
    /** The block edit; null with the stroke backend. */
    TSharedPtr<FOdysseyRasterBlockEdit> Block;
    /** The stroke edit; null with the block backend. */
    TSharedPtr<FOdysseyStrokeEdit> Stroke;
};

/** Begins an edit of a content with a backend and paints into it; returns the edit, empty when no edit began. */
inline FTestEdit BeginKeptEdit(FOdysseyPaintEngine& Engine, FOdysseyRasterContent& Content, EBackend Backend)
{
    FTestEdit Edit;
    if (Backend == EBackend::Block)
    {
        Edit.Block = Odyssey::RasterContentBlocks::BeginBlockEdit(Content);
        if (Edit.Block)
        {
            const TSharedRef<FOdysseyRasterBlockEdit> BlockEdit = Edit.Block.ToSharedRef();
            Engine.BeginEdit(BlockEdit);
        }
        return Edit;
    }

    Edit.Stroke = FOdysseyStrokeEdit::Begin(Content);
    if (Edit.Stroke)
    {
        const TSharedRef<FOdysseyStrokeEdit> StrokeEdit = Edit.Stroke.ToSharedRef();
        Engine.BeginEdit(StrokeEdit);
    }
    return Edit;
}

/** Returns true when an edit began. */
inline bool IsBegun(const FTestEdit& Edit)
{
    return Edit.Block.IsValid() || Edit.Stroke.IsValid();
}

/** Begins an edit of a content with a backend and paints into it; returns false when no edit began. */
inline bool BeginEdit(FOdysseyPaintEngine& Engine, FOdysseyRasterContent& Content, EBackend Backend)
{
    const FTestEdit Edit = BeginKeptEdit(Engine, Content, Backend);
    return IsBegun(Edit);
}

/** Draws an opaque color into a rect of the BGRA8 paint block, as a brush does; nothing without paint block. */
inline void PaintRect(FOdysseyPaintEngine& Engine, FIntRect Rect, FColor Color)
{
    const TSharedPtr<::ULIS::FBlock> PaintBlock = Engine.GetPaintBlock();
    if (!PaintBlock)
    {
        UE_LOGF(LogTemp, Error, "Cannot paint: the paint engine has no paint block.");
        return;
    }

    Odyssey::PainterEditorTests::FillBlockRect(*PaintBlock, Rect, Color);
    const ::ULIS::FRectI Dirty = ::ULIS::FRectI::FromMinMax(Rect.Min.X, Rect.Min.Y, Rect.Max.X, Rect.Max.Y);
    PaintBlock->Dirty(Dirty);
}

/** Draws the opaque red stroke. */
inline void PaintStroke(FOdysseyPaintEngine& Engine)
{
    PaintRect(Engine, StrokeRect, FColor::Red);
}

/** Returns the pixels of a render target, row by row, as stored: no conversion to gamma. */
inline TArray<FLinearColor> ReadTarget(UTextureRenderTarget2D* Target)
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
[[nodiscard]] inline TStrongObjectPtr<UTextureRenderTarget2D> CreateTarget(FIntPoint Size)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>());
    Target->InitCustomFormat(Size.X, Size.Y, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

/** Renders the pixels shown by the views, i.e. through the active edit sessions. */
inline TArray<FLinearColor> RenderShown(const FTestLayer& Test)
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

/** Renders the tiles of the layer, i.e. its committed content. */
inline TArray<FLinearColor> RenderCommitted(const FTestLayer& Test)
{
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = CreateTarget(Test.Size);
    const FIntRect Canvas(FIntPoint::ZeroValue, Test.Size);
    const UOdysseyTiledImage* const Image = Test.Layer->GetTiledImage();
    Image->Render(Target.Get(), Canvas, FIntPoint::ZeroValue);
    return ReadTarget(Target.Get());
}

/** Returns true when the views show a layer through an active edit session. */
inline bool IsShown(const UOdysseyTextureLayerImageRaster* Layer)
{
    FOdysseyRenderContext Context;
    FOdysseyRasterEditSession::AddOverrides(Context);
    const FGuid RenderingId = Layer->GetRenderingId();
    return Context.Overrides.Contains(RenderingId);
}

/** Returns the largest component difference between two colors. */
inline float PixelDifference(FLinearColor Expected, FLinearColor Actual)
{
    const FLinearColor Difference = Actual - Expected;
    const float RedDifference = FMath::Abs(Difference.R);
    const float GreenDifference = FMath::Abs(Difference.G);
    const float BlueDifference = FMath::Abs(Difference.B);
    const float ColorDifference = FMath::Max3(RedDifference, GreenDifference, BlueDifference);
    const float AlphaDifference = FMath::Abs(Difference.A);
    return FMath::Max(ColorDifference, AlphaDifference);
}

/** Returns the largest component difference between two images; the largest float when their sizes differ or they are empty. */
inline float MaxDifference(TConstArrayView<FLinearColor> Expected, TConstArrayView<FLinearColor> Actual)
{
    if (Expected.Num() != Actual.Num() || Expected.IsEmpty())
    {
        return TNumericLimits<float>::Max();
    }

    float Max = 0.0f;
    for (int32 Index = 0; Index < Actual.Num(); ++Index)
    {
        const float Difference = PixelDifference(Expected[Index], Actual[Index]);
        Max = FMath::Max(Max, Difference);
    }
    return Max;
}

/** Returns an image of a size, row by row, whose pixels are given by a function of their position. */
inline TArray<FLinearColor> MakeImage(FIntPoint Size, TFunctionRef<FLinearColor(FIntPoint)> ColorAt)
{
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(Size.X * Size.Y);
    for (int32 PixelY = 0; PixelY < Size.Y; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Size.X; ++PixelX)
        {
            const FLinearColor Color = ColorAt(FIntPoint(PixelX, PixelY));
            Pixels.Add(Color);
        }
    }
    return Pixels;
}

/** Returns the image of a size filled with the background color: a layer without stroke. */
inline TArray<FLinearColor> MakeBackgroundImage(FIntPoint Size)
{
    TArray<FLinearColor> Pixels;
    Pixels.Init(Background, Size.X * Size.Y);
    return Pixels;
}

/** Returns the image of a size holding a color in the rect of the stroke and the background color elsewhere. */
inline TArray<FLinearColor> MakeStrokeImage(FIntPoint Size, FLinearColor StrokeColor)
{
    return MakeImage(Size, [StrokeColor](FIntPoint Position) -> FLinearColor
    {
        if (StrokeRect.Contains(Position))
        {
            return StrokeColor;
        }
        return Background;
    });
}

/** Adds the two backends as the parameters of a complex test. */
inline void AddBackendTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands)
{
    OutBeautifiedNames.Add(TEXT("BlockEdit"));
    OutTestCommands.Add(TEXT("Block"));
    OutBeautifiedNames.Add(TEXT("StrokeEdit"));
    OutTestCommands.Add(TEXT("Stroke"));
}

/** Returns the backend a complex test runs with, from its parameter. */
inline EBackend ParseBackend(const FString& Parameters)
{
    if (Parameters == TEXT("Stroke"))
    {
        return EBackend::Stroke;
    }
    return EBackend::Block;
}

/**
 * Begins an edit of a layer with a backend and draws the red stroke into the paint block, without showing it: the paint engine
 * is not updated. Reports to the test what fails.
 * @return The edit, unset when the stroke could not be painted.
 */
inline TOptional<FTestEdit> BeginPaintedEdit(FAutomationTestBase& TestBase, FOdysseyPaintEngine& Engine, const FTestLayer& Test, EBackend Backend)
{
    FOdysseyRasterContent& Content = Test.Layer->GetRasterContent();
    const FTestEdit Edit = BeginKeptEdit(Engine, Content, Backend);
    const bool bBegun = IsBegun(Edit);
    if (!TestBase.TestTrue(TEXT("Paint into an edit of the layer"), bBegun))
    {
        return {};
    }

    const TSharedPtr<::ULIS::FBlock> PaintBlock = Engine.GetPaintBlock();
    const bool bPaintBlock = PaintBlock.IsValid();
    if (!TestBase.TestTrue(TEXT("The edit has a paint block"), bPaintBlock))
    {
        return {};
    }

    const FGuid LayerId = Test.Layer->GetRenderingId();
    const bool bEditingLayer = Engine.IsEditing(LayerId);
    TestBase.TestTrue(TEXT("The paint engine edits the layer"), bEditingLayer);
    PaintStroke(Engine);
    return Edit;
}
}

/**
 * Fixtures shared by the automation tests of the cut, the copy and the paste of raster pixels: a canvas filled with a
 * background color, selections of it, and the count of the pixels that differ from an expected image.
 */
namespace Odyssey::PainterEditorTests::CutPaste
{
/** The width of the canvas of the tests, in pixels. */
inline constexpr int32 Width = 90;
/** The height of the canvas of the tests, in pixels. */
inline constexpr int32 Height = 70;
/** The color the test layers are filled with. */
inline const FColor Background(64, 128, 191, 255);
/** Selected pixels, away from the canvas origin so that the area offsets matter. */
inline const FIntPoint Inside(20, 20);

/** Returns a raster layer of a new BGRA8 texture filled with the background color. */
inline UOdysseyTextureLayerImageRaster* MakeLayer(TStrongObjectPtr<UTexture2D>& OutTexture)
{
    using namespace Odyssey::PainterEditorTests;
    FTestTexture Test = MakeFilledTestTexture(FIntPoint(Width, Height), Background, EEncoding::Linear, TC_VectorDisplacementmap);
    OutTexture = MoveTemp(Test.Texture);
    return Test.Layer;
}

/** Returns a new selection of the canvas size. */
[[nodiscard]] inline TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeSelection()
{
    return Odyssey::PainterEditorTests::MakeRasterSelection(FIntPoint(Width, Height));
}

/** Returns a selection of the rectangle (10, 10) to (40, 30), which holds Inside. */
[[nodiscard]] inline TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeInnerSelection()
{
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    Selection->Add({ FVector2D(10, 10), FVector2D(40, 10), FVector2D(40, 30), FVector2D(10, 30) });
    return Selection;
}

/** Returns the BGRA8 pixel of a block. */
inline FColor PixelAt(const ::ULIS::FBlock& Block, FIntPoint Position)
{
    const uint8* Pixel = Block.PixelBits(static_cast<uint16>(Position.X), static_cast<uint16>(Position.Y));
    return FColor(Pixel[2], Pixel[1], Pixel[0], Pixel[3]);
}

/** Returns true when no channel of two colors differs by more than one step. */
inline bool NearlyEqual(const FColor& A, const FColor& B)
{
    return FMath::Abs(A.R - B.R) <= 1 && FMath::Abs(A.G - B.G) <= 1 && FMath::Abs(A.B - B.B) <= 1 && FMath::Abs(A.A - B.A) <= 1;
}

/** Returns true when an actual pixel matches the expected one; any transparent pixel matches a transparent expected pixel. */
inline bool MatchesPixel(FColor Actual, FColor Expected)
{
    if (Expected.A == 0)
    {
        return Actual.A == 0;
    }
    return NearlyEqual(Actual, Expected);
}

/** Returns true when a mask selects a pixel. The pixel must lie inside the mask. */
inline bool IsMaskSelected(const ::ULIS::FBlock& Mask, FIntPoint Position)
{
    const uint8* const Scanline = Mask.ScanlineBits(static_cast<uint16>(Position.Y));
    const float* const Line = reinterpret_cast<const float*>(Scanline);
    return Line[Position.X] > 0.0f;
}

/** Returns the mask of a selection when it has the canvas size; null, with a warning, otherwise. */
inline TSharedPtr<::ULIS::FBlock> GetCanvasMask(TNotNull<UOdysseyPainterEditorRasterSelection*> Selection)
{
    TSharedPtr<::ULIS::FBlock> Mask = Selection->GetBlock();
    if (!Mask)
    {
        UE_LOGFMT(LogTemp, Warning, "The selection has no mask: every pixel is counted as wrong.");
        return nullptr;
    }

    const int32 MaskWidth = Mask->Width();
    const int32 MaskHeight = Mask->Height();
    if (MaskWidth != Width || MaskHeight != Height)
    {
        UE_LOGF(LogTemp, Warning, "The selection mask is %dx%d instead of the canvas size %dx%d: every pixel is counted as wrong.",
            MaskWidth, MaskHeight, Width, Height);
        return nullptr;
    }
    return Mask;
}

/**
 * Returns the number of pixels of a BGRA8 block that differ from the expected image, or the canvas pixel count
 * (every pixel wrong) with a warning when the block does not have the canvas size.
 */
inline int32 CountWrongPixels(const ::ULIS::FBlock& Block, TFunctionRef<FColor(FIntPoint Position)> Expected)
{
    const int32 BlockWidth = Block.Width();
    const int32 BlockHeight = Block.Height();
    if (BlockWidth != Width || BlockHeight != Height)
    {
        UE_LOGF(LogTemp, Warning, "The block is %dx%d instead of the canvas size %dx%d: every pixel is counted as wrong.",
            BlockWidth, BlockHeight, Width, Height);
        return Width * Height;
    }
    int32 WrongPixels = 0;
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            const FIntPoint Position(PixelX, PixelY);
            const FColor ActualPixel = PixelAt(Block, Position);
            const FColor ExpectedPixel = Expected(Position);
            if (!MatchesPixel(ActualPixel, ExpectedPixel))
            {
                ++WrongPixels;
            }
        }
    }
    return WrongPixels;
}

/**
 * Reads the whole committed content once and returns the number of its pixels that differ from the expected image,
 * or the canvas pixel count (every pixel wrong) with a warning when the content cannot be read at the canvas size.
 */
inline int32 CountWrongPixels(FOdysseyRasterContent& Content, TFunctionRef<FColor(FIntPoint Position)> Expected)
{
    const TSharedPtr<::ULIS::FBlock> Block = Odyssey::RasterContentBlocks::ReadBlock(Content);
    if (!Block)
    {
        UE_LOGFMT(LogTemp, Warning, "Cannot read the committed content: every pixel is counted as wrong.");
        return Width * Height;
    }
    return CountWrongPixels(*Block, Expected);
}
}

/**
 * Fixtures shared by the automation tests of the raster selection: a canvas, the polygon the tests select, and the count of
 * the pixels of a mask that differ from the expected ones.
 */
namespace Odyssey::PainterEditorTests::Selection
{
/** The width of the canvas of the tests, in pixels. */
inline constexpr int32 Width = 200;
/** The height of the canvas of the tests, in pixels. */
inline constexpr int32 Height = 150;

/**
 * The pixels that the polygon of MakePolygon() selects. Its points are the corners (10, 10) and (50, 40) of a rectangle,
 * in the coordinates of the selection, where the point (X, Y) is the top left corner of the pixel (X, Y), as the contour
 * the selection shows: the rectangle covers the pixels 10 to 49 along X and 10 to 39 along Y.
 */
inline const FIntRect PolygonRect(10, 10, 50, 40);

/** Returns the polygon the tests select: the outline of PolygonRect. */
[[nodiscard]] inline TArray<FVector2D> MakePolygon()
{
    return { FVector2D(10, 10), FVector2D(50, 10), FVector2D(50, 40), FVector2D(10, 40) };
}

/** Returns a new empty selection of the canvas size. */
[[nodiscard]] inline TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakeSelection()
{
    return Odyssey::PainterEditorTests::MakeRasterSelection(FIntPoint(Width, Height));
}

/** Returns a new selection of the canvas size holding the polygon, added outside any transaction. */
[[nodiscard]] inline TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> MakePolygonSelection()
{
    TStrongObjectPtr<UOdysseyPainterEditorRasterSelection> Selection = MakeSelection();
    Selection->Add(MakePolygon());
    return Selection;
}

/** Expected mask of an empty selection: no pixel is selected. */
inline bool SelectsNothing(FIntPoint)
{
    return false;
}

/** Expected mask of the polygon: the pixels of PolygonRect are selected. */
inline bool SelectsPolygon(FIntPoint Position)
{
    return PolygonRect.Contains(Position);
}

/**
 * Counts the pixels of a mask that differ from the expected ones, over the whole canvas: exactly 1 where a pixel is expected
 * selected, exactly 0 elsewhere. Reports the first wrong pixel as an error. A mask that has not the size of the canvas is
 * reported and counts as wholly wrong.
 * @param Test The test that receives the errors.
 * @param Mask The mask of a selection, of grey floats.
 * @param IsExpectedSelected Returns true for the pixels expected selected.
 */
[[nodiscard]] inline int32 CountWrongMaskPixels(FAutomationTestBase& Test, const ::ULIS::FBlock& Mask, TFunctionRef<bool(FIntPoint Position)> IsExpectedSelected)
{
    const int32 MaskWidth = Mask.Width();
    const int32 MaskHeight = Mask.Height();
    const bool bWidth = Test.TestEqual(TEXT("The mask has the width of the canvas"), MaskWidth, Width);
    const bool bHeight = Test.TestEqual(TEXT("The mask has the height of the canvas"), MaskHeight, Height);
    if (!bWidth || !bHeight)
    {
        return Width * Height;
    }
    int32 WrongPixels = 0;
    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        const uint8* const Scanline = Mask.ScanlineBits(static_cast<uint16>(PixelY));
        const float* const Line = reinterpret_cast<const float*>(Scanline);
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            float Expected = 0.0f;
            if (IsExpectedSelected(FIntPoint(PixelX, PixelY)))
            {
                Expected = 1.0f;
            }

            if (Line[PixelX] == Expected)
            {
                continue;
            }

            if (WrongPixels == 0)
            {
                const FString Message = FString::Printf(TEXT("First wrong pixel of the mask: (%d, %d) expected %f, got %f"), PixelX, PixelY, Expected, Line[PixelX]);
                Test.AddError(Message);
            }
            ++WrongPixels;
        }
    }
    return WrongPixels;
}
}

#endif
