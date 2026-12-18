// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/ArrayView.h"
#include "Containers/StringView.h"
#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "Interfaces/ITargetPlatform.h"
#include "Interfaces/ITargetPlatformManagerModule.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Selection.h"
#include "TextureResource.h"
#include "Tickable.h"
#include "UObject/LinkerLoad.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"
#include "UObject/WeakObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationCellImageStagger.h"
#include "OdysseyAnimationCellImageVector.h"
#include "OdysseyAnimationCellsSelection.h"
#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationImage.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyAnimationRunTable.h"
#include "OdysseyCompositingColors.h"
#include "OdysseyRasterContentBlocks.h"
#include "Editing/OdysseyRasterBlockEdit.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyLayerStackSelection.h"
#include "OdysseyLighttable.h"
#include "OdysseyRenderContext.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingCompositionEntry.h"
#include "OdysseyRenderingFlags.h"
#include "OdysseyRenderingType.h"
#include "OdysseyVectorBucket.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorLayer.h"

/** Fixtures shared by the automation tests of the OdysseyAnimationEditor module. */
namespace Odyssey::AnimationEditorTests
{
/** The size of the animations of MakeAnimation(), and of the renders of Render(). */
inline constexpr int32 Width = 73;
inline constexpr int32 Height = 67;
inline constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** The seeds of the patterns MakeAnimation() fills its two cells with. */
inline constexpr uint8 FirstSeed = 47;
inline constexpr uint8 SecondSeed = 191;

/** A seed no cell of MakeAnimation() is filled with: filling a cell with it changes its pixels. */
inline constexpr uint8 EditSeed = 113;

/**
 * The tolerance of a render of the cells of MakeAnimation() in an 8-bit animation against ExpectedFillPixels():
 * the tiles of such an animation hold half floats.
 */
inline constexpr float FillTolerance = 0.002f;

/** The animation formats, each holding its cells in tiles of its own format. */
inline constexpr EOdysseyAnimationFormat Formats[] = { EOdysseyAnimationFormat::BGRA8, EOdysseyAnimationFormat::RGBAF };

/** Returns the name of an animation format, to label the assertions of each format. */
inline const TCHAR* FormatName(EOdysseyAnimationFormat Format)
{
    if (Format == EOdysseyAnimationFormat::BGRA8)
    {
        return TEXT("BGRA8");
    }
    return TEXT("RGBAF");
}

/**
 * Returns the render texture an asset saved before the tiled image storage holds, read through its legacy property;
 * null, with an error added to the test, when the owner has no Texture property.
 */
inline UObject* LegacyRenderTexture(FAutomationTestBase& Test, TNotNull<UObject*> Owner)
{
    const UClass* OwnerClass = Owner->GetClass();
    const FObjectProperty* Property = FindFProperty<FObjectProperty>(OwnerClass, TEXT("Texture"));
    if (!Property)
    {
        const FString OwnerName = Owner->GetName();
        const FString Message = FString::Printf(TEXT("%s has no Texture property: its legacy render texture cannot be read."), *OwnerName);
        Test.AddError(Message);
        return nullptr;
    }
    return Property->GetObjectPropertyValue_InContainer(Owner);
}

/** Returns a raster cell of the first layer of an animation of MakeAnimation(). */
inline UOdysseyAnimationCellImageRaster* Cell(TNotNull<UOdysseyAnimation*> Animation, int32 Index)
{
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    const TConstArrayView<UOdysseyLayer*> RootLayers = LayerStack->GetRootLayers();
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(RootLayers[0]);
    const TConstArrayView<UOdysseyAnimationCell*> Cells = Layer->GetCells();
    return CastChecked<UOdysseyAnimationCellImageRaster>(Cells[Index]);
}

/** Returns the layer of the cells of MakeAnimation(). */
inline UOdysseyAnimationLayer* FirstLayer(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationCellImageRaster* const First = Cell(Animation, 0);
    return First->GetLayer();
}

/** Returns a lighttable showing the previous key, at the default opacity of a key: 0 %. */
inline FOdysseyLighttable MakeLighttable()
{
    FOdysseyLighttable Lighttable;
    Lighttable.bIsActivated = true;
    Lighttable.PreviousKeys[0].bIsActivated = true;
    return Lighttable;
}

/** The 8-bit encoded color Fill() writes at a pixel. */
inline FColor FillColor(uint8 Seed, int32 PixelX, int32 PixelY)
{
    return FColor(Seed, uint8((PixelX * 3 + PixelY * 5) % 251), uint8(255 - Seed), uint8(255));
}

/** Fills a raster cell with a pattern of the seed, whose channels differ, so that swapped channels are detected. */
inline void Fill(TNotNull<UOdysseyAnimationCellImageRaster*> Target, uint8 Seed)
{
    FOdysseyRasterContent& RasterContent = Target->GetRasterContent();
    Odyssey::RasterContentBlocks::EditBlock(RasterContent, [Seed](ULIS::FBlock& Block) -> void
    {
        // Both animation formats have four channels; write through ULIS for the float variant too.
        for (int32 PixelY = 0; PixelY < Height; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < Width; ++PixelX)
            {
                const FColor Color = FillColor(Seed, PixelX, PixelY);
                const ULIS::FColor BlockColor(ULIS::Format_RGBA8, {Color.R, Color.G, Color.B, Color.A});
                Block.SetPixel(PixelX, PixelY, BlockColor);
            }
        }
    });
}

/** Fills a raster cell of an animation of the size of those of MakeAnimation() with one 8-bit encoded color. */
inline void FillUniform(TNotNull<UOdysseyAnimationCellImageRaster*> Target, FColor Color)
{
    FOdysseyRasterContent& RasterContent = Target->GetRasterContent();
    Odyssey::RasterContentBlocks::EditBlock(RasterContent, [Color](ULIS::FBlock& Block) -> void
    {
        // Both animation formats have four channels; write through ULIS for the float variant too.
        const ULIS::FColor BlockColor(ULIS::Format_RGBA8, {Color.R, Color.G, Color.B, Color.A});
        for (int32 PixelY = 0; PixelY < Height; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < Width; ++PixelX)
            {
                Block.SetPixel(PixelX, PixelY, BlockColor);
            }
        }
    });
}

