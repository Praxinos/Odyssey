// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019
#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "ScopedTransaction.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationExport.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyExportImage.h"
#include "OdysseyLayer.h"
#include "OdysseyAnimationCellImageStagger.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLayerStackRenderContext.h"
#include "OdysseyLighttable.h"
#include "OdysseyRenderContext.h"

#include "OdysseyAnimationEditorTestUtils.h"

namespace Odyssey::RenderContextAnimationTests
{
using namespace Odyssey::AnimationEditorTests;

/** The tolerance of a render of the cells of MakeAnimation() in an 8-bit animation, whose tiles hold half floats. */
constexpr float FillTolerance = 0.002f;

/** The tolerance of a render of cells replaced by a uniform color. */
constexpr float ReplacementTolerance = 0.001f;

/** Replaces the render of a node with a uniform color, in a render context. */
void ReplaceWithColor(FOdysseyRenderContext& Context, FGuid RenderingId, FLinearColor Color)
{
    Context.Overrides.FindOrAdd(RenderingId).RenderReplacement = [Color](FRDGBuilder& Graph, EShaderPlatform, FRDGTextureRef Destination,
        const FIntRect&, const FIntRect& Rect, const FMatrix&) -> void
    {
        AddClearRenderTargetPass(Graph, Destination, Color, Rect);
    };
}

/** Returns a render context of a frame, replacing the first cell of MakeAnimation() with red and the second with green. */
FOdysseyRenderContext MakeRedGreenContext(TNotNull<UOdysseyAnimation*> Animation, int32 Frame)
{
    FOdysseyRenderContext Context = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(Frame));
    UOdysseyAnimationCellImageRaster* First = Cell(Animation, 0);
    const FGuid FirstId = First->GetRenderingId();
    ReplaceWithColor(Context, FirstId, FLinearColor::Red);
    UOdysseyAnimationCellImageRaster* Second = Cell(Animation, 1);
    const FGuid SecondId = Second->GetRenderingId();
    ReplaceWithColor(Context, SecondId, FLinearColor::Green);
    return Context;
}

/** Sets the frame of the animation extension of a render context. */
void SetFrame(FOdysseyRenderContext& Context, int32 Frame)
{
    Context.FindOrAddExtension<FOdysseyAnimationRenderContext>().Frame = FFrameNumber(Frame);
}

/** Returns the layer of the cells of MakeAnimation(). */
UOdysseyAnimationLayer* FirstLayer(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationCellImageRaster* First = Cell(Animation, 0);
    UOdysseyAnimationLayer* const Layer = First->GetLayer();
    return CastChecked<UOdysseyAnimationLayer>(Layer);
}

/** Returns an editor render context of frame 2 of MakeAnimation(), which shows the second cell, its layer showing the first cell as a lighttable key. */
FOdysseyRenderContext MakeLighttableContext(TNotNull<UOdysseyAnimation*> Animation, EOdysseyLighttableDisplayPosition Position)
{
    FOdysseyRenderContext Context;
    Context.Type = EOdysseyRenderingType::Editor;
    SetFrame(Context, 2);
    TSharedPtr<FOdysseyLighttable> Lighttable = MakeShared<FOdysseyLighttable>();
    Lighttable->bIsActivated = true;
    Lighttable->DisplayPosition = Position;
    Lighttable->PreviousKeys[0].bIsActivated = true;
    Lighttable->PreviousKeys[0].Opacity = 100.f;
    FOdysseyLayerStackRenderContext& LayerStackContext = Context.FindOrAddExtension<FOdysseyLayerStackRenderContext>();
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation);
    const FGuid LayerId = Layer->GetRenderingId();
    LayerStackContext.Overrides.FindOrAdd(LayerId).Lighttable = Lighttable;
    return Context;
}

/** Counts, in a render context, the renders built for the first cell of MakeAnimation(): on frame 2, the lighttable alone shows it. */
void CountFirstCellRenders(FOdysseyRenderContext& Context, TNotNull<UOdysseyAnimation*> Animation, int32& OutCount)
{
    UOdysseyAnimationCellImageRaster* First = Cell(Animation, 0);
    const FGuid FirstId = First->GetRenderingId();
    Context.Overrides.FindOrAdd(FirstId).RenderDecorator = [&OutCount](IOdysseyTextureRenderingAbility::FRenderFunction Original)
        -> IOdysseyTextureRenderingAbility::FRenderFunction
    {
        ++OutCount;
        return Original;
    };
}

/** Replaces the content of the layer of MakeAnimation() with opaque green, in a render context. */
void ReplaceLayerContentWithGreen(FOdysseyRenderContext& Context, TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation);
    const FGuid LayerId = Layer->GetRenderingId();
    Context.Overrides.FindOrAdd(LayerId).ContentReplacement = [](FRDGBuilder& Graph, EShaderPlatform, FRDGTextureRef Destination,
        const FIntRect&, const FIntRect& Rect, const FMatrix&) -> void
    {
        AddClearRenderTargetPass(Graph, Destination, FLinearColor::Green, Rect);
    };
}

