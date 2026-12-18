// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimation.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationPlayer.h"
#include "OdysseyAnimationRenderContext.h"
#include "OdysseyLayer.h"
#include "OdysseyLayerStack.h"
#include "OdysseyLayerStackRenderContext.h"
#include "OdysseyLighttable.h"
#include "OdysseyRenderContext.h"
#include "OdysseyRenderingCompositionEntry.h"
#include "Tests/OdysseyAnimationEditorTestUtils.h"

/**
 * The renders of an animation through a render context: its overrides, its lighttable, its frame, its rendering flags and
 * its copies, the renders of a layer before and after the range of its cells, and the renders of a stagger cell.
 */
namespace Odyssey::AnimationEditorCoreRenderContextTests
{
using namespace Odyssey::AnimationEditorTests;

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

/**
 * Returns an editor render context of frame 2 of MakeAnimation(), which shows the second cell, its layer showing the first cell
 * as a lighttable key, at an opacity of 100 % and tinted with red: a color of channels 0 and 1, the same encoded as decoded.
 */
FOdysseyRenderContext MakeLighttableContext(TNotNull<UOdysseyAnimation*> Animation, EOdysseyLighttableDisplayPosition Position)
{
    FOdysseyRenderContext Context;
    Context.Type = EOdysseyRenderingType::Editor;
    SetFrame(Context, 2);
    const FOdysseyLighttable PreviousKeyLighttable = MakeLighttable();
    TSharedPtr<FOdysseyLighttable> Lighttable = MakeShared<FOdysseyLighttable>(PreviousKeyLighttable);
    Lighttable->DisplayPosition = Position;
    Lighttable->PreviousKeys[0].Opacity = 100.f;
    Lighttable->PreviousKeysColor = FLinearColor::Red;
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

/**
 * Replaces the first cell of MakeAnimation(), the key of MakeLighttableContext(), with opaque black in a render context:
 * the lighttable of MakeLighttableContext() then shows opaque red on every pixel.
 */
void ReplaceKeyWithBlack(FOdysseyRenderContext& Context, TNotNull<UOdysseyAnimation*> Animation)
{
    UOdysseyAnimationCellImageRaster* Key = Cell(Animation, 0);
    const FGuid KeyId = Key->GetRenderingId();
    ReplaceWithColor(Context, KeyId, FLinearColor::Black);
}

/** The pan of the cells the tests move out of pegs, in pixels of the cell: 3 pixels to the right. */
constexpr int32 PanX = 3;

/** The pan of the cells the tests move out of pegs, in pixels of the cell: 2 pixels up, the rows of an image going down. */
constexpr int32 PanY = -2;

/** Moves a cell out of pegs by the pan (PanX, PanY), a whole number of pixels, without rotation nor scale. */
void PanOutOfPegs(TNotNull<UOdysseyAnimationCellImageRaster*> Target)
{
    FOdysseyAnimationCellOutOfPegs Pegs;
    Pegs.Pan = FVector2D(PanX, PanY);
    Target->SetOutOfPegs(Pegs);
}

/** Returns whether the render pixel (PixelX, PixelY) shows a pixel of a cell moved by PanOutOfPegs(): the cell pixel (PixelX - PanX, PixelY - PanY) exists. */
bool IsCoveredByPannedCell(int32 PixelX, int32 PixelY)
{
    const int32 CellX = PixelX - PanX;
    const int32 CellY = PixelY - PanY;
    const bool bInColumns = CellX >= 0 && CellX < Width;
    const bool bInRows = CellY >= 0 && CellY < Height;
    return bInColumns && bInRows;
}

/**
 * Checks that a render shows, moved by PanOutOfPegs(), a cell of an 8-bit animation filled by Fill() with a seed: the pixels
 * covered by the moved cell have the decoded color Fill() wrote in the pixel they show, and the others are transparent.
 * The color under a zero alpha is unspecified: only the alpha of the pixels the cell does not cover is compared.
 */
bool CheckPannedFill(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Pixels, uint8 Seed)
{
    const FString Label(What);
    const int32 NumPixels = Pixels.Num();
    const FString CountMessage = Label + TEXT(": pixel count");
    if (!Test.TestEqual(CountMessage, NumPixels, Width * Height))
    {
        return false;
    }

    for (int32 Index = 0; Index < NumPixels; ++Index)
    {
        const int32 PixelX = Index % Width;
        const int32 PixelY = Index / Width;
        const FLinearColor& Actual = Pixels[Index];
        if (IsCoveredByPannedCell(PixelX, PixelY))
        {
            const FColor CellColor = FillColor(Seed, PixelX - PanX, PixelY - PanY);
            const FLinearColor Expected = FLinearColor::FromSRGBColor(CellColor);
            if (!Actual.Equals(Expected, FillTolerance))
            {
                const FString ExpectedText = Expected.ToString();
                const FString ActualText = Actual.ToString();
                const FString Message = FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *Label, PixelX, PixelY, *ExpectedText, *ActualText);
                Test.AddError(Message);
                return false;
            }
        }
        else if (!FMath::IsNearlyZero(Actual.A, ReplacementTolerance))
        {
            const FString Message = FString::Printf(TEXT("%s: pixel (%d, %d), past the borders of the moved cell, expected alpha 0, got %f"), *Label, PixelX, PixelY, Actual.A);
            Test.AddError(Message);
            return false;
        }
    }
    return true;
}

/**
 * Checks that a render shows an opaque cell moved by PanOutOfPegs() and nothing else, whatever the colors of the cell:
 * the alpha is 1 on the pixels covered by the moved cell and 0 on the others.
 */
bool CheckPannedCoverage(FAutomationTestBase& Test, FStringView What, TConstArrayView<FLinearColor> Pixels)
{
    const FString Label(What);
    const int32 NumPixels = Pixels.Num();
    const FString CountMessage = Label + TEXT(": pixel count");
    if (!Test.TestEqual(CountMessage, NumPixels, Width * Height))
    {
        return false;
    }

    for (int32 Index = 0; Index < NumPixels; ++Index)
    {
        const int32 PixelX = Index % Width;
        const int32 PixelY = Index / Width;
        float ExpectedAlpha = 0.0f;
        if (IsCoveredByPannedCell(PixelX, PixelY))
        {
            ExpectedAlpha = 1.0f;
        }

        const float ActualAlpha = Pixels[Index].A;
        if (!FMath::IsNearlyEqual(ActualAlpha, ExpectedAlpha, ReplacementTolerance))
        {
            const FString Message = FString::Printf(TEXT("%s: pixel (%d, %d) expected alpha %f, got %f"), *Label, PixelX, PixelY, ExpectedAlpha, ActualAlpha);
            Test.AddError(Message);
            return false;
        }
    }
    return true;
}

/**
 * Returns the render of an animation of MakeAnimation(), its first cell replaced with red and its second with green, on
 * frame -1, the frame before the range of the cells of its layer (frames 0 to 4), the layer having the given pre behaviour.
 */
TArray<FLinearColor> RenderBeforeRange(EOdysseyLayerImagePostBehaviour Behaviour)
{
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const NewAnimation = Animation.Get();
    UOdysseyAnimationLayer* const Layer = FirstLayer(NewAnimation);
    Layer->SetPreBehaviour(Behaviour);
    const FOdysseyRenderContext Context = MakeRedGreenContext(NewAnimation, -1);
    return RenderWithContext(NewAnimation, EOdysseyRenderingType::Render, &Context);
}

/**
 * Returns the render of an animation of MakeAnimation(), its first cell replaced with red and its second with green, on
 * a frame after the range of the cells of its layer (frames 0 to 4), the layer having the given post behaviour.
 */
TArray<FLinearColor> RenderAfterRange(EOdysseyLayerImagePostBehaviour Behaviour, int32 Frame)
{
    const TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const NewAnimation = Animation.Get();
    UOdysseyAnimationLayer* const Layer = FirstLayer(NewAnimation);
    Layer->SetPostBehaviour(Behaviour);
    const FOdysseyRenderContext Context = MakeRedGreenContext(NewAnimation, Frame);
    return RenderWithContext(NewAnimation, EOdysseyRenderingType::Render, &Context);
}

/**
 * Returns the render context the copy tests copy: of the editor rendering type, with the out of pegs rendering flag, one
 * override, of the node OverriddenId, and the animation extension, on frame 2. Each value differs from the one of a default
 * render context, so that a copy that loses one is told from the original.
 */
FOdysseyRenderContext MakeContextToCopy(const FGuid OverriddenId)
{
    FOdysseyRenderContext Context = FOdysseyAnimationRenderContext::MakeForFrame(FFrameNumber(2));
    Context.Type = EOdysseyRenderingType::Editor;
    Context.Flags = EOdysseyRenderingFlags::OutOfPegs;
    Context.Overrides.FindOrAdd(OverriddenId);
    return Context;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextLighttablePreviewTest, "Odyssey.Animation.RenderContext.LighttableKeysFollowOverrides",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The override of a cell, e.g. its edit preview, also applies when the cell is rendered as a lighttable key. */
bool FOdysseyRenderContextLighttablePreviewTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const AnimationObject = Animation.Get();

    // On frame 2, the second cell is shown, and the first one only through the previous key of the lighttable.
    FOdysseyRenderContext Context = MakeLighttableContext(AnimationObject, EOdysseyLighttableDisplayPosition::UnderLayer);
    int32 DecoratorCalls = 0;
    CountFirstCellRenders(Context, AnimationObject, DecoratorCalls);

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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    const FGuid LayerId = Layer->GetRenderingId();

    // The layer has no content at all: its content decorator returns no render.
    FOdysseyRenderContext EmptyContext = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::UnderLayer);
    EmptyContext.Overrides.FindOrAdd(LayerId).ContentDecorator = [](IOdysseyTextureRenderingAbility::FRenderFunction)
        -> IOdysseyTextureRenderingAbility::FRenderFunction
    {
        return IOdysseyTextureRenderingAbility::FRenderFunction();
    };
    // The lighttable of a black key is opaque red everywhere, see ReplaceKeyWithBlack(): nothing else is drawn.
    ReplaceKeyWithBlack(EmptyContext, Animation.Get());
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &EmptyContext);
    CheckUniform(*this, TEXT("A layer without content renders its lighttable under it"), Rendered, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextOverlayWithoutContentTest, "Odyssey.Animation.RenderContext.OverlayRendersWithoutContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A node without content still renders its overlay: a lighttable shown above a layer whose content is empty. */
bool FOdysseyRenderContextOverlayWithoutContentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    const FGuid LayerId = Layer->GetRenderingId();

    // The layer has no content at all: its content decorator returns no render.
    FOdysseyRenderContext EmptyContext = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::AboveLayer);
    EmptyContext.Overrides.FindOrAdd(LayerId).ContentDecorator = [](IOdysseyTextureRenderingAbility::FRenderFunction)
        -> IOdysseyTextureRenderingAbility::FRenderFunction
    {
        return IOdysseyTextureRenderingAbility::FRenderFunction();
    };
    // The lighttable of a black key is opaque red everywhere, see ReplaceKeyWithBlack(): nothing else is drawn.
    ReplaceKeyWithBlack(EmptyContext, Animation.Get());
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &EmptyContext);
    CheckUniform(*this, TEXT("A layer without content renders its lighttable above it"), Rendered, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextUnderlayUnderContentTest, "Odyssey.Animation.RenderContext.UnderlayIsDrawnUnderContent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** The underlay of a node is drawn under its content: an opaque content hides a lighttable shown under its layer. */
bool FOdysseyRenderContextUnderlayUnderContentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    FOdysseyRenderContext Context = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::AboveLayer);
    ReplaceLayerContentWithGreen(Context, Animation.Get());
    // The lighttable of a black key is opaque red everywhere, see ReplaceKeyWithBlack(): drawn over the opaque green content,
    // it hides it. Odyssey.Animation.RenderContext.UnderlayIsDrawnUnderContent shows that this content is drawn.
    ReplaceKeyWithBlack(Context, Animation.Get());
    const TArray<FLinearColor> Rendered = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Editor, &Context);
    CheckUniform(*this, TEXT("The lighttable shows over the replaced content"), Rendered, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextContentReplacementKeepsLighttableTest, "Odyssey.Animation.RenderContext.ContentReplacementKeepsLighttable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Replacing the content of a node leaves its underlay as it is: the lighttable of a layer is still built. */
bool FOdysseyRenderContextContentReplacementKeepsLighttableTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimationLayer* Layer = FirstLayer(Animation.Get());
    const FOdysseyRenderContext Context = MakeLighttableContext(Animation.Get(), EOdysseyLighttableDisplayPosition::UnderLayer);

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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    for (const bool bLinearCompositing : { false, true })
    {
        FString Mode = TEXT("encoded compositing");
        if (bLinearCompositing)
        {
            Mode = TEXT("linear compositing");
        }
        TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextResizeFrameTest, "Odyssey.Animation.RenderContext.ResizeDefaultsToFrameZero",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A resized render whose render context has no frame anymore renders frame 0. */
bool FOdysseyRenderContextResizeFrameTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
/** A lighttable key out of pegs is drawn moved by its pan, once, whether the request asks for cells out of pegs or not. */
bool FOdysseyRenderContextOutOfPegsKeyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const RenderedAnimation = Animation.Get();
    FOdysseyRenderContext Context = MakeLighttableContext(RenderedAnimation, EOdysseyLighttableDisplayPosition::AboveLayer);
    // The lighttable alone: the cell of the frame is replaced with nothing visible, so the render has the alpha of the key.
    UOdysseyAnimationCellImageRaster* Second = Cell(RenderedAnimation, 1);
    const FGuid SecondId = Second->GetRenderingId();
    ReplaceWithColor(Context, SecondId, FLinearColor::Transparent);

    // Only the key is out of pegs. It is opaque: moved once, it covers the pixels IsCoveredByPannedCell() tells, and only them.
    // Moved twice, by the lighttable and by the request, it would be 6 pixels to the right and 4 pixels up; not moved, everywhere.
    UOdysseyAnimationCellImageRaster* Key = Cell(RenderedAnimation, 0);
    PanOutOfPegs(Key);
    const TArray<FLinearColor> WithoutFlag = RenderWithContext(RenderedAnimation, EOdysseyRenderingType::Editor, &Context);
    Context.Flags = EOdysseyRenderingFlags::OutOfPegs;
    const TArray<FLinearColor> WithFlag = RenderWithContext(RenderedAnimation, EOdysseyRenderingType::Editor, &Context);

    CheckPannedCoverage(*this, TEXT("Without the out of pegs flag, the key is moved by its pan once"), WithoutFlag);
    CheckPannedCoverage(*this, TEXT("With the out of pegs flag, the key is moved by its pan once"), WithFlag);
    ComparePixels(*this, TEXT("The key is moved once, with or without the out of pegs flag"), WithoutFlag, WithFlag, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextPlayerFlagsTest, "Odyssey.Animation.RenderContext.PlayerFollowsRenderFlags",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/**
 * A player renders its frame again when its rendering flags change, the composition of the frame being the same: it shows
 * the cell of its frame moved out of pegs with the out of pegs flag, and on pegs without it.
 */
bool FOdysseyRenderContextPlayerFlagsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    UOdysseyAnimation* const PlayedAnimation = Animation.Get();
    UOdysseyAnimationCellImageRaster* First = Cell(PlayedAnimation, 0);
    PanOutOfPegs(First);

    // The player updates its render target when it ticks, as in the editor: each read ticks it first.
    const TStrongObjectPtr<UOdysseyAnimationPlayer> PlayerOwner = MakePlayer(PlayedAnimation);
    UOdysseyAnimationPlayer* const Player = PlayerOwner.Get();

    // A new player is on frame 0, which shows the first cell: on pegs, the pixels Fill() wrote, decoded.
    const TArray<FLinearColor> ExpectedOnPegs = ExpectedFillPixels(FirstSeed);
    const TArray<FLinearColor> OnPegs = ReadUpdatedPixels(Player);
    if (!TestFalse(TEXT("The player renders the frame"), OnPegs.IsEmpty()))
    {
        return false;
    }

    ComparePixels(*this, TEXT("Without the out of pegs flag, the player shows the cell on pegs"), ExpectedOnPegs, OnPegs, FillTolerance);
    Player->SetRenderFlags(EOdysseyRenderingFlags::OutOfPegs);
    const TArray<FLinearColor> OutOfPegs = ReadUpdatedPixels(Player);
    if (!TestFalse(TEXT("The player renders the frame with the out of pegs flag"), OutOfPegs.IsEmpty()))
    {
        return false;
    }

    CheckPannedFill(*this, TEXT("With the out of pegs flag, the player shows the cell moved"), OutOfPegs, FirstSeed);
    Player->SetRenderFlags(EOdysseyRenderingFlags::None);
    const TArray<FLinearColor> OnPegsAgain = ReadUpdatedPixels(Player);
    ComparePixels(*this, TEXT("Without the flag, the player shows the cell on pegs again"), ExpectedOnPegs, OnPegsAgain, FillTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextCopyKeepsValuesTest, "Odyssey.Rendering.Context.CopyKeepsValues",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A copy of a render context starts with the rendering type, the rendering flags, the overrides and the extensions of the original. */
// To move to OdysseyRendering: it tests FOdysseyRenderContext, with the animation extension as the only extension at hand here.
bool FOdysseyRenderContextCopyKeepsValuesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const FGuid OverriddenId = FGuid::NewGuid();
    const FOdysseyRenderContext Original = MakeContextToCopy(OverriddenId);
    const FOdysseyRenderContext Copy = Original;
    // The expected values are those MakeContextToCopy() documents, not read back from the original.
    TestTrue(TEXT("The copy has the rendering type of the original"), Copy.Type == EOdysseyRenderingType::Editor);
    TestTrue(TEXT("The copy has the rendering flags of the original"), Copy.Flags == EOdysseyRenderingFlags::OutOfPegs);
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

    const FFrameNumber CopiedFrame = CopiedExtension->Frame.GetValue();
    TestEqual(TEXT("The copied extension has the frame of the original"), CopiedFrame.Value, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderContextCopyLeavesOriginalTest, "Odyssey.Rendering.Context.CopyLeavesOriginalUnchanged",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** A copy of a render context clones its extensions: changing an extension of the copy leaves the one of the original unchanged. */
bool FOdysseyRenderContextCopyLeavesOriginalTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const FGuid OverriddenId = FGuid::NewGuid();
    const FOdysseyRenderContext Original = MakeContextToCopy(OverriddenId);
    FOdysseyRenderContext Copy = Original;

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

    const FFrameNumber OriginalFrame = OriginalExtension->Frame.GetValue();
    TestEqual(TEXT("Changing the copy leaves the frame of the original"), OriginalFrame.Value, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPreBehaviourNoneTest, "Odyssey.Animation.Layer.PreBehaviourNoneRendersNothing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Before the range of its cells, a layer without pre behaviour renders nothing. */
bool FOdysseyAnimationLayerPreBehaviourNoneTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderBeforeRange(EOdysseyLayerImagePostBehaviour::None);
    CheckUniform(*this, TEXT("Before the animation range, None clears the output"), Pixels, FLinearColor::Transparent, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPreBehaviourHoldTest, "Odyssey.Animation.Layer.PreBehaviourHoldRendersFirstCell",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Before the range of its cells, a layer holding renders its first frame, frame 0: the first cell, replaced with red. */
bool FOdysseyAnimationLayerPreBehaviourHoldTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderBeforeRange(EOdysseyLayerImagePostBehaviour::Hold);
    CheckUniform(*this, TEXT("Pre Hold renders the first cell"), Pixels, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPreBehaviourLoopTest, "Odyssey.Animation.Layer.PreBehaviourLoopRendersLastCell",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** One frame before the range of its cells, a layer looping renders its last frame, frame 4: the second cell, replaced with green. */
bool FOdysseyAnimationLayerPreBehaviourLoopTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderBeforeRange(EOdysseyLayerImagePostBehaviour::Loop);
    CheckUniform(*this, TEXT("Pre Loop renders the last cell"), Pixels, FLinearColor::Green, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPreBehaviourPingPongTest, "Odyssey.Animation.Layer.PreBehaviourPingPongRendersFirstCell",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** One frame before the range of its cells, a layer in ping-pong renders the frame after its first, frame 1: the first cell, replaced with red. */
bool FOdysseyAnimationLayerPreBehaviourPingPongTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderBeforeRange(EOdysseyLayerImagePostBehaviour::PingPong);
    CheckUniform(*this, TEXT("Pre PingPong reflects into the first cell"), Pixels, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourNoneTest, "Odyssey.Animation.Layer.PostBehaviourNoneRendersNothing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** After the range of its cells, a layer without post behaviour renders nothing. */
bool FOdysseyAnimationLayerPostBehaviourNoneTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderAfterRange(EOdysseyLayerImagePostBehaviour::None, 5);
    CheckUniform(*this, TEXT("After the animation range, None clears the output"), Pixels, FLinearColor::Transparent, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourHoldTest, "Odyssey.Animation.Layer.PostBehaviourHoldRendersLastCell",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** After the range of its cells, a layer holding renders its last frame, frame 4: the second cell, replaced with green. */
bool FOdysseyAnimationLayerPostBehaviourHoldTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderAfterRange(EOdysseyLayerImagePostBehaviour::Hold, 5);
    CheckUniform(*this, TEXT("Post Hold renders the last cell"), Pixels, FLinearColor::Green, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourLoopTest, "Odyssey.Animation.Layer.PostBehaviourLoopRendersFirstCell",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** One frame after the range of its cells, a layer looping renders its first frame, frame 0: the first cell, replaced with red. */
bool FOdysseyAnimationLayerPostBehaviourLoopTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderAfterRange(EOdysseyLayerImagePostBehaviour::Loop, 5);
    CheckUniform(*this, TEXT("Post Loop renders the first cell"), Pixels, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourPingPongTest, "Odyssey.Animation.Layer.PostBehaviourPingPongRendersFirstCell",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/**
 * Three frames after the range of its cells, on frame 7, a layer in ping-pong renders the frame three frames before its last,
 * frame 1: the first cell, replaced with red.
 */
bool FOdysseyAnimationLayerPostBehaviourPingPongTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    const TArray<FLinearColor> Pixels = RenderAfterRange(EOdysseyLayerImagePostBehaviour::PingPong, 7);
    CheckUniform(*this, TEXT("Post PingPong reflects into the first cell"), Pixels, FLinearColor::Red, ReplacementTolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationLayerPostBehaviourCompositionTest, "Odyssey.Animation.Layer.CompositionFollowsPostBehaviour",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** After the range of its cells, the rendering composition of a layer holds the cell its post behaviour resolves, and only it. */
bool FOdysseyAnimationLayerPostBehaviourCompositionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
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
    using namespace Odyssey::AnimationEditorCoreRenderContextTests;
    TStrongObjectPtr<UOdysseyAnimation> Animation = MakeTransientAnimation();
    AddStagger(Animation.Get());
    FOdysseyRenderContext Context = MakeRedGreenContext(Animation.Get(), 5);
    const TArray<FLinearColor> FirstPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Stagger renders the first referenced cell"), FirstPixels, FLinearColor::Red, ReplacementTolerance);
    SetFrame(Context, 7);
    const TArray<FLinearColor> LaterPixels = RenderWithContext(Animation.Get(), EOdysseyRenderingType::Render, &Context);
    CheckUniform(*this, TEXT("Stagger renders the later referenced cell"), LaterPixels, FLinearColor::Green, ReplacementTolerance);
    return true;
}
#endif