/**
 * Returns the linear colors an 8-bit animation renders for a cell filled by Fill(): the encoded colors, decoded.
 * Only for EOdysseyAnimationFormat::BGRA8 animations.
 */
inline TArray<FLinearColor> ExpectedFillPixels(uint8 Seed)
{
    TArray<FLinearColor> Pixels;
    Pixels.Reserve(Width * Height);
    for (int32 Index = 0; Index < Width * Height; ++Index)
    {
        const FColor Color = FillColor(Seed, Index % Width, Index / Width);
        const FLinearColor Pixel = FLinearColor::FromSRGBColor(Color);
        Pixels.Add(Pixel);
    }
    return Pixels;
}

/**
 * Creates an animation of one raster layer, current, holding two cells: the first exposed on two frames and filled with FirstSeed,
 * the second exposed on three frames and filled with SecondSeed.
 */
inline UOdysseyAnimation* MakeAnimation(UObject* Outer, EOdysseyAnimationFormat Format)
{
    UOdysseyAnimation* Animation = NewObject<UOdysseyAnimation>(Outer, NAME_None, RF_Public | RF_Transactional);
    Animation->Init(Width, Height, Format, 24.0f);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation);
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(RasterLayerClass);
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    LayerStack->SetCurrentLayer(Layer);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const FirstCell = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* First = CastChecked<UOdysseyAnimationCellImageRaster>(FirstCell);
    UOdysseyAnimationCell* const SecondCell = Layer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* Second = CastChecked<UOdysseyAnimationCellImageRaster>(SecondCell);
    First->SetExposure(2);
    Second->SetExposure(3);
    Fill(First, FirstSeed);
    Fill(Second, SecondSeed);
    return Animation;
}

/** Creates an 8-bit animation of MakeAnimation() in the transient package, kept alive by the returned pointer. */
inline TStrongObjectPtr<UOdysseyAnimation> MakeTransientAnimation()
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    return TStrongObjectPtr<UOdysseyAnimation>(NewAnimation);
}

/** Returns the composition of the final render of the first frame of an animation, which shows the first cell of MakeAnimation(). */
inline TArray<FOdysseyRenderingCompositionEntry> FinalComposition(TNotNull<const UOdysseyAnimation*> Animation)
{
    return Animation->GetRenderingComposition(EOdysseyRenderingType::Render, 0);
}

/** Adds a second raster layer to an animation of MakeAnimation(), without making it current. */
inline UOdysseyLayer* AddSecondLayer(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    return LayerStack->AddLayer(RasterLayerClass);
}

/** Creates a 16x16 8-bit animation in the transient package, without source, user data nor legacy content, kept alive by the returned pointer. */
inline TStrongObjectPtr<UOdysseyAnimation> MakeAnimationWithoutSource()
{
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(TransientPackage);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    Animation->Init(16, 16, EOdysseyAnimationFormat::BGRA8, 24.0f);
    return Animation;
}

/** Makes both bounds of an animation manual: each then starts from the frame its automatic mode gave. */
inline void SetManualBoundModes(const TNotNull<UOdysseyAnimation*> Animation)
{
    Animation->SetLeftBoundMode(EOdysseyAnimationBoundMode::Manual);
    Animation->SetRightBoundMode(EOdysseyAnimationBoundMode::Manual);
}

/** Creates a linear float render target of the size of the animations of MakeAnimation(). */
inline TStrongObjectPtr<UTextureRenderTarget2D> MakeRenderTarget()
{
    UTextureRenderTarget2D* const NewTarget = NewObject<UTextureRenderTarget2D>();
    TStrongObjectPtr<UTextureRenderTarget2D> Target(NewTarget);
    Target->InitCustomFormat(Width, Height, PF_A32B32G32R32F, true);
    Target->UpdateResourceImmediate(true);
    return Target;
}

/** Waits for the rendering commands and returns the linear pixels of a render target; empty, with the reason logged, when they cannot be read. */
inline TArray<FLinearColor> ReadPixels(TNotNull<UTextureRenderTarget2D*> Target)
{
    FlushRenderingCommands();
    TArray<FLinearColor> Pixels;
    FTextureRenderTargetResource* const Resource = Target->GameThread_GetRenderTargetResource();
    if (!Resource)
    {
        UE_LOGF(LogTemp, Error, "Cannot read %ls: it has no resource.", *Target->GetName());
        return {};
    }

    FReadSurfaceDataFlags ReadFlags(RCM_MinMax);
    ReadFlags.SetLinearToGamma(false);
    if (!Resource->ReadLinearColorPixels(Pixels, ReadFlags))
    {
        UE_LOGF(LogTemp, Error, "Cannot read the pixels of %ls.", *Target->GetName());
        return {};
    }
    return Pixels;
}

/** Creates a player of an animation; it has no render target yet. */
inline TStrongObjectPtr<UOdysseyAnimationPlayer> MakePlayer(const TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationPlayer* const NewPlayer = NewObject<UOdysseyAnimationPlayer>();
    TStrongObjectPtr<UOdysseyAnimationPlayer> Player(NewPlayer);
    Player->SetAnimation(Animation);
    return Player;
}

/** Updates a player as the engine does at each frame, without advancing its time. */
inline void UpdatePlayer(const TNotNull<UOdysseyAnimationPlayer*> Player)
{
    FTickableObjectBase* const Tickable = Player;
    Tickable->Tick(0.0f);
}

/** Returns the pixels the render target of a player shows; empty, with the reason logged, when it has none. */
inline TArray<FLinearColor> ReadShownPixels(const TNotNull<UOdysseyAnimationPlayer*> Player)
{
    UTextureRenderTarget2D* const Target = Player->GetRenderTarget();
    if (Target == nullptr)
    {
        UE_LOGF(LogTemp, Error, "The player of %ls has no render target.", *GetNameSafe(Player->GetAnimation()));
        return {};
    }
    return ReadPixels(Target);
}