/** Returns whether a render holds a pixel whose color is not the given one, within the tolerance on each channel. */
bool HasPixelOtherThan(TConstArrayView<FLinearColor> Pixels, FLinearColor Color, float Tolerance)
{
    return Pixels.ContainsByPredicate([Color, Tolerance](const FLinearColor& Pixel) -> bool { return !Pixel.Equals(Color, Tolerance); });
}

/** Returns whether a render holds a pixel that is not fully transparent. */
bool HasVisiblePixel(TConstArrayView<FLinearColor> Pixels)
{
    return Pixels.ContainsByPredicate([](const FLinearColor& Pixel) -> bool { return Pixel.A > 0.0f; });
}

/**
 * Adds a stagger cell of four frames after the cells of MakeAnimation(), on frames 5 to 8. It loops on every previous frame:
 * it shows the first cell on its frames 5 and 6, and the second cell on its frames 7 and 8.
 */
UOdysseyAnimationCellImageStagger* AddStagger(TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation);
    UClass* const StaggerClass = UOdysseyAnimationCellImageStagger::StaticClass();
    UOdysseyAnimationCell* const AddedCell = Layer->AddCell(StaggerClass);
    UOdysseyAnimationCellImageStagger* Stagger = CastChecked<UOdysseyAnimationCellImageStagger>(AddedCell);
    Stagger->SetExposure(4);
    return Stagger;
}

/** Checks that an exported 8-bit image holds the pattern Fill() writes with a seed, within one 8-bit step. */
bool CheckExportedFill(FAutomationTestBase& Test, FStringView What, const FString& Path, uint8 Seed)
{
    const FString Label(What);
    FImage Image;
    const bool bLoaded = FImageUtils::LoadImage(*Path, Image);
    if (!Test.TestTrue(Label + TEXT(": decode the exported image"), bLoaded))
    {
        return false;
    }

    const bool bWidth = Test.TestEqual(Label + TEXT(": exported width"), static_cast<int32>(Image.SizeX), Width);
    const bool bHeight = Test.TestEqual(Label + TEXT(": exported height"), static_cast<int32>(Image.SizeY), Height);
    if (!bWidth || !bHeight)
    {
        return false;
    }

    // Read the decoded bytes directly: the exported pixel converters of ImageCore are not linked by this module.
    const bool bFormat = Test.TestTrue(Label + TEXT(": exported images decode to 8-bit BGRA"), Image.Format == ERawImageFormat::BGRA8);
    const bool bGamma = Test.TestTrue(Label + TEXT(": exported images decode as sRGB"), Image.GammaSpace == EGammaSpace::sRGB);
    if (!bFormat || !bGamma)
    {
        return false;
    }

    const TArrayView64<FColor> Pixels = Image.AsBGRA8();

    for (int32 PixelY = 0; PixelY < Height; ++PixelY)
    {
        for (int32 PixelX = 0; PixelX < Width; ++PixelX)
        {
            const FColor Expected = FillColor(Seed, PixelX, PixelY);
            const FColor Actual = Pixels[int64(PixelY) * Image.SizeX + PixelX];
            const bool bRedMatches = FMath::Abs(int32(Actual.R) - int32(Expected.R)) <= 1;
            const bool bGreenMatches = FMath::Abs(int32(Actual.G) - int32(Expected.G)) <= 1;
            const bool bBlueMatches = FMath::Abs(int32(Actual.B) - int32(Expected.B)) <= 1;
            const bool bAlphaMatches = FMath::Abs(int32(Actual.A) - int32(Expected.A)) <= 1;
            const bool bMatches = bRedMatches && bGreenMatches && bBlueMatches && bAlphaMatches;
            if (!bMatches)
            {
                Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, PixelX, PixelY, *Expected.ToString(), *Actual.ToString()));
                return false;
            }
        }
    }
    return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextLighttablePreviewTest, "Odyssey.Animation.RenderContext.LighttableKeysFollowOverrides",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The override of a cell, e.g. its edit preview, also applies when the cell is rendered as a lighttable key. */