/** Updates a player as UpdatePlayer() does, then returns the pixels its render target shows as ReadShownPixels() does. */
inline TArray<FLinearColor> ReadUpdatedPixels(const TNotNull<UOdysseyAnimationPlayer*> Player)
{
    UpdatePlayer(Player);
    return ReadShownPixels(Player);
}

/** Renders an animation with a copy of a render context, or a default one when null, given the rendering type, and returns its linear pixels. */
inline TArray<FLinearColor> RenderWithContext(TNotNull<UOdysseyAnimation*> Animation, EOdysseyRenderingType Type, const FOdysseyRenderContext* RenderContext)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeRenderTarget();
    FOdysseyRenderContext TypedContext;
    if (RenderContext)
    {
        TypedContext = *RenderContext;
    }
    TypedContext.Type = Type;
    Animation->Render_GameThread(Target.Get(), TypedContext);
    return ReadPixels(Target.Get());
}

/** Renders a frame of an animation as a view does, showing the active edit sessions, with rendering options, and returns its linear pixels. */
inline TArray<FLinearColor> Render(TNotNull<UOdysseyAnimation*> Animation, int32 Frame, EOdysseyRenderingType Type, EOdysseyRenderingFlags RenderingFlags)
{
    FOdysseyRenderContext RenderContext;
    RenderContext.Flags = RenderingFlags;
    FOdysseyRasterEditSession::AddOverrides(RenderContext);
    RenderContext.FindOrAddExtension<FOdysseyAnimationRenderContext>().Frame = FFrameNumber(Frame);
    return RenderWithContext(Animation, Type, &RenderContext);
}

/** Render() without rendering option. */
inline TArray<FLinearColor> Render(TNotNull<UOdysseyAnimation*> Animation, int32 Frame, EOdysseyRenderingType Type)
{
    return Render(Animation, Frame, Type, EOdysseyRenderingFlags::None);
}

/** Checks that two renders of the size of the animations of MakeAnimation() match, pixel by pixel. */
inline bool ComparePixels(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Expected, TConstArrayView<FLinearColor> Actual, float Tolerance)
{
    const FString Label(What);
    if (!Test.TestEqual(Label + TEXT(": rendered pixel count"), Actual.Num(), Width * Height)
        || !Test.TestEqual(Label + TEXT(": reference pixel count"), Expected.Num(), Actual.Num()))
    {
        return false;
    }

    float MaxDifference = 0.0f;
    for (int32 Index = 0; Index < Actual.Num(); ++Index)
    {
        const FLinearColor Difference = Actual[Index] - Expected[Index];
        const float RedDifference = FMath::Abs(Difference.R);
        const float GreenDifference = FMath::Abs(Difference.G);
        const float BlueDifference = FMath::Abs(Difference.B);
        const float AlphaDifference = FMath::Abs(Difference.A);
        const float RedGreenDifference = FMath::Max(RedDifference, GreenDifference);
        const float BlueAlphaDifference = FMath::Max(BlueDifference, AlphaDifference);
        const float PixelDifference = FMath::Max(RedGreenDifference, BlueAlphaDifference);
        MaxDifference = FMath::Max(MaxDifference, PixelDifference);
        if (!Actual[Index].Equals(Expected[Index], Tolerance))
        {
            Test.AddError(FString::Printf(TEXT("%s: pixel %d differs: %s vs %s"), *Label, Index,
                *Expected[Index].ToString(), *Actual[Index].ToString()));
            return false;
        }
    }
    Test.AddInfo(FString::Printf(TEXT("%s: maximum component difference %.7f"), *Label, MaxDifference));
    return true;
}

/** Checks that every pixel of a render of the size of the animations of MakeAnimation() has the given color. */
inline bool CheckUniform(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Pixels, FLinearColor Expected, float Tolerance)
{
    const FString Label(What);
    if (!Test.TestEqual(Label + TEXT(": pixel count"), Pixels.Num(), Width * Height))
    {
        return false;
    }

    for (int32 Index = 0; Index < Pixels.Num(); ++Index)
    {
        if (!Pixels[Index].Equals(Expected, Tolerance))
        {
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, Index % Width, Index / Width,
                *Expected.ToString(), *Pixels[Index].ToString()));
            return false;
        }
    }
    return true;
}

/** Returns the raster cells of the root layers of an animation. */
inline TArray<UOdysseyAnimationCellImageRaster*> RasterCells(TNotNull<UOdysseyAnimation*> Animation)
{
    TArray<UOdysseyAnimationCellImageRaster*> Cells;
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    const TConstArrayView<UOdysseyLayer*> Layers = LayerStack->GetRootLayers();
    for (UOdysseyLayer* Layer : Layers)
    {
        UOdysseyAnimationLayer* AnimationLayer = CastChecked<UOdysseyAnimationLayer>(Layer);
        const TConstArrayView<UOdysseyAnimationCell*> LayerCells = AnimationLayer->GetCells();
        for (UOdysseyAnimationCell* AnimationCell : LayerCells)
        {
            if (UOdysseyAnimationCellImageRaster* RasterCell = Cast<UOdysseyAnimationCellImageRaster>(AnimationCell))
            {
                Cells.Add(RasterCell);
            }
        }
    }
    return Cells;
}

/** The color the scenes of the vector tests fill the canvas with; asymmetric, so that swapped channels are detected. */
inline const FColor VectorFill(200, 40, 120, 255);

/** The color a scene is drawn with when its layer shows no colors: the default monochrome color of FOdysseyVectorGroupPaint. */
inline const FColor Monochrome(160, 160, 160, 255);

/** Creates an animation with one layer of the given class, current, holding one cell of the given class exposed on two frames. */
inline UOdysseyAnimation* MakeAnimation(UObject* Outer, EOdysseyAnimationFormat Format, UClass* LayerClass, UClass* CellClass)
{
    UOdysseyAnimation* Animation = NewObject<UOdysseyAnimation>(Outer, NAME_None, RF_Public | RF_Transactional);
    Animation->Init(Width, Height, Format, 24.0f);
    UOdysseyAnimationLayerStack* LayerStack = OdysseyAnimationEditor::GetOrCreateLayerStack(Animation);
    UOdysseyLayer* const AddedLayer = LayerStack->AddLayer(LayerClass);
    UOdysseyAnimationLayer* Layer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    LayerStack->SetCurrentLayer(Layer);
    UOdysseyAnimationCell* const AddedCell = Layer->AddCell(CellClass);
    AddedCell->SetExposure(2);
    return Animation;
}

/** Returns the first cell of the first layer of an animation of MakeVectorAnimation(), or of a vector layer of MakeAnimation(). */
inline UOdysseyAnimationCellImageVector* FirstVectorCell(TNotNull<const UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayerStack* const LayerStack = OdysseyAnimationEditor::GetLayerStack(Animation);
    const TConstArrayView<UOdysseyLayer*> RootLayers = LayerStack->GetRootLayers();
    UOdysseyAnimationLayer* const Layer = CastChecked<UOdysseyAnimationLayer>(RootLayers[0]);
    const TConstArrayView<UOdysseyAnimationCell*> Cells = Layer->GetCells();
    return CastChecked<UOdysseyAnimationCellImageVector>(Cells[0]);
}

/** Sets the color of the background of the scene of a vector cell, which fills the canvas, and redraws the cell. */
inline void SetSceneColor(TNotNull<UOdysseyAnimationCellImageVector*> Target, const FColor& Color)
{
    FOdysseyVectorCell* const VectorCell = Target->GetVectorCell();
    FOdysseyVectorGroupPaint* const Scene = VectorCell->GetScene();
    FOdysseyVectorBucket& Background = Scene->GetBackgroundBucket();
    Background.SetSolidColor(Color.R, Color.G, Color.B, Color.A);
    VectorCell->InvalidateRect();
    FOdysseyVectorLayer* const VectorLayer = VectorCell->GetLayer();
    VectorLayer->RequestRedraw(VectorCell, 0);
}

/**
 * Returns the linear color an animation renders for an 8-bit color of the render of a vector scene:
 * decoded in 8-bit animations, as it is in float ones.
 */
inline FLinearColor VectorLinear(const FColor& Color, EOdysseyAnimationFormat Format)
{
    if (Format == EOdysseyAnimationFormat::BGRA8)
    {
        return FLinearColor::FromSRGBColor(Color);
    }
    return Color.ReinterpretAsLinear();
}

/** The precision of the tiles a vector scene is rendered into: half floats for decoded colors, bytes otherwise. */
inline float VectorTolerance(EOdysseyAnimationFormat Format)
{
    if (Format == EOdysseyAnimationFormat::BGRA8)
    {
        return 0.002f;
    }
    return 0.5f / 255.0f + 0.0001f;
}

/** Creates an animation of a vector layer, holding one cell exposed on two frames, whose scene fills the canvas with SceneColor. */
inline UOdysseyAnimation* MakeVectorAnimation(UObject* Outer, EOdysseyAnimationFormat Format, FColor SceneColor)
{
    UClass* const LayerClass = UOdysseyAnimationLayerImageVector::StaticClass();
    UClass* const CellClass = UOdysseyAnimationCellImageVector::StaticClass();
    UOdysseyAnimation* Animation = MakeAnimation(Outer, Format, LayerClass, CellClass);
    UOdysseyAnimationCellImageVector* const VectorCell = FirstVectorCell(Animation);
    SetSceneColor(VectorCell, SceneColor);
    return Animation;
}

/** The area BeginErasingEdit() erases: inside the first tile of the cell, away from the edges of the image. */
inline const FIntRect ErasedRect(2, 3, 6, 8);

/**
 * Begins a block edit of a cell of an 8-bit animation, erases ErasedRect in its working block and uploads it into the edit session,
 * without committing it. Returns null, with a test error, when the edit cannot begin.
 */
// Remove with FOdysseyRasterBlockEdit.
inline TSharedPtr<FOdysseyRasterBlockEdit> BeginErasingEdit(FAutomationTestBase& Test, TNotNull<UOdysseyAnimationCellImageRaster*> RasterCell)
{
    FOdysseyRasterContent& RasterContent = RasterCell->GetRasterContent();
    TSharedPtr<FOdysseyRasterBlockEdit> Edit = Odyssey::RasterContentBlocks::BeginBlockEdit(RasterContent);
    if (!Test.TestTrue(TEXT("Begin an edit"), Edit.IsValid()))
    {
        return nullptr;
    }

    // The working block of an 8-bit animation holds four bytes per pixel, in rows of Width pixels.
    constexpr int32 BytesPerPixel = 4;
    const TSharedRef<ULIS::FBlock>& Block = Edit->GetBlock();
    uint8* const Bits = Block->Bits();
    const int32 NumErasedBytesPerRow = ErasedRect.Width() * BytesPerPixel;
    for (int32 PixelY = ErasedRect.Min.Y; PixelY < ErasedRect.Max.Y; ++PixelY)
    {
        uint8* const ErasedRow = Bits + (PixelY * Width + ErasedRect.Min.X) * BytesPerPixel;
        FMemory::Memzero(ErasedRow, NumErasedBytesPerRow);
    }
    Edit->Update({ ErasedRect });
    return Edit;
}

/**
 * Returns the linear colors frame 0 of the 8-bit animation of MakeAnimation() renders once BeginErasingEdit() erased its first cell:
 * the fill of the first cell, with the erased pixels transparent.
 */
inline TArray<FLinearColor> ExpectedErasedPixels()
{
    TArray<FLinearColor> Pixels = ExpectedFillPixels(FirstSeed);
    for (int32 PixelY = ErasedRect.Min.Y; PixelY < ErasedRect.Max.Y; ++PixelY)
    {
        for (int32 PixelX = ErasedRect.Min.X; PixelX < ErasedRect.Max.X; ++PixelX)
        {
            Pixels[PixelY * Width + PixelX] = FLinearColor::Transparent;
        }
    }
    return Pixels;
}

/** The number of frames of the animation of MakeMergeFixture(): its bottom cells are exposed for 2 then 3 frames. */
inline constexpr int32 MergeFrameCount = 5;