bool FOdysseyRenderContextLighttablePreviewTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageRaster* First = Cell(Animation.Get(), 0);
    UOdysseyAnimationCellImageRaster* Second = Cell(Animation.Get(), 1);

    // On frame 2, the second cell is shown, and the first one only through the previous key of the lighttable.
    FOdysseyRenderContext Context;
    Context.Type = EOdysseyRenderingType::Editor;
    SetFrame(Context, 2);
    int32 DecoratorCalls = 0;
    const FGuid FirstId = First->GetRenderingId();
    Context.Overrides.FindOrAdd(FirstId).RenderDecorator = [&DecoratorCalls](IOdysseyTextureRenderingAbility::FRenderFunction Original)
        -> IOdysseyTextureRenderingAbility::FRenderFunction
    {
        ++DecoratorCalls;
        return Original;
    };
    TSharedPtr<FOdysseyLighttable> Lighttable = MakeShared<FOdysseyLighttable>();
    Lighttable->bIsActivated = true;
    Lighttable->PreviousKeys[0].bIsActivated = true;
    Lighttable->PreviousKeys[0].Opacity = 100.f;
    FOdysseyLayerStackRenderContext& LayerStackContext = Context.FindOrAddExtension<FOdysseyLayerStackRenderContext>();
    UOdysseyAnimationLayer* SecondLayer = Second->GetLayer();
    const FGuid SecondLayerId = SecondLayer->GetRenderingId();
    LayerStackContext.Overrides.FindOrAdd(SecondLayerId).Lighttable = Lighttable;

    IOdysseyTextureRenderingAbility::FRenderFunction Draw;
    const bool bBuilt = Animation->BuildRenderFunction(Context, Draw);
    if (!TestTrue(TEXT("Build the render with the lighttable override"), bBuilt))
    {
        return false;
    }

    TestEqual(TEXT("The override applies to the lighttable key showing its cell"), DecoratorCalls, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextUnderlayWithoutContentTest, "Odyssey.Animation.RenderContext.UnderlayRendersWithoutContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A node without content still renders its underlay: a lighttable shown under a layer whose content is empty. */
bool FOdysseyRenderContextUnderlayWithoutContentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    const FGuid LayerId = Layer->GetRenderingId();

    // The lighttable alone: the shown cell is replaced with nothing visible.
    FOdysseyRenderContext KeysContext = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::UnderLayer);
    UOdysseyAnimationCellImageRaster* Second = Cell(Animation.Get(), 1);
    const FGuid SecondId = Second->GetRenderingId();
    ReplaceWithColor(KeysContext, SecondId, FLinearColor::Transparent);
    const TArray<FLinearColor> Keys = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &KeysContext);
    if (!TestTrue(TEXT("The lighttable shows its key"), HasVisiblePixel(Keys)))
    {
        return false;
    }

    // The layer has no content at all: its content decorator returns no render.
    FOdysseyRenderContext EmptyContext = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::UnderLayer);
    EmptyContext.Overrides.FindOrAdd(LayerId).ContentDecorator = [](IOdysseyTextureRenderingAbility::FRenderFunction)
        -> IOdysseyTextureRenderingAbility::FRenderFunction
    {
        return IOdysseyTextureRenderingAbility::FRenderFunction();
    };
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &EmptyContext);
    ComparePixels(*this, TEXT("A layer without content renders its lighttable under it"), Keys, Rendered, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextOverlayWithoutContentTest, "Odyssey.Animation.RenderContext.OverlayRendersWithoutContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A node without content still renders its overlay: a lighttable shown above a layer whose content is empty. */
bool FOdysseyRenderContextOverlayWithoutContentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    const FGuid LayerId = Layer->GetRenderingId();

    // The lighttable alone: the shown cell is replaced with nothing visible.
    FOdysseyRenderContext KeysContext = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::AboveLayer);
    UOdysseyAnimationCellImageRaster* Second = Cell(Animation.Get(), 1);
    const FGuid SecondId = Second->GetRenderingId();
    ReplaceWithColor(KeysContext, SecondId, FLinearColor::Transparent);
    const TArray<FLinearColor> Keys = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &KeysContext);
    if (!TestTrue(TEXT("The lighttable shows its key"), HasVisiblePixel(Keys)))
    {
        return false;
    }

    // The layer has no content at all: its content decorator returns no render.
    FOdysseyRenderContext EmptyContext = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::AboveLayer);
    EmptyContext.Overrides.FindOrAdd(LayerId).ContentDecorator = [](IOdysseyTextureRenderingAbility::FRenderFunction)
        -> IOdysseyTextureRenderingAbility::FRenderFunction
    {
        return IOdysseyTextureRenderingAbility::FRenderFunction();
    };
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &EmptyContext);
    ComparePixels(*this, TEXT("A layer without content renders its lighttable above it"), Keys, Rendered, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextUnderlayUnderContentTest, "Odyssey.Animation.RenderContext.UnderlayIsDrawnUnderContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The underlay of a node is drawn under its content: an opaque content hides a lighttable shown under its layer. */
bool FOdysseyRenderContextUnderlayUnderContentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    FOdysseyRenderContext Context = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::UnderLayer);
    ReplaceLayerContentWithGreen(Context, Animation.Get());
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &Context);
    CheckUniform(*this, TEXT("The opaque content hides the lighttable under it"), Rendered, FLinearColor::Green, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextOverlayOverContentTest, "Odyssey.Animation.RenderContext.OverlayIsDrawnOverContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The overlay of a node is drawn over its content, replaced or not: a lighttable shown above its layer shows over an opaque replacement. */
bool FOdysseyRenderContextOverlayOverContentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    FOdysseyRenderContext Context = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::AboveLayer);
    ReplaceLayerContentWithGreen(Context, Animation.Get());
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &Context);
    const FLinearColor TopLeft = Rendered.IsEmpty() ? FLinearColor::Transparent : Rendered[0];
    TestEqual(TEXT("The replaced content is rendered opaque"), TopLeft.A, 1.0f, ReplacementTolerance);
    TestTrue(TEXT("The lighttable shows over the replaced content"), HasPixelOtherThan(Rendered, FLinearColor::Green, 0.05f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextContentReplacementKeepsLighttableTest, "Odyssey.Animation.RenderContext.ContentReplacementKeepsLighttable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Replacing the content of a node leaves its underlay as it is: the lighttable of a layer is still built. */
bool FOdysseyRenderContextContentReplacementKeepsLighttableTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    FOdysseyRenderContext Context = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::UnderLayer);
    int32 KeyRenders = 0;
    CountFirstCellRenders(Context, Animation.Get(), KeyRenders);
    ReplaceLayerContentWithGreen(Context, Animation.Get());

    IOdysseyTextureRenderingAbility::FRenderFunction Draw;
    const bool bBuilt = Animation->BuildRenderFunction(Context, Draw);
    if (!TestTrue(TEXT("Build the render with the content of the layer replaced"), bBuilt))
    {
        return false;
    }

    TestEqual(TEXT("The lighttable key is built beside the replaced content"), KeyRenders, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextRenderReplacementReplacesLighttableTest, "Odyssey.Animation.RenderContext.RenderReplacementReplacesLighttable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Replacing the whole render of a node replaces its underlay too: the lighttable of a layer is not built. */
bool FOdysseyRenderContextRenderReplacementReplacesLighttableTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    FOdysseyRenderContext Context = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::UnderLayer);
    int32 KeyRenders = 0;
    CountFirstCellRenders(Context, Animation.Get(), KeyRenders);
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    const FGuid LayerId = Layer->GetRenderingId();
    ReplaceWithColor(Context, LayerId, FLinearColor::Green);

    IOdysseyTextureRenderingAbility::FRenderFunction Draw;
    const bool bBuilt = Animation->BuildRenderFunction(Context, Draw);
    if (!TestTrue(TEXT("Build the render with the layer replaced"), bBuilt))
    {
        return false;
    }

    TestEqual(TEXT("The replacement takes the place of the lighttable too"), KeyRenders, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextLighttableAssetTest, "Odyssey.Animation.RenderContext.LighttableOverrideLeavesAsset",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A lighttable override of a render context does not change the lighttable of the layer. */
bool FOdysseyRenderContextLighttableAssetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    FOdysseyRenderContext Context;
    Context.Type = EOdysseyRenderingType::Editor;
    SetFrame(Context, 2);
    TSharedPtr<FOdysseyLighttable> Lighttable = MakeShared<FOdysseyLighttable>();
    Lighttable->bIsActivated = true;
    Lighttable->PreviousKeys[0].bIsActivated = true;
    Lighttable->PreviousKeys[0].Opacity = 100.f;
    FOdysseyLayerStackRenderContext& LayerStackContext = Context.FindOrAddExtension<FOdysseyLayerStackRenderContext>();
    const FGuid LayerId = Layer->GetRenderingId();
    LayerStackContext.Overrides.FindOrAdd(LayerId).Lighttable = Lighttable;

    IOdysseyTextureRenderingAbility::FRenderFunction Draw;
    const bool bBuilt = Animation->BuildRenderFunction(Context, Draw);
    if (!TestTrue(TEXT("Build the render with the lighttable override"), bBuilt))
    {
        return false;
    }

    TestFalse(TEXT("The lighttable of the layer remains disabled"), Layer->GetLighttable().bIsActivated);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextOverrideLifetimeTest, "Odyssey.Animation.RenderContext.OverrideOutlivesContext",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A render submitted with a cell replacement shows it once executed, even when its render context changed or died in between. */
bool FOdysseyRenderContextOverrideLifetimeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeRenderTarget();
    {
        FOdysseyRenderContext Context = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(2));
        UOdysseyAnimationCellImageRaster* Second = Cell(Animation.Get(), 1);
        const FGuid SecondId = Second->GetRenderingId();
        ReplaceWithColor(Context, SecondId, FLinearColor::Green);
        Animation->Render_GameThread(Target.Get(), Context);
        // Submitted commands must own the resolved replacement.
        Context.Overrides.Empty();
    }

    // The context is destroyed before the rendering commands execute.
    const TArray<FLinearColor> Pixels = ReadPixels(Target.Get());
    CheckUniform(*this, TEXT("The replacement survives its context"), Pixels, FLinearColor::Green, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextOverrideDataTest, "Odyssey.Animation.RenderContext.OverrideLeavesCellData",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Rendering a cell replaced by a render context does not change the pixels of the cell. */
bool FOdysseyRenderContextOverrideDataTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    FOdysseyRenderContext Context = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(2));
    UOdysseyAnimationCellImageRaster* Second = Cell(Animation.Get(), 1);
    const FGuid SecondId = Second->GetRenderingId();
    ReplaceWithColor(Context, SecondId, FLinearColor::Green);
    const TArray<FLinearColor> Replaced = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("The replaced cell is rendered as the replacement"), Replaced, FLinearColor::Green, ReplacementTolerance);
    const TArray<FLinearColor> Expected = ExpectedFillPixels(SecondSeed);
    const TArray<FLinearColor> Rendered = Render(Animation.Get(), 2, EOdysseyRenderingType::Render);
    ComparePixels(*this, TEXT("Without the replacement, the cell renders its own pixels"), Expected, Rendered, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextFrameTest, "Odyssey.Animation.RenderContext.FrameSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The frame of the animation extension of a render context selects the frame an animation renders. */
bool FOdysseyRenderContextFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    FOdysseyRenderContext Context;
    SetFrame(Context, 2);
    const TArray<FLinearColor> Expected = ExpectedFillPixels(SecondSeed);
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    ComparePixels(*this, TEXT("Frame 2 shows the second cell"), Expected, Rendered, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationStaggerColorsTest, "Odyssey.Animation.Stagger.RendersReferencedCellColors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/**
 * A stagger cell renders the pixels of the cell it references, whether the animation blends linear or encoded colors:
 * the colors of the referenced cell are converted once, not again by the stagger cell.
 */
bool FOdysseyAnimationStaggerColorsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const bool bLinearCompositing : { false, true })
    {
        FString Mode = TEXT("encoded compositing");
        if (bLinearCompositing)
        {
            Mode = TEXT("linear compositing");
        }
        UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
        TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
        Animation->SetLinearCompositing(bLinearCompositing);
        AddStagger(Animation.Get());
        FOdysseyRenderContext Context;
        SetFrame(Context, 5);
        const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
        const TArray<FLinearColor> Expected = ExpectedFillPixels(FirstSeed);
        ComparePixels(*this, Mode + TEXT(": frame 5 shows the pixels of the first cell"), Expected, Rendered, FillTolerance);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationStaggerUndoBehaviourTest, "Odyssey.Animation.Stagger.UndoBehaviourNotifies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Undoing a change of the behaviour of a stagger cell announces the change of the frames it replicates. */
bool FOdysseyAnimationStaggerUndoBehaviourTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageStagger* const Stagger = AddStagger(Animation.Get());
    {
        const FText TransactionName = FText::FromStringView(TEXTVIEW("Set the stagger behaviour"));
        const FScopedTransaction Transaction(TransactionName);
        Stagger->SetBehaviour(EOdysseyAnimationCellImageStaggerBehaviour::PingPong);
    }

    const FGuid StaggerId = Stagger->GetRenderingId();
    const FRenderingChangeCounter Changes(StaggerId);

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the behaviour"), bUndone))
    {
        return false;
    }

    TestEqual(TEXT("The behaviour is the one from before the change"), Stagger->GetBehaviour(), EOdysseyAnimationCellImageStaggerBehaviour::Loop);
    TestEqual(TEXT("Announced changes of the composition of the stagger cell"), Changes.GetNumCompositionChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationStaggerUndoReachTest, "Odyssey.Animation.Stagger.UndoReachNotifies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Undoing a change of the reach of a stagger cell announces the change of the frames it replicates. */
bool FOdysseyAnimationStaggerUndoReachTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    FScopedTestTransactionBuffer TransactionBuffer;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationCellImageStagger* const Stagger = AddStagger(Animation.Get());
    {
        const FText TransactionName = FText::FromStringView(TEXTVIEW("Set the stagger reach"));
        const FScopedTransaction Transaction(TransactionName);
        Stagger->SetReach(3, false);
    }

    const FGuid StaggerId = Stagger->GetRenderingId();
    const FRenderingChangeCounter Changes(StaggerId);

    const bool bUndone = GEditor->UndoTransaction();
    if (!TestTrue(TEXT("Undo the reach"), bUndone))
    {
        return false;
    }

    TestEqual(TEXT("The reach is the one from before the change"), Stagger->GetReach(), 0);
    TestEqual(TEXT("Announced changes of the composition of the stagger cell"), Changes.GetNumCompositionChanges(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextResizeFrameTest, "Odyssey.Animation.RenderContext.ResizeDefaultsToFrameZero",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A resized render whose render context has no frame anymore renders frame 0. */
bool FOdysseyRenderContextResizeFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    FOdysseyRenderContext Context = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(2));
    FOdysseyAnimationRenderContext& AnimationContext = Context.FindOrAddExtension<FOdysseyAnimationRenderContext>();
    AnimationContext.Frame.Reset();
    TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeRenderTarget();
    Animation->RenderAndResize_GameThread(Target.Get(), Context);

    const TArray<FLinearColor> Expected = ExpectedFillPixels(FirstSeed);
    const TArray<FLinearColor> Rendered = ReadPixels(Target.Get());
    ComparePixels(*this, TEXT("The resized render shows frame 0"), Expected, Rendered, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextResizeOnePixelTest, "Odyssey.Animation.RenderContext.ResizeOnePixelSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A resized render of a source rect of one pixel fills the destination with this pixel. */
bool FOdysseyRenderContextResizeOnePixelTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    const FOdysseyRenderContext Context = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(0));
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = MakeRenderTarget();
    UTextureRenderTarget2D* const RenderTarget = Target.Get();
    const FIntRect OnePixel(0, 0, 1, 1);
    const FIntRect WholeTarget(0, 0, Width, Height);
    Animation->RenderAndResize_GameThread(RenderTarget, Context, OnePixel, WholeTarget);

    const FColor FirstPixel = FillColor(FirstSeed, 0, 0);
    const FLinearColor ExpectedPixel = FLinearColor::FromSRGBColor(FirstPixel);
    TArray<FLinearColor> Expected;
    Expected.Init(ExpectedPixel, Width * Height);
    const TArray<FLinearColor> Rendered = ReadPixels(RenderTarget);
    ComparePixels(*this, TEXT("The resized render shows the first pixel everywhere"), Expected, Rendered, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextOutOfPegsKeyTest, "Odyssey.Animation.RenderContext.OutOfPegsFlagTransformsKeyOnce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A lighttable key out of pegs is drawn at the same place whether the request asks for cells out of pegs or not. */
bool FOdysseyRenderContextOutOfPegsKeyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimation* const RenderedAnimation = Animation.Get();
    FOdysseyRenderContext Context = MakeLighttableContext(RenderedAnimation, EOdysseyLighttableDisplayPosition::AboveLayer);
    const TArray<FLinearColor> OnPegs = RenderWithContext(RenderedAnimation, EOdysseyRenderingType::Editor, &Context);

    // Only the key is out of pegs: the cell of the frame is drawn at the same place by both requests.
    UOdysseyAnimationCellImageRaster* Key = Cell(RenderedAnimation, 0);
    FOdysseyAnimationCellOutOfPegs Pegs;
    Pegs.Pan = FVector2D(3, -2);
    Key->SetOutOfPegs(Pegs);
    const TArray<FLinearColor> WithoutFlag = RenderWithContext(RenderedAnimation, EOdysseyRenderingType::Editor, &Context);
    Context.Flags = EOdysseyRenderingFlags::OutOfPegs;
    const TArray<FLinearColor> WithFlag = RenderWithContext(RenderedAnimation, EOdysseyRenderingType::Editor, &Context);

    TestFalse(TEXT("The key out of pegs is moved"), WithoutFlag == OnPegs);
    ComparePixels(*this, TEXT("The key is moved once, with or without the out of pegs flag"), WithoutFlag, WithFlag, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextPlayerFlagsTest, "Odyssey.Animation.RenderContext.PlayerFollowsRenderFlags",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A player renders its frame again when its rendering flags change, the composition of the frame being the same. */
bool FOdysseyRenderContextPlayerFlagsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimation* const PlayedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* First = Cell(PlayedAnimation, 0);
    FOdysseyAnimationCellOutOfPegs Pegs;
    Pegs.Pan = FVector2D(3, -2);
    First->SetOutOfPegs(Pegs);

    UOdysseyAnimationPlayer* const NewPlayer = NewObject<UOdysseyAnimationPlayer>();
    TStrongObjectPtr<UOdysseyAnimationPlayer> Player(NewPlayer);
    Player->SetAnimation(PlayedAnimation);
    // The player updates its render target when it ticks, as in the editor.
    FTickableEditorObject* const Tickable = Player.Get();
    auto ReadPlayer = [&Player, Tickable]() -> TArray<FLinearColor>
    {
        Tickable->Tick(0.0f);
        UTextureRenderTarget2D* const Target = Player->GetRenderTarget();
        if (!Target)
        {
            UE_LOGF(LogTemp, Error, "The player of %ls has no render target.", *GetNameSafe(Player->GetAnimation()));
            return {};
        }
        return ReadPixels(Target);
    };

    const TArray<FLinearColor> OnPegs = ReadPlayer();
    if (!TestFalse(TEXT("The player renders the frame"), OnPegs.IsEmpty()))
    {
        return false;
    }

    Player->SetRenderFlags(EOdysseyRenderingFlags::OutOfPegs);
    const TArray<FLinearColor> OutOfPegs = ReadPlayer();
    if (!TestFalse(TEXT("The player renders the frame with the out of pegs flag"), OutOfPegs.IsEmpty()))
    {
        return false;
    }

    TestFalse(TEXT("With the out of pegs flag, the player shows the cell moved"), OutOfPegs == OnPegs);
    Player->SetRenderFlags(EOdysseyRenderingFlags::None);
    const TArray<FLinearColor> OnPegsAgain = ReadPlayer();
    TestTrue(TEXT("Without the flag, the player shows the cell on pegs again"), OnPegsAgain == OnPegs);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextCopyTest, "Odyssey.Rendering.Context.Copy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A copy of a render context clones its extensions: it starts with their values, and changing them leaves the original unchanged. */
// To move to OdysseyRendering: it tests FOdysseyRenderContext, with the animation extension as the only extension at hand here.
bool FOdysseyRenderContextCopyTest::RunTest(const FString& Parameters)
{
    FOdysseyRenderContext Original = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(2));
    Original.Type = EOdysseyRenderingType::Editor;
    Original.Flags = EOdysseyRenderingFlags::OutOfPegs;
    const FGuid OverriddenId = FGuid::NewGuid();
    Original.Overrides.FindOrAdd(OverriddenId);
    FOdysseyRenderContext Copy = Original;
    TestTrue(TEXT("The copy has the rendering type of the original"), Copy.Type == Original.Type);
    TestTrue(TEXT("The copy has the rendering flags of the original"), Copy.Flags == Original.Flags);
    TestTrue(TEXT("The copy has the overrides of the original"), Copy.Overrides.Contains(OverriddenId));
    const FOdysseyAnimationRenderContext* CopiedExtension = Copy.GetExtension<FOdysseyAnimationRenderContext>();
    if (!TestNotNull(TEXT("The copy has the extension"), CopiedExtension))
    {
        return false;
    }

    if (!TestTrue(TEXT("The copied extension has a frame"), CopiedExtension->Frame.IsSet()))
    {
        return false;
    }

    TestEqual(TEXT("The copied extension has the frame of the original"), CopiedExtension->Frame.GetValue().Value, 2);

    FOdysseyAnimationRenderContext& CopyExtension = Copy.FindOrAddExtension<FOdysseyAnimationRenderContext>();
    CopyExtension.Frame.Reset();
    const FOdysseyAnimationRenderContext* OriginalExtension = Original.GetExtension<FOdysseyAnimationRenderContext>();
    if (!TestNotNull(TEXT("The original keeps its extension"), OriginalExtension))
    {
        return false;
    }

    if (!TestTrue(TEXT("The original keeps its frame"), OriginalExtension->Frame.IsSet()))
    {
        return false;
    }

    TestEqual(TEXT("Changing the copy leaves the frame of the original"), OriginalExtension->Frame.GetValue().Value, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPreBehaviourTest, "Odyssey.Animation.Layer.PreBehaviour",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Before the range of its cells, a layer renders nothing, or its first cell (Hold), its last (Loop) or its first reflected (PingPong). */
bool FOdysseyAnimationLayerPreBehaviourTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    const FOdysseyRenderContext Context = MakeRedGreenContext(Animation.Get(), -1);
    const TArray<FLinearColor> NonePixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Before the animation range, None clears the output"), NonePixels, FLinearColor::Transparent, ReplacementTolerance);
    Layer->SetPreBehaviour(EOdysseyLayerImagePostBehaviour::Hold);
    const TArray<FLinearColor> HoldPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Pre Hold renders the first cell"), HoldPixels, FLinearColor::Red, ReplacementTolerance);
    Layer->SetPreBehaviour(EOdysseyLayerImagePostBehaviour::Loop);
    const TArray<FLinearColor> LoopPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Pre Loop renders the last cell"), LoopPixels, FLinearColor::Green, ReplacementTolerance);
    Layer->SetPreBehaviour(EOdysseyLayerImagePostBehaviour::PingPong);
    const TArray<FLinearColor> PingPongPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Pre PingPong reflects into the first cell"), PingPongPixels, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourTest, "Odyssey.Animation.Layer.PostBehaviour",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** After the range of its cells, a layer renders nothing, or its last cell (Hold), its first (Loop) or its cells reflected (PingPong). */
bool FOdysseyAnimationLayerPostBehaviourTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    FOdysseyRenderContext Context = MakeRedGreenContext(Animation.Get(), 5);
    const TArray<FLinearColor> NonePixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("After the animation range, None clears the output"), NonePixels, FLinearColor::Transparent, ReplacementTolerance);
    Layer->SetPostBehaviour(EOdysseyLayerImagePostBehaviour::Hold);
    const TArray<FLinearColor> HoldPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Post Hold renders the last cell"), HoldPixels, FLinearColor::Green, ReplacementTolerance);
    Layer->SetPostBehaviour(EOdysseyLayerImagePostBehaviour::Loop);
    const TArray<FLinearColor> LoopPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Post Loop renders the first cell"), LoopPixels, FLinearColor::Red, ReplacementTolerance);
    Layer->SetPostBehaviour(EOdysseyLayerImagePostBehaviour::PingPong);
    SetFrame(Context, 7);
    const TArray<FLinearColor> PingPongPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Post PingPong reflects into the first cell"), PingPongPixels, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourCompositionTest, "Odyssey.Animation.Layer.CompositionFollowsPostBehaviour",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** After the range of its cells, the rendering composition of a layer holds the cell its post behaviour resolves, and only it. */
bool FOdysseyAnimationLayerPostBehaviourCompositionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    Layer->SetPostBehaviour(EOdysseyLayerImagePostBehaviour::PingPong);
    const TArray<FOdysseyRenderingCompositionEntry> Composition = Layer->GetRenderingComposition(EOdysseyRenderingType::Render, 7);
    UOdysseyAnimationCellImageRaster* First = Cell(Animation.Get(), 0);
    const FGuid FirstId = First->GetRenderingId();
    TestTrue(TEXT("Rendering composition follows the resolved animation cell"), UE::OdysseyRendering::ContainsRenderingId(Composition, FirstId));
    UOdysseyAnimationCellImageRaster* Second = Cell(Animation.Get(), 1);
    const FGuid SecondId = Second->GetRenderingId();
    TestFalse(TEXT("Rendering composition excludes the other animation cell"), UE::OdysseyRendering::ContainsRenderingId(Composition, SecondId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationCellStaggerTest, "Odyssey.Animation.Cell.Stagger",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A stagger cell renders the cells of the earlier frames of its layer it replicates. */
bool FOdysseyAnimationCellStaggerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    AddStagger(Animation.Get());
    FOdysseyRenderContext Context = MakeRedGreenContext(Animation.Get(), 5);
    const TArray<FLinearColor> FirstPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Stagger renders the first referenced cell"), FirstPixels, FLinearColor::Red, ReplacementTolerance);
    SetFrame(Context, 7);
    const TArray<FLinearColor> LaterPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Stagger renders the later referenced cell"), LaterPixels, FLinearColor::Green, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationExportImageSequenceTest, "Odyssey.Animation.Export.ImageSequence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** An image sequence export writes one image per distinct frame, holding the pixels of the cells the frame resolves, stagger cells included. */
bool FOdysseyAnimationExportImageSequenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextAnimationTests;
    UPackage* const TransientPackage = GetTransientPackage();
    UOdysseyAnimation* const NewAnimation = MakeAnimation(TransientPackage, EOdysseyAnimationFormat::BGRA8);
    TStrongObjectPtr<UOdysseyAnimation> Animation(NewAnimation);
    AddStagger(Animation.Get());
    const FString IntermediateDirectory = FPaths::ProjectIntermediateDir();
    const FString ExportDirectory = FPaths::Combine(IntermediateDirectory, TEXT("OdysseyAnimationExportTests"));
    const FGuid ExportGuid = FGuid::NewGuid();
    const FString ExportName = ExportGuid.ToString(EGuidFormats::Digits);
    // Frames 5 and 6 show the first cell, frame 7 the second: only frames 5 and 7 are written.
    const TArray<FString> ExportedPaths = Odyssey::ExportAsImageSequence(Animation.Get(), FInt32Range(5, 7),
        ExportName, ExportDirectory, EOdysseyExportImageFormat::PNG);
    IFileManager& FileManager = IFileManager::Get();
    ON_SCOPE_EXIT
    {
        for (const FString& ExportedPath : ExportedPaths)
        {
            FileManager.Delete(*ExportedPath);
        }
    };
    if (!TestEqual(TEXT("Sequence export writes one image per distinct frame"), ExportedPaths.Num(), 2))
    {
        return false;
    }

    CheckExportedFill(*this, TEXT("Frame 5 shows the first cell"), ExportedPaths[0], FirstSeed);
    CheckExportedFill(*this, TEXT("Frame 7 shows the second cell"), ExportedPaths[1], SecondSeed);
    return true;
}
#endif