/** The compositing modes the merge of layers is tested with. */
inline const EOdysseyCompositingMode MergeCompositingModes[] = { EOdysseyCompositingMode::Encoded, EOdysseyCompositingMode::Linear };

/** An animation of two raster layers to merge. */
struct FMergeFixture
{
    /** The animation, kept alive for the lifetime of the fixture. */
    TStrongObjectPtr<UOdysseyAnimation> Animation;

    /** The layer stack of the animation. */
    UOdysseyAnimationLayerStack* Stack = nullptr;

    /** The layer of MakeAnimation(), whose cells are exposed for 2 and 3 frames. */
    UOdysseyLayer* Bottom = nullptr;

    /** The half transparent layer above it, whose cell is exposed for 4 frames. */
    UOdysseyLayer* Top = nullptr;
};

/** Returns the label of the assertions of a merge in an animation format and a compositing mode. */
inline FString MergeCaseName(EOdysseyAnimationFormat Format, EOdysseyCompositingMode Mode)
{
    const TCHAR* ModeName = TEXT("encoded");
    if (Mode == EOdysseyCompositingMode::Linear)
    {
        ModeName = TEXT("linear");
    }
    const TCHAR* const Name = FormatName(Format);
    return FString::Printf(TEXT("%s, %s compositing"), Name, ModeName);
}

/**
 * Creates the animation of MakeAnimation() in a format and a compositing mode, with a half transparent layer of one cell
 * exposed for 4 frames over its cells exposed for 2 and 3 frames.
 */
inline FMergeFixture MakeMergeFixture(EOdysseyAnimationFormat Format, EOdysseyCompositingMode Mode)
{
    FMergeFixture Fixture;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, Format);
    Fixture.Animation.Reset(NewAnimation);
    NewAnimation->SetLinearCompositing(Mode == EOdysseyCompositingMode::Linear);
    Fixture.Stack = OdysseyAnimationEditor::GetLayerStack(NewAnimation);
    const TArray<UOdysseyLayer*>& RootLayers = Fixture.Stack->GetRootLayers();
    Fixture.Bottom = RootLayers[0];

    UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
    UOdysseyLayer* const AddedLayer = Fixture.Stack->AddLayer(RasterLayerClass);
    UOdysseyAnimationLayer* const TopLayer = CastChecked<UOdysseyAnimationLayer>(AddedLayer);
    UClass* const RasterCellClass = UOdysseyAnimationCellImageRaster::StaticClass();
    UOdysseyAnimationCell* const AddedCell = TopLayer->AddCell(RasterCellClass);
    UOdysseyAnimationCellImageRaster* const TopCell = CastChecked<UOdysseyAnimationCellImageRaster>(AddedCell);
    TopCell->SetExposure(4);
    Fill(TopCell, 120);
    TopLayer->SetOpacity(0.5f);
    Fixture.Top = TopLayer;
    return Fixture;
}

/** Returns the final render of each of the MergeFrameCount frames of an animation. */
inline TArray<TArray<FLinearColor>> RenderMergeFrames(TNotNull<UOdysseyAnimation*> Animation)
{
    TArray<TArray<FLinearColor>> Frames;
    Frames.Reserve(MergeFrameCount);
    for (int32 Frame = 0; Frame < MergeFrameCount; ++Frame)
    {
        TArray<FLinearColor> Pixels = Render(Animation, Frame, EOdysseyRenderingType::Render);
        Frames.Add(MoveTemp(Pixels));
    }
    return Frames;
}

/**
 * Replaces the editor transaction buffer with a private one for its lifetime,
 * so that a test neither records into the user's undo history nor depends on it.
 */
class FScopedTestTransactionBuffer
{
public:
    /** Installs a new private buffer as the editor transaction buffer. */
    FScopedTestTransactionBuffer()
        : TestBuffer(MakeBuffer())
        , OriginalBuffer(GEditor->Trans.Get())
        , Guard(GEditor->Trans, TestBuffer.Get())
    {
    }

    /** Returns the private buffer, e.g. to inspect its transactions. */
    UTransBuffer* Get() const
    {
        return TestBuffer.Get();
    }

private:
    /** Creates an initialized transaction buffer in the transient package. */
    static UTransBuffer* MakeBuffer()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UTransBuffer* Buffer = NewObject<UTransBuffer>(TransientPackage);
        Buffer->Initialize(1024 * 1024);
        return Buffer;
    }

    /** The buffer the editor records into during the test. */
    TStrongObjectPtr<UTransBuffer> TestBuffer;
    /** Keeps the user's buffer alive while it is not referenced by the editor. */
    TStrongObjectPtr<UTransactor> OriginalBuffer;
    /** Swaps GEditor->Trans for TestBuffer and restores the user's buffer on destruction. */
    TGuardValue<TObjectPtr<UTransactor>> Guard;
};

/** Preserves the caller's selection and cursor while tests exercise the shared selection object. */
class FScopedAnimationSelection
{
public:
    /** Selects the objects and restores the cursor of before the test. */
    ~FScopedAnimationSelection()
    {
        USelection* Selection = OdysseyLayerStackSelection::Get();
        Selection->BeginBatchSelectOperation();
        Selection->DeselectAll();
        for (const TStrongObjectPtr<UObject>& Object : PreviousObjects)
            Selection->Select(Object.Get());
        Selection->EndBatchSelectOperation();
        OdysseyAnimationCellsSelection::SetCellSelectionCursor(PreviousCursor.Get());
    }

    /** Remembers the selected objects and the cursor, then empties the selection. */
    FScopedAnimationSelection()
        : PreviousCursor(OdysseyAnimationCellsSelection::GetCellSelectionCursor())
    {
        TArray<UObject*> Objects;
        OdysseyLayerStackSelection::Get()->GetSelectedObjects(Objects);
        for (UObject* Object : Objects)
            PreviousObjects.Emplace(Object);
        Select({});
    }

    /** Replaces the selection and sends the normal batched selection notification. */
    static void Select(const TArray<UObject*>& Objects)
    {
        USelection* Selection = OdysseyLayerStackSelection::Get();
        Selection->BeginBatchSelectOperation();
        Selection->DeselectAll();
        for (UObject* Object : Objects)
            Selection->Select(Object);
        Selection->EndBatchSelectOperation();
    }

private:
    /** The cursor of the cell selection before the test. */
    TStrongObjectPtr<UOdysseyAnimationCell> PreviousCursor;
    /** The objects selected before the test. */
    TArray<TStrongObjectPtr<UObject>> PreviousObjects;
};

/**
 * Adds a stagger cell of four frames after the cells of MakeAnimation(), on frames 5 to 8. It loops on every previous frame:
 * it shows the first cell on its frames 5 and 6, and the second cell on its frames 7 and 8.
 */
inline UOdysseyAnimationCellImageStagger* AddStagger(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation);
    UClass* const StaggerClass = UOdysseyAnimationCellImageStagger::StaticClass();
    UOdysseyAnimationCell* const AddedCell = Layer->AddCell(StaggerClass);
    UOdysseyAnimationCellImageStagger* Stagger = CastChecked<UOdysseyAnimationCellImageStagger>(AddedCell);
    Stagger->SetExposure(4);
    return Stagger;
}

/**
 * An animation of two raster layers, the first one current, each holding one stagger cell.
 * Changing the current layer clears the selection: a test selects its cells once this fixture is created.
 */
struct FCellInEachOfTwoLayers
{
    /** Creates the animation, its two layers and the cell of each, then makes the first layer current. */
    FCellInEachOfTwoLayers()
    {
        UPackage* const TransientPackage = GetTransientPackage();
        UOdysseyAnimation* const NewAnimation = NewObject<UOdysseyAnimation>(TransientPackage);
        Animation.Reset(NewAnimation);
        NewAnimation->Init(16, 16, EOdysseyAnimationFormat::BGRA8, 24.f);
        Stack = OdysseyAnimationEditor::GetOrCreateLayerStack(NewAnimation);
        UClass* const RasterLayerClass = UOdysseyAnimationLayerImageRaster::StaticClass();
        UOdysseyLayer* const FirstAddedLayer = Stack->AddLayer(RasterLayerClass);
        UOdysseyLayer* const SecondAddedLayer = Stack->AddLayer(RasterLayerClass);
        FirstLayer = CastChecked<UOdysseyAnimationLayer>(FirstAddedLayer);
        SecondLayer = CastChecked<UOdysseyAnimationLayer>(SecondAddedLayer);
        UClass* const StaggerCellClass = UOdysseyAnimationCellImageStagger::StaticClass();
        First = FirstLayer->AddCell(StaggerCellClass);
        Second = SecondLayer->AddCell(StaggerCellClass);
        Stack->SetCurrentLayer(FirstLayer);
    }

    /** The animation, kept alive for the lifetime of this object. */
    TStrongObjectPtr<UOdysseyAnimation> Animation;

    /** The layer stack of the animation. */
    UOdysseyAnimationLayerStack* Stack = nullptr;

    /** The current layer, which holds First. */
    UOdysseyAnimationLayer* FirstLayer = nullptr;

    /** The layer that holds Second. */
    UOdysseyAnimationLayer* SecondLayer = nullptr;

    /** The cell of FirstLayer. */
    UOdysseyAnimationCell* First = nullptr;

    /** The cell of SecondLayer. */
    UOdysseyAnimationCell* Second = nullptr;
};

/**
 * The folder where the tests of the module save assets, mounted as the content root "/OdysseyAnimationEditorTests/" while this
 * object lives. Declare one sandbox per test, before the fixtures that use it: a second one would empty the folder of the first.
 */
class FTestAssetSandbox
{
public:
    /** Empties the sandbox folder, so that leftovers of a crashed run do no harm, and mounts it. */
    FTestAssetSandbox()
        : MountPoint(TEXT("/OdysseyAnimationEditorTests/"))
    {
        const FString TransientDir = FPaths::AutomationTransientDir();
        const FString FullDirectory = FPaths::ConvertRelativePathToFull(TransientDir / TEXT("OdysseyAnimationEditorTests"));
        Directory = FullDirectory + TEXT("/");
        EmptyDirectory();
        IFileManager& FileManager = IFileManager::Get();
        if (!FileManager.MakeDirectory(*Directory, true))
        {
            UE_LOGF(LogTemp, Warning, "Cannot create the sandbox folder %ls.", *Directory);
        }

        FPackageName::RegisterMountPoint(MountPoint, Directory);
    }

    /** Releases the files of the packages created or tracked, unmounts the sandbox folder and empties it. */
    ~FTestAssetSandbox()
    {
        for (const TWeakObjectPtr<UPackage>& Tracked : Packages)
        {
            if (UPackage* Package = Tracked.Get())
            {
                ResetLoaders(Package);
            }
        }

        FPackageName::UnRegisterMountPoint(MountPoint, Directory);
        EmptyDirectory();
    }

    UE_NONCOPYABLE(FTestAssetSandbox);

    /** Creates a package with a new unique name in the sandbox; Save() writes its file. Several packages can live in one sandbox. */
    [[nodiscard]] UPackage* CreatePackage()
    {
        const FGuid Guid = FGuid::NewGuid();
        const FString Id = Guid.ToString(EGuidFormats::Digits);
        const FString PackageName = MountPoint + Id;
        UPackage* Package = ::CreatePackage(*PackageName);
        Packages.Add(Package);
        return Package;
    }

    /**
     * Tracks a package loaded from a file of the sandbox by the test itself, so that its file is released before the folder
     * is emptied.
     */
    void Track(TNotNull<UPackage*> Package)
    {
        Packages.Add(Package);
    }

    /** Returns the full path of the sandbox folder, ending with a slash: tests writing plain files use a folder under it. */
    [[nodiscard]] const FString& GetDirectory() const
    {
        return Directory;
    }

    /**
     * Returns the file a package of the sandbox is saved to, from the name of the package: take it before the package is
     * renamed, as FReloadedAnimation does.
     */
    [[nodiscard]] FString GetFilename(TNotNull<const UPackage*> Package) const
    {
        const FString PackageName = Package->GetName();
        const FString& Extension = FPackageName::GetAssetPackageExtension();
        return FPackageName::LongPackageNameToFilename(PackageName, Extension);
    }

    /**
     * Saves a package holding an asset to a file with the given arguments, through UPackage::SavePackage: the editor
     * broadcasts no save event.
     * @param Filename The file to write, e.g. the value of GetFilename().
     * @return False when the save fails.
     */
    bool Save(TNotNull<UPackage*> Package, TNotNull<UObject*> Asset, const FString& Filename, const FSavePackageArgs& Args) const
    {
        return UPackage::SavePackage(Package, Asset, *Filename, Args);
    }

private:
    /** Deletes the sandbox folder and its files; logs a warning when a file cannot be deleted. */
    void EmptyDirectory() const
    {
        IFileManager& FileManager = IFileManager::Get();
        if (!FileManager.DeleteDirectory(*Directory, false, true))
        {
            UE_LOGF(LogTemp, Warning, "Cannot empty the sandbox folder %ls.", *Directory);
        }
    }

private:
    /** The content root the sandbox folder is mounted as, which starts the names of its packages. */
    FString MountPoint;
    /** The full path of the sandbox folder, ending with a slash. */
    FString Directory;
    /** The packages created or tracked in the sandbox, whose loaders are reset before the folder is emptied. */
    TArray<TWeakObjectPtr<UPackage>> Packages;
};

/** Returns the image the frames of a run of an animation show, or nullptr when the run has none. */
inline const FOdysseyAnimationImage* RunImage(TNotNull<const UOdysseyAnimation*> Animation, const int32 RunIndex)
{
    const FOdysseyAnimationRunTable& RunTable = Animation->GetRunTable();
    const TConstArrayView<FOdysseyAnimationRun> Runs = RunTable.GetRuns();
    const TConstArrayView<FOdysseyAnimationImage> Images = Animation->GetImages();
    const int32 ImageIndex = Runs[RunIndex].ImageIndex;
    if (!Images.IsValidIndex(ImageIndex))
    {
        return nullptr;
    }
    return &Images[ImageIndex];
}

/** Returns the linear colors of the BGRA8 sRGB encoded pixels of an image of an animation. */
inline TArray<FLinearColor> DecodedPixels(const FOdysseyAnimationImage& Image)
{
    const FSharedBuffer Pixels = Image.GetPixels();
    const FColor* ColorData = static_cast<const FColor*>(Pixels.GetData());
    const int32 NumColors = static_cast<int32>(Pixels.GetSize() / sizeof(FColor));
    const TConstArrayView<FColor> Colors(ColorData, NumColors);
    TArray<FLinearColor> LinearColors;
    LinearColors.Reserve(Colors.Num());
    for (const FColor Color : Colors)
    {
        const FLinearColor LinearColor = FLinearColor::FromSRGBColor(Color);
        LinearColors.Add(LinearColor);
    }
    return LinearColors;
}

/** Returns the Windows target platform, which every editor that runs these tests can cook for; null, with a test error, without it. */
inline const ITargetPlatform* FindWindowsPlatform(FAutomationTestBase& Test)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(TEXTVIEW("Windows"));
    Test.TestNotNull(TEXT("Windows target platform"), Platform);
    return Platform;
}

/** Returns a target platform an editor may not have, or null, with a warning that the test is skipped, when it does not. */
inline const ITargetPlatform* FindOptionalPlatform(FAutomationTestBase& Test, const FStringView PlatformName)
{
    ITargetPlatformManagerModule& PlatformManager = GetTargetPlatformManagerRef();
    const ITargetPlatform* const Platform = PlatformManager.FindTargetPlatform(PlatformName);
    if (Platform == nullptr)
    {
        TStringBuilder<128> Message;
        Message << TEXT("SKIPPED: the target platform ") << PlatformName << TEXT(" is not installed.");
        const FString MessageString = Message.ToString();
        Test.AddWarning(MessageString);
    }
    return Platform;
}

/** Returns the number of images a cook in progress built for a platform; INDEX_NONE when it built none. */
inline int32 CountCookedImages(const TNotNull<const UOdysseyAnimation*> Animation, const TNotNull<const ITargetPlatform*> Platform)
{
    const FOdysseyAnimationCookedImages* const CookedImages = Animation->FindCookedImages(Platform);
    if (CookedImages == nullptr)
    {
        return INDEX_NONE;
    }
    return CookedImages->Num();
}

/** Returns the number of textures in a package. */
inline int32 CountTextures(TNotNull<UPackage*> Package)
{
    int32 NumTextures = 0;
    ForEachObjectWithPackage(Package, [&NumTextures](UObject* Object) -> bool
    {
        if (Object->IsA<UTexture2D>())
        {
            NumTextures++;
        }
        return true;
    });
    return NumTextures;
}

/** Counts the rendering changes a node announces while this counter exists. */
class FRenderingChangeCounter
{
public:
    /** Starts counting the changes announced with the rendering id InId. */
    explicit FRenderingChangeCounter(FGuid InId)
        : Id(InId)
    {
        IOdysseyRenderingAbility::FOnChanged& Delegate = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
        Handle = Delegate.AddLambda([this](const FOdysseyRenderingChangedEvent& Event) -> void
        {
            if (Event.GetId() != Id)
            {
                return;
            }

            const EOdysseyRenderingChangeFlags ChangeFlags = Event.GetFlags();
            if (EnumHasAnyFlags(ChangeFlags, EOdysseyRenderingChangeFlags::EditorOnly))
            {
                ++NumEditorOnlyChanges;
            }

            if (Event.GetType() == EOdysseyRenderingChangeType::Composition)
            {
                ++NumCompositionChanges;
            }
            else
            {
                ++NumValueChanges;
            }
        });
    }

    /** Stops counting. */
    ~FRenderingChangeCounter()
    {
        IOdysseyRenderingAbility::FOnChanged& Delegate = IOdysseyRenderingAbility::OnRenderingChangedDelegate();
        Delegate.Remove(Handle);
    }

    FRenderingChangeCounter(const FRenderingChangeCounter&) = delete;
    FRenderingChangeCounter& operator=(const FRenderingChangeCounter&) = delete;

    /** Returns the number of changes of the image of the node announced so far. */
    int32 GetNumValueChanges() const
    {
        return NumValueChanges;
    }

    /** Returns the number of changes of the nodes the node is rendered from announced so far. */
    int32 GetNumCompositionChanges() const
    {
        return NumCompositionChanges;
    }

    /** Returns the number of changes of either kind announced so far as editor-only. */
    int32 GetNumEditorOnlyChanges() const
    {
        return NumEditorOnlyChanges;
    }

private:
    /** The rendering id of the node whose changes are counted. */
    const FGuid Id;

    /** The binding to IOdysseyRenderingAbility::OnRenderingChangedDelegate(). */
    FDelegateHandle Handle;

    /** The value changes counted so far. */
    int32 NumValueChanges = 0;

    /** The composition changes counted so far. */
    int32 NumCompositionChanges = 0;

    /** The changes of either kind counted so far that were announced as editor-only. */
    int32 NumEditorOnlyChanges = 0;
};

/** Returns the arguments the tests save their packages with. */
inline FSavePackageArgs MakeTestSaveArgs()
{
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public;
    Args.SaveFlags = SAVE_NoError;
    return Args;
}
/** Returns the arguments the tests save a package with as an autosave does. */
inline FSavePackageArgs MakeTestAutosaveArgs()
{
    FSavePackageArgs Args = MakeTestSaveArgs();
    Args.SaveFlags |= SAVE_FromAutosave;
    return Args;
}

/**
 * An animation in a package of its own, which the test saves to a file of the sandbox; the sandbox deletes the file.
 * Declare it after its sandbox, which must outlive it.
 */
class FSavedAnimation
{
public:
    /** Creates an animation of MakeAnimation() in a new package of the sandbox. */
    explicit FSavedAnimation(FTestAssetSandbox& InSandbox)
        : FSavedAnimation(InSandbox, [](UPackage* InPackage) -> UOdysseyAnimation*
        {
            return MakeAnimation(InPackage, EOdysseyAnimationFormat::BGRA8);
        })
    {
    }

    /** Creates, in a new package of the sandbox, the animation a function makes in the package it is given. */
    explicit FSavedAnimation(FTestAssetSandbox& InSandbox, TFunctionRef<UOdysseyAnimation*(UPackage*)> MakeAnimationIn)
        : Sandbox(&InSandbox)
        , Package(InSandbox.CreatePackage())
        , Filename(InSandbox.GetFilename(Package))
        , Animation(MakeAnimationIn(Package))
    {
    }

    /** Not copyable: one object stands for the package and its file. */
    FSavedAnimation(const FSavedAnimation&) = delete;

    /** Not assignable: one object stands for the package and its file. */
    FSavedAnimation& operator=(const FSavedAnimation&) = delete;

    /** Returns the animation. */
    UOdysseyAnimation* Get() const
    {
        return Animation.Get();
    }

    /** Returns the file the package is saved to. */
    const FString& GetFilename() const
    {
        return Filename;
    }

    /** Saves the package, which renders the changed images of the animation; false when the save fails. */
    bool Save() const
    {
        const FSavePackageArgs Args = MakeTestSaveArgs();
        return Save(Args);
    }

    /** Saves the package with the given arguments; false when the save fails. */
    bool Save(const FSavePackageArgs& Args) const
    {
        UOdysseyAnimation* const SavedAnimation = Animation.Get();
        return Sandbox->Save(Package, SavedAnimation, Filename, Args);
    }

private:
    /** The sandbox holding the package and its file. */
    FTestAssetSandbox* const Sandbox;

    /** The package of the animation, kept alive by the animation. */
    UPackage* const Package;

    /** Value of GetFilename(). */
    const FString Filename;

    /** The animation under test, kept alive for the lifetime of this object. */
    const TStrongObjectPtr<UOdysseyAnimation> Animation;
};

/** A saved animation loaded again from its file, beside the original. */
class FReloadedAnimation
{
public:
    /** Loads the saved package of an animation again, after moving the original package out of its name. */
    explicit FReloadedAnimation(const TNotNull<UOdysseyAnimation*> Original)
    {
        UPackage* const Package = Original->GetPackage();
        const FString PackageName = Package->GetName();
        const FString AssetName = Original->GetName();
        // A unique name: a reloaded animation can be reloaded in turn, beside the package moved for its own load.
        const FGuid MovedGuid = FGuid::NewGuid();
        const FString MovedId = MovedGuid.ToString(EGuidFormats::Digits);
        const FString MovedName = PackageName + TEXT("_Moved") + MovedId;
        Package->Rename(*MovedName, nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
        LoadedPackage = LoadPackage(nullptr, *PackageName, LOAD_None);
        if (LoadedPackage)
        {
            Loaded = FindObject<UOdysseyAnimation>(LoadedPackage, *AssetName);
        }
    }

    /** Releases the file of the loaded package, which the test deletes. */
    ~FReloadedAnimation()
    {
        if (LoadedPackage)
        {
            ResetLoaders(LoadedPackage);
        }
    }

    /** Not copyable: the destructor releases the file. */
    FReloadedAnimation(const FReloadedAnimation&) = delete;

    /** Not assignable: the destructor releases the file. */
    FReloadedAnimation& operator=(const FReloadedAnimation&) = delete;

    /** Returns the loaded animation, or nullptr when it could not be loaded. */
    UOdysseyAnimation* Get() const
    {
        return Loaded;
    }

    /** Saves the loaded package to a file; false when the save fails. Requires a loaded animation. */
    bool Save(const FString& Filename) const
    {
        const FSavePackageArgs Args = MakeTestSaveArgs();
        return UPackage::SavePackage(LoadedPackage, Loaded, *Filename, Args);
    }

private:
    /** The package loaded from the saved file; nullptr when the load failed. */
    UPackage* LoadedPackage = nullptr;

    /** Value of Get(). */
    UOdysseyAnimation* Loaded = nullptr;
};
}

#endif
